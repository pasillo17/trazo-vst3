#include "PluginEditor.h"

namespace
{
    const juce::Colour backgroundColour { 0xff0d0d12 };
    const juce::Colour panelColour      { 0xff17171f };
    const juce::Colour textColour       { 0xfff2f2f5 };
    const juce::Colour mutedColour      { 0xff9a9aad };
    const juce::Colour accentColour     { 0xfff5c518 };

    const trazo::Effect effectOrder[9] = {
        trazo::Effect::Throw, trazo::Effect::Reverse, trazo::Effect::Stutter,
        trazo::Effect::Tape, trazo::Effect::Demon, trazo::Effect::Doubler,
        trazo::Effect::Phone, trazo::Effect::Delay, trazo::Effect::Reverb
    };
}

juce::Colour TrazoEditor::colourForEffect (trazo::Effect e)
{
    switch (e)
    {
        case trazo::Effect::Throw:   return juce::Colour (0xff22d3ee);
        case trazo::Effect::Reverse: return juce::Colour (0xff3b82f6);
        case trazo::Effect::Stutter: return juce::Colour (0xffeab308);
        case trazo::Effect::Tape:    return juce::Colour (0xffec4899);
        case trazo::Effect::Demon:   return juce::Colour (0xff9333ea);
        case trazo::Effect::Doubler: return juce::Colour (0xff22c55e);
        case trazo::Effect::Phone:   return juce::Colour (0xfff97316);
        case trazo::Effect::Delay:   return juce::Colour (0xff14b8a6);
        case trazo::Effect::Reverb:  return juce::Colour (0xffa855f7);
    }
    return juce::Colours::white;
}

// ---------------------------------------------------------------- WaveformView

void TrazoEditor::WaveformView::setSnapshot (const trazo::StereoBuffer& buffer)
{
    durationSeconds = buffer.duration();
    const int columns = 1600;
    peaks.assign ((std::size_t) columns, { 0.0f, 0.0f });
    if (buffer.length() == 0)
        return;
    const auto& data = buffer.ch[0];
    for (int x = 0; x < columns; ++x)
    {
        const std::size_t a = (std::size_t) ((double) x / columns * (double) data.size());
        const std::size_t b = std::max (a + 1, (std::size_t) ((double) (x + 1) / columns * (double) data.size()));
        float mn = 1.0f, mx = -1.0f;
        const std::size_t step = std::max<std::size_t> (1, (b - a) / 64);
        for (std::size_t i = a; i < b && i < data.size(); i += step)
        {
            mn = std::min (mn, data[i]);
            mx = std::max (mx, data[i]);
        }
        peaks[(std::size_t) x] = { mn, mx };
    }
    repaint();
}

void TrazoEditor::WaveformView::setRegions (const std::vector<trazo::Region>& newRegions,
                                            int selectedIndex)
{
    regions = newRegions;
    selected = selectedIndex;
    repaint();
}

double TrazoEditor::WaveformView::xToSeconds (int x) const
{
    if (getWidth() <= 0 || durationSeconds <= 0)
        return 0.0;
    return juce::jlimit (0.0, durationSeconds, (double) x / getWidth() * durationSeconds);
}

