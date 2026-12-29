#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "TrazoDSP.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// FACON V6 (GAUCHO PLUGINS): panel claro con iconos, secciones de 4 compases y
// arrastrar FX a la playlist. Estabilidad/velocidad de V5 intactas.
// 1) Primera pasada: el DAW reproduce y FACON captura la voz con la posicion
//    exacta del proyecto (samples + PPQ + BPM).
// 2) El usuario pinta zonas de efecto sobre la onda capturada.
// 3) Un hilo de fondo renderiza el resultado completo (dry + efectos + colas).
// 4) En las siguientes pasadas, si la posicion del DAW cae dentro del rango
//    capturado, la salida del plugin ES el render, sincronizado sample a
//    sample. Fuera de ese rango suena el original intacto.
// Exportar el clip como WAV queda como opcion secundaria en el editor.
class TrazoProcessor final : public juce::AudioProcessor
{
public:
    TrazoProcessor();
    ~TrazoProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return trazo::kProductName; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    // Cola maxima de los efectos (reverb/delay) para el bounce del DAW.
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- Captura y estado (el editor lee, nunca bloquea el audio) ----
    bool getCaptureSnapshot (trazo::StereoBuffer& out) const;
    // Copia SOLO un rango (para picos incrementales del editor: nunca
    // copiar la captura entera por frame, esa era la lentitud de V4).
    bool readCaptureRange (int start, int count, trazo::StereoBuffer& out) const;
    int getCapturedSamples() const { return capturedSamples.load(); }
    int getCaptureGeneration() const { return captureGeneration.load(); }
    // Clip renderizado publicado (para exportar sin re-renderizar en UI).
    struct ExportClip
    {
        trazo::StereoBuffer audio;
        trazo::StereoBuffer delta;
        // PPQ del proyecto donde empieza el archivo (incluye el
        // pre-roll del swell: puede ser antes del inicio de la
        // captura). Soltando el WAV en ese compas cae en tiempo.
        double startPpq = 0.0;
    };
    std::shared_ptr<const ExportClip> getExportClip() const;
    double getCaptureDurationSeconds() const;
    double getDetectedBpm() const { return detectedBpm.load(); }
    double getCaptureBpm() const { return captureBpm.load(); }
    double getCaptureStartPpq() const { return captureStartPpq.load(); }
    int getTimeSignatureNumerator() const { return timeSigNumerator.load(); }
    bool isTransportPlaying() const { return transportPlaying.load(); }
    bool isCaptureArmed() const { return captureArmed.load(); }
    bool isWetActive() const { return wetActive.load(); }
    bool isRenderReady() const { return renderReady.load(); }
    bool isRenderPending() const { return renderPending.load(); }
    bool hasCapture() const { return capturedSamples.load() > 0; }
    // Segundos del playhead relativos al inicio de la captura; -1 si no aplica.
    double getPlayheadOffsetSeconds() const;
    void clearCapture();

    // ---- Carga directa de audio (arrastrar archivo / Cargar audio) ----
    // Instala el audio como captura ya bloqueada, ubicada en startPpq.
    // Se llama desde el hilo de mensajes; nunca realoca el buffer.
    void loadCaptureAudio (const trazo::StereoBuffer& audio, double startPpq);
    // Mueve el inicio de la captura a otro compas (alineacion manual).
    void setCaptureAlignmentPpq (double startPpq);
    double getCurrentPpq() const { return currentPpq.load(); }
    double getProjectSampleRate() const { return currentSampleRate; }
    bool isCaptureFromFile() const { return captureFromFile.load(); }

    // ---- Ajustes recordados por efecto (mix + 3 parametros) ----
    trazo::EffectSettings getEffectSettings (trazo::Effect) const;
    void setEffectSettings (trazo::Effect, trazo::EffectSettings);

    // ---- Zonas pintadas (persistidas en el proyecto) ----
    std::vector<trazo::Region> getRegions() const;
    // Guarda las zonas, bloquea la captura si ya hay una y pide re-render.
    void setRegions (std::vector<trazo::Region> newRegions);
    void requestRender();

