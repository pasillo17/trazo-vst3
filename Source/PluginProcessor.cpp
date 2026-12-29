#include "PluginProcessor.h"
#include "PluginEditor.h"

TrazoProcessor::TrazoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    for (int i = 0; i < trazo::kEffectSlots; ++i)
        effectSettings[(std::size_t) i] =
            trazo::defaultSettings (trazo::legacyEffectFromIndex (i));
    retireQueue.reserve (16); // que el audio nunca realoque al retirar
    renderThread = std::thread ([this] { renderWorkerLoop(); });
}

TrazoProcessor::~TrazoProcessor()
{
    stopWorker.store (true);
    if (renderThread.joinable())
        renderThread.join();
}

void TrazoProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    monitorGainStep = 1.0f / std::max (64.0f, (float) (currentSampleRate * 0.010));
    clipFadeTotal = (int) std::max (128.0, currentSampleRate * 0.012);
    captureGeneration.fetch_add (1);
    {
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        const int wanted = (int) (currentSampleRate * maxCaptureSeconds);
        if (capture.getNumChannels() != 2 || capture.getNumSamples() != wanted)
            capture.setSize (2, wanted);
        capture.clear();
    }
    capturedSamples.store (0);
    captureStartSample.store (-1);
    captureArmed.store (true);
    expectedNextPosition = -1;
    wasPlaying = false;
    wetGain = 0.0f;
    deltaGain = 0.0f;
    dryGain = 1.0f;
    audioClipCache.reset();
    previousClip.reset();
    retirePending.reset();
    clipFadePos = clipFadeTotal;
    publishClip (nullptr);
}

bool TrazoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
           && out == juce::AudioChannelSet::stereo();
}

void TrazoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    bool isPlaying = false;
    juce::int64 positionInSamples = -1;
    double ppq = -1.0;
    double bpm = 0.0;

    if (auto* playHead = getPlayHead())
    {
        if (auto info = playHead->getPosition())
        {
            isPlaying = info->getIsPlaying();
            if (auto b = info->getBpm(); b && std::isfinite (*b) && *b > 0.0) { bpm = *b; detectedBpm.store (bpm); }
            if (auto pos = info->getTimeInSamples()) positionInSamples = *pos;
            if (auto p = info->getPpqPosition(); p && std::isfinite (*p)) ppq = *p;
            if (auto ts = info->getTimeSignature())  timeSigNumerator.store (juce::jmax (1, ts->numerator));
        }
    }
    // Fallback si el DAW no da posicion en samples: PPQ + BPM.
    if (positionInSamples < 0 && ppq >= 0.0 && bpm > 0.0 && currentSampleRate > 0.0)
        positionInSamples = (juce::int64) std::llround (ppq * 60.0 / bpm * currentSampleRate);

    transportPlaying.store (isPlaying);
    currentPositionSample.store (positionInSamples);
    currentPpq.store (ppq);

    if (clearRequested.exchange (false))
    {
        capturedSamples.store (0);
        captureStartSample.store (-1);
        expectedNextPosition = -1;
    }

    // Entrada mono a salida estereo: duplicar para que el dry suene centrado.
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    float inPeak = 0.0f;
    for (int c = 0; c < numOut; ++c)
        inPeak = std::max (inPeak, buffer.getMagnitude (c, 0, numSamples));
    inputLevel.store (std::max (inPeak, inputLevel.load() * 0.90f));
    const auto monitor = getMonitorMode();

    if (! isPlaying || numIn == 0)
    {
        // Fin de la pasada de captura: bloquearla y renderizar si hay zonas.
        if (wasPlaying && captureArmed.load() && capturedSamples.load() > 0)
        {
            captureArmed.store (false);
            requestRender();
        }
        wasPlaying = false;
        expectedNextPosition = -1;
        wetGain = 0.0f;
        deltaGain = 0.0f;
        wetActive.store (false);
        if (monitor == MonitorMode::Delta)
        {
            // En DELTA parado no suena nada: no se esta agregando nada.
            float g = dryGain;
            const float step = monitorGainStep;
            for (int i = 0; i < numSamples; ++i)
            {
                g = std::max (0.0f, g - step);
                for (int c = 0; c < numOut; ++c)
                    buffer.getWritePointer (c)[i] *= g;
            }
            dryGain = g;
        }
        else
        {
            dryGain = 1.0f;
        }
        float outPeak = 0.0f;
        for (int c = 0; c < numOut; ++c)
            outPeak = std::max (outPeak, buffer.getMagnitude (c, 0, numSamples));
        outputLevel.store (std::max (outPeak, outputLevel.load() * 0.90f));
        deltaLevel.store (deltaLevel.load() * 0.90f);
        return;
    }
    wasPlaying = true;

    if (captureArmed.load() && ! captureLoading.load())
    {
        audioInCapture.fetch_add (1);
        struct CaptureGuard { TrazoProcessor* p; ~CaptureGuard() { p->audioInCapture.fetch_sub (1); } } guard { this };
        // ---- Pasada de captura: suena el original, se guarda el dry ----
        wetGain = 0.0f;
        deltaGain = 0.0f;
        wetActive.store (false);

        // Salto de posicion (loop, click en la regla, play desde otro compas):
        // la captura arranca de nuevo desde ahi.
        if (positionInSamples >= 0 && expectedNextPosition >= 0
            && std::abs (positionInSamples - expectedNextPosition) > numSamples * 2)
        {
            capturedSamples.store (0);
            captureGeneration.fetch_add (1);
        }
        if (capturedSamples.load() == 0)
        {
            captureStartSample.store (positionInSamples);
            if (ppq >= 0.0) captureStartPpq.store (ppq);
            if (bpm > 0.0)  captureBpm.store (bpm);
        }
        expectedNextPosition = positionInSamples >= 0 ? positionInSamples + numSamples : -1;

        const int writePos = capturedSamples.load();
        const int room = std::max (0, capture.getNumSamples() - std::max (0, writePos));
        const int toCopy = std::min (numSamples, room);
        if (toCopy <= 0)
        {
            // Captura llena (5 minutos): bloquear y renderizar lo que hay.
            captureArmed.store (false);
            requestRender();
            return;
        }
        for (int c = 0; c < 2; ++c)
        {
            const int srcChannel = std::min (c, numIn - 1);
            capture.copyFrom (c, writePos, buffer, srcChannel, 0, toCopy);
        }
        capturedSamples.store (writePos + toCopy);
        if (monitor == MonitorMode::Delta)
        {
            float g = dryGain;
            const float step = monitorGainStep;
            for (int i = 0; i < numSamples; ++i)
            {
                g = std::max (0.0f, g - step);
                for (int c = 0; c < numOut; ++c)
                    buffer.getWritePointer (c)[i] *= g;
            }
            dryGain = g;
        }
        else
        {
            dryGain = 1.0f;
        }
        float outPeak = 0.0f;
        for (int c = 0; c < numOut; ++c)
            outPeak = std::max (outPeak, buffer.getMagnitude (c, 0, numSamples));
        outputLevel.store (std::max (outPeak, outputLevel.load() * 0.90f));
        deltaLevel.store (deltaLevel.load() * 0.90f);
        return;
    }

    // ---- Reproduccion en el lugar + monitor MIX/DELTA/ORIGINAL ----
    expectedNextPosition = positionInSamples >= 0 ? positionInSamples + numSamples : -1;

    if (auto lock = std::unique_lock<std::mutex> (publishMutex, std::try_to_lock);
        lock.owns_lock())
    {
        if (publishedClip != audioClipCache)
        {
            // Swap con crossfade: el clip anterior sigue sonando ~12 ms
            // mezclado con el nuevo. Sin esto, repintar con DELTA abierto
            // producia un escalon audible (crujido) en cada re-render.
            retireClip (std::move (previousClip));
            previousClip = std::move (audioClipCache);
            audioClipCache = publishedClip;
            clipFadePos = 0;
        }
    }
    if (retirePending != nullptr)
        retireClip (std::move (retirePending));
    const auto& clip = audioClipCache;
    const juce::int64 clipLength = clip != nullptr
                                       ? (juce::int64) clip->audio.length() : 0;
    const juce::int64 offset = (clip != nullptr && positionInSamples >= 0)
                                   ? positionInSamples - clip->startSample : -1;

    // Objetivos de ganancia segun monitor y posicion. Fuera del rango:
    // MIX/ORIGINAL = dry intacto, DELTA = silencio (nada agregado ahi).
    // Dentro: MIX = render, DELTA = solo lo agregado, ORIGINAL = dry.
    float* out[2] = { buffer.getWritePointer (0),
                      numOut > 1 ? buffer.getWritePointer (1) : nullptr };
    const float gainStep = monitorGainStep; // rampa ~10 ms, sin clicks
    float deltaPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        const juce::int64 clipPos = offset + i;
        const bool inside = clip != nullptr && clip->startSample >= 0
                            && clipPos >= 0 && clipPos < clipLength;
        float targetDry = 1.0f, targetWet = 0.0f, targetDelta = 0.0f;
        if (inside && monitor == MonitorMode::Mix)
        {
            targetDry = 0.0f; targetWet = 1.0f;
        }
        else if (monitor == MonitorMode::Delta)
        {
            targetDry = 0.0f;
            targetDelta = inside ? 1.0f : 0.0f;
        }
        auto approach = [gainStep] (float current, float target)
        {
            return current < target ? std::min (target, current + gainStep)
                                    : std::max (target, current - gainStep);
        };
        dryGain = approach (dryGain, targetDry);
        wetGain = approach (wetGain, targetWet);
        deltaGain = approach (deltaGain, targetDelta);
        if (dryGain >= 0.999f && wetGain <= 0.001f && deltaGain <= 0.001f)
        {
            if (clipFadePos < clipFadeTotal) ++clipFadePos;
            continue; // dry puro: cero costo, cero alteracion
        }
        const float fade = clipFadeTotal > 0
            ? std::min (1.0f, (float) clipFadePos / (float) clipFadeTotal) : 1.0f;
        const bool fading = fade < 1.0f && previousClip != nullptr;
        const juce::int64 prevPos = (fading && positionInSamples >= 0
                                     && previousClip->startSample >= 0)
            ? positionInSamples + i - previousClip->startSample : -1;
        const bool prevInside = fading && prevPos >= 0
            && prevPos < (juce::int64) previousClip->audio.length();
        for (int c = 0; c < 2 && out[c] != nullptr; ++c)
        {
            float wet = inside
                ? clip->audio.ch[(std::size_t) c][(std::size_t) clipPos] : 0.0f;
            float delta = inside
                ? clip->delta.ch[(std::size_t) c][(std::size_t) clipPos] : 0.0f;
            if (fading)
            {
                const float pw = prevInside
                    ? previousClip->audio.ch[(std::size_t) c][(std::size_t) prevPos] : 0.0f;
                const float pd = prevInside
                    ? previousClip->delta.ch[(std::size_t) c][(std::size_t) prevPos] : 0.0f;
                wet = pw + (wet - pw) * fade;
                delta = pd + (delta - pd) * fade;
            }
            deltaPeak = std::max (deltaPeak, std::abs (delta * deltaGain));
            out[c][i] = out[c][i] * dryGain + wet * wetGain + delta * deltaGain;
        }
        if (clipFadePos < clipFadeTotal)
            ++clipFadePos;
    }
    wetActive.store (wetGain > 0.5f || deltaGain > 0.5f);
    float outPeak = 0.0f;
    for (int c = 0; c < numOut; ++c)
        outPeak = std::max (outPeak, buffer.getMagnitude (c, 0, numSamples));
    outputLevel.store (std::max (outPeak, outputLevel.load() * 0.90f));
    deltaLevel.store (std::max (deltaPeak, deltaLevel.load() * 0.90f));
}

