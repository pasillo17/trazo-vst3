#include "PluginProcessor.h"
#include "PluginEditor.h"

TrazoProcessor::TrazoProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

void TrazoProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;
    capture.setSize (2, (int) (sampleRate * maxCaptureSeconds));
    capture.clear();
    capturedSamples.store (0);
    expectedNextPosition = -1;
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

    // El audio pasa intacto: TRAZO no suena en vivo, solo escucha.
    // (Si la entrada es mono, se duplica a estereo en la captura.)

    bool isPlaying = false;
    juce::int64 positionInSamples = -1;

    if (auto* playHead = getPlayHead())
    {
        if (auto info = playHead->getPosition())
        {
            isPlaying = info->getIsPlaying();
            if (auto bpm = info->getBpm())
                detectedBpm.store (*bpm);
            if (auto pos = info->getTimeInSamples())
                positionInSamples = *pos;
        }
    }
    transportPlaying.store (isPlaying);

    if (clearRequested.exchange (false))
    {
        capturedSamples.store (0);
        expectedNextPosition = -1;
    }

    if (! isPlaying || numIn == 0)
    {
        expectedNextPosition = -1;
        return;
    }

    // Salto de posicion (loop, click en la regla, nuevo play desde otro compas):
    // la captura arranca de nuevo desde ahi.
    if (positionInSamples >= 0 && expectedNextPosition >= 0
        && std::abs (positionInSamples - expectedNextPosition) > numSamples * 2)
    {
        capturedSamples.store (0);
    }
    if (capturedSamples.load() == 0)
    {
        if (auto* playHead = getPlayHead())
            if (auto info = playHead->getPosition())
                if (auto ppq = info->getPpqPosition())
                    captureStartPpq.store (*ppq);
    }
    expectedNextPosition = positionInSamples >= 0 ? positionInSamples + numSamples : -1;

    const int writePos = capturedSamples.load();
    const int room = capture.getNumSamples() - writePos;
    const int toCopy = std::min (numSamples, room);
    if (toCopy <= 0)
        return; // captura llena (5 minutos): se conserva lo que hay

    for (int c = 0; c < 2; ++c)
    {
        const int srcChannel = std::min (c, numIn - 1);
        capture.copyFrom (c, writePos, buffer, srcChannel, 0, toCopy);
    }
    capturedSamples.store (writePos + toCopy);
}

bool TrazoProcessor::getCaptureSnapshot (trazo::StereoBuffer& out) const
{
    const int n = capturedSamples.load();
    if (n <= 0 || capture.getNumSamples() == 0)
        return false;

    out.sampleRate = currentSampleRate;
    for (int c = 0; c < 2; ++c)
    {
        out.ch[(std::size_t) c].assign (capture.getReadPointer (c),
                                        capture.getReadPointer (c) + n);
    }
    return true;
}

double TrazoProcessor::getCaptureDurationSeconds() const
{
    return currentSampleRate > 0 ? capturedSamples.load() / currentSampleRate : 0.0;
}

void TrazoProcessor::clearCapture()
{
    clearRequested.store (true);
}

std::vector<trazo::Region> TrazoProcessor::getRegions() const
{
    const std::lock_guard<std::mutex> lock (regionsMutex);
    return regions;
}

void TrazoProcessor::setRegions (std::vector<trazo::Region> newRegions)
{
    const std::lock_guard<std::mutex> lock (regionsMutex);
    regions = std::move (newRegions);
}

void TrazoProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::XmlElement xml ("TRAZO");
    xml.setAttribute ("version", 1);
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
