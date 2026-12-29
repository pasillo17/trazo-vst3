#include "PluginEditor.h"

namespace
{
    // Paleta TRAZO V2: negro casi puro, un color propio por efecto.
    const juce::Colour bgTop      { 0xff0a0a0c };
    const juce::Colour bgBottom   { 0xff050506 };
    const juce::Colour panel      { 0xff101013 };
    const juce::Colour panelEdge  { 0xff26262c };
    const juce::Colour textMain   { 0xfff4f4f6 };
    const juce::Colour textMuted  { 0xff8e8e99 };
    const juce::Colour inkDark    { 0xff0b0b0d };

    const trazo::Effect effectOrder[9] = {
        trazo::Effect::Throw, trazo::Effect::Reverse, trazo::Effect::Stutter,
        trazo::Effect::Tape, trazo::Effect::Demon, trazo::Effect::Doubler,
        trazo::Effect::Phone, trazo::Effect::Delay, trazo::Effect::Reverb
    };

    juce::Font font (float height, bool bold = false, float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions (height, bold ? juce::Font::bold
                                                      : juce::Font::plain));
        if (kerning != 0.0f)
            f.setExtraKerningFactor (kerning);
        return f;
    }

    void stroke (juce::Graphics& g, const juce::Path& path, float width)
    {
        g.strokePath (path, juce::PathStrokeType (width,
                                                  juce::PathStrokeType::curved,
                                                  juce::PathStrokeType::rounded));
    }

    // Icono simple por efecto, dibujado con paths (sin imagenes).
    void drawEffectIcon (juce::Graphics& g, trazo::Effect effect,
                         juce::Rectangle<float> area, juce::Colour colour)
    {
        const float cx = area.getCentreX(), cy = area.getCentreY();
        const float r = std::min (area.getWidth(), area.getHeight()) * 0.5f;
        g.setColour (colour);

        switch (effect)
        {
            case trazo::Effect::Throw:
            {
                juce::Path arc;
                arc.addArc (cx - r, cy - r * 0.55f, r * 2.0f, r * 1.5f,
                            juce::MathConstants<float>::pi * 1.05f,
                            juce::MathConstants<float>::pi * 1.95f, true);
                stroke (g, arc, 2.4f);
                juce::Path head;
                head.addTriangle ({ cx + r * 0.92f, cy - r * 0.62f },
                                  { cx + r * 0.55f, cy - r * 0.78f },
                                  { cx + r * 0.78f, cy - r * 0.28f });
                g.fillPath (head);
                g.fillEllipse (cx - r - 2.0f, cy - r * 0.35f, 4.0f, 4.0f);
                break;
            }
            case trazo::Effect::Reverse:
            {
                for (int dir = 0; dir < 2; ++dir)
                {
                    const float y = cy + (dir == 0 ? -r * 0.42f : r * 0.42f);
                    const float x1 = cx - r * 0.85f, x2 = cx + r * 0.85f;
                    juce::Path line;
                    line.startNewSubPath (x1, y);
                    line.lineTo (x2, y);
                    stroke (g, line, 2.4f);
                    juce::Path head;
                    if (dir == 0)
                        head.addTriangle ({ x2 + 2.0f, y }, { x2 - r * 0.38f, y - r * 0.30f },
                                          { x2 - r * 0.38f, y + r * 0.30f });
                    else
                        head.addTriangle ({ x1 - 2.0f, y }, { x1 + r * 0.38f, y - r * 0.30f },
                                          { x1 + r * 0.38f, y + r * 0.30f });
                    g.fillPath (head);
                }
                break;
            }
            case trazo::Effect::Stutter:
            {
                const float heights[5] = { 1.0f, 0.55f, 1.0f, 0.55f, 1.0f };
                for (int i = 0; i < 5; ++i)
                {
                    const float x = cx - r * 0.85f + (float) i * r * 0.425f;
                    const float h = r * 1.5f * heights[i];
                    g.fillRoundedRectangle (x - 2.0f, cy - h * 0.5f, 4.0f, h, 2.0f);
                }
                break;
            }
            case trazo::Effect::Tape:
            {
                juce::Path curve;
                curve.startNewSubPath (cx - r * 0.9f, cy - r * 0.75f);
                curve.cubicTo (cx - r * 0.1f, cy - r * 0.7f,
                               cx + r * 0.2f, cy + r * 0.55f,
                               cx + r * 0.9f, cy + r * 0.62f);
                stroke (g, curve, 2.4f);
                g.fillEllipse (cx - r * 0.9f - 2.5f, cy - r * 0.75f - 2.5f, 5.0f, 5.0f);
                juce::Path base;
                base.startNewSubPath (cx - r * 0.9f, cy + r * 0.85f);
                base.lineTo (cx + r * 0.9f, cy + r * 0.85f);
                g.setColour (colour.withAlpha (0.45f));
                stroke (g, base, 1.6f);
                break;
            }
            case trazo::Effect::Demon:
            {
                juce::Path horns;
                horns.startNewSubPath (cx - r * 0.72f, cy - r * 0.25f);
                horns.quadraticTo (cx - r * 0.95f, cy - r * 0.95f, cx - r * 0.35f, cy - r * 0.72f);
                horns.startNewSubPath (cx + r * 0.72f, cy - r * 0.25f);
                horns.quadraticTo (cx + r * 0.95f, cy - r * 0.95f, cx + r * 0.35f, cy - r * 0.72f);
                stroke (g, horns, 2.6f);
                juce::Path face;
                face.addTriangle ({ cx - r * 0.68f, cy - r * 0.35f },
                                  { cx + r * 0.68f, cy - r * 0.35f },
                                  { cx, cy + r * 0.85f });
                stroke (g, face, 2.4f);
                g.fillEllipse (cx - r * 0.34f - 2.0f, cy - r * 0.08f, 4.0f, 4.0f);
                g.fillEllipse (cx + r * 0.34f - 2.0f, cy - r * 0.08f, 4.0f, 4.0f);
                break;
            }
            case trazo::Effect::Doubler:
            {
                g.drawEllipse (cx - r * 0.95f, cy - r * 0.62f, r * 1.24f, r * 1.24f, 2.4f);
                g.setColour (colour.withAlpha (0.65f));
                g.drawEllipse (cx - r * 0.29f, cy - r * 0.62f, r * 1.24f, r * 1.24f, 2.4f);
                break;
            }
            case trazo::Effect::Phone:
            {
                auto body = juce::Rectangle<float> (cx - r * 0.48f, cy - r * 0.9f,
                                                    r * 0.96f, r * 1.8f);
                g.drawRoundedRectangle (body, r * 0.22f, 2.4f);
                juce::Path speaker;
                speaker.startNewSubPath (cx - r * 0.22f, cy - r * 0.62f);
                speaker.lineTo (cx + r * 0.22f, cy - r * 0.62f);
                stroke (g, speaker, 2.4f);
                g.fillEllipse (cx - 2.0f, cy + r * 0.58f, 4.0f, 4.0f);
                break;
            }
            case trazo::Effect::Delay:
            {
                const float sizes[4] = { 7.0f, 5.5f, 4.0f, 2.8f };
                for (int i = 0; i < 4; ++i)
                {
                    const float x = cx - r * 0.85f + (float) i * r * 0.57f;
                    g.setColour (colour.withAlpha (1.0f - 0.22f * (float) i));
                    g.fillEllipse (x - sizes[i] * 0.5f, cy - sizes[i] * 0.5f,
                                   sizes[i], sizes[i]);
                }
                break;
            }
            case trazo::Effect::Reverb:
            {
                g.fillEllipse (cx - r * 0.85f - 2.5f, cy - 2.5f, 5.0f, 5.0f);
                for (int i = 0; i < 3; ++i)
                {
                    const float rr = r * (0.45f + 0.32f * (float) i);
                    juce::Path arc;
                    arc.addArc (cx - r * 0.85f - rr, cy - rr, rr * 2.0f, rr * 2.0f,
                                -juce::MathConstants<float>::pi * 0.38f,
                                juce::MathConstants<float>::pi * 0.38f, true);
                    g.setColour (colour.withAlpha (1.0f - 0.28f * (float) i));
                    stroke (g, arc, 2.4f);
                }
                break;
            }
        }
    }

    void drawScrew (juce::Graphics& g, float cx, float cy)
    {
        g.setColour (juce::Colour (0xff1c1c21));
        g.fillEllipse (cx - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colour (0xff3a3a44));
        g.drawEllipse (cx - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.0f);
        juce::Path slot;
        slot.startNewSubPath (cx - 3.6f, cy + 2.2f);
        slot.lineTo (cx + 3.6f, cy - 2.2f);
        g.setColour (juce::Colour (0xff0a0a0c));
        stroke (g, slot, 1.8f);
        g.setColour (juce::Colours::white.withAlpha (0.10f));
        g.fillEllipse (cx - 3.5f, cy - 4.5f, 3.0f, 2.0f);
    }
}

