#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "TrazoDSP.h"

#include <atomic>
#include <mutex>
#include <vector>

// TRAZO no procesa en tiempo real: escucha la pista mientras el DAW reproduce,
// guarda la captura con la posicion del proyecto, y el editor pinta efectos
// sobre esa captura para renderizar un clip .wav arrastrable.
class TrazoProcessor final : public juce::AudioProcessor
{
public:
    TrazoProcessor();
    ~TrazoProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TRAZO"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Captura (hilo de audio escribe, editor lee) ----
    // Copia lo capturado hasta ahora. Devuelve false si todavia no hay nada.
    bool getCaptureSnapshot (trazo::StereoBuffer& out) const;
    double getCaptureDurationSeconds() const;
    double getDetectedBpm() const { return detectedBpm.load(); }
    double getCaptureStartPpq() const { return captureStartPpq.load(); }
    bool isTransportPlaying() const { return transportPlaying.load(); }
    void clearCapture();

    // ---- Zonas pintadas (las guarda el procesador para persistir en el proyecto) ----
    std::vector<trazo::Region> getRegions() const;
    void setRegions (std::vector<trazo::Region> newRegions);

private:
    static constexpr double maxCaptureSeconds = 300.0; // 5 minutos

    juce::AudioBuffer<float> capture;      // prealocado en prepareToPlay
    std::atomic<int> capturedSamples { 0 };
    std::atomic<double> detectedBpm { 120.0 };
    std::atomic<double> captureStartPpq { 0.0 };
    std::atomic<bool> transportPlaying { false };
    std::atomic<bool> clearRequested { false };

    // Solo hilo de audio:
    juce::int64 expectedNextPosition = -1;
    double currentSampleRate = 44100.0;

    mutable std::mutex regionsMutex;
    std::vector<trazo::Region> regions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrazoProcessor)
};