void TrazoEditor::WaveformView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff101018));
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (juce::Colour (0xff2b2b3a));
    g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);

    if (durationSeconds <= 0.0 || peaks.empty())
    {
        g.setColour (mutedColour);
        g.setFont (juce::FontOptions (16.0f));
        g.drawText ("Dale play a tu voz en el DAW: TRAZO la captura y aca aparece la onda",
                    getLocalBounds(), juce::Justification::centred, true);
        return;
    }

    const float w = bounds.getWidth(), h = bounds.getHeight();
    g.setColour (juce::Colour (0xff3d3d55));
    for (int x = 0; x < getWidth(); ++x)
    {
        const auto& peak = peaks[(std::size_t) juce::jlimit (0, (int) peaks.size() - 1,
                                    x * (int) peaks.size() / std::max (1, getWidth()))];
        const float y1 = (1.0f - peak.second) * h / 2.0f;
        const float y2 = (1.0f - peak.first) * h / 2.0f;
        g.fillRect ((float) x, y1, 1.0f, std::max (1.0f, y2 - y1));
    }

    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        const auto& r = regions[i];
        const float x1 = (float) (r.start / durationSeconds * w);
        const float x2 = (float) (r.end / durationSeconds * w);
        const auto colour = colourFor ? colourFor (r.effect) : juce::Colours::white;
        g.setColour (colour.withAlpha (0.33f));
        g.fillRect (x1, 0.0f, x2 - x1, h);
        g.setColour (colour);
        g.drawRect (x1, 1.0f, x2 - x1, h - 2.0f, (int) i == selected ? 3.0f : 1.5f);
        g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
        g.drawText (trazo::effectName (r.effect), (int) x1 + 5, 4, 110, 16,
                    juce::Justification::topLeft, false);
    }

    if (dragging)
    {
        const float x1 = (float) (std::min (dragStart, dragNow) / durationSeconds * w);
        const float x2 = (float) (std::max (dragStart, dragNow) / durationSeconds * w);
        const auto colour = colourFor ? colourFor (currentEffect) : juce::Colours::white;
        g.setColour (colour.withAlpha (0.27f));
        g.fillRect (x1, 0.0f, x2 - x1, h);
    }
}

void TrazoEditor::WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (durationSeconds <= 0.0)
        return;
    dragging = true;
    dragStart = dragNow = xToSeconds (e.x);
}

void TrazoEditor::WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging)
        return;
    dragNow = xToSeconds (e.x);
    repaint();
}

void TrazoEditor::WaveformView::mouseUp (const juce::MouseEvent&)
{
    if (! dragging)
        return;
    dragging = false;
    const double a = std::min (dragStart, dragNow);
    const double b = std::max (dragStart, dragNow);
    if (b - a < 0.05)
    {
        if (onClickAt) onClickAt (a);
    }
    else if (onPaintRegion)
    {
        onPaintRegion (a, b);
    }
    repaint();
}

// ---------------------------------------------------------------- DragClipButton

void TrazoEditor::DragClipButton::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (ready ? accentColour : panelColour);
    g.fillRoundedRectangle (bounds, 10.0f);
    g.setColour (ready ? juce::Colour (0xff141414) : mutedColour);
    g.setFont (juce::FontOptions (15.0f, juce::Font::bold));
    g.drawText (ready ? "Arrastrame a una pista del DAW"
                      : "Renderiza para poder arrastrar el clip",
                getLocalBounds(), juce::Justification::centred, true);
    setMouseCursor (ready ? juce::MouseCursor::DraggingHandCursor
                          : juce::MouseCursor::NormalCursor);
}

void TrazoEditor::DragClipButton::mouseDrag (const juce::MouseEvent& e)
{
    if (ready && ! dragStarted && e.getDistanceFromDragStart() > 6)
    {
        dragStarted = true;
        if (onDragStart) onDragStart();
    }
}

// ---------------------------------------------------------------- Editor

