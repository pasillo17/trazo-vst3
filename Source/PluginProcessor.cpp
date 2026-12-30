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
    if (stateLoadThread.joinable())
        stateLoadThread.join();
}

void TrazoProcessor::markDirty (juce::int64 start, juce::int64 end)
{
    auto cur = dirtyStart.load();
    while ((cur < 0 || start < cur)
           && ! dirtyStart.compare_exchange_weak (cur, start)) {}
    cur = dirtyEnd.load();
    while (end > cur
           && ! dirtyEnd.compare_exchange_weak (cur, end)) {}
}

bool TrazoProcessor::consumeDirtyRange (double& startSec, double& endSec)
{
    const auto start = dirtyStart.exchange (-1);
    const auto end = dirtyEnd.exchange (-1);
    if (start < 0 || end <= start || currentSampleRate <= 0.0)
        return false;
    startSec = (double) start / currentSampleRate;
    endSec = (double) end / currentSampleRate;
    return true;
}

void TrazoProcessor::endCaptureSegment()
{
    if (memory.segmentActive())
    {
        memory.endSegment ((int) (currentSampleRate * 0.005));
        captureWriting.store (false);
        coverageVersion.fetch_add (1);
        requestRender();
    }
}

void TrazoProcessor::setCaptureArmed (bool armed)
{
    captureArmed.store (armed);
    if (! armed && ! transportPlaying.load())
        endCaptureSegment();
    // Si esta sonando, el hilo de audio cierra el segmento al
    // ver el desarme en el proximo bloque.
}

void TrazoProcessor::prepareToPlay (double sampleRate, int)
{
    const double newRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    monitorGainStep = 1.0f / std::max (64.0f, (float) (newRate * 0.010));
    clipFadeTotal = (int) std::max (128.0, newRate * 0.012);
    {
        // La memoria NO se borra al preparar (Melodyne): solo se
        // crea si no existe o se resamplea si cambio el sample rate.
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        const auto wanted = (juce::int64) (newRate * maxCaptureSeconds);
        if (! memory.ready())
            memory.init (wanted, newRate);
        else
            memory.resample (newRate, wanted);
        capturedSamples.store ((int) memory.extent());
        captureStartSample.store (memory.originSample());
        captureHasOrigin.store (memory.hasOrigin());
        captureStartPpq.store (memory.originPpq());
        if (memory.bpm() > 0.0)
            captureBpm.store (memory.bpm());
    }
    currentSampleRate = newRate;
    captureGeneration.fetch_add (1);
    coverageVersion.fetch_add (1);
    expectedNextPosition = -1;
    wasPlaying = false;
    wetGain = 0.0f;
    deltaGain = 0.0f;
    dryGain = 1.0f;
    audioClipCache.reset();
    previousClip.reset();
    retirePending.reset();
    clipFadePos = clipFadeTotal;
    stopPreview();
    previewGain = 0.0f;
    publishClip (nullptr);
    if (memory.hasAudio())
        requestRender();
}

bool TrazoProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& in = layouts.getMainInputChannelSet();
    const auto& out = layouts.getMainOutputChannelSet();
    return (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo())
           && out == juce::AudioChannelSet::stereo();
}


void TrazoProcessor::startPreview (double offsetSeconds, bool loopBlock,
                                   double loopStartSeconds,
                                   double loopEndSeconds)
{
    if (transportPlaying.load() || capturedSamples.load() <= 0)
        return; // con el DAW sonando manda el DAW, nunca sumarse
    previewLoopEnabled.store (loopBlock && loopEndSeconds > loopStartSeconds);
    previewLoopStart.store (loopStartSeconds);
    previewLoopEnd.store (loopEndSeconds);
    previewRequestOffset.store (std::max (0.0, offsetSeconds));
    previewRequestGeneration.fetch_add (1);
    previewPlaying.store (true);
}

void TrazoProcessor::stopPreview()
{
    previewPlaying.store (false);
}

void TrazoProcessor::adoptPublishedClip()
{
    if (auto lock = std::unique_lock<std::mutex> (publishMutex,
                                                  std::try_to_lock);
        lock.owns_lock())
    {
        if (publishedClip != audioClipCache)
        {
            retireClip (std::move (previousClip));
            previousClip = std::move (audioClipCache);
            audioClipCache = publishedClip;
            clipFadePos = 0;
        }
    }
    if (retirePending != nullptr)
        retireClip (std::move (retirePending));
}