juce::Colour TrazoEditor::colourForEffect (trazo::Effect e)
{
    switch (e)
    {
        case trazo::Effect::Throw:   return juce::Colour (0xffff4d8d); // rosa
        case trazo::Effect::Reverse: return juce::Colour (0xff8b5cf6); // violeta
        case trazo::Effect::Stutter: return juce::Colour (0xff22d3ee); // cian
        case trazo::Effect::Tape:    return juce::Colour (0xfff59e0b); // ambar
        case trazo::Effect::Demon:   return juce::Colour (0xffef4444); // rojo
        case trazo::Effect::Doubler: return juce::Colour (0xff34d399); // verde
        case trazo::Effect::Phone:   return juce::Colour (0xfffacc15); // amarillo
        case trazo::Effect::Delay:   return juce::Colour (0xff3b82f6); // azul
        case trazo::Effect::Reverb:  return juce::Colour (0xffe879f9); // magenta
    }
    return juce::Colours::white;
}

// ------------------------------------------------------------ LookAndFeel

void TrazoEditor::TrazoLookAndFeel::drawRotarySlider (
    juce::Graphics& g, int x, int y, int width, int height,
    float sliderPosProportional, float rotaryStartAngle,
    float rotaryEndAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y,
                                          (float) width, (float) height).reduced (4.0f);
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    auto knob = juce::Rectangle<float> (diameter, diameter)
                    .withCentre (bounds.getCentre());
    const auto centre = knob.getCentre();
    const float radius = diameter * 0.5f;
    const auto colour = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float angle = rotaryStartAngle
                        + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    // Arco de recorrido + arco de valor con glow.
    auto arcPath = [&] (float from, float to)
    {
        juce::Path p;
        const float arcR = radius + 3.0f;
        p.addArc (centre.x - arcR, centre.y - arcR, arcR * 2.0f, arcR * 2.0f,
                  from, to, true);
        return p;
    };
    g.setColour (juce::Colour (0xff26262e));
    stroke (g, arcPath (rotaryStartAngle, rotaryEndAngle), 3.0f);
    if (sliderPosProportional > 0.001f)
    {
        g.setColour (colour.withAlpha (0.30f));
        stroke (g, arcPath (rotaryStartAngle, angle), 7.0f);
        g.setColour (colour);
        stroke (g, arcPath (rotaryStartAngle, angle), 3.0f);
    }

    // Sombra, cuerpo metalico oscuro y borde.
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (knob.translated (0.0f, 3.0f));
    juce::ColourGradient body (juce::Colour (0xff33333b), centre.x, knob.getY(),
                               juce::Colour (0xff101014), centre.x, knob.getBottom(),
                               false);
    g.setGradientFill (body);
    g.fillEllipse (knob);
    g.setColour (juce::Colour (0xff45454f));
    g.drawEllipse (knob.reduced (0.5f), 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillEllipse (knob.reduced (radius * 0.42f).translated (0.0f, -radius * 0.28f));

    // Indicador.
    const juce::Point<float> tip (centre.x + std::sin (angle) * radius * 0.78f,
                                  centre.y - std::cos (angle) * radius * 0.78f);
    const juce::Point<float> base (centre.x + std::sin (angle) * radius * 0.34f,
                                   centre.y - std::cos (angle) * radius * 0.34f);
    juce::Path indicator;
    indicator.startNewSubPath (base);
    indicator.lineTo (tip);
    g.setColour (textMain);
    stroke (g, indicator, 3.0f);
    g.setColour (colour);
    g.fillEllipse (tip.x - 2.5f, tip.y - 2.5f, 5.0f, 5.0f);
}