TrazoEditor::TrazoEditor (TrazoProcessor& p)
    : AudioProcessorEditor (&p), processor (p), regions (p.getRegions())
{
    setSize (960, 580);
    setWantsKeyboardFocus (true);

    titleLabel.setText ("TRAZO", juce::dontSendNotification);
    titleLabel.setFont (juce::FontOptions (34.0f, juce::Font::bold));
    titleLabel.setColour (juce::Label::textColourId, textColour);
    addAndMakeVisible (titleLabel);

    statusLabel.setColour (juce::Label::textColourId, mutedColour);
    statusLabel.setFont (juce::FontOptions (14.0f));
    addAndMakeVisible (statusLabel);

    for (std::size_t i = 0; i < effectButtons.size(); ++i)
    {
        auto& button = effectButtons[i];
        const auto effect = effectOrder[i];
        button.setButtonText (trazo::effectName (effect));
        button.setClickingTogglesState (true);
        button.setRadioGroupId (1);
        button.setColour (juce::TextButton::buttonColourId, panelColour);
        button.setColour (juce::TextButton::buttonOnColourId, colourForEffect (effect));
        button.setColour (juce::TextButton::textColourOffId, colourForEffect (effect));
        button.setColour (juce::TextButton::textColourOnId, juce::Colour (0xff141414));
        button.onClick = [this, effect] { selectEffect (effect); };
        addAndMakeVisible (button);
    }

    waveform.colourFor = [] (trazo::Effect e) { return colourForEffect (e); };
    waveform.onPaintRegion = [this] (double start, double end)
    {
        trazo::Region r;
        r.effect = currentEffect;
        r.start = start;
        r.end = end;
        r.mix = (float) mixSlider.getValue();
        r.param = (float) paramSlider.getValue();
        regions.push_back (r);
        selectedRegion = (int) regions.size() - 1;
        renderDirty = true;
        syncRegionsToProcessor();
        statusLabel.setText (juce::String (trazo::effectName (currentEffect)) + " pintado de "
                                 + juce::String (start, 2) + "s a " + juce::String (end, 2)
                                 + "s. Renderiza y arrastra el clip.",
                             juce::dontSendNotification);
    };
    waveform.onClickAt = [this] (double seconds)
    {
        selectedRegion = -1;
        for (std::size_t i = 0; i < regions.size(); ++i)
            if (seconds >= regions[i].start && seconds <= regions[i].end)
                selectedRegion = (int) i;
        if (selectedRegion >= 0)
        {
            const auto& r = regions[(std::size_t) selectedRegion];
            selectEffect (r.effect);
            mixSlider.setValue (r.mix, juce::dontSendNotification);
            paramSlider.setValue (r.param, juce::dontSendNotification);
            updateSliderLabels();
        }
        waveform.setRegions (regions, selectedRegion);
    };
    addAndMakeVisible (waveform);

    auto setupSlider = [this] (juce::Slider& slider, double min, double max, double value)
    {
        slider.setRange (min, max, 0.001);
        slider.setValue (value, juce::dontSendNotification);
        slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible (slider);
    };
    setupSlider (mixSlider, 0.0, 1.0, 0.85);
    setupSlider (paramSlider, 0.0, 1.0, 0.5);
    setupSlider (bpmSlider, 40.0, 240.0, 120.0);

    auto onSliderChange = [this]
    {
        updateSliderLabels();
        if (selectedRegion >= 0 && selectedRegion < (int) regions.size())
        {
            regions[(std::size_t) selectedRegion].mix = (float) mixSlider.getValue();
            regions[(std::size_t) selectedRegion].param = (float) paramSlider.getValue();
            renderDirty = true;
            syncRegionsToProcessor();
        }
    };
    mixSlider.onValueChange = onSliderChange;
    paramSlider.onValueChange = onSliderChange;
    bpmSlider.onValueChange = [this] { updateSliderLabels(); renderDirty = true; };

    for (auto* label : { &mixLabel, &paramLabel, &bpmLabel })
    {
        label->setColour (juce::Label::textColourId, mutedColour);
        label->setFont (juce::FontOptions (14.0f));
        addAndMakeVisible (*label);
    }

    clearCaptureButton.onClick = [this]
    {
        processor.clearCapture();
        regions.clear();
        selectedRegion = -1;
        renderDirty = true;
        lastCaptureDuration = -1.0;
        syncRegionsToProcessor();
        refreshCapture();
    };
    clearRegionsButton.onClick = [this]
    {
        regions.clear();
        selectedRegion = -1;
        renderDirty = true;
        syncRegionsToProcessor();
    };
    renderButton.onClick = [this] { renderToTempFile(); };
    saveButton.onClick = [this] { saveWavWithChooser(); };
    for (auto* button : { &clearCaptureButton, &clearRegionsButton, &renderButton, &saveButton })
    {
        button->setColour (juce::TextButton::buttonColourId, panelColour);
        button->setColour (juce::TextButton::textColourOffId, textColour);
        addAndMakeVisible (*button);
    }
    renderButton.setColour (juce::TextButton::buttonColourId, accentColour);
    renderButton.setColour (juce::TextButton::textColourOffId, juce::Colour (0xff141414));

    dragClip.onDragStart = [this]
    {
        if (renderDirty && ! renderToTempFile())
            return;
        if (renderedFile.existsAsFile())
            performExternalDragDropOfFiles ({ renderedFile.getFullPathName() }, false, &dragClip);
    };
    addAndMakeVisible (dragClip);

    selectEffect (trazo::Effect::Reverse);
    waveform.setRegions (regions, selectedRegion);
    updateSliderLabels();
    refreshCapture();
    startTimer (150);
}

