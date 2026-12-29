#include "PluginProcessor.h"
#include "PluginEditor.h"

TrazoProcessor::TrazoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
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
    currentSampleRate = sampleRate;
    captureGeneration.fetch_add (1);
    {
        const std::lock_guard<std::mutex> lock (captureBufferMutex);
        capture.setSize (2, (int) (sampleRate * maxCaptureSeconds));
        capture.clear();
    }
    capturedSamples.store (0);
    captureStartSample.store (-1);
    captureArmed.store (true);
    expectedNextPosition = -1;
    wasPlaying = false;
    wetGain = 0.0f;
    audioClipCache.reset();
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
            if (auto b = info->getBpm())            { bpm = *b; detectedBpm.store (bpm); }
            if (auto pos = info->getTimeInSamples()) positionInSamples = *pos;
            if (auto p = info->getPpqPosition())     ppq = *p;
            if (auto ts = info->getTimeSignature())  timeSigNumerator.store (juce::jmax (1, ts->numerator));
        }
    }
    // Fallback si el DAW no da posicion en samples: PPQ + BPM.
    if (positionInSamples < 0 && ppq >= 0.0 && bpm > 0.0 && currentSampleRate > 0.0)
        positionInSamples = (juce::int64) std::llround (ppq * 60.0 / bpm * currentSampleRate);

    transportPlaying.store (isPlaying);
    currentPositionSample.store (positionInSamples);

    if (clearRequested.exchange (false))
    {
        capturedSamples.store (0);
        captureStartSample.store (-1);
        expectedNextPosition = -1;
    }

    // Entrada mono a salida estereo: duplicar para que el dry suene centrado.
    if (numIn == 1 && numOut > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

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
        wetActive.store (false);
        return;
    }
    wasPlaying = true;

    if (captureArmed.load())
    {
        // ---- Pasada de captura: suena el original, se guarda el dry ----
        wetGain = 0.0f;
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
        const int room = capture.getNumSamples() - writePos;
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
        return;
    }

    // ---- Reproduccion en el lugar: render dentro del rango, dry fuera ----
    expectedNextPosition = positionInSamples >= 0 ? positionInSamples + numSamples : -1;

    if (auto lock = std::unique_lock<std::mutex> (publishMutex, std::try_to_lock);
        lock.owns_lock())
    {
        audioClipCache = publishedClip;
    }
    const auto& clip = audioClipCache;

    if (clip == nullptr || clip->startSample < 0 || positionInSamples < 0)
    {
        wetGain = 0.0f;
        wetActive.store (false);
        return; // sin zonas o sin posicion: original intacto, cero costo
    }

    const juce::int64 clipLength = (juce::int64) clip->audio.length();
    const juce::int64 offset = positionInSamples - clip->startSample;
    const bool blockOverlaps = offset < clipLength && offset + numSamples > 0;

    if (! blockOverlaps && wetGain <= 0.0f)
    {
        wetActive.store (false);
        return; // fuera de la zona capturada: original intacto
    }

    const float gainStep = 1.0f / (float) crossfadeSamples;
    float* out[2] = { buffer.getWritePointer (0),
                      numOut > 1 ? buffer.getWritePointer (1) : nullptr };

    for (int i = 0; i < numSamples; ++i)
    {
        const juce::int64 clipPos = offset + i;
        const float target = (clipPos >= 0 && clipPos < clipLength) ? 1.0f : 0.0f;
        wetGain = wetGain < target ? std::min (target, wetGain + gainStep)
                                   : std::max (target, wetGain - gainStep);
        if (wetGain <= 0.0f)
            continue;
        for (int c = 0; c < 2 && out[c] != nullptr; ++c)
        {
            const float wet = (clipPos >= 0 && clipPos < clipLength)
                                  ? clip->audio.ch[(std::size_t) c][(std::size_t) clipPos]
                                  : 0.0f;
            out[c][i] = out[c][i] * (1.0f - wetGain) + wet * wetGain;
        }
    }
    wetActive.store (wetGain > 0.5f);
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
        if (! renderDirty.load())
            continue;

        // Debounce: esperar a que el usuario deje de pintar/mover knobs.
        const auto now = std::chrono::duration_cast<std::chrono::milliseconds> (
                             std::chrono::steady_clock::now().time_since_epoch())
                             .count();
        if (now - lastRenderRequestMs.load() < 120)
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
        clip->audio = trazo::renderRegions (snapshot, regionsSnapshot, bpm);
        clip->startSample = captureStartSample.load();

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
    captureGeneration.fetch_add (1);
    capturedSamples.store (0);
    captureStartSample.store (-1);
    captureArmed.store (true);
    clearRequested.store (true);
    publishClip (nullptr);
    requestRender();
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
    juce::XmlElement xml ("TRAZO");
    xml.setAttribute ("version", 2);
    for (const auto& r : getRegions())
    {
        auto* el = xml.createNewChildElement ("Region");
        el->setAttribute ("effect", (int) r.effect);
        el->setAttribute ("start", r.start);
        el->setAttribute ("end", r.end);
        el->setAttribute ("mix", (double) r.mix);
        el->setAttribute ("param", (double) r.param);
    }
    copyXmlToBinary (xml, destData);
}

void TrazoProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (! xml->hasTagName ("TRAZO"))
            return;
        std::vector<trazo::Region> loaded;
        for (auto* el : xml->getChildIterator())
        {
            if (! el->hasTagName ("Region"))
                continue;
            trazo::Region r;
            r.effect = (trazo::Effect) juce::jlimit (0, 8, el->getIntAttribute ("effect"));
            r.start = el->getDoubleAttribute ("start");
            r.end = el->getDoubleAttribute ("end");
            r.mix = (float) el->getDoubleAttribute ("mix", 0.85);
            r.param = (float) el->getDoubleAttribute ("param", 0.5);
            if (r.end > r.start)
                loaded.push_back (r);
        }
        setRegions (std::move (loaded));
    }
}

juce::AudioProcessorEditor* TrazoProcessor::createEditor()
{
    return new TrazoEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TrazoProcessor();
}
