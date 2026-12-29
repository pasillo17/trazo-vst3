#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"

// Editor V4: la onda pintable es la firma visual (centro absoluto,
// gradiente de energia, cristal luminoso), zoom de precision con
// snap, monitor MIX/DELTA/ORIGINAL, presets, medidores y 15 tarjetas.
// Negro premium analogico que brilla, un color por efecto.
// Todo dibujado con juce::Graphics, sin imagenes externas.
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

    // Arrastrar un archivo de audio sobre la ventana = carga instantanea.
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
                                   bool shouldDrawButtonAsHighlighted,
                                   bool shouldDrawButtonAsDown) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&,
                             bool shouldDrawButtonAsHighlighted,
                             bool shouldDrawButtonAsDown) override;
        juce::Font getTextButtonFont (juce::TextButton&, int buttonHeight) override;
    };

    struct EffectCard final : public juce::Component
    {
        trazo::Effect effect = trazo::Effect::Swell;
        juce::Colour colour;
        bool selected = false;
        float glowPhase = 0.0f; // pulso suave de la seleccionada
        std::function<void (trazo::Effect)> onSelect;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    };

    // Onda: regla de compases, zonas con glow, playhead.
    // Pincel pinta, goma despinta lo que toca (parte zonas).
    struct WaveformView final : public juce::Component
    {
        enum class Tool { Brush, Eraser };

        std::function<void (double, double)> onPaintRegion;
        std::function<void (double)> onClickAt;
        std::function<void ()> onEraseBegin;              // para el undo
        std::function<void (double, double)> onEraseRange;
        std::function<juce::Colour (trazo::Effect)> colourFor;

        Tool tool = Tool::Brush;
        // Snap al pintar/borrar: 0=off, 1=compas, 2=tiempo, 3=16avo.
        int snapMode = 3;
        float glowPhase = 0.0f;
        void setSnapshot (const trazo::StereoBuffer& buffer, double bpm,
                          double startPpq, int timeSigNumerator);
        void setRegions (const std::vector<trazo::Region>& newRegions, int selectedIndex);
        void setCurrentEffect (trazo::Effect e) { currentEffect = e; }
        void setPlayhead (double offsetSeconds);
        double duration() const { return durationSeconds; }
        // Zoom horizontal: factor >1 acerca, centrado en un tiempo.
        void zoomBy (double factor, double centreSeconds);
        void zoomFit();
        bool isZoomed() const { return viewDuration > 0.0; }
        double viewSeconds() const
        {
            return viewDuration > 0.0 ? viewDuration : durationSeconds;
        }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;
        void mouseWheelMove (const juce::MouseEvent&,
                             const juce::MouseWheelDetails&) override;
        void mouseDoubleClick (const juce::MouseEvent&) override;

    private:
        double xToSeconds (int x) const;
        float secondsToX (double seconds) const;
        double snapSeconds (double seconds) const;
        void clampView();
        juce::Rectangle<float> waveArea() const;
        juce::Rectangle<float> rulerArea() const;
        juce::Rectangle<float> scrollArea() const;
        bool erasingNow (const juce::MouseEvent&) const;

        std::vector<float> peaks;      // picos cada 1 ms: zoom preciso
        double peaksPerSecond = 1000.0;
        double viewStart = 0.0;        // segundos visibles desde aca
        double viewDuration = 0.0;     // 0 = todo (fit)
        bool panning = false;
        bool scrolling = false;
        double panStartView = 0.0;
        int panStartX = 0;
        double durationSeconds = 0.0;
        double bpm = 0.0;
        double startPpq = 0.0;
        int timeSigNumerator = 4;
        std::vector<trazo::Region> regions;
        int selected = -1;
        trazo::Effect currentEffect = trazo::Effect::Swell;
        bool dragging = false;
        bool dragErasing = false;
        double dragStart = 0.0, dragNow = 0.0, lastErasePos = 0.0;
        double playheadSeconds = -1.0;
    };

    // Boton secundario arrastrable (exportar clip / solo FX).
    struct DragClipButton final : public juce::Component
    {
        std::function<void()> onDragStart;
        juce::String title, readyHint, idleHint;
        bool ready = false;
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    private:
        bool dragStarted = false;
    };

    void timerCallback() override;
    void refreshCapture();
    void syncRegionsToProcessor();
    void selectEffect (trazo::Effect);
    void loadKnobsForCurrentEffect();
    void updateKnobLabels();
    void updateStatus();
    void setTool (WaveformView::Tool);
    void pushUndo();
    void undo();
    void redo();
    bool renderToTempFile (bool fxOnly);
    void saveWavWithChooser();
    void loadAudioFile (const juce::File&);
    void chooseAudioFile();
    void nudgeAlignment (double beats);
    void setMonitorMode (TrazoProcessor::MonitorMode);
    void applyPreset (int presetIndex);
    void updateSnapButton();
    static juce::Colour colourForEffect (trazo::Effect);

    TrazoProcessor& processor;
    TrazoLookAndFeel lookAndFeel;

    std::array<EffectCard, trazo::kNumEffects> effectCards;
    WaveformView waveform;
    std::array<juce::Slider, 4> knobs;   // MIX + 3 parametros
    std::array<juce::Label, 4> knobLabels;
    juce::Label effectTitleLabel, hintLabel, alignLabel;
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
    juce::ComboBox presetBox;
    DragClipButton dragClip, dragFx;

    trazo::Effect currentEffect = trazo::Effect::Swell;
    std::vector<trazo::Region> regions;
    int selectedRegion = -1;
    double lastCaptureDuration = -1.0;
    bool renderDirty = true;
    bool fileDragOver = false;
    juce::File renderedFile, renderedFxFile;
    juce::String loadedFileName;

    std::vector<std::vector<trazo::Region>> undoStack, redoStack;

    juce::Rectangle<int> headerBounds, bottomPanelBounds, toolbarBounds,
        meterBounds;
    juce::String statusText, lastBpmText, lastAlignText;
    juce::Colour statusColour;
    juce::Image grainImage;
    float glowPhase = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrazoEditor)
};