// Preview interno con el transporte parado. Reemplaza la entrada
// (nunca se suma a un monitoreo en vivo) con rampa de 8 ms al
// arrancar/parar y crossfade corto al repetir el bloque en loop.
void TrazoProcessor::renderPreview (juce::AudioBuffer<float>& buffer,
                                    int numOut)
{
    adoptPublishedClip();
    const int numSamples = buffer.getNumSamples();
    const double sr = std::max (1.0, currentSampleRate);
    const int generation = previewRequestGeneration.load();
    if (generation != previewSeenGeneration)
    {
        previewSeenGeneration = generation;
        previewPosSamples = previewRequestOffset.load() * sr;
    }
    const auto& clip = audioClipCache;
    const juce::int64 pad = (clip != nullptr && captureHasOrigin.load())
        ? captureStartSample.load() - clip->startSample : 0;
    const double endPos = clip != nullptr
        ? (double) ((juce::int64) clip->audio.length() - pad)
        : (double) capturedSamples.load();
    const auto monitor = getMonitorMode();
    auto readSource = [&] (int c, double pos) -> float
    {
        const juce::int64 idx = (juce::int64) std::llround (pos);
        if (clip != nullptr)
        {
            const juce::int64 clipIdx = idx + pad;
            if (clipIdx < 0 || clipIdx >= (juce::int64) clip->audio.length())
                return 0.0f;
            const float wet = clip->audio.ch[(std::size_t) c][(std::size_t) clipIdx];
            const float delta = clip->delta.ch[(std::size_t) c][(std::size_t) clipIdx];
            return monitor == MonitorMode::Delta ? delta
                 : monitor == MonitorMode::Original ? wet - delta : wet;
        }
        if (monitor == MonitorMode::Delta || idx < 0
            || idx >= capturedSamples.load())
            return 0.0f;
        return memory.sample (c, idx);
    };
    const bool loop = previewLoopEnabled.load();
    const double loopStart = previewLoopStart.load() * sr;
    const double loopEnd = previewLoopEnd.load() * sr;
    const double loopFade = std::min (256.0, std::max (0.0, (loopEnd - loopStart) * 0.25));
    const float gainStep = 1.0f / std::max (64.0f, (float) (sr * 0.008));
    float deltaPeak = 0.0f;
    for (int i = 0; i < numSamples; ++i)
    {
        if (loop && loopEnd > loopStart && previewPosSamples >= loopEnd)
            previewPosSamples = loopStart + (previewPosSamples - loopEnd);
        if (! loop && previewPosSamples >= endPos)
            previewPlaying.store (false);
        const float target = previewPlaying.load() ? 1.0f : 0.0f;
        previewGain = previewGain < target
            ? std::min (target, previewGain + gainStep)
            : std::max (target, previewGain - gainStep);
        for (int c = 0; c < numOut; ++c)
        {
            const int srcChannel = std::min (c, 1);
            float src = readSource (srcChannel, previewPosSamples);
            if (loop && loopFade > 0.0
                && previewPosSamples >= loopEnd - loopFade
                && previewPosSamples < loopEnd)
            {
                const double w = (previewPosSamples - (loopEnd - loopFade))
                                 / loopFade;
                const float wrapped = readSource (
                    srcChannel, loopStart + (previewPosSamples
                                             - (loopEnd - loopFade)));
                src = (float) (src * (1.0 - w) + wrapped * w);
            }
            if (monitor == MonitorMode::Delta)
                deltaPeak = std::max (deltaPeak, std::abs (src * previewGain));
            auto* out = buffer.getWritePointer (c);
            out[i] = out[i] * (1.0f - previewGain) + src * previewGain;
        }
        if (previewPlaying.load())
            previewPosSamples += 1.0;
        if (clipFadePos < clipFadeTotal)
            ++clipFadePos;
    }
    previewOffsetSeconds.store (previewPosSamples / sr);
    wetActive.store (previewGain > 0.5f
                     && monitor != MonitorMode::Original);
    float outPeak = 0.0f;
    for (int c = 0; c < numOut; ++c)
        outPeak = std::max (outPeak, buffer.getMagnitude (c, 0, numSamples));
    outputLevel.store (std::max (outPeak, outputLevel.load() * 0.90f));
    deltaLevel.store (std::max (deltaPeak, deltaLevel.load() * 0.90f));
}

void TrazoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    bool isPlaying = false;
    juce::int64 positionInSamples = -1;
    bool positionKnown = false;
    double ppq = -1.0;
    bool ppqKnown = false;
    double bpm = 0.0;

    if (auto* playHead = getPlayHead())
    {
        if (auto info = playHead->getPosition())
        {
            isPlaying = info->getIsPlaying();
            if (auto b = info->getBpm(); b && std::isfinite (*b) && *b > 0.0) { bpm = *b; detectedBpm.store (bpm); }
            if (auto pos = info->getTimeInSamples())
            { positionInSamples = *pos; positionKnown = true; }
            if (auto p = info->getPpqPosition(); p && std::isfinite (*p))
            { ppq = *p; ppqKnown = true; }
            if (auto ts = info->getTimeSignature())  timeSigNumerator.store (juce::jmax (1, ts->numerator));
        }
    }
    // Fallback si el DAW no da posicion en samples: PPQ + BPM.
    // PPQ negativo (count-in) tambien es posicion valida (V21).
    if (! positionKnown && ppqKnown && bpm > 0.0 && currentSampleRate > 0.0)
    {
        positionInSamples = (juce::int64) std::llround (ppq * 60.0 / bpm * currentSampleRate);
        positionKnown = true;
    }

    transportPlaying.store (isPlaying);
    if (isPlaying && previewPlaying.load())
        previewPlaying.store (false); // el DAW manda: nunca sumarse
    currentPositionSample.store (positionInSamples);
    currentPpq.store (ppq);
    currentPpqKnown.store (ppqKnown);

    if (clearRequested.exchange (false))
    {
        expectedNextPosition = -1;
        expectedNextKnown = false;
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
        // Fin de la pasada: cerrar el segmento (punch-out con
        // crossfade) y renderizar. La memoria queda armada y lo
        // grabado no se olvida: la proxima pasada sigue sumando.
        if (wasPlaying)
            endCaptureSegment();
        wasPlaying = false;
        expectedNextPosition = -1;
        expectedNextKnown = false;
        if (previewPlaying.load() || previewGain > 0.0f)
        {
            renderPreview (buffer, numOut);
            return;
        }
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

    // ---- Memoria de timeline: grabar sin olvidar (V9) ----
    // Con CAPTURAR armado se escribe el dry de entrada en su
    // posicion exacta de la cancion, encima de lo que ya hubiera
    // (punch-in) y sin tocar el resto. Despues se sigue a la
    // reproduccion en el lugar: se escucha el render mientras la
    // memoria se actualiza por debajo. Nunca realimenta porque se
    // captura la entrada, no la salida.
    if (captureArmed.load() && positionKnown)
    {
        audioInCapture.fetch_add (1);
        struct CaptureGuard { TrazoProcessor* p; ~CaptureGuard() { p->audioInCapture.fetch_sub (1); } } guard { this };
        if (! captureLoading.load())
        {
            // Salto/loop: cerrar el segmento anterior y pedir
            // render, asi la seccion recien grabada suena con
            // efecto en la siguiente vuelta del loop.
            if (memory.segmentActive() && expectedNextKnown
                && std::abs (positionInSamples - expectedNextPosition)
                       > numSamples * 2)
                endCaptureSegment();
            if (! memory.hasOrigin())
            {
                // Origen en la posicion real, tambien si es antes
                // del compas 1 (ppq/sample negativos validos).
                const double originPpq = ppqKnown ? ppq
                    : (bpm > 0.0 && currentSampleRate > 0.0
                           ? (double) positionInSamples
                                 / currentSampleRate * bpm / 60.0
                           : 0.0);
                memory.setOrigin (positionInSamples, originPpq, bpm);
                captureStartSample.store (positionInSamples);
                captureHasOrigin.store (true);
                captureStartPpq.store (originPpq);
                if (bpm > 0.0)  captureBpm.store (bpm);
            }
            const float* srcL = buffer.getReadPointer (0);
            const float* srcR = numOut > 1 ? buffer.getReadPointer (1) : srcL;
            const int fade = (int) (currentSampleRate * 0.005);
            const int written = memory.write (positionInSamples, srcL, srcR,
                                              numSamples, fade);
            if (written < 0)
            {
                // Antes del origen: pedir rebase al hilo de fondo
                // (corre el lienzo y las zonas) y no escribir este
                // bloque. El audio sigue sonando original/render.
                endCaptureSegment();
                const auto need = (juce::int64) -written;
                // V21: nada de 30 s de headroom vacio (eso inventaba
                // compases negativos y una vista vacia enorme). Solo
                // el extra para que el nuevo origen caiga en un
                // inicio de compas: menos de un compas.
                juce::int64 headroom = 0;
                if (ppqKnown && bpm > 0.0 && currentSampleRate > 0.0)
                {
                    const int num = std::max (1, timeSigNumerator.load());
                    const double intoBar = ppq
                        - std::floor (ppq / num) * num;
                    headroom = (juce::int64) std::llround (
                        intoBar * 60.0 / bpm * currentSampleRate);
                }
                headroom = std::min (headroom, std::max<juce::int64> (0,
                    memory.capacity() - memory.extent() - need));
                rebaseRequest.store (need + headroom);
            }
            else if (written == 0)
            {
                memoryFull.store (true); // lienzo lleno: aviso en UI
                endCaptureSegment();
            }
            else
            {
                captureWriting.store (true);
                memoryFull.store (false);
                capturedSamples.store ((int) memory.extent());
                const auto rel = positionInSamples - memory.originSample();
                markDirty (rel, rel + written);
                if (written < numSamples)
                    memoryFull.store (true);
            }
        }
    }
    else if (memory.segmentActive())
    {
        endCaptureSegment(); // desarme en caliente
    }

    // ---- Reproduccion en el lugar + monitor MIX/DELTA/ORIGINAL ----
    expectedNextPosition = positionInSamples + numSamples;
    expectedNextKnown = positionKnown;

    // Swap con crossfade ~12 ms (ver adoptPublishedClip): sin esto,
    // repintar con DELTA abierto producia un escalon audible.
    adoptPublishedClip();
    previewGain = 0.0f; // el DAW arranco: preview fuera, sin sumarse
    const auto& clip = audioClipCache;
    const juce::int64 clipLength = clip != nullptr
                                       ? (juce::int64) clip->audio.length() : 0;
    const juce::int64 offset = (clip != nullptr && positionKnown)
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
        const bool inside = clip != nullptr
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
        const juce::int64 prevPos = (fading && positionKnown)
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
        // Rebase: capturar antes del origen corre el lienzo y las
        // zonas la misma cantidad (las coordenadas del editor se
        // resincronizan por regionsVersion).
        if (const auto shift = rebaseRequest.exchange (0); shift > 0)
        {
            captureLoading.store (true);
            for (int i = 0; i < 200 && audioInCapture.load() > 0; ++i)
                std::this_thread::sleep_for (std::chrono::milliseconds (1));
            std::int64_t done = 0;
            {
                const std::lock_guard<std::mutex> lock (captureBufferMutex);
                done = memory.shiftRight (shift);
                if (done > 0)
                {
                    capturedSamples.store ((int) memory.extent());
                    captureStartSample.store (memory.originSample());
                    captureHasOrigin.store (memory.hasOrigin());
                    const double bpmNow = captureBpm.load() > 0.0
                        ? captureBpm.load() : detectedBpm.load();
                    if (bpmNow > 0.0 && currentSampleRate > 0.0)
                        captureStartPpq.store (captureStartPpq.load()
                            - (double) done / currentSampleRate
                                  * bpmNow / 60.0);
                    memory.setOriginPpq (captureStartPpq.load());
                }
            }
            if (done > 0)
            {
                const double shiftSec = currentSampleRate > 0.0
                    ? (double) done / currentSampleRate : 0.0;
                auto shifted = getRegions();
                for (auto& r : shifted)
                {
                    r.start += shiftSec;
                    r.end += shiftSec;
                }
                {
                    const std::lock_guard<std::mutex> lock (regionsMutex);
                    regions = std::move (shifted);
                }
                regionsVersion.fetch_add (1);
                captureGeneration.fetch_add (1);
                coverageVersion.fetch_add (1);
                markDirty (0, memory.extent());
                requestRender();
            }
            else
            {
                memoryFull.store (true);
            }
            captureLoading.store (false);
        }
        if (! renderDirty.load())
            continue;

        // Debounce: esperar a que el usuario deje de pintar/mover knobs.
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds> (
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
        if (now - lastRenderRequestMs.load() < 180)
            continue;

        // No renderizar en el medio de un segmento de captura: el
        // render se pide solo al cerrar el segmento (stop/salto).
        if (captureWriting.load() && transportPlaying.load())
            continue;

        renderDirty.store (false);

        const auto regionsSnapshot = getRegions();
        if (regionsSnapshot.empty())
        {
            publishClip (nullptr);
            renderPending.store (renderDirty.load());
            continue;
        }

        const int generation = captureGeneration.load();
        const int coverage = coverageVersion.load();
        const int version = regionsVersion.load();
        if (! memory.hasAudio())
        {
            // Zonas cargadas del proyecto pero todavia sin memoria:
            // el render se pide solo al grabar la primera seccion.
            renderPending.store (false);
            continue;
        }

        trazo::StereoBuffer snapshot;
        std::vector<trazo::MemoryInterval> coverageSnapshot;
        {
            const std::lock_guard<std::mutex> lock (captureBufferMutex);
            snapshot = memory.snapshot();
            coverageSnapshot = memory.intervals();
        }
        snapshot.sampleRate = currentSampleRate;

        // Si la memoria o las zonas cambiaron durante la copia,
        // descartar: ya hay un pedido nuevo en camino.
        if (generation != captureGeneration.load()
            || coverage != coverageVersion.load()
            || version != regionsVersion.load())
        {
            renderPending.store (renderDirty.load());
            continue;
        }

        const double bpm = captureBpm.load() > 0.0 ? captureBpm.load()
                                                   : detectedBpm.load();
        auto clip = std::make_shared<RenderedClip>();
        clip->audio = trazo::renderRegions (snapshot, regionsSnapshot, bpm,
                                            false, &stopWorker,
                                            timeSigNumerator.load());
        const auto padSamples = (juce::int64) std::llround (
            trazo::renderPreRollSeconds (regionsSnapshot, bpm,
                                        timeSigNumerator.load())
            * currentSampleRate);
        clip->startSample = captureStartSample.load() - padSamples;
        clip->padSamples = padSamples;
        clip->coverage = coverageSnapshot;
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
            && coverage == coverageVersion.load()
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
    const std::lock_guard<std::mutex> lock (captureBufferMutex);
    if (! memory.hasAudio())
        return false;
    out = memory.snapshot();
    out.sampleRate = currentSampleRate;
    return out.length() > 0;
}

std::vector<std::pair<double, double>>
TrazoProcessor::getCoverageIntervals() const
{
    std::vector<std::pair<double, double>> out;
    if (currentSampleRate <= 0.0)
        return out;
    const std::lock_guard<std::mutex> lock (captureBufferMutex);
    for (const auto& iv : memory.intervals())
        out.push_back ({ (double) iv.start / currentSampleRate,
                         (double) iv.end / currentSampleRate });
    return out;
}

juce::String TrazoProcessor::getMemoryLabel() const
{
    const std::lock_guard<std::mutex> lock (captureBufferMutex);
    const double bpm = captureBpm.load() > 0.0 ? captureBpm.load()
                                               : detectedBpm.load();
    return juce::String (trazo::memoryCoverageLabel (
        memory.intervals(), captureStartPpq.load(), bpm,
        currentSampleRate, timeSigNumerator.load()));
}

void TrazoProcessor::normalizeMemoryLocked()
{
    // captureBufferMutex ya tomado por el llamador.
    if (! memory.hasOrigin() || currentSampleRate <= 0.0)
        return;
    const double bpm = memory.bpm() > 0.0 ? memory.bpm()
                       : captureBpm.load() > 0.0 ? captureBpm.load()
                                                 : detectedBpm.load();
    if (bpm > 0.0 && memory.bpm() <= 0.0)
        memory.setBpm (bpm);
    // PPQ desfasado del origen en samples por mas de 8 compases:
    // el sample del DAW manda (bug V20: origen reseteado sin
    // mover el ppq etiquetaba todo decenas de compases atras).
    // Una alineacion manual chica (+/- comp) no se toca.
    if (bpm > 0.0)
    {
        const double expectedPpq = (double) memory.originSample()
            / currentSampleRate * bpm / 60.0;
        const double barBeats = std::max (1, timeSigNumerator.load());
        if (std::abs (memory.originPpq() - expectedPpq) > barBeats * 8.0)
            memory.setOriginPpq (expectedPpq);
    }
    // Recortar vacio inicial hasta el primer tramo capturado o
    // la primera zona, lo que este antes. Zonas corren lo mismo.
    const auto intervals = memory.intervals();
    if (intervals.empty())
        return;
    juce::int64 remove = intervals.front().start;
    {
        const std::lock_guard<std::mutex> rlock (regionsMutex);
        for (const auto& r : regions)
            remove = std::min (remove, (juce::int64) std::floor (
                std::max (0.0, r.start) * currentSampleRate));
    }
    // Solo si el vacio es grande (>1 s): un pre-roll corto queda.
    if (remove <= (juce::int64) currentSampleRate)
        return;
    const auto done = memory.trimLeading (remove);
    if (done <= 0)
        return;
    const double shiftSec = (double) done / currentSampleRate;
    {
        const std::lock_guard<std::mutex> rlock (regionsMutex);
        for (auto& r : regions)
        {
            r.start = std::max (0.0, r.start - shiftSec);
            r.end = std::max (r.start, r.end - shiftSec);
        }
    }
    regionsVersion.fetch_add (1);
    captureGeneration.fetch_add (1);
    coverageVersion.fetch_add (1);
    markDirty (0, memory.extent());
}

void TrazoProcessor::forgetMemoryRangeSeconds (double startSec,
                                               double endSec)
{
    stopPreview();
    captureLoading.store (true);
    for (int i = 0; i < 200 && audioInCapture.load() > 0; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    {
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        memory.forgetRange (
            (juce::int64) std::llround (startSec * currentSampleRate),
            (juce::int64) std::llround (endSec * currentSampleRate));
        normalizeMemoryLocked();
        capturedSamples.store ((int) memory.extent());
    }
    captureLoading.store (false);
    captureGeneration.fetch_add (1);
    coverageVersion.fetch_add (1);
    markDirty (0, (juce::int64) (endSec * currentSampleRate));
    publishClip (nullptr);
    requestRender();
}

double TrazoProcessor::getCaptureDurationSeconds() const
{
    return currentSampleRate > 0 ? capturedSamples.load() / currentSampleRate : 0.0;
}

double TrazoProcessor::getPlayheadOffsetSeconds() const
{
    const auto pos = currentPositionSample.load();
    const auto start = captureStartSample.load();
    if (! transportPlaying.load() || ! captureHasOrigin.load()
        || currentSampleRate <= 0)
        return -1.0;
    return (double) (pos - start) / currentSampleRate;
}

void TrazoProcessor::clearCapture()
{
    // Nueva toma: memoria vacia y captura armada de nuevo. Las
    // zonas las limpia el editor (con undo).
    stopPreview();
    captureLoading.store (true);
    for (int i = 0; i < 200 && audioInCapture.load() > 0; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    {
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        memory.clear();
        capturedSamples.store (0);
        captureStartSample.store (-1);
        captureHasOrigin.store (false);
    }
    captureFromFile.store (false);
    memoryFull.store (false);
    captureArmed.store (true);
    captureLoading.store (false);
    captureGeneration.fetch_add (1);
    coverageVersion.fetch_add (1);
    clearRequested.store (true);
    publishClip (nullptr);
    requestRender();
}

void TrazoProcessor::loadCaptureAudio (const trazo::StereoBuffer& audio,
                                       double startPpq)
{
    // Cargar audio llena la memoria en su compas de inicio sin
    // borrar el resto (solo pisa el solape, con crossfade).
    stopPreview();
    captureLoading.store (true);
    for (int i = 0; i < 200 && audioInCapture.load() > 0; ++i)
        std::this_thread::sleep_for (std::chrono::milliseconds (1));
    const double bpm = detectedBpm.load() > 0.0 ? detectedBpm.load() : 120.0;
    const auto songPos = (juce::int64) std::llround (
        startPpq * 60.0 / bpm * currentSampleRate);
    {
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        if (! memory.ready())
            memory.init ((juce::int64) (currentSampleRate
                                        * maxCaptureSeconds),
                         currentSampleRate);
        if (! memory.hasOrigin())
        {
            memory.setOrigin (songPos, startPpq, bpm);
            captureStartSample.store (songPos);
            captureHasOrigin.store (true);
            captureStartPpq.store (startPpq);
            captureBpm.store (bpm);
        }
        else if (songPos < memory.originSample())
        {
            const auto shift = memory.originSample() - songPos;
            if (memory.shiftRight (shift) > 0)
            {
                captureStartSample.store (memory.originSample());
                captureHasOrigin.store (memory.hasOrigin());
                captureStartPpq.store (captureStartPpq.load()
                    - (double) shift / currentSampleRate * bpm / 60.0);
                memory.setOriginPpq (captureStartPpq.load());
                auto shifted = getRegions();
                const double shiftSec =
                    (double) shift / currentSampleRate;
                for (auto& r : shifted)
                {
                    r.start += shiftSec;
                    r.end += shiftSec;
                }
                const std::lock_guard<std::mutex> rlock (regionsMutex);
                regions = std::move (shifted);
                regionsVersion.fetch_add (1);
            }
        }
        const int fade = (int) (currentSampleRate * 0.005);
        memory.write (songPos, audio.ch[0].data(), audio.ch[1].data(),
                      (int) audio.length(), fade);
        memory.endSegment (fade);
        capturedSamples.store ((int) memory.extent());
        markDirty (songPos - memory.originSample(),
                   songPos - memory.originSample()
                       + (juce::int64) audio.length());
    }
    captureFromFile.store (true);
    captureLoading.store (false);
    captureGeneration.fetch_add (1);
    coverageVersion.fetch_add (1);
    publishClip (nullptr);
    requestRender();
}

void TrazoProcessor::setCaptureAlignmentPpq (double startPpq)
{
    const double bpm = captureBpm.load() > 0.0 ? captureBpm.load()
                                               : detectedBpm.load();
    captureStartPpq.store (startPpq);
    if (bpm > 0.0 && currentSampleRate > 0.0)
    {
        const auto sample = (juce::int64) std::llround (
            startPpq * 60.0 / bpm * currentSampleRate);
        captureStartSample.store (sample);
        captureHasOrigin.store (true);
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        memory.setOrigin (sample, startPpq, bpm);
    }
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
    // Pintar NO desarma la memoria (V9): se puede seguir grabando
    // otras secciones sin olvidar lo pintado ni lo capturado.
    requestRender();
}

void TrazoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    // Tag historico del estado guardado: no cambiar, romperia
    // el recall de proyectos de versiones anteriores.
    juce::XmlElement xml ("TRAZO");
    xml.setAttribute ("version", 16); // V16: STUTTER modo ANTES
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
        el->setAttribute ("p3", (double) settings.params[3]);
        el->setAttribute ("p4", (double) settings.params[4]);
        el->setAttribute ("p5", (double) settings.params[5]);
        el->setAttribute ("p6", (double) settings.params[6]);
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
        el->setAttribute ("p3", (double) r.params[3]);
        el->setAttribute ("p4", (double) r.params[4]);
        el->setAttribute ("p5", (double) r.params[5]);
        el->setAttribute ("p6", (double) r.params[6]);
    }
    // Memoria de timeline (V9): tramos sparse 16-bit -> GZIP ->
    // base64. Tipico: ~10 MB/min sin comprimir, bastante menos
    // comprimido en voz. Tope 48 MB comprimidos: si se excede se
    // guardan igual zonas/ajustes y la UI avisa (nunca crashear
    // ni perder el proyecto por el audio).
    {
        std::vector<std::uint8_t> blob;
        {
            const std::lock_guard<std::mutex> lock (captureBufferMutex);
            if (memory.hasAudio())
                blob = memory.encode (96u * 1024u * 1024u);
        }
        bool stored = false;
        if (! blob.empty())
        {
            juce::MemoryOutputStream compressed;
            {
                juce::GZIPCompressorOutputStream gzip (compressed, 6);
                gzip.write (blob.data(), blob.size());
                gzip.flush();
            }
            if (compressed.getDataSize() <= 48u * 1024u * 1024u)
            {
                auto* el = xml.createNewChildElement ("Memory");
                el->setAttribute ("encoding", "gzip-base64-v1");
                el->addTextElement (juce::Base64::toBase64 (
                    compressed.getData(), compressed.getDataSize()));
                stored = true;
            }
        }
        memoryStateOmitted.store (! stored && memory.hasAudio());
        if (! stored && memory.hasAudio())
            xml.setAttribute ("memoryOmitted", 1);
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
        const int stateVersion = xml->getIntAttribute ("version", 1);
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
                trazo::EffectSettings settings =
                    trazo::defaultSettings (legacy);
                settings.mix = (float) el->getDoubleAttribute ("mix", 0.85);
                if ((stateVersion < 8
                     && (trazo::isEchoEffect (legacy)
                         || trazo::isSwellEffect (legacy)))
                    || (stateVersion < 15
                        && trazo::isStutterEffect (legacy)))
                {
                    // V7-: parametros viejos -> equivalentes V8.
                    // V14-: stutter de 3 parametros -> V15.
                    const std::array<float, 3> old {
                        (float) el->getDoubleAttribute ("p0", 0.5),
                        (float) el->getDoubleAttribute ("p1", 0.5),
                        (float) el->getDoubleAttribute ("p2", 0.5) };
                    settings.params = trazo::isStutterEffect (legacy)
                        ? trazo::migrateLegacyStutterParams (old)
                        : trazo::isEchoEffect (legacy)
                            ? trazo::migrateLegacyEchoParams (legacy, old)
                            : trazo::migrateLegacySwellParams (old);
                }
                else
                {
                    for (int k = 0; k < trazo::kMaxEffectParams; ++k)
                        settings.params[(std::size_t) k] = (float)
                            el->getDoubleAttribute (
                                "p" + juce::String (k),
                                settings.params[(std::size_t) k]);
                }
                // V13: volumen swell guardado con rango -12/+12
                // pasa al rango -12/+8 (recorte a +8). Los estados
                // V7- ya migraron arriba con la codificacion nueva.
                if (stateVersion >= 8 && stateVersion < 13
                    && trazo::isSwellEffect (legacy))
                    settings.params[3] =
                        trazo::migrateSwellVolumeParamV12 (settings.params[3]);
                // V16: el STUTTER suma el modo ANTES (5 -> 6 modos);
                // remapear el valor guardado V15 para que el modo
                // elegido siga siendo el mismo.
                if (stateVersion == 15
                    && trazo::isStutterEffect (legacy))
                    settings.params[1] =
                        trazo::migrateStutterModeParamV15 (settings.params[1]);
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
                if ((stateVersion < 8
                     && (trazo::isEchoEffect (r.effect)
                         || trazo::isSwellEffect (r.effect)))
                    || (stateVersion < 15
                        && trazo::isStutterEffect (r.effect)))
                {
                    const std::array<float, 3> old {
                        (float) el->getDoubleAttribute (
                            "p0", el->getDoubleAttribute (
                                "param", defaults.params[0])),
                        (float) el->getDoubleAttribute ("p1", 0.5),
                        (float) el->getDoubleAttribute ("p2", 0.5) };
                    r.params = trazo::isStutterEffect (r.effect)
                        ? trazo::migrateLegacyStutterParams (old)
                        : trazo::isEchoEffect (r.effect)
                            ? trazo::migrateLegacyEchoParams (r.effect, old)
                            : trazo::migrateLegacySwellParams (old);
                }
                else
                {
                    r.params[0] = (float) el->getDoubleAttribute (
                        "p0", el->getDoubleAttribute ("param", defaults.params[0]));
                    for (int k = 1; k < trazo::kMaxEffectParams; ++k)
                        r.params[(std::size_t) k] = (float)
                            el->getDoubleAttribute (
                                "p" + juce::String (k),
                                defaults.params[(std::size_t) k]);
                }
                if (stateVersion >= 8 && stateVersion < 13
                    && trazo::isSwellEffect (r.effect))
                    r.params[3] =
                        trazo::migrateSwellVolumeParamV12 (r.params[3]);
                if (stateVersion == 15
                    && trazo::isStutterEffect (r.effect))
                    r.params[1] =
                        trazo::migrateStutterModeParamV15 (r.params[1]);
                if (r.end > r.start)
                    loaded.push_back (r);
            }
        }
        setRegions (std::move (loaded));
        // Memoria V9: descomprimir e instalar en hilo de fondo
        // para no congelar la apertura del proyecto. Estados V8 y
        // anteriores no traen memoria: zonas quedan y la primera
        // pasada vuelve a llenarla.
        if (auto* memEl = xml->getChildByName ("Memory"))
        {
            const auto text = memEl->getAllSubText();
            if (text.isNotEmpty() && text.length() < 80 * 1024 * 1024)
            {
                if (stateLoadThread.joinable())
                    stateLoadThread.join();
                stateLoadThread = std::thread ([this, text]
                {
                    juce::MemoryOutputStream compressed;
                    if (! juce::Base64::convertFromBase64 (compressed, text))
                        return;
                    juce::MemoryInputStream source (
                        compressed.getData(), compressed.getDataSize(),
                        false);
                    juce::GZIPDecompressorInputStream gzip (
                        &source, false,
                        juce::GZIPDecompressorInputStream::gzipFormat);
                    juce::MemoryBlock blob;
                    gzip.readIntoMemoryBlock (blob, 96 * 1024 * 1024);
                    if (blob.getSize() == 0)
                        return;
                    trazo::TimelineMemory restored;
                    const double sr = currentSampleRate > 0.0
                        ? currentSampleRate : 44100.0;
                    double storedSr = sr;
                    if (blob.getSize() >= 16)
                        std::memcpy (&storedSr,
                                     (const char*) blob.getData() + 8, 8);
                    if (storedSr < 8000.0 || storedSr > 384000.0)
                        return;
                    if (! restored.decode (
                            (const std::uint8_t*) blob.getData(),
                            blob.getSize(),
                            (juce::int64) (storedSr
                                           * maxCaptureSeconds)))
                        return;
                    // Instalar con la escritura pausada; si el
                    // sample rate del proyecto difiere, resamplear.
                    captureLoading.store (true);
                    for (int i = 0; i < 500 && audioInCapture.load() > 0; ++i)
                        std::this_thread::sleep_for (
                            std::chrono::milliseconds (1));
                    {
                        const std::lock_guard<std::mutex> lock (
                            captureBufferMutex);
                        restored.resample (
                            sr, (juce::int64) (sr * maxCaptureSeconds));
                        memory = std::move (restored);
                        // V21: estado viejo con headroom vacio u
                        // origen desfasado se normaliza al cargar,
                        // sin perder audio ni zonas.
                        normalizeMemoryLocked();
                        capturedSamples.store ((int) memory.extent());
                        captureStartSample.store (memory.originSample());
                        captureHasOrigin.store (memory.hasOrigin());
                        captureStartPpq.store (memory.originPpq());
                        if (memory.bpm() > 0.0)
                            captureBpm.store (memory.bpm());
                        markDirty (0, memory.extent());
                    }
                    captureLoading.store (false);
                    captureGeneration.fetch_add (1);
                    coverageVersion.fetch_add (1);
                    requestRender();
                });
            }
        }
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
    // libera aca: caso rarisimo y preferible a bloquear el audio.
}

bool TrazoProcessor::readCaptureRange (int start, int count,
                                       trazo::StereoBuffer& out) const
{
    if (count <= 0 || start < 0)
        return false;
    const std::lock_guard<std::mutex> lock (captureBufferMutex);
    memory.copyRange (start, count, out);
    out.sampleRate = currentSampleRate;
    return out.length() > 0;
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
    // V19 anti-click: la copia exportada (clip y solo-FX, misma
    // envolvente) lleva fades de archivo y micro-crossfades en los
    // bordes de captura. El clip interno no se toca: en el DAW la
    // voz sigue fuera del rango y ya suena continuo.
    std::vector<std::size_t> boundaries;
    for (const auto& iv : clip->coverage)
    {
        boundaries.push_back ((std::size_t) std::max<juce::int64> (
            0, clip->padSamples + iv.start));
        boundaries.push_back ((std::size_t) std::max<juce::int64> (
            0, clip->padSamples + iv.end));
    }
    trazo::applyExportAntiClick (out->audio, boundaries);
    trazo::applyExportAntiClick (out->delta, boundaries);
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