    // ---- Monitor MIX / DELTA / ORIGINAL (V4) ----
    // DELTA = solo lo que los efectos agregan (render - dry exacto,
    // incluido el pre-roll del swell y las colas). Cambia en vivo con
    // crossfade corto y no afecta la exportacion.
    enum class MonitorMode { Mix = 0, Delta = 1, Original = 2 };
    void setMonitorMode (MonitorMode mode) { monitorMode.store ((int) mode); }
    MonitorMode getMonitorMode() const
    {
        return (MonitorMode) juce::jlimit (0, 2, monitorMode.load());
    }
    // Niveles para los medidores de la UI (pico con caida suave).
    float getInputLevel() const { return inputLevel.load(); }
    float getOutputLevel() const { return outputLevel.load(); }
    float getDeltaLevel() const { return deltaLevel.load(); }

private:
    struct RenderedClip
    {
        trazo::StereoBuffer audio;          // dry + efectos + colas
        trazo::StereoBuffer delta;          // solo lo agregado (audio - dry)
        juce::int64 startSample = -1;       // posicion en el proyecto
        double startPpq = 0.0;              // idem en PPQ (para exportar)
    };

    static constexpr double maxCaptureSeconds = 300.0; // 5 minutos
    static constexpr int crossfadeSamples = 128;       // bordes sin clicks

    void renderWorkerLoop();
    void publishClip (std::shared_ptr<const RenderedClip> clip);

    // Captura: prealocada en prepareToPlay, solo el hilo de audio la escribe
    // (y solo mientras captureArmed). El render la lee con chequeo de
    // generacion para descartar copias torn si algo cambio en el medio.
    juce::AudioBuffer<float> capture;
    // Solo protege la realocacion en prepareToPlay contra las copias del
    // hilo de render y del editor. El hilo de audio nunca lo toma.
    mutable std::mutex captureBufferMutex;
    std::atomic<int> capturedSamples { 0 };
    std::atomic<juce::int64> captureStartSample { -1 };
    std::atomic<double> captureStartPpq { 0.0 };
    std::atomic<double> captureBpm { 0.0 };
    std::atomic<double> detectedBpm { 120.0 };
    std::atomic<int> timeSigNumerator { 4 };
    std::atomic<bool> transportPlaying { false };
    std::atomic<bool> captureArmed { true };
    std::atomic<bool> clearRequested { false };
    std::atomic<bool> wetActive { false };
    std::atomic<double> currentPpq { -1.0 };
    std::atomic<bool> captureFromFile { false };
    std::atomic<juce::int64> currentPositionSample { -1 };
    std::atomic<int> captureGeneration { 0 };

    // Solo hilo de audio:
    juce::int64 expectedNextPosition = -1;
    bool wasPlaying = false;
    float wetGain = 0.0f;    // ganancia del render (MIX)
    float deltaGain = 0.0f;  // ganancia del delta
    float dryGain = 1.0f;    // ganancia del original
    std::atomic<int> monitorMode { 0 };
    std::atomic<float> inputLevel { 0.0f };
    std::atomic<float> outputLevel { 0.0f };
    std::atomic<float> deltaLevel { 0.0f };
    std::shared_ptr<const RenderedClip> audioClipCache;
    // Crossfade al publicar un render nuevo mientras suena (V4 cambiaba
    // el buffer de golpe: eso eran los crujidos del DELTA al repintar).
    std::shared_ptr<const RenderedClip> previousClip;
    int clipFadePos = 0;
    int clipFadeTotal = 512;
    float monitorGainStep = 1.0f / 441.0f; // rampa de monitor ~10 ms
    // Clips retirados: se liberan en el hilo de render, nunca en audio
    // (liberar vectores de MB en processBlock = dropouts/crujidos).
    std::shared_ptr<const RenderedClip> retirePending;
    mutable std::mutex retireMutex;
    std::vector<std::shared_ptr<const RenderedClip>> retireQueue;
    void retireClip (std::shared_ptr<const RenderedClip> clip);
    std::atomic<bool> captureLoading { false };
    std::atomic<int> audioInCapture { 0 };
    double currentSampleRate = 44100.0;

    // Render publicado: el hilo de fondo escribe, el de audio lee con
    // try_lock (nunca bloquea; si falla usa su copia cacheada).
    mutable std::mutex publishMutex;
    std::shared_ptr<const RenderedClip> publishedClip;
    std::atomic<bool> renderReady { false };
    std::atomic<bool> renderPending { false };

    // Pedidos de render con debounce (atomics: se piden desde cualquier hilo).
    std::atomic<bool> renderDirty { false };
    std::atomic<juce::int64> lastRenderRequestMs { 0 };
    std::atomic<int> regionsVersion { 0 };
    std::thread renderThread;
    std::atomic<bool> stopWorker { false };

    mutable std::mutex regionsMutex;
    std::vector<trazo::Region> regions;
    std::array<trazo::EffectSettings, trazo::kEffectSlots> effectSettings;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrazoProcessor)
};
