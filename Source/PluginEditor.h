#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"

#include <atomic>
#include <thread>

// Editor V7: rediseño visual desde las referencias de Alejo.
// Layout FACON/Voxgaucho (header, onda dorada, barra de acciones,
// 3 paneles), sobriedad El Pampero (grafito calido, cobre, crema)
// y de El Pampa solo guarda fina, cuero sutil y plata en knobs.
// Marca GAUCHO PLUGINS. Rendimiento V5/V6 intacto: onda cacheada
// O(pixels), repaint parcial, cero allocs en paint/audio.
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
    struct TrazoLookAndFeel final : public juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                               float sliderPosProportional, float rotaryStartAngle,
                               float rotaryEndAngle, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&,
                                   const juce::Colour& backgroundColour,
                                   bool highlighted, bool down) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&,
                             bool highlighted, bool down) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    };

    // Tarjeta de efecto: icono vectorial propio + nombre + color.
    // Activa = llena de su color; inactiva = neutra con icono color.
    struct EffectPill final : public juce::Component
    {
        trazo::Effect effect = trazo::Effect::Swell;
        juce::Colour colour;
        bool selected = false;
        std::function<void (trazo::Effect)> onSelect;
        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    };

    struct WaveformView final : public juce::Component
    {
        enum class Tool { Brush, Eraser };

        std::function<void (double, double)> onPaintRegion;
        std::function<void (double)> onClickAt;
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
        void setCurrentEffect (trazo::Effect e) { currentEffect = e; }
        void setPlayhead (double offsetSeconds);
        double duration() const { return durationSeconds; }
        void zoomBy (double factor, double centreSeconds);
        void zoomFit();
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

        std::vector<std::vector<float>> pyramid; // [0]=1ms, [1]=2ms, ...
        double viewStart = 0.0;
        double viewDuration = 0.0; // 0 = fit
        double durationSeconds = 0.0;
        double bpm = 0.0;
        double startPpq = 0.0;
        int timeSigNumerator = 4;
        std::vector<trazo::Region> regions;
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
        int currentBlockIndex = -1000000; // bloque de 4 compases del playhead
        juce::Image cache;
        bool cacheDirty = true;
    };

    // Boton de arrastre a la playlist: se agarra y se suelta en una
    // pista del DAW. El de FX es el protagonista (lleno, grande).
    struct DragClipButton final : public juce::Component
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
    void updateDragButtons();
    void setHelp (const juce::String& text);
    static juce::Colour colourForEffect (trazo::Effect);

    TrazoProcessor& processor;
    TrazoLookAndFeel lookAndFeel;

    std::array<EffectPill, trazo::kNumEffects> effectPills;
    WaveformView waveform;
    std::array<juce::Slider, 4> knobs;
    std::array<juce::Label, 4> knobLabels;
    juce::Label effectTitleLabel, alignLabel, statusLabel, helpLabel;
    juce::TextButton brushButton { "Pincel" };
    juce::TextButton eraserButton { "Goma" };
    juce::TextButton loadButton { "Cargar audio" };
    juce::TextButton clearCaptureButton { "Capturar de nuevo" };
    juce::TextButton clearRegionsButton { "Borrar zonas" };
    juce::TextButton saveButton { "Guardar WAV" };
    juce::TextButton alignBarDown { "- compas" };
    juce::TextButton alignBeatDown { "- tiempo" };
    juce::TextButton alignBeatUp { "+ tiempo" };
    juce::TextButton alignBarUp { "+ compas" };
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
    juce::TextButton newTakeButton { "Nueva toma" };
    juce::ComboBox presetBox;
    DragClipButton dragClip, dragFx;

    trazo::Effect currentEffect = trazo::Effect::Swell;
    std::vector<trazo::Region> regions;
    int selectedRegion = -1;
    int peaksBuiltSamples = 0;
    int lastCaptureGeneration = -1;
    bool exportDirty = true;
    bool fileDragOver = false;
    juce::File renderedFile, renderedFxFile;
    juce::String loadedFileName;
    juce::String lastStatusText, lastAlignText, lastHelpText;
    juce::String dragDropHint; // "soltalo en el compas 9" (con pre-roll)
    juce::Rectangle<int> meterBounds;
    juce::Rectangle<int> headerBounds, actionBarBounds;
    juce::Rectangle<int> effectsPanel, paramsPanel, outputPanel;
    juce::String lastTempoText;
    juce::Image guardaCache; // franja guarda pampas, se rehace al resize
    bool pendingKnobSync = false;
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