// ------------------------------------------------------------------ render

void TrazoProcessor::requestRender()
{
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds> (
                         std::chrono::steady_clock::now().time_since_epoch())
                         .count();
    lastRenderRequestMs.store ((juce::int64) now);
    renderDirty.store (true);
    renderPending.store (true);
}

void TrazoProcessor::publishClip (std::shared_ptr<const RenderedClip> clip)
{
    {
        const std::lock_guard<std::mutex> lock (publishMutex);
        publishedClip = std::move (clip);
    }
    renderReady.store (publishedClip != nullptr);
}

void TrazoProcessor::renderWorkerLoop()
{
    while (! stopWorker.load())
    {
        std::this_thread::sleep_for (std::chrono::milliseconds (25));
        {   // Liberar clips retirados aca, nunca en el hilo de audio.
            std::vector<std::shared_ptr<const RenderedClip>> dead;
            {
                const std::lock_guard<std::mutex> lock (retireMutex);
                dead.swap (retireQueue);
            }
        }
        if (! renderDirty.load())
            continue;

        // Debounce: esperar a que el usuario deje de pintar/mover knobs.
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds> (
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
        if (now - lastRenderRequestMs.load() < 180)
            continue;

        // No renderizar en el medio de la pasada de captura.
        if (captureArmed.load() && transportPlaying.load())
            continue;

        renderDirty.store (false);

        const auto regionsSnapshot = getRegions();
        if (regionsSnapshot.empty())
        {
            publishClip (nullptr);
            renderPending.store (renderDirty.load());
            continue;
        }

        const int n = capturedSamples.load();
        const int generation = captureGeneration.load();
        const int version = regionsVersion.load();
        if (n <= 0 || capture.getNumSamples() == 0)
        {
            // Zonas cargadas del proyecto pero todavia sin captura:
            // el render se pide solo al terminar la primera pasada.
            renderPending.store (false);
            continue;
        }

        trazo::StereoBuffer snapshot;
        snapshot.sampleRate = currentSampleRate;
        {
            const std::lock_guard<std::mutex> lock (captureBufferMutex);
            if (n > capture.getNumSamples())
            {
                renderPending.store (renderDirty.load());
                continue;
            }
            for (int c = 0; c < 2; ++c)
                snapshot.ch[(std::size_t) c].assign (capture.getReadPointer (c),
                                                     capture.getReadPointer (c) + n);
        }

        // Si la captura o las zonas cambiaron durante la copia, descartar:
        // ya hay un pedido nuevo en camino (renderDirty) o lo habra.
        if (generation != captureGeneration.load()
            || n != capturedSamples.load()
            || version != regionsVersion.load())
        {
            renderPending.store (renderDirty.load());
            continue;
        }

        const double bpm = captureBpm.load() > 0.0 ? captureBpm.load()
                                                   : detectedBpm.load();
        auto clip = std::make_shared<RenderedClip>();
        clip->audio = trazo::renderRegions (snapshot, regionsSnapshot, bpm, false, &stopWorker);
        const auto padSamples = (juce::int64) std::llround (
            trazo::renderPreRollSeconds (regionsSnapshot, bpm) * currentSampleRate);
        clip->startSample = captureStartSample.load() - padSamples;
        // Inicio del archivo en PPQ: el pre-roll del swell va antes de
        // la captura, asi el WAV arrastrado cae en tiempo si se suelta
        // en este compas (el editor lo muestra en el boton y el nombre).
        clip->startPpq = captureStartPpq.load()
            - (currentSampleRate > 0.0 && bpm > 0.0
                   ? (double) padSamples / currentSampleRate * bpm / 60.0
                   : 0.0);
        // DELTA exacto: render menos dry alineado (incluye pre-roll,
        // colas y el limitador). Es lo que los efectos agregan, ni mas
        // ni menos.
        clip->delta.sampleRate = clip->audio.sampleRate;
        for (int c = 0; c < 2; ++c)
        {
            clip->delta.ch[(std::size_t) c].resize (clip->audio.length());
            for (std::size_t i = 0; i < clip->audio.length(); ++i)
            {
                const long dryPos = (long) i - (long) padSamples;
                const float dry = (dryPos >= 0 && dryPos < (long) snapshot.length())
                    ? snapshot.ch[(std::size_t) c][(std::size_t) dryPos] : 0.0f;
                clip->delta.ch[(std::size_t) c][i] =
                    clip->audio.ch[(std::size_t) c][i] - dry;
            }
        }

        if (generation == captureGeneration.load()
            && version == regionsVersion.load())
        {
            publishClip (std::move (clip));
        }
        renderPending.store (renderDirty.load());
    }
}

// ------------------------------------------------------------------ acceso

bool TrazoProcessor::getCaptureSnapshot (trazo::StereoBuffer& out) const
{
    const int n = capturedSamples.load();
    if (n <= 0 || capture.getNumSamples() == 0)
        return false;

    out.sampleRate = currentSampleRate;
    const std::lock_guard<std::mutex> lock (captureBufferMutex);
    const int count = std::min (n, capture.getNumSamples());
    if (count <= 0)
        return false;
    for (int c = 0; c < 2; ++c)
        out.ch[(std::size_t) c].assign (capture.getReadPointer (c),
                                        capture.getReadPointer (c) + count);
    return true;
}

double TrazoProcessor::getCaptureDurationSeconds() const
{
    return currentSampleRate > 0 ? capturedSamples.load() / currentSampleRate : 0.0;
}

double TrazoProcessor::getPlayheadOffsetSeconds() const
{
    const auto pos = currentPositionSample.load();
    const auto start = captureStartSample.load();
    if (! transportPlaying.load() || pos < 0 || start < 0 || currentSampleRate <= 0)
        return -1.0;
    return (double) (pos - start) / currentSampleRate;
}

void TrazoProcessor::clearCapture()
{
    captureFromFile.store (false);
    captureGeneration.fetch_add (1);
    capturedSamples.store (0);
    captureStartSample.store (-1);
    captureArmed.store (true);
    clearRequested.store (true);
    publishClip (nullptr);
    requestRender();
}

void TrazoProcessor::loadCaptureAudio (const trazo::StereoBuffer& audio,
                                       double startPpq)
{
    // Bloquear la captura por play y esperar a que el hilo de audio
    // salga de la rama de captura antes de tocar el buffer (en V4
    // cargar un archivo reproduciendo era una carrera de datos).
    captureArmed.store (false);
    captureLoading.store (true);
    for (int i = 0; i < 200 && audioInCapture.load() > 0; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    captureGeneration.fetch_add (1);
    const double bpm = detectedBpm.load() > 0.0 ? detectedBpm.load() : 120.0;
    {
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        const int capacity = capture.getNumSamples();
        const int count = std::min (capacity, (int) audio.length());
        if (count <= 0)
        {
            captureLoading.store (false);
            return;
        }
        for (int c = 0; c < 2; ++c)
            capture.copyFrom (c, 0, audio.ch[(std::size_t) c].data(), count);
        capturedSamples.store (count);
    }
    captureStartPpq.store (startPpq);
    captureBpm.store (bpm);
    captureStartSample.store ((juce::int64) std::llround (
        startPpq * 60.0 / bpm * currentSampleRate));
    captureFromFile.store (true);
    captureLoading.store (false);
    publishClip (nullptr);
    requestRender();
}

void TrazoProcessor::setCaptureAlignmentPpq (double startPpq)
{
    const double bpm = captureBpm.load() > 0.0 ? captureBpm.load()
                                               : detectedBpm.load();
    captureStartPpq.store (startPpq);
    if (bpm > 0.0 && currentSampleRate > 0.0)
        captureStartSample.store ((juce::int64) std::llround (
            startPpq * 60.0 / bpm * currentSampleRate));
    requestRender();
}

trazo::EffectSettings TrazoProcessor::getEffectSettings (trazo::Effect e) const
{
    const std::lock_guard<std::mutex> lock (regionsMutex);
    return effectSettings[(std::size_t) e];
}

void TrazoProcessor::setEffectSettings (trazo::Effect e,
                                        trazo::EffectSettings settings)
{
    const std::lock_guard<std::mutex> lock (regionsMutex);
    effectSettings[(std::size_t) e] = settings;
}

std::vector<trazo::Region> TrazoProcessor::getRegions() const
{
    const std::lock_guard<std::mutex> lock (regionsMutex);
    return regions;
}

void TrazoProcessor::setRegions (std::vector<trazo::Region> newRegions)
{
    {
        const std::lock_guard<std::mutex> lock (regionsMutex);
        regions = std::move (newRegions);
    }
    regionsVersion.fetch_add (1);
    // Pintar bloquea la captura: lo capturado hasta aca es la frase.
    // (Para capturar otra, el boton "Capturar de nuevo".)
    if (! getRegions().empty() && capturedSamples.load() > 0)
        captureArmed.store (false);
    requestRender();
}

void TrazoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Tag historico del estado guardado: no cambiar, romperia
    // el recall de proyectos de versiones anteriores.
    juce::XmlElement xml ("TRAZO");
    xml.setAttribute ("version", 5);
    xml.setAttribute ("monitor", (int) getMonitorMode());
    for (auto effect : trazo::kEffects)
    {
        const auto settings = getEffectSettings (effect);
        auto* el = xml.createNewChildElement ("EffectSettings");
        el->setAttribute ("effect", (int) effect); // indice legacy estable
        el->setAttribute ("mix", (double) settings.mix);
        el->setAttribute ("p0", (double) settings.params[0]);
        el->setAttribute ("p1", (double) settings.params[1]);
        el->setAttribute ("p2", (double) settings.params[2]);
    }
    for (const auto& r : getRegions())
    {
        auto* el = xml.createNewChildElement ("Region");
        el->setAttribute ("effect", (int) r.effect);
        el->setAttribute ("start", r.start);
        el->setAttribute ("end", r.end);
        el->setAttribute ("mix", (double) r.mix);
        el->setAttribute ("p0", (double) r.params[0]);
        el->setAttribute ("p1", (double) r.params[1]);
        el->setAttribute ("p2", (double) r.params[2]);
    }
    copyXmlToBinary (xml, destData);
}

void TrazoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! xml->hasTagName ("TRAZO"))
            return;
        setMonitorMode ((MonitorMode) juce::jlimit (
            0, 2, xml->getIntAttribute ("monitor", 0)));
        std::vector<trazo::Region> loaded;
        for (auto* el : xml->getChildIterator())
        {
            if (el->hasTagName ("EffectSettings"))
            {
                const int idx = el->getIntAttribute ("effect", -1);
                if (idx < 0 || idx >= trazo::kEffectSlots)
                    continue;
                auto legacy = trazo::legacyEffectFromIndex (idx);
                if (legacy == trazo::Effect::Demon)
                    legacy = trazo::Effect::Octave; // V5: DEMON -> OCTAVA
                if (! trazo::isKeptEffect (legacy))
                    continue; // GATE/FILTER/PAN/CRUSH salieron en V5
                trazo::EffectSettings settings;
                settings.mix = (float) el->getDoubleAttribute ("mix", 0.85);
                settings.params[0] = (float) el->getDoubleAttribute ("p0", 0.5);
                settings.params[1] = (float) el->getDoubleAttribute ("p1", 0.5);
                settings.params[2] = (float) el->getDoubleAttribute ("p2", 0.5);
                setEffectSettings (legacy, settings);
            }
            else if (el->hasTagName ("Region"))
            {
                trazo::Region r;
                r.effect = trazo::legacyEffectFromIndex (el->getIntAttribute ("effect"));
                if (r.effect == trazo::Effect::Demon)
                    r.effect = trazo::Effect::Octave;
                if (! trazo::isKeptEffect (r.effect))
                    continue;
                r.start = el->getDoubleAttribute ("start");
                r.end = el->getDoubleAttribute ("end");
                r.mix = (float) el->getDoubleAttribute ("mix", 0.85);
                // V2 guardaba un solo "param": va al primer parametro y
                // el resto queda en el default del efecto.
                const auto defaults = trazo::defaultSettings (r.effect);
                r.params = defaults.params;
                r.params[0] = (float) el->getDoubleAttribute (
                    "p0", el->getDoubleAttribute ("param", defaults.params[0]));
                r.params[1] = (float) el->getDoubleAttribute ("p1", defaults.params[1]);
                r.params[2] = (float) el->getDoubleAttribute ("p2", defaults.params[2]);
                if (r.end > r.start)
                    loaded.push_back (r);
            }
        }
        setRegions (std::move (loaded));
    }
}