void TrazoEditor::selectEffect (trazo::Effect effect)
{
    currentEffect = effect;
    waveform.setCurrentEffect (effect);
    for (std::size_t i = 0; i < effectButtons.size(); ++i)
        effectButtons[i].setToggleState (effectOrder[i] == effect, juce::dontSendNotification);
    updateSliderLabels();
}

void TrazoEditor::updateSliderLabels()
{
    mixLabel.setText ("Mix / intensidad: "
                          + juce::String (juce::roundToInt (mixSlider.getValue() * 100)) + "%",
                      juce::dontSendNotification);
    paramLabel.setText (juce::String (trazo::effectParamName (currentEffect)) + ": "
                            + juce::String (juce::roundToInt (paramSlider.getValue() * 100)) + "%",
                        juce::dontSendNotification);
    bpmLabel.setText ("BPM (DAW detecta " + juce::String (processor.getDetectedBpm(), 1)
                          + "): " + juce::String (bpmSlider.getValue(), 0),
                      juce::dontSendNotification);
}

void TrazoEditor::syncRegionsToProcessor()
{
    processor.setRegions (regions);
    waveform.setRegions (regions, selectedRegion);
    dragClip.ready = ! regions.empty();
    dragClip.repaint();
}

void TrazoEditor::refreshCapture()
{
    trazo::StereoBuffer snapshot;
    if (processor.getCaptureSnapshot (snapshot))
        waveform.setSnapshot (snapshot);
    else
        waveform.setSnapshot ({});
    waveform.setRegions (regions, selectedRegion);
}

void TrazoEditor::timerCallback()
{
    const double duration = processor.getCaptureDurationSeconds();
    if (std::abs (duration - lastCaptureDuration) > 0.05)
    {
        lastCaptureDuration = duration;
        refreshCapture();
    }
    if (processor.isTransportPlaying())
    {
        statusLabel.setText ("Capturando... " + juce::String (duration, 1) + "s a "
                                 + juce::String (processor.getDetectedBpm(), 1) + " BPM",
                             juce::dontSendNotification);
        if (! bpmSlider.isMouseButtonDown())
            bpmSlider.setValue (processor.getDetectedBpm(), juce::dontSendNotification);
        updateSliderLabels();
    }
    else if (duration > 0.0 && regions.empty())
    {
        statusLabel.setText ("Captura lista: " + juce::String (duration, 1)
                                 + "s. Elegi un efecto y pintalo sobre la onda.",
                             juce::dontSendNotification);
    }
}

bool TrazoEditor::keyPressed (const juce::KeyPress& key)
{
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        && selectedRegion >= 0 && selectedRegion < (int) regions.size())
    {
        regions.erase (regions.begin() + selectedRegion);
        selectedRegion = -1;
        renderDirty = true;
        syncRegionsToProcessor();
        return true;
    }
    return false;
}