void TrazoEditor::TrazoLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour&,
    bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? juce::Colour (0xff1e1e26)
                      : highlighted ? juce::Colour (0xff191920)
                                    : juce::Colour (0xff131318));
    g.fillRoundedRectangle (bounds, 9.0f);
    g.setColour (highlighted ? juce::Colour (0xff3d3d4a)
                             : juce::Colour (0xff2a2a33));
    g.drawRoundedRectangle (bounds, 9.0f, 1.0f);
}

void TrazoEditor::TrazoLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool highlighted, bool)
{
    g.setColour (highlighted ? textMain : juce::Colour (0xffc9c9d4));
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawText (button.getButtonText(), button.getLocalBounds(),
                juce::Justification::centred, true);
}

juce::Font TrazoEditor::TrazoLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return font (13.0f, true, 0.04f);
}

// ------------------------------------------------------------ EffectCard

void TrazoEditor::EffectCard::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (3.0f);
    const float corner = 13.0f;

    if (selected)
    {
        g.setColour (colour.withAlpha (0.32f));
        g.fillRoundedRectangle (bounds.expanded (3.0f), corner + 3.0f);
        juce::ColourGradient fill (colour.brighter (0.25f), bounds.getX(), bounds.getY(),
                                   colour.darker (0.12f), bounds.getX(), bounds.getBottom(),
                                   false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, corner);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.0f);
    }
    else
    {
        g.setColour (isMouseOver() ? juce::Colour (0xff16161c)
                                   : juce::Colour (0xff101014));
        g.fillRoundedRectangle (bounds, corner);
        g.setColour (colour.withAlpha (isMouseOver() ? 0.85f : 0.45f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.2f);
    }

    const auto ink = selected ? inkDark : colour;
    auto iconArea = bounds.withTrimmedBottom (26.0f).reduced (10.0f, 6.0f);
    drawEffectIcon (g, effect, iconArea, ink);

    g.setColour (ink);
    g.setFont (font (11.5f, true, 0.10f));
    g.drawText (trazo::effectName (effect),
                bounds.withTop (bounds.getBottom() - 26.0f).toNearestInt(),
                juce::Justification::centred, false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void TrazoEditor::EffectCard::mouseDown (const juce::MouseEvent&)
{
    if (onSelect)
        onSelect (effect);
}

// ------------------------------------------------------------ WaveformView

void TrazoEditor::WaveformView::setSnapshot (const trazo::StereoBuffer& buffer,
                                             double newBpm, double newStartPpq,
                                             int newTimeSigNumerator)
{
    durationSeconds = buffer.duration();
    bpm = newBpm;
    startPpq = newStartPpq;
    timeSigNumerator = juce::jmax (1, newTimeSigNumerator);
    const int columns = 1600;
    peaks.assign ((std::size_t) columns, 0.0f);
    if (buffer.length() == 0)
    {
        repaint();
        return;
    }
    for (int x = 0; x < columns; ++x)
    {
        const std::size_t a = (std::size_t) ((double) x / columns * (double) buffer.length());
        const std::size_t b = std::max (a + 1, (std::size_t) ((double) (x + 1) / columns
                                                              * (double) buffer.length()));
        float peak = 0.0f;
        const std::size_t step = std::max<std::size_t> (1, (b - a) / 64);
        for (std::size_t i = a; i < b && i < buffer.length(); i += step)
            peak = std::max (peak, std::max (std::abs (buffer.ch[0][i]),
                                             std::abs (buffer.ch[1][i])));
        peaks[(std::size_t) x] = std::min (1.0f, peak);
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

void TrazoEditor::WaveformView::setPlayhead (double offsetSeconds)
{
    if (std::abs (offsetSeconds - playheadSeconds) > 0.005)
    {
        playheadSeconds = offsetSeconds;
        repaint();
    }
}

juce::Rectangle<float> TrazoEditor::WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (2.0f).withTrimmedTop (20.0f);
}

float TrazoEditor::WaveformView::secondsToX (double seconds) const
{
    const auto area = waveArea();
    if (durationSeconds <= 0.0)
        return area.getX();
    return area.getX() + (float) (seconds / durationSeconds) * area.getWidth();
}

double TrazoEditor::WaveformView::xToSeconds (int x) const
{
    const auto area = waveArea();
    if (area.getWidth() <= 0.0f || durationSeconds <= 0.0)
        return 0.0;
    return juce::jlimit (0.0, durationSeconds,
                         (double) (x - area.getX()) / area.getWidth() * durationSeconds);
}

void TrazoEditor::WaveformView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg (juce::Colour (0xff0d0d11), bounds.getX(), bounds.getY(),
                             juce::Colour (0xff070709), bounds.getX(), bounds.getBottom(),
                             false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds, 14.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 14.0f, 1.0f);

    const auto area = waveArea();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.46f;

    if (durationSeconds <= 0.0 || peaks.empty())
    {
        g.setColour (textMuted);
        g.setFont (font (16.0f, true, 0.06f));
        g.drawText ("DALE PLAY A TU VOZ EN EL DAW",
                    getLocalBounds().withTrimmedBottom (28),
                    juce::Justification::centredBottom, true);
        g.setFont (font (13.5f));
        g.drawText ("TRAZO captura la pasada y aca aparece la onda para pintar",
                    getLocalBounds().withTrimmedTop (28),
                    juce::Justification::centredTop, true);
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (juce::MouseCursor::CrosshairCursor);

    // Regla de compases (o segundos si no hay BPM) + grilla suave.
    g.saveState();
    g.reduceClipRegion (bounds.toNearestInt());
    if (bpm > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const int firstBeat = (int) std::ceil (startPpq - 0.0001);
        const int lastBeat = (int) std::floor (startPpq + durationSeconds / beatSec);
        for (int beat = firstBeat; beat <= lastBeat; ++beat)
        {
            const double t = ((double) beat - startPpq) * beatSec;
            const float x = secondsToX (t);
            const bool isBar = ((beat % timeSigNumerator) + timeSigNumerator)
                                   % timeSigNumerator == 0;
            g.setColour (juce::Colours::white.withAlpha (isBar ? 0.14f : 0.05f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            if (isBar)
            {
                g.setColour (textMuted.withAlpha (0.85f));
                g.setFont (font (10.0f, true, 0.08f));
                g.drawText (juce::String (beat / timeSigNumerator + 1),
                            (int) x + 4, 3, 40, 14,
                            juce::Justification::topLeft, false);
            }
        }
    }
    else
    {
        const double step = durationSeconds > 40.0 ? 10.0
                            : durationSeconds > 16.0 ? 5.0
                            : durationSeconds > 8.0 ? 2.0 : 1.0;
        for (double t = 0.0; t <= durationSeconds; t += step)
        {
            const float x = secondsToX (t);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            g.setColour (textMuted.withAlpha (0.85f));
            g.setFont (font (10.0f, true));
            g.drawText (juce::String (t, 0) + "s", (int) x + 4, 3, 40, 14,
                        juce::Justification::topLeft, false);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (area.getX(), midY, area.getWidth(), 1.0f);

    // Zonas pintadas: franjas translucidas del color del efecto.
    auto drawRegion = [&] (double start, double end, juce::Colour colour,
                           bool isSelected, const juce::String& name)
    {
        const float x1 = secondsToX (start);
        const float x2 = secondsToX (end);
        auto rect = juce::Rectangle<float> (x1, area.getY() + 2.0f,
                                            std::max (3.0f, x2 - x1),
                                            area.getHeight() - 4.0f);
        g.setColour (colour.withAlpha (isSelected ? 0.34f : 0.24f));
        g.fillRoundedRectangle (rect, 8.0f);
        g.setColour (colour.withAlpha (isSelected ? 1.0f : 0.75f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 8.0f, isSelected ? 2.0f : 1.2f);
        if (name.isNotEmpty() && rect.getWidth() > 58.0f)
        {
            const auto labelFont = font (10.0f, true, 0.08f);
            const float labelW = juce::GlyphArrangement::getStringWidth (labelFont, name) + 14.0f;
            auto chip = juce::Rectangle<float> (rect.getX() + 5.0f, rect.getY() + 5.0f,
                                                labelW, 17.0f);
            g.setColour (colour);
            g.fillRoundedRectangle (chip, 5.0f);
            g.setColour (inkDark);
            g.setFont (labelFont);
            g.drawText (name, chip.toNearestInt(), juce::Justification::centred, false);
        }
    };
    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        const auto& r = regions[i];
        drawRegion (r.start, r.end,
                    colourFor ? colourFor (r.effect) : juce::Colours::white,
                    (int) i == selected, trazo::effectName (r.effect));
    }
    if (dragging)
    {
        drawRegion (std::min (dragStart, dragNow), std::max (dragStart, dragNow),
                    colourFor ? colourFor (currentEffect) : juce::Colours::white,
                    true, trazo::effectName (currentEffect));
    }

    // Onda suave y rellena: envolvente simetrica blanco/lila palido.
    juce::Path wave;
    const int steps = std::max (2, (int) area.getWidth() / 2);
    for (int s = 0; s <= steps; ++s)
    {
        const float x = area.getX() + area.getWidth() * (float) s / (float) steps;
        const int peakIndex = juce::jlimit (0, (int) peaks.size() - 1,
                                            s * (int) peaks.size() / steps);
        const float amp = std::max (0.012f, peaks[(std::size_t) peakIndex]);
        const float y = midY - amp * halfH;
        if (s == 0) wave.startNewSubPath (x, y);
        else        wave.lineTo (x, y);
    }
    for (int s = steps; s >= 0; --s)
    {
        const float x = area.getX() + area.getWidth() * (float) s / (float) steps;
        const int peakIndex = juce::jlimit (0, (int) peaks.size() - 1,
                                            s * (int) peaks.size() / steps);
        const float amp = std::max (0.012f, peaks[(std::size_t) peakIndex]);
        wave.lineTo (x, midY + amp * halfH);
    }
    wave.closeSubPath();
    juce::ColourGradient waveFill (juce::Colour (0xfff5f3ff).withAlpha (0.92f),
                                   area.getX(), area.getY(),
                                   juce::Colour (0xffa78bfa).withAlpha (0.38f),
                                   area.getX(), area.getBottom(), false);
    g.setGradientFill (waveFill);
    g.fillPath (wave);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    stroke (g, wave, 1.0f);

    // Playhead sincronizado con el DAW.
    if (playheadSeconds >= 0.0 && playheadSeconds <= durationSeconds)
    {
        const float x = secondsToX (playheadSeconds);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.fillRect (x - 2.5f, area.getY(), 5.0f, area.getHeight());
        g.setColour (juce::Colours::white);
        g.fillRect (x - 0.75f, area.getY(), 1.5f, area.getHeight());
        juce::Path marker;
        marker.addTriangle ({ x - 5.0f, 2.0f }, { x + 5.0f, 2.0f }, { x, 10.0f });
        g.fillPath (marker);
    }
    g.restoreState();
}

void TrazoEditor::WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (durationSeconds <= 0.0)
        return;
    dragging = true;
    dragStart = dragNow = xToSeconds (e.x);
    repaint();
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

// ------------------------------------------------------------ DragClipButton

void TrazoEditor::DragClipButton::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    if (ready)
    {
        juce::ColourGradient fill (juce::Colour (0xff23232b), bounds.getX(), bounds.getY(),
                                   juce::Colour (0xff141419), bounds.getX(), bounds.getBottom(),
                                   false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, 9.0f);
        g.setColour (isMouseOver() ? juce::Colour (0xff8b5cf6)
                                   : juce::Colour (0xff4c3a75));
        g.drawRoundedRectangle (bounds, 9.0f, 1.2f);
        g.setColour (textMain);
    }
    else
    {
        g.setColour (juce::Colour (0xff111116));
        g.fillRoundedRectangle (bounds, 9.0f);
        g.setColour (juce::Colour (0xff26262e));
        g.drawRoundedRectangle (bounds, 9.0f, 1.0f);
        g.setColour (textMuted);
    }
    g.setFont (font (13.0f, true, 0.04f));
    g.drawText ("Exportar clip", getLocalBounds().withTrimmedBottom (14),
                juce::Justification::centredBottom, true);
    g.setFont (font (10.5f));
    g.setColour (ready ? textMuted : textMuted.withAlpha (0.7f));
    g.drawText (ready ? "arrastrame a una pista" : "pinta una zona primero",
                getLocalBounds().withTrimmedTop (16),
                juce::Justification::centredTop, true);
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

// ------------------------------------------------------------ Editor

TrazoEditor::TrazoEditor (TrazoProcessor& p)
    : AudioProcessorEditor (&p), processor (p), regions (p.getRegions())
{
    setLookAndFeel (&lookAndFeel);
    setSize (1040, 640);
    setResizeLimits (880, 560, 1440, 920);
    setResizable (true, true);
    setWantsKeyboardFocus (true);

    // Grano muy leve, pre-renderizado una sola vez.
    grainImage = juce::Image (juce::Image::ARGB, 256, 256, true);
    {
        juce::Image::BitmapData pixels (grainImage, juce::Image::BitmapData::writeOnly);
        juce::Random rng (20261228);
        for (int y = 0; y < 256; ++y)
            for (int x = 0; x < 256; ++x)
            {
                const auto alpha = (juce::uint8) rng.nextInt (14);
                pixels.setPixelColour (x, y, juce::Colour ((juce::uint8) 255,
                                                           (juce::uint8) 255,
                                                           (juce::uint8) 255, alpha));
            }
    }

    for (std::size_t i = 0; i < effectCards.size(); ++i)
    {
        auto& card = effectCards[i];
        card.effect = effectOrder[i];
        card.colour = colourForEffect (effectOrder[i]);
        card.onSelect = [this] (trazo::Effect e) { selectEffect (e); };
        addAndMakeVisible (card);
    }

    waveform.colourFor = [] (trazo::Effect e) { return colourForEffect (e); };
    waveform.onPaintRegion = [this] (double start, double end)
    {
        trazo::Region r;
        r.effect = currentEffect;
        r.start = start;
        r.end = end;
        r.mix = (float) mixKnob.getValue();
        r.param = (float) paramKnob.getValue();
        regions.push_back (r);
        selectedRegion = (int) regions.size() - 1;
        renderDirty = true;
        syncRegionsToProcessor(); // dispara el re-render en fondo
        updateStatus();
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
            mixKnob.setValue (r.mix, juce::dontSendNotification);
            paramKnob.setValue (r.param, juce::dontSendNotification);
            updateKnobLabels();
        }
        waveform.setRegions (regions, selectedRegion);
    };
    addAndMakeVisible (waveform);

    auto setupKnob = [this] (juce::Slider& knob, double value)
    {
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setRange (0.0, 1.0, 0.001);
        knob.setValue (value, juce::dontSendNotification);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setDoubleClickReturnValue (true, value);
        knob.setMouseDragSensitivity (180);
        addAndMakeVisible (knob);
    };
    setupKnob (mixKnob, 0.85);
    setupKnob (paramKnob, 0.5);

    auto onKnobChange = [this]
    {
        updateKnobLabels();
        if (selectedRegion >= 0 && selectedRegion < (int) regions.size())
        {
            regions[(std::size_t) selectedRegion].mix = (float) mixKnob.getValue();
            regions[(std::size_t) selectedRegion].param = (float) paramKnob.getValue();
            renderDirty = true;
            syncRegionsToProcessor(); // debounce en el procesador
        }
    };
    mixKnob.onValueChange = onKnobChange;
    paramKnob.onValueChange = onKnobChange;

    for (auto* label : { &mixLabel, &paramLabel })
    {
        label->setColour (juce::Label::textColourId, textMuted);
        label->setFont (font (12.5f, true, 0.05f));
        label->setJustificationType (juce::Justification::centred);
        addAndMakeVisible (*label);
    }
    effectTitleLabel.setColour (juce::Label::textColourId, textMain);
    effectTitleLabel.setFont (font (15.0f, true, 0.14f));
    effectTitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (effectTitleLabel);
    hintLabel.setText ("Pinta arrastrando sobre la onda. Clic en una zona "
                       "la selecciona; Supr la borra. Doble clic en un knob "
                       "lo vuelve a su valor inicial.",
                       juce::dontSendNotification);
    hintLabel.setColour (juce::Label::textColourId, textMuted);
    hintLabel.setFont (font (11.5f));
    hintLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (hintLabel);

    clearCaptureButton.onClick = [this]
    {
        processor.clearCapture();
        regions.clear();
        selectedRegion = -1;
        renderDirty = true;
        lastCaptureDuration = -1.0;
        syncRegionsToProcessor();
        refreshCapture();
        updateStatus();
    };
    clearRegionsButton.onClick = [this]
    {
        regions.clear();
        selectedRegion = -1;
        renderDirty = true;
        syncRegionsToProcessor();
        updateStatus();
    };
    saveButton.onClick = [this] { saveWavWithChooser(); };
    for (auto* button : { &clearCaptureButton, &clearRegionsButton, &saveButton })
        addAndMakeVisible (*button);

    dragClip.onDragStart = [this]
    {
        if (renderDirty && ! renderToTempFile())
            return;
        if (renderedFile.existsAsFile())
            performExternalDragDropOfFiles ({ renderedFile.getFullPathName() },
                                            false, &dragClip);
    };
    addAndMakeVisible (dragClip);

    selectEffect (trazo::Effect::Reverse);
    waveform.setRegions (regions, selectedRegion);
    updateKnobLabels();
    refreshCapture();
    updateStatus();
    startTimer (33);
}

TrazoEditor::~TrazoEditor()
{
    setLookAndFeel (nullptr);
}

void TrazoEditor::selectEffect (trazo::Effect effect)
{
    currentEffect = effect;
    waveform.setCurrentEffect (effect);
    for (auto& card : effectCards)
    {
        card.selected = card.effect == effect;
        card.repaint();
    }
    const auto colour = colourForEffect (effect);
    mixKnob.setColour (juce::Slider::rotarySliderFillColourId, colour);
    paramKnob.setColour (juce::Slider::rotarySliderFillColourId, colour);
    mixKnob.repaint();
    paramKnob.repaint();
    effectTitleLabel.setText (trazo::effectName (effect),
                              juce::dontSendNotification);
    effectTitleLabel.setColour (juce::Label::textColourId, colour);
    updateKnobLabels();
}

void TrazoEditor::updateKnobLabels()
{
    mixLabel.setText ("MIX  " + juce::String (juce::roundToInt (mixKnob.getValue() * 100)) + "%",
                      juce::dontSendNotification);
    paramLabel.setText (juce::String (trazo::effectParamName (currentEffect)).toUpperCase()
                            + "  "
                            + juce::String (juce::roundToInt (paramKnob.getValue() * 100)) + "%",
                        juce::dontSendNotification);
}

void TrazoEditor::syncRegionsToProcessor()
{
    processor.setRegions (regions);
    waveform.setRegions (regions, selectedRegion);
    dragClip.ready = ! regions.empty() && processor.hasCapture();
    dragClip.repaint();
}

void TrazoEditor::refreshCapture()
{
    trazo::StereoBuffer snapshot;
    const double bpm = processor.getCaptureBpm() > 0.0 ? processor.getCaptureBpm()
                                                       : processor.getDetectedBpm();
    if (processor.getCaptureSnapshot (snapshot))
        waveform.setSnapshot (snapshot, bpm, processor.getCaptureStartPpq(),
                              processor.getTimeSignatureNumerator());
    else
        waveform.setSnapshot ({}, bpm, processor.getCaptureStartPpq(),
                              processor.getTimeSignatureNumerator());
    waveform.setRegions (regions, selectedRegion);
    dragClip.ready = ! regions.empty() && processor.hasCapture();
    dragClip.repaint();
}

void TrazoEditor::updateStatus()
{
    juce::String text;
    juce::Colour colour;
    const bool playing = processor.isTransportPlaying();
    const bool armed = processor.isCaptureArmed();
    const double duration = processor.getCaptureDurationSeconds();

    if (playing && armed)
    {
        text = "Capturando... " + juce::String (duration, 1)
               + "s - para el transporte o pinta una zona";
        colour = juce::Colour (0xfff59e0b);
    }
    else if (! processor.hasCapture())
    {
        text = "Dale play a tu voz: TRAZO captura la pasada";
        colour = textMuted;
    }
    else if (regions.empty())
    {
        text = "Pinta sobre la onda: el efecto suena puesto en la pista";
        colour = juce::Colour (0xff22d3ee);
    }
    else if (processor.isRenderPending() && ! processor.isRenderReady())
    {
        text = "Aplicando efecto...";
        colour = juce::Colour (0xff8b5cf6);
    }
    else if (playing && processor.isWetActive())
    {
        text = "Efecto activo en la pista";
        colour = juce::Colour (0xff34d399);
    }
    else if (playing)
    {
        text = "Fuera de la zona capturada: suena original";
        colour = juce::Colour (0xfff97316);
    }
    else
    {
        text = "Listo: dale play desde el mismo compas y suena con efecto";
        colour = juce::Colour (0xff34d399);
    }

    if (text != statusText || colour != statusColour)
    {
        statusText = text;
        statusColour = colour;
        repaint (headerBounds);
    }
}

void TrazoEditor::timerCallback()
{
    const double duration = processor.getCaptureDurationSeconds();
    if (std::abs (duration - lastCaptureDuration) > 0.05)
    {
        lastCaptureDuration = duration;
        refreshCapture();
    }
    waveform.setPlayhead (processor.getPlayheadOffsetSeconds());
    updateStatus();
    // BPM detectado en el header: repintar solo si cambio el texto.
    const auto bpmText = juce::String (processor.getDetectedBpm(), 1);
    if (bpmText != lastBpmText)
    {
        lastBpmText = bpmText;
        repaint (headerBounds);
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
        updateStatus();
        return true;
    }
    return false;
}

bool TrazoEditor::renderToTempFile()
{
    trazo::StereoBuffer capture;
    if (! processor.getCaptureSnapshot (capture) || regions.empty())
        return false;

    const double bpm = processor.getCaptureBpm() > 0.0 ? processor.getCaptureBpm()
                                                       : processor.getDetectedBpm();
    const auto rendered = trazo::renderRegions (capture, regions, bpm);

    juce::AudioBuffer<float> buffer (2, (int) rendered.length());
    for (int c = 0; c < 2; ++c)
        buffer.copyFrom (c, 0, rendered.ch[(std::size_t) c].data(),
                         (int) rendered.length());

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
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg (bgTop, bounds.getX(), bounds.getY(),
                             bgBottom, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();
    if (grainImage.isValid())
    {
        g.setTiledImageFill (grainImage, 0, 0, 0.5f);
        g.fillRect (bounds);
    }
    g.setColour (panelEdge);
    g.drawRect (bounds.reduced (0.5f), 1.0f);

    // Panel inferior.
    auto panelBounds = bottomPanelBounds.toFloat();
    juce::ColourGradient panelFill (juce::Colour (0xff121218), panelBounds.getX(),
                                    panelBounds.getY(), juce::Colour (0xff0b0b0f),
                                    panelBounds.getX(), panelBounds.getBottom(), false);
    g.setGradientFill (panelFill);
    g.fillRoundedRectangle (panelBounds, 14.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (panelBounds.reduced (0.5f), 14.0f, 1.0f);

    // Tornillos en las esquinas.
    drawScrew (g, 16.0f, 16.0f);
    drawScrew (g, bounds.getWidth() - 16.0f, 16.0f);
    drawScrew (g, 16.0f, bounds.getHeight() - 16.0f);
    drawScrew (g, bounds.getWidth() - 16.0f, bounds.getHeight() - 16.0f);

    // Logo TRAZO con pincelada de colores.
    const float logoX = 34.0f;
    g.setColour (textMain);
    g.setFont (font (30.0f, true, 0.16f));
    g.drawText ("TRAZO", (int) logoX, 14, 190, 36,
                juce::Justification::topLeft, false);
    juce::Path brush;
    brush.startNewSubPath (logoX + 2.0f, 52.0f);
    brush.cubicTo (logoX + 55.0f, 46.0f, logoX + 110.0f, 58.0f,
                   logoX + 158.0f, 49.0f);
    brush.cubicTo (logoX + 110.0f, 55.0f, logoX + 55.0f, 52.0f,
                   logoX + 2.0f, 56.0f);
    brush.closeSubPath();
    juce::ColourGradient brushFill (colourForEffect (trazo::Effect::Throw),
                                    logoX, 50.0f,
                                    colourForEffect (trazo::Effect::Stutter),
                                    logoX + 160.0f, 50.0f, false);
    brushFill.addColour (0.5, colourForEffect (trazo::Effect::Reverse));
    g.setGradientFill (brushFill);
    g.fillPath (brush);
    g.setColour (textMuted);
    g.setFont (font (9.5f, true, 0.30f));
    g.drawText ("PINTA EFECTOS DE VOZ", (int) logoX + 2, 60, 220, 14,
                juce::Justification::topLeft, false);

    // Pildora de estado, centrada.
    if (statusText.isNotEmpty())
    {
        const auto statusFont = font (13.0f, true, 0.03f);
        const float pillW = juce::GlyphArrangement::getStringWidth (statusFont, statusText) + 48.0f;
        auto pill = juce::Rectangle<float> (pillW, 32.0f)
                        .withCentre ({ bounds.getCentreX(), 40.0f });
        g.setColour (statusColour.withAlpha (0.12f));
        g.fillRoundedRectangle (pill, 16.0f);
        g.setColour (statusColour.withAlpha (0.65f));
        g.drawRoundedRectangle (pill.reduced (0.5f), 16.0f, 1.0f);
        g.setColour (statusColour);
        g.fillEllipse (pill.getX() + 14.0f, pill.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setColour (textMain);
        g.setFont (statusFont);
        g.drawText (statusText,
                    pill.withTrimmedLeft (28.0f).withTrimmedRight (8.0f).toNearestInt(),
                    juce::Justification::centredLeft, true);
    }

    // BPM detectado, a la derecha.
    g.setColour (textMuted);
    g.setFont (font (10.0f, true, 0.22f));
    g.drawText ("BPM DEL DAW", (int) bounds.getWidth() - 174, 20, 140, 14,
                juce::Justification::topRight, false);
    g.setColour (textMain);
    g.setFont (font (22.0f, true, 0.04f));
    g.drawText (juce::String (processor.getDetectedBpm(), 1),
                (int) bounds.getWidth() - 174, 34, 140, 28,
                juce::Justification::topRight, false);
}

void TrazoEditor::resized()
{
    auto area = getLocalBounds().reduced (22, 16);
    headerBounds = area.removeFromTop (66);
    area.removeFromTop (8);

    auto cardsRow = area.removeFromTop (96);
    const int cardWidth = cardsRow.getWidth() / 9;
    for (auto& card : effectCards)
        card.setBounds (cardsRow.removeFromLeft (cardWidth));
    area.removeFromTop (12);

    bottomPanelBounds = area.removeFromBottom (132);
    area.removeFromBottom (12);
    waveform.setBounds (area);

    auto panel = bottomPanelBounds.reduced (18, 12);
    auto buttonsArea = panel.removeFromRight (356);
    auto titleArea = panel.removeFromLeft (150);
    effectTitleLabel.setBounds (titleArea.removeFromTop (30));
    hintLabel.setBounds (titleArea.removeFromTop (64));

    auto knobArea = panel;
    const int knobWidth = std::min (150, knobArea.getWidth() / 2);
    auto mixArea = knobArea.removeFromLeft (knobWidth);
    auto paramArea = knobArea.removeFromLeft (std::min (210, knobArea.getWidth()));
    mixLabel.setBounds (mixArea.removeFromBottom (20));
    mixKnob.setBounds (mixArea);
    paramLabel.setBounds (paramArea.removeFromBottom (20));
    paramKnob.setBounds (paramArea);

    auto row1 = buttonsArea.removeFromTop (buttonsArea.getHeight() / 2);
    auto row2 = buttonsArea;
    clearCaptureButton.setBounds (row1.removeFromLeft (row1.getWidth() / 2).reduced (4));
    clearRegionsButton.setBounds (row1.reduced (4));
    dragClip.setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (4));
    saveButton.setBounds (row2.reduced (4));
}