void TrazoProcessor::retireClip (std::shared_ptr<const RenderedClip> clip)
{
    if (clip == nullptr)
        return;
    if (auto lock = std::unique_lock<std::mutex> (retireMutex, std::try_to_lock);
        lock.owns_lock())
    {
        retireQueue.push_back (std::move (clip));
    }
    else if (retirePending == nullptr)
    {
        retirePending = std::move (clip); // reintenta el proximo bloque
    }
    // Si ya hay uno pendiente y el mutex esta ocupado, este clip se
    // libera aca: caso rarísimo y preferible a bloquear el audio.
}

bool TrazoProcessor::readCaptureRange (int start, int count,
                                       trazo::StereoBuffer& out) const
{
    if (count <= 0 || start < 0)
        return false;
    out.sampleRate = currentSampleRate;
    const std::lock_guard<std::mutex> lock (captureBufferMutex);
    const int available = std::min (capturedSamples.load(),
                                    capture.getNumSamples());
    if (start >= available)
        return false;
    const int n = std::min (count, available - start);
    for (int c = 0; c < 2; ++c)
        out.ch[(std::size_t) c].assign (capture.getReadPointer (c) + start,
                                        capture.getReadPointer (c) + start + n);
    return n > 0;
}

std::shared_ptr<const TrazoProcessor::ExportClip>
TrazoProcessor::getExportClip() const
{
    std::shared_ptr<const RenderedClip> clip;
    {
        const std::lock_guard<std::mutex> lock (publishMutex);
        clip = publishedClip;
    }
    if (clip == nullptr)
        return nullptr;
    auto out = std::make_shared<ExportClip>();
    out->audio = clip->audio;
    out->delta = clip->delta;
    out->startPpq = clip->startPpq;
    return out;
}

juce::AudioProcessorEditor* TrazoProcessor::createEditor()
{
    return new TrazoEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TrazoProcessor();
}
