#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"

// Editor V2: negro premium analogico, un color por efecto, knobs rotativos.
// Todo dibujado con juce::Graphics, sin imagenes externas.
class TrazoEditor final : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          private juce::Timer
{
public:
    explicit TrazoEditor (TrazoProcessor&);
    ~TrazoEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    // LookAndFeel propio: knobs analogicos y botones discretos oscuros.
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

    // Tarjeta de efecto: color propio, icono dibujado con paths, nombre.
    struct EffectCard final : public juce::Component
    {
        trazo::Effect effect = trazo::Effect::Reverse;
        juce::Colour colour;
        bool selected = false;
        std::function<void (trazo::Effect)> onSelect;

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseEnter (const juce::MouseEvent&) override { repaint(); }
        void mouseExit (const juce::MouseEvent&) override { repaint(); }
    };

    // Onda capturada: regla de compases, zonas de colores, playhead.
    // Se pinta arrastrando; clic selecciona una zona.
    struct WaveformView final : public juce::Component
    {
        std::function<void (double, double)> onPaintRegion; // inicio, fin en segundos
        std::function<void (double)> onClickAt;             // segundos
        std::function<juce::Colour (trazo::Effect)> colourFor;

        void setSnapshot (const trazo::StereoBuffer& buffer, double bpm,
                          double startPpq, int timeSigNumerator);
        void setRegions (const std::vector<trazo::Region>& newRegions, int selectedIndex);
        void setCurrentEffect (trazo::Effect e) { currentEffect = e; }
        void setPlayhead (double offsetSeconds);
        double duration() const { return durationSeconds; }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        double xToSeconds (int x) const;
        float secondsToX (double seconds) const;
        juce::Rectangle<float> waveArea() const;

        std::vector<float> peaks; // amplitud maxima por columna
        double durationSeconds = 0.0;
        double bpm = 0.0;
        double startPpq = 0.0;
        int timeSigNumerator = 4;
        std::vector<trazo::Region> regions;
        int selected = -1;
        trazo::Effect currentEffect = trazo::Effect::Reverse;
        bool dragging = false;
        double dragStart = 0.0, dragNow = 0.0;
        double playheadSeconds = -1.0;
    };

    // Boton secundario: arrastrar el clip exportado a una pista del DAW.
    struct DragClipButton final : public juce::Component
    {
        std::function<void()> onDragStart;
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
    void updateKnobLabels();
    void updateStatus();
    bool renderToTempFile();
    void saveWavWithChooser();
    static juce::Colour colourForEffect (trazo::Effect);

    TrazoProcessor& processor;
    TrazoLookAndFeel lookAndFeel;

    std::array<EffectCard, 9> effectCards;
    WaveformView waveform;
    juce::Slider mixKnob, paramKnob;
    juce::Label mixLabel, paramLabel, effectTitleLabel, hintLabel;
    juce::TextButton clearCaptureButton { "Capturar de nuevo" };
    juce::TextButton clearRegionsButton { "Borrar zonas" };
    juce::TextButton saveButton { "Guardar WAV" };
    DragClipButton dragClip;

    trazo::Effect currentEffect = trazo::Effect::Reverse;
    std::vector<trazo::Region> regions;
    int selectedRegion = -1;
    double lastCaptureDuration = -1.0;
    bool renderDirty = true;
    juce::File renderedFile;

    juce::Rectangle<int> headerBounds, bottomPanelBounds;
    juce::String statusText, lastBpmText;
    juce::Colour statusColour;
    juce::Image grainImage;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrazoEditor)
};