bool TrazoEditor::renderToTempFile()
{
    trazo::StereoBuffer capture;
    if (! processor.getCaptureSnapshot (capture))
    {
        statusLabel.setText ("Todavia no hay captura: dale play a la voz en el DAW primero.",
                             juce::dontSendNotification);
        return false;
    }
    if (regions.empty())
    {
        statusLabel.setText ("Pinta al menos una zona con un efecto antes de renderizar.",
                             juce::dontSendNotification);
        return false;
    }

    const auto rendered = trazo::renderRegions (capture, regions, bpmSlider.getValue());

    juce::AudioBuffer<float> buffer (2, (int) rendered.length());
    for (int c = 0; c < 2; ++c)
        buffer.copyFrom (c, 0, rendered.ch[(std::size_t) c].data(), (int) rendered.length());

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile ("TRAZO");
    dir.createDirectory();
    renderedFile = dir.getChildFile ("trazo-voz-compas-"
                                     + juce::String (processor.getCaptureStartPpq(), 2)
                                     + ".wav");
    renderedFile.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream =
        std::make_unique<juce::FileOutputStream> (renderedFile);
    if (! static_cast<juce::FileOutputStream*> (stream.get())->openedOk())
        return false;
    auto writer = wav.createWriterFor (stream,
                                       juce::AudioFormatWriterOptions()
                                           .withSampleRate (rendered.sampleRate)
                                           .withNumChannels (2)
                                           .withBitsPerSample (16));
    if (writer == nullptr)
        return false;
    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    writer.reset();

    renderDirty = false;
    dragClip.ready = true;
    dragClip.repaint();
    statusLabel.setText ("Clip listo (" + juce::String (rendered.duration(), 1)
                             + "s). Arrastralo a una pista nueva, alineado al compas donde capturaste.",
                         juce::dontSendNotification);
    return true;
}

void TrazoEditor::saveWavWithChooser()
{
    if (renderDirty && ! renderToTempFile())
        return;
    auto chooser = std::make_shared<juce::FileChooser> (
        "Guardar clip con efectos",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory)
            .getChildFile ("trazo-voz-con-efectos.wav"),
        "*.wav");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                              | juce::FileBrowserComponent::canSelectFiles,
                          [this, chooser] (const juce::FileChooser& fc)
                          {
                              const auto target = fc.getResult();
                              if (target != juce::File() && renderedFile.existsAsFile())
                                  renderedFile.copyFileTo (target);
                          });
}

void TrazoEditor::paint (juce::Graphics& g)
{
    g.fillAll (backgroundColour);
}

void TrazoEditor::resized()
{
    auto area = getLocalBounds().reduced (18);
    auto header = area.removeFromTop (64);
    titleLabel.setBounds (header.removeFromLeft (220));
    statusLabel.setBounds (header);

    auto effectsRow = area.removeFromTop (46);
    const int buttonWidth = effectsRow.getWidth() / 9;
    for (auto& button : effectButtons)
        button.setBounds (effectsRow.removeFromLeft (buttonWidth).reduced (3, 4));

    area.removeFromTop (8);
    waveform.setBounds (area.removeFromTop (230));
    area.removeFromTop (10);

    auto slidersRow = area.removeFromTop (76);
    auto mixArea = slidersRow.removeFromLeft (slidersRow.getWidth() / 3);
    auto paramArea = slidersRow.removeFromLeft (slidersRow.getWidth() / 2);
    mixLabel.setBounds (mixArea.removeFromTop (22));
    mixSlider.setBounds (mixArea.reduced (0, 6));
    paramLabel.setBounds (paramArea.removeFromTop (22));
    paramSlider.setBounds (paramArea.reduced (0, 6));
    bpmLabel.setBounds (slidersRow.removeFromTop (22));
    bpmSlider.setBounds (slidersRow.reduced (0, 6));

    area.removeFromTop (8);
    auto bottomRow = area.removeFromTop (52);
    clearCaptureButton.setBounds (bottomRow.removeFromLeft (170).reduced (3, 4));
    clearRegionsButton.setBounds (bottomRow.removeFromLeft (140).reduced (3, 4));
    renderButton.setBounds (bottomRow.removeFromLeft (140).reduced (3, 4));
    saveButton.setBounds (bottomRow.removeFromLeft (140).reduced (3, 4));
    dragClip.setBounds (bottomRow.reduced (3, 4));
}
