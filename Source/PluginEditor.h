#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"

class TrazoEditor final : public juce::AudioProcessorEditor,
                          public juce::DragAndDropContainer,
                          private juce::Timer
{
public:
    explicit TrazoEditor (TrazoProcessor&);
    ~TrazoEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    // Vista de la onda capturada: se pinta arrastrando, clic selecciona una zona.
    struct WaveformView final : public juce::Component
    {
        std::function<void (double, double)> onPaintRegion; // inicio, fin en segundos
        std::function<void (double)> onClickAt;             // segundos
        std::function<juce::Colour (trazo::Effect)> colourFor;

        void setSnapshot (const trazo::StereoBuffer& buffer);
        void setRegions (const std::vector<trazo::Region>& newRegions, int selectedIndex);
        void setCurrentEffect (trazo::Effect e) { currentEffect = e; }
        double duration() const { return durationSeconds; }

        void paint (juce::Graphics&) override;
        void mouseDown (const juce::MouseEvent&) override;
        void mouseDrag (const juce::MouseEvent&) override;
        void mouseUp (const juce::MouseEvent&) override;

    private:
        double xToSeconds (int x) const;
        std::vector<std::pair<float, float>> peaks; // min/max por columna
        double durationSeconds = 0.0;
        std::vector<trazo::Region> regions;
        int selected = -1;
        trazo::Effect currentEffect = trazo::Effect::Reverse;
        bool dragging = false;
        double dragStart = 0.0, dragNow = 0.0;
    };

    // Boton del que se arrastra el .wav renderizado directo a una pista del DAW.
    struct DragClipButton final : public juce::Component
    {
        std::function<void()> onDragStart;
        bool ready = false;
        void paint (juce::Graphics&) override;
        void mouseDrag (const juce::MouseEvent&) override;
    private:
        bool dragStarted = false;
    public:
        void mouseUp (const juce::MouseEvent&) override { dragStarted = false; }
    };

    void timerCallback() override;
    void refreshCapture();
    void syncRegionsToProcessor();
    void selectEffect (trazo::Effect);
    void updateSliderLabels();
    bool renderToTempFile();
    void saveWavWithChooser();
    static juce::Colour colourForEffect (trazo::Effect);

    TrazoProcessor& processor;

    juce::Label titleLabel, statusLabel, mixLabel, paramLabel, bpmLabel;
    std::array<juce::TextButton, 9> effectButtons;
    WaveformView waveform;
    juce::Slider mixSlider, paramSlider, bpmSlider;
    juce::TextButton clearCaptureButton { "Capturar de nuevo" };
    juce::TextButton clearRegionsButton { "Borrar zonas" };
    juce::TextButton renderButton { "Renderizar" };
    juce::TextButton saveButton { "Guardar WAV" };
    DragClipButton dragClip;

    trazo::Effect currentEffect = trazo::Effect::Reverse;
    std::vector<trazo::Region> regions;
    int selectedRegion = -1;
    double lastCaptureDuration = -1.0;
    bool renderDirty = true;
    juce::File renderedFile;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrazoEditor)
};
