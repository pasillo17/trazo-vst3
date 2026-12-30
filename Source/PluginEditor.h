#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "GauchoLookAndFeel.h"

#include <atomic>
#include <thread>

// Editor V22: hardware analogico argentino (referencia oficial).
// Serif Playfair embebida, guarda diamante, quebracho ancho,
// toolbar de iconos, transporte preview central, efectos lista
// 3x4, knobs metalicos con valor separado, VU papel protagonista.
// Solo visual/UX/layout sobre la V17: DSP, memoria Melodyne,
// persistencia, IDs y funciones intactos. FACON sin acento,
// HECHO EN ARGENTINA, marca GAUCHO PLUGINS. Onda cacheada
// O(pixels), repaint parcial.
class TrazoEditor final : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          public juce::FileDragAndDropTarget,
                          private juce::Timer
{
public:
    explicit TrazoEditor (TrazoProcessor&);
    ~TrazoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void fileDragEnter (const juce::StringArray&, int, int) override;
    void fileDragExit (const juce::StringArray&) override;
    void filesDropped (const juce::StringArray& files, int, int) override;

private:
    // Tarjeta de efecto: icono vectorial propio + nombre.
    // Activa = ambar llena; inactiva = hueco con icono ambar.
    struct EffectPill final : public juce::Component,
                              public juce::SettableTooltipClient
    {
        trazo::Effect effect = trazo::Effect::Swell;
        juce::Colour colour;
        bool selected = false;
        int zoneCount = 0; // zonas pintadas de este efecto (V15)
        std::function<void (trazo::Effect)> onSelect;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    };

    struct WaveformView final : public juce::Component,
                                public juce::SettableTooltipClient
    {
        enum class Tool { Brush, Eraser };

        std::function<void (double, double)> onPaintRegion;
        std::function<void (double)> onClickAt;
        std::function<void (double)> onPreviewAt; // click regla / doble click
        std::function<void ()> onEraseBegin;
        std::function<void (double, double)> onEraseRange;
        std::function<void ()> onEraseEnd;
        std::function<juce::Colour (trazo::Effect)> colourFor;

        Tool tool = Tool::Brush;
        int snapMode = 3; // 0 off, 1 compas, 2 tiempo, 3 1/16

        // Picos base cada 1 ms + piramide (cada nivel duplica el bucket).
        // Se construye una vez por captura/carga y se extiende de a
        // pedazos mientras captura: nunca se copia la captura entera.
        void setPeaks (std::vector<float> basePeaks, double durationSec,
                       double bpm, double startPpq, int timeSigNumerator);
        void appendPeaks (const std::vector<float>& more, double durationSec);
        void setTiming (double bpm, double startPpq, int timeSigNumerator);
        void setRegions (const std::vector<trazo::Region>& newRegions, int selectedIndex);
        // V12: actualiza una zona en vivo (knobs del swell) y dispara
        // el barrido luminoso de su cola creciendo hacia la frase.
        void updateRegion (int index, const trazo::Region& region);
        void triggerSwellAnimation (int index);
        void tickSwellAnimation(); // desde el timer del editor
        // Mapa de cobertura V9: intervalos capturados (segundos).
        void setCoverage (std::vector<std::pair<double, double>> intervals);
        // Actualiza picos de un rango (punch-in / captura nueva).
        void splicePeaks (double startSec, const std::vector<float>& peaks,
                          double durationSec);
        void setCurrentEffect (trazo::Effect e) { currentEffect = e; }
        // Ajuste vigente del swell para previsualizar su cola
        // mientras se pinta (antes de soltar el mouse).
        void setSwellPreview (float mix,
                              std::array<float, trazo::kMaxEffectParams> params)
        { swellPreviewMix = mix; swellPreviewParams = params; }
        // Idem STUTTER: previsualizar el gesto ANTES al pintar.
        void setStutterPreview (float mix,
                                std::array<float, trazo::kMaxEffectParams> params)
        { stutterPreviewMix = mix; stutterPreviewParams = params; }
        void setPlayhead (double offsetSeconds);
        void setPreviewPlayhead (double offsetSeconds);
        double duration() const { return durationSeconds; }
        void zoomBy (double factor, double centreSeconds);
        void zoomFit(); // encuadra el contenido, no el vacio
        void applyContentFit();
        bool isZoomed() const { return viewDuration > 0.0; }
        double viewSeconds() const
        {
            return viewDuration > 0.0 ? viewDuration : durationSeconds;
        }
        void invalidate() { cacheDirty = true; repaint(); }

        void paint (juce::Graphics&) override;
        void resized() override { cacheDirty = true; }
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&,
                             const juce::MouseWheelDetails&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        void rebuildPyramid();
        void rebuildCache();
        float peakInRange (double t0, double t1) const;
        double xToSeconds (int x) const;
        float secondsToX (double seconds) const;
        double snapSeconds (double seconds) const;
        void clampView();
        juce::Rectangle<float> waveArea() const;
        juce::Rectangle<float> rulerArea() const;
        juce::Rectangle<float> scrollArea() const;
        bool erasingNow (const juce::MouseEvent&) const;
        void repaintDragArea (double a, double b);
        // Cola fantasma + curva del SWELL (V12), en la cache.
        void drawSwellGhosts (juce::Graphics& g,
                              juce::Rectangle<float> area,
                              float midY, float halfH, bool curvesOnly);
        // Fantasma del STUTTER ANTES (V16): ticks previos que
        // crecen hacia la silaba, como la cola del swell.
        void drawStutterBeforeGhosts (juce::Graphics& g,
                                      juce::Rectangle<float> area,
                                      float midY, float halfH,
                                      bool curvesOnly);
        juce::Rectangle<int> swellStrip (int index) const;

        std::vector<std::vector<float>> pyramid; // [0]=1ms, [1]=2ms, ...
        double viewStart = 0.0;
        double viewDuration = 0.0; // 0 = todo el lienzo
        bool fitMode = true; // V21: Fit sigue al contenido
        double durationSeconds = 0.0;
        double bpm = 0.0;
        double startPpq = 0.0;
        int timeSigNumerator = 4;
        std::vector<trazo::Region> regions;
        std::vector<std::pair<double, double>> coverage;
        int selected = -1;
        trazo::Effect currentEffect = trazo::Effect::Swell;
        bool dragging = false;
        bool dragErasing = false;
        bool panning = false;
        bool scrolling = false;
        double panStartView = 0.0;
        int panStartX = 0;
        double dragStart = 0.0, dragNow = 0.0, lastErasePos = 0.0;
        double playheadSeconds = -1.0;
        double previewSeconds = -1.0; // playhead crema del preview
        int rulerDownX = 0;
        bool rulerMoved = false;
        bool rulerRightButton = false;
        int currentBlockIndex = -1000000; // bloque de 4 compases del playhead
        juce::Image cache;
        bool cacheDirty = true;
        // Animacion del swell: barrido de una pasada (~800 ms).
        float swellPreviewMix = 0.65f;
        std::array<float, trazo::kMaxEffectParams> swellPreviewParams {};
        float stutterPreviewMix = 0.85f;
        std::array<float, trazo::kMaxEffectParams> stutterPreviewParams {};
        int swellAnimIndex = -1;
        juce::int64 swellAnimStartMs = 0;
        juce::int64 lastSwellAnimMs = 0;
    };

    // Boton de arrastre a la playlist: se agarra y se suelta en una
    // pista del DAW. El de FX es el protagonista (lleno, grande).
    struct DragClipButton final : public juce::Component,
                                  public juce::SettableTooltipClient
    {
        std::function<void()> onDragStart;
        juce::String title;
        juce::String subtitle;
        bool ready = false;
        bool primary = false;
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    private:
        bool dragStarted = false;
    };

    void timerCallback() override;
    void rebuildPeaksFromCapture();
    void syncRegionsToProcessor (bool requestRenderNow = true);
    void selectEffect (trazo::Effect);
    void loadKnobsForCurrentEffect();
    void updateKnobLabels();
    void updateStatus();
    bool swellNeedsAir() const;
    bool stutterBeforeNeedsAir() const;
    bool stutterBeforeActive() const;
    void setTool (WaveformView::Tool);
    void pushUndo();
    void undo();
    void redo();
    void prepareExportFilesAsync();
    void saveWavWithChooser();
    void loadAudioFile (const juce::File&);
    void chooseAudioFile();
    void nudgeAlignment (double beats);
    void setMonitorMode (TrazoProcessor::MonitorMode);
    void applyPreset (int presetIndex);
    void updateSnapButton();
    bool isEchoSelected() const;
    void applyEchoParam (int paramIndex, float value,
                         const juce::String& help, bool pushUndoFirst = true);
    void startPreviewAt (double seconds);
    void updatePreviewButtons();
    void updateEchoControls (const trazo::EffectSettings& settings);
    void updateDragButtons();
    void updatePillZoneCounts();
    void setHelp (const juce::String& text);
    static juce::Colour colourForEffect (trazo::Effect);

    TrazoProcessor& processor;
    gaucho::CustomLookAndFeel lookAndFeel;
    // Tooltips V13: una sola instancia, hija del editor (escala
    // con el DAW, sin ventana nativa).
    juce::TooltipWindow tooltipWindow { this, 650 };
    float vuValue = -20.0f; // aguja del mini VU (balistica suave)

    std::array<EffectPill, trazo::kNumEffects> effectPills;
    WaveformView waveform;
    std::array<juce::Slider, 6> knobs; // mix + hasta 5 (delay)
    std::array<juce::Label, 6> knobLabels;
    std::array<juce::Label, 6> knobValueLabels; // valor naranja V18
    juce::Label effectTitleLabel, alignLabel, statusLabel, helpLabel;
    juce::TextButton brushButton { "Pincel" };
    juce::TextButton eraserButton { "Goma" };
    juce::TextButton loadButton { "Cargar audio" };
    juce::TextButton clearCaptureButton { "Capturar de nuevo" };
    juce::TextButton clearRegionsButton { "Borrar zonas" };
    juce::TextButton saveButton { "Guardar WAV" };
    juce::TextButton alignBarDown { "- Comp" };
    juce::TextButton alignBeatDown { "- Tpo" };
    juce::TextButton alignBeatUp { "+ Tpo" };
    juce::TextButton alignBarUp { "+ Comp" };
    juce::TextButton mixButton { "MIX" };
    juce::TextButton deltaButton { "DELTA" };
    juce::TextButton originalButton { "ORIGINAL" };
    juce::TextButton zoomOutButton { "-" };
    juce::TextButton zoomInButton { "+" };
    juce::TextButton zoomFitButton { "Fit" };
    juce::TextButton snapButton { "Snap 1/16" };
    juce::TextButton presetPrevButton { "<" };
    juce::TextButton presetNextButton { ">" };
    juce::TextButton undoButton { "Deshacer" };
    juce::TextButton redoButton { "Rehacer" };
    juce::TextButton captureButton { "CAPTURAR" };
    juce::TextButton forgetButton { "Olvidar" };
    juce::TextButton previewButton { "Escuchar" };
    juce::TextButton loopButton { "Loop 4 comp." };
    juce::TextButton newTakeButton { "Nueva toma" };
    juce::ComboBox presetBox;
    DragClipButton dragClip, dragFx;
    // Panel DELAY/THROW V8: pildoras de tiempo/modo/filtro.
    std::array<juce::TextButton, trazo::kDelayDivisionCount> divisionButtons;
    std::array<juce::TextButton, 3> modeButtons;
    std::array<juce::TextButton, 4> filterPresetButtons;
    // Panel SWELL V8: largo en compases + curva.
    std::array<juce::TextButton, trazo::kSwellLengthCount> swellLengthButtons;
    std::array<juce::TextButton, 3> curveButtons;
    // Panel SCRATCH V14: division del ciclo + patron del gesto.
    std::array<juce::TextButton, trazo::kScratchDivisionCount>
        scratchDivisionButtons;
    std::array<juce::TextButton, trazo::kScratchPatternCount>
        scratchPatternButtons;
    // Panel STUTTER V15: division del slice + modo del gesto.
    std::array<juce::TextButton, trazo::kStutterDivisionCount>
        stutterDivisionButtons;
    std::array<juce::TextButton, trazo::kStutterModeCount>
        stutterModeButtons;

    trazo::Effect currentEffect = trazo::Effect::Swell;
    std::vector<trazo::Region> regions;
    int selectedRegion = -1;
    int peaksBuiltSamples = 0;
    int lastCaptureGeneration = -1;
    int lastRegionsVersion = -1;
    int lastCoverageVersion = -1;
    juce::int64 lastPeakSyncMs = 0;
    bool exportDirty = true;
    bool fileDragOver = false;
    juce::File renderedFile, renderedFxFile;
    juce::String loadedFileName;
    juce::String lastStatusText, lastAlignText, lastHelpText;
    juce::String dragDropHint; // "soltalo en el compas 9" (con pre-roll)
    juce::Rectangle<int> meterBounds;
    juce::Rectangle<int> headerBounds, actionBarBounds;
    juce::Rectangle<int> toolbarBounds, transportBounds;
    int sideCheekPx = 24, headerPx = 74, footerPx = 32;
    juce::Rectangle<int> effectsPanel, paramsPanel, outputPanel;
    juce::String lastTempoText;
    juce::Image guardaCache;
    juce::Image noiseCache; // V22 textura procedural 128x128 // franja guarda pampas, se rehace al resize
    bool pendingKnobSync = false;
    bool lastPreviewPlaying = false;
    double lastPreviewStartSeconds = 0.0;
    juce::int64 lastKnobChangeMs = 0;

    std::vector<std::vector<trazo::Region>> undoStack, redoStack;

    // Hilos de fondo del editor: miembros con join en el destructor y
    // SafePointer en los callbacks (V4 despegaba el hilo de carga con
    // `this` crudo: cerrar el editor cargando = use-after-free).
    std::thread loadThread;
    std::thread exportThread;
    std::atomic<bool> exportBusy { false };
    std::atomic<int> loadGeneration { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrazoEditor)
};
