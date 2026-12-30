#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "TrazoDSP.h"

#include <atomic>
#include <chrono>
#include <memory>
#include <mutex>
#include <thread>
#include <vector>

// FACON V9 (GAUCHO PLUGINS) - HECHO EN ARGENTINA.
// Memoria de timeline tipo Melodyne: con CAPTURAR armado, cada tramo
// que suena queda guardado en su compas exacto y nada se olvida al
// grabar otra seccion (punch-in actualiza solo el solape, con
// crossfade). La memoria sobrevive a cerrar/reabrir el proyecto
// (tramos sparse 16-bit comprimidos dentro del estado).
// El usuario pinta zonas sobre cualquier seccion capturada; un hilo
// de fondo renderiza dry + efectos + colas y en cada pasada la
// salida ES el render sincronizado. Fuera de la memoria, original.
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
    double getTailLengthSeconds() const override { return 20.0; } // delay 1 compas + feedback alto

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
    // Arma/desarma la memoria: armado, sigue grabando donde pase
    // sin olvidar lo anterior. Desarmar cierra el segmento.
    void setCaptureArmed (bool armed);
    // Olvida un rango de la memoria (segundos relativos al origen).
    void forgetMemoryRangeSeconds (double startSec, double endSec);
    // Intervalos capturados en segundos relativos al origen.
    std::vector<std::pair<double, double>> getCoverageIntervals() const;
    // "9-16 y 33-48" para el estado de la UI (vacio si no hay).
    juce::String getMemoryLabel() const;
    int getCoverageVersion() const { return coverageVersion.load(); }
    int getRegionsVersion() const { return regionsVersion.load(); }
    bool isMemoryFull() const { return memoryFull.load(); }
    bool isMemoryStateOmitted() const { return memoryStateOmitted.load(); }
    // Rango ensuciado desde la ultima lectura del editor (segundos);
    // devuelve false si no hay nada nuevo. Para picos incrementales.
    bool consumeDirtyRange (double& startSec, double& endSec);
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
    bool hasCurrentPpq() const { return currentPpqKnown.load(); }
    double getProjectSampleRate() const { return currentSampleRate; }
    bool isCaptureFromFile() const { return captureFromFile.load(); }

    // ---- Ajustes recordados por efecto (mix + parametros; delay usa 7) ----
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

    // ---- Preview interno "Escuchar desde aca" (V8) ----
    // Un VST3 no puede mover el playhead ni arrancar el transporte
    // del DAW (la API es de solo lectura). Esto reproduce la
    // captura/render desde un punto, solo dentro de FACON, con el
    // monitor MIX/DELTA/ORIGINAL aplicado. Si el DAW arranca, el
    // preview se detiene y nunca se suma encima.
    void startPreview (double offsetSeconds, bool loopBlock,
                       double loopStartSeconds, double loopEndSeconds);
    void stopPreview();
    bool isPreviewPlaying() const { return previewPlaying.load(); }
    // Segundos relativos a la captura; -1 si no suena.
    double getPreviewOffsetSeconds() const
    {
        return previewPlaying.load() ? previewOffsetSeconds.load() : -1.0;
    }

private:
    struct RenderedClip
    {
        trazo::StereoBuffer audio;          // dry + efectos + colas
        trazo::StereoBuffer delta;          // solo lo agregado (audio - dry)
        juce::int64 startSample = -1;       // posicion en el proyecto
        double startPpq = 0.0;              // idem en PPQ (para exportar)
        // V19: para el anti-click de exportacion, donde empieza y
        // termina cada tramo capturado dentro del archivo (pre-roll
        // + intervalos de memoria). Sin esto el WAV cortaba la voz
        // de golpe donde terminaba la captura y seguia la cola.
        juce::int64 padSamples = 0;
        std::vector<trazo::MemoryInterval> coverage;
    };

    static constexpr double maxCaptureSeconds = 300.0; // 5 minutos
    static constexpr int crossfadeSamples = 128;       // bordes sin clicks

    void renderWorkerLoop();
    void publishClip (std::shared_ptr<const RenderedClip> clip);
    // Adopta el clip publicado con crossfade (try_lock, sin allocs).
    void adoptPublishedClip();
    // Preview con el transporte parado: reemplaza la entrada con
    // rampa de 8 ms, respeta monitor y loop de bloque.
    void renderPreview (juce::AudioBuffer<float>& buffer, int numOut);

    // Memoria de timeline: lienzo prealocado (5 min) indexado por
    // posicion de la cancion. Solo el hilo de audio escribe (con
    // CAPTURAR armado, siempre el dry de entrada: nunca realimenta);
    // rebase/carga/olvido ocurren en fondo con la escritura pausada.
    trazo::TimelineMemory memory;
    void markDirty (juce::int64 start, juce::int64 end);
    // V21: recorta vacio inicial del lienzo y realinea ppq si
    // quedo desfasado del origen en samples (bug V20). Requiere
    // captureBufferMutex tomado; corre zonas lo mismo.
    void normalizeMemoryLocked();
    void endCaptureSegment();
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
    std::atomic<bool> currentPpqKnown { false };
    std::atomic<bool> captureHasOrigin { false };
    std::atomic<bool> captureFromFile { false };
    std::atomic<juce::int64> currentPositionSample { -1 };
    std::atomic<int> captureGeneration { 0 };
    std::atomic<int> coverageVersion { 0 };
    std::atomic<bool> memoryFull { false };
    std::atomic<bool> memoryStateOmitted { false };
    std::atomic<bool> captureWriting { false };
    std::atomic<juce::int64> rebaseRequest { 0 };
    std::atomic<juce::int64> dirtyStart { -1 };
    std::atomic<juce::int64> dirtyEnd { -1 };
    std::thread stateLoadThread;

    // Solo hilo de audio:
    juce::int64 expectedNextPosition = -1;
    bool expectedNextKnown = false;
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

    // Preview interno: pedidos del editor por atomics, posicion solo
    // del hilo de audio. Sin locks ni allocs en processBlock.
    std::atomic<bool> previewPlaying { false };
    std::atomic<double> previewRequestOffset { 0.0 };
    std::atomic<int> previewRequestGeneration { 0 };
    std::atomic<bool> previewLoopEnabled { false };
    std::atomic<double> previewLoopStart { 0.0 };
    std::atomic<double> previewLoopEnd { 0.0 };
    std::atomic<double> previewOffsetSeconds { -1.0 };
    int previewSeenGeneration = 0;      // solo hilo de audio
    double previewPosSamples = 0.0;     // solo hilo de audio, coords captura
    float previewGain = 0.0f;           // solo hilo de audio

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
