#include "PluginEditor.h"

namespace
{
    // Paleta TRAZO V3: negro casi puro, un color propio por efecto.
    const juce::Colour bgTop      { 0xff0b0b0e };
    const juce::Colour bgBottom   { 0xff050506 };
    const juce::Colour panelEdge  { 0xff2c2c34 };
    const juce::Colour textMain   { 0xfff6f6f8 };
    const juce::Colour textMuted  { 0xff9a9aa6 };
    const juce::Colour inkDark    { 0xff0b0b0d };

    // Orden de la grilla: primero los gestos creativos de detalle,
    // despues textura y espacio. 2 filas: 8 + 7.
    const trazo::Effect effectOrder[trazo::kNumEffects] = {
        trazo::Effect::Swell,   trazo::Effect::Reverse, trazo::Effect::Throw,
        trazo::Effect::Delay,   trazo::Effect::Stutter, trazo::Effect::Gate,
        trazo::Effect::Filter,  trazo::Effect::Octave,
        trazo::Effect::Tape,    trazo::Effect::Demon,   trazo::Effect::Doubler,
        trazo::Effect::Phone,   trazo::Effect::Pan,     trazo::Effect::Crush,
        trazo::Effect::Reverb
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
            case trazo::Effect::Swell:
            {
                // Ola que crece hacia el ataque.
                juce::Path wave;
                wave.startNewSubPath (cx - r * 0.95f, cy + r * 0.55f);
                wave.cubicTo (cx - r * 0.4f, cy + r * 0.5f,
                              cx + r * 0.1f, cy - r * 0.15f,
                              cx + r * 0.55f, cy - r * 0.8f);
                stroke (g, wave, 2.6f);
                juce::Path base;
                base.startNewSubPath (cx + r * 0.55f, cy - r * 0.95f);
                base.lineTo (cx + r * 0.55f, cy + r * 0.85f);
                g.setColour (colour.withAlpha (0.55f));
                stroke (g, base, 1.8f);
                g.setColour (colour);
                g.fillEllipse (cx + r * 0.55f - 3.0f, cy - r * 0.8f - 3.0f, 6.0f, 6.0f);
                break;
            }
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
            case trazo::Effect::Gate:
            {
                for (int i = 0; i < 4; ++i)
                {
                    const float x = cx - r * 0.9f + (float) i * r * 0.48f;
                    g.setColour (colour.withAlpha (i % 2 == 0 ? 1.0f : 0.30f));
                    g.fillRoundedRectangle (x, cy - r * 0.75f, r * 0.30f, r * 1.5f, 2.0f);
                }
                break;
            }
            case trazo::Effect::Filter:
            {
                juce::Path curve;
                curve.startNewSubPath (cx - r * 0.95f, cy - r * 0.55f);
                curve.lineTo (cx - r * 0.1f, cy - r * 0.55f);
                curve.cubicTo (cx + r * 0.35f, cy - r * 0.55f,
                               cx + r * 0.45f, cy + r * 0.6f,
                               cx + r * 0.95f, cy + r * 0.68f);
                stroke (g, curve, 2.6f);
                g.fillEllipse (cx - r * 0.1f - 3.0f, cy - r * 0.55f - 3.0f, 6.0f, 6.0f);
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
            case trazo::Effect::Pan:
            {
                juce::Path arc;
                arc.addArc (cx - r * 0.9f, cy - r * 0.9f, r * 1.8f, r * 1.8f,
                            juce::MathConstants<float>::pi * 1.15f,
                            juce::MathConstants<float>::pi * 1.85f, true);
                stroke (g, arc, 2.4f);
                g.fillEllipse (cx - r * 0.95f - 3.0f, cy - r * 0.1f, 6.0f, 6.0f);
                g.fillEllipse (cx + r * 0.95f - 3.0f, cy - r * 0.1f, 6.0f, 6.0f);
                juce::Path needle;
                needle.startNewSubPath (cx, cy + r * 0.75f);
                needle.lineTo (cx - r * 0.45f, cy - r * 0.45f);
                stroke (g, needle, 2.4f);
                break;
            }
            case trazo::Effect::Crush:
            {
                const float steps[4] = { 0.75f, 0.35f, -0.1f, -0.55f };
                juce::Path stair;
                float x = cx - r * 0.95f;
                stair.startNewSubPath (x, cy - r * steps[0]);
                for (int i = 0; i < 4; ++i)
                {
                    const float x2 = cx - r * 0.95f + r * 1.9f * (float) (i + 1) / 4.0f;
                    stair.lineTo (x2, cy - r * steps[i]);
                    if (i < 3)
                        stair.lineTo (x2, cy - r * steps[i + 1]);
                }
                stroke (g, stair, 2.6f);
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
            case trazo::Effect::Octave:
            {
                // Dos ondas: la voz y su octava (una el doble de rapida).
                for (int layer = 0; layer < 2; ++layer)
                {
                    juce::Path sine;
                    const float amp = layer == 0 ? r * 0.55f : r * 0.38f;
                    const float cycles = layer == 0 ? 1.0f : 2.0f;
                    const float yOff = layer == 0 ? r * 0.28f : -r * 0.42f;
                    for (int i = 0; i <= 24; ++i)
                    {
                        const float x = cx - r * 0.92f + r * 1.84f * (float) i / 24.0f;
                        const float y = cy + yOff - amp * std::sin (
                            cycles * 2.0f * juce::MathConstants<float>::pi
                            * (float) i / 24.0f);
                        if (i == 0) sine.startNewSubPath (x, y);
                        else        sine.lineTo (x, y);
                    }
                    g.setColour (colour.withAlpha (layer == 0 ? 1.0f : 0.65f));
                    stroke (g, sine, 2.4f);
                }
                break;
            }
        }
    }

    void drawScrew (juce::Graphics& g, float cx, float cy)
    {
        g.setColour (juce::Colour (0xff1e1e24));
        g.fillEllipse (cx - 6.0f, cy - 6.0f, 12.0f, 12.0f);
        g.setColour (juce::Colour (0xff484854));
        g.drawEllipse (cx - 6.0f, cy - 6.0f, 12.0f, 12.0f, 1.0f);
        juce::Path slot;
        slot.startNewSubPath (cx - 3.6f, cy + 2.2f);
        slot.lineTo (cx + 3.6f, cy - 2.2f);
        g.setColour (juce::Colour (0xff0a0a0c));
        stroke (g, slot, 1.8f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillEllipse (cx - 3.5f, cy - 4.5f, 3.0f, 2.0f);
    }
}

juce::Colour TrazoEditor::colourForEffect (trazo::Effect e)
{
    switch (e)
    {
        case trazo::Effect::Swell:   return juce::Colour (0xffc084fc); // lila brillante
        case trazo::Effect::Throw:   return juce::Colour (0xffff4d8d); // rosa
        case trazo::Effect::Reverse: return juce::Colour (0xff8b5cf6); // violeta
        case trazo::Effect::Stutter: return juce::Colour (0xff22d3ee); // cian
        case trazo::Effect::Gate:    return juce::Colour (0xff2dd4bf); // turquesa
        case trazo::Effect::Filter:  return juce::Colour (0xffa3e635); // lima
        case trazo::Effect::Tape:    return juce::Colour (0xfff59e0b); // ambar
        case trazo::Effect::Demon:   return juce::Colour (0xffef4444); // rojo
        case trazo::Effect::Doubler: return juce::Colour (0xff34d399); // verde
        case trazo::Effect::Phone:   return juce::Colour (0xfffacc15); // amarillo
        case trazo::Effect::Pan:     return juce::Colour (0xff38bdf8); // celeste
        case trazo::Effect::Crush:   return juce::Colour (0xfffb923c); // naranja
        case trazo::Effect::Delay:   return juce::Colour (0xff3b82f6); // azul
        case trazo::Effect::Reverb:  return juce::Colour (0xffe879f9); // magenta
        case trazo::Effect::Octave:  return juce::Colour (0xff818cf8); // indigo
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
                                          (float) width, (float) height).reduced (5.0f);
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    auto knob = juce::Rectangle<float> (diameter, diameter)
                    .withCentre (bounds.getCentre());
    const auto centre = knob.getCentre();
    const float radius = diameter * 0.5f;
    const auto colour = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float angle = rotaryStartAngle
                        + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

    auto arcPath = [&] (float from, float to, float arcR)
    {
        juce::Path p;
        p.addArc (centre.x - arcR, centre.y - arcR, arcR * 2.0f, arcR * 2.0f,
                  from, to, true);
        return p;
    };
    // Anillo luminoso: halo ancho + nucleo brillante.
    g.setColour (juce::Colour (0xff26262e));
    stroke (g, arcPath (rotaryStartAngle, rotaryEndAngle, radius + 3.0f), 3.0f);
    if (sliderPosProportional > 0.001f)
    {
        g.setColour (colour.withAlpha (0.16f));
        stroke (g, arcPath (rotaryStartAngle, angle, radius + 3.0f), 13.0f);
        g.setColour (colour.withAlpha (0.38f));
        stroke (g, arcPath (rotaryStartAngle, angle, radius + 3.0f), 7.0f);
        g.setColour (colour.brighter (0.25f));
        stroke (g, arcPath (rotaryStartAngle, angle, radius + 3.0f), 3.2f);
    }

    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (knob.translated (0.0f, 3.0f));
    juce::ColourGradient body (juce::Colour (0xff3d3d47), centre.x, knob.getY(),
                               juce::Colour (0xff101014), centre.x, knob.getBottom(),
                               false);
    g.setGradientFill (body);
    g.fillEllipse (knob);
    g.setColour (colour.withAlpha (0.45f));
    g.drawEllipse (knob.reduced (0.5f), 1.2f);
    // Reflejo especular arriba a la izquierda.
    g.setColour (juce::Colours::white.withAlpha (0.13f));
    g.fillEllipse (knob.reduced (radius * 0.45f)
                       .translated (-radius * 0.18f, -radius * 0.34f));
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillEllipse (knob.reduced (radius * 0.30f)
                       .translated (radius * 0.22f, radius * 0.38f));

    const juce::Point<float> tip (centre.x + std::sin (angle) * radius * 0.78f,
                                  centre.y - std::cos (angle) * radius * 0.78f);
    const juce::Point<float> base (centre.x + std::sin (angle) * radius * 0.34f,
                                   centre.y - std::cos (angle) * radius * 0.34f);
    juce::Path indicator;
    indicator.startNewSubPath (base);
    indicator.lineTo (tip);
    g.setColour (textMain);
    stroke (g, indicator, 3.0f);
    g.setColour (colour.withAlpha (0.35f));
    g.fillEllipse (tip.x - 5.0f, tip.y - 5.0f, 10.0f, 10.0f);
    g.setColour (colour.brighter (0.3f));
    g.fillEllipse (tip.x - 2.5f, tip.y - 2.5f, 5.0f, 5.0f);
}

void TrazoEditor::TrazoLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const bool toggled = button.getToggleState();
    if (toggled)
    {
        // Herramienta activa: relleno luminoso del color asignado.
        const auto accent = backgroundColour == juce::Colour()
                                ? juce::Colour (0xff8b5cf6) : backgroundColour;
        g.setColour (accent.withAlpha (0.28f));
        g.fillRoundedRectangle (bounds.expanded (2.0f), 11.0f);
        juce::ColourGradient fill (accent.brighter (0.2f), bounds.getX(), bounds.getY(),
                                   accent.darker (0.15f), bounds.getX(), bounds.getBottom(),
                                   false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, 9.0f);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), 9.0f, 1.0f);
        return;
    }
    juce::ColourGradient fill (down ? juce::Colour (0xff22222c)
                                    : highlighted ? juce::Colour (0xff1c1c24)
                                                  : juce::Colour (0xff14141a),
                               bounds.getX(), bounds.getY(),
                               juce::Colour (0xff0e0e12), bounds.getX(), bounds.getBottom(),
                               false);
    g.setGradientFill (fill);
    g.fillRoundedRectangle (bounds, 9.0f);
    g.setColour (highlighted ? juce::Colour (0xff4a4a58)
                             : juce::Colour (0xff2e2e38));
    g.drawRoundedRectangle (bounds, 9.0f, 1.0f);
    // Brillo superior tipo hardware.
    g.setColour (juce::Colours::white.withAlpha (highlighted ? 0.10f : 0.05f));
    g.fillRoundedRectangle (bounds.withHeight (bounds.getHeight() * 0.45f), 9.0f);
}

void TrazoEditor::TrazoLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool highlighted, bool)
{
    g.setColour (button.getToggleState() ? inkDark
                                         : highlighted ? textMain
                                                       : juce::Colour (0xffd2d2dc));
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
    const float pulse = 0.5f + 0.5f * std::sin (glowPhase);

    if (selected)
    {
        // Glow en capas, con pulso suave: que brille.
        g.setColour (colour.withAlpha (0.10f + 0.05f * pulse));
        g.fillRoundedRectangle (bounds.expanded (7.0f), corner + 7.0f);
        g.setColour (colour.withAlpha (0.22f + 0.08f * pulse));
        g.fillRoundedRectangle (bounds.expanded (3.5f), corner + 3.5f);
        juce::ColourGradient fill (colour.brighter (0.38f), bounds.getX(), bounds.getY(),
                                   colour.darker (0.10f), bounds.getX(), bounds.getBottom(),
                                   false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, corner);
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.fillRoundedRectangle (bounds.withHeight (bounds.getHeight() * 0.42f), corner);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.2f);
    }
    else
    {
        const bool over = isMouseOver();
        juce::ColourGradient fill (over ? juce::Colour (0xff1a1a22)
                                        : juce::Colour (0xff111116),
                                   bounds.getX(), bounds.getY(),
                                   juce::Colour (0xff0b0b0f), bounds.getX(),
                                   bounds.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, corner);
        if (over)
        {
            g.setColour (colour.withAlpha (0.18f));
            g.fillRoundedRectangle (bounds.expanded (2.5f), corner + 2.5f);
        }
        g.setColour (colour.withAlpha (over ? 0.95f : 0.55f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), corner, 1.2f);
        g.setColour (juce::Colours::white.withAlpha (0.045f));
        g.fillRoundedRectangle (bounds.withHeight (bounds.getHeight() * 0.4f), corner);
    }

    const auto ink = selected ? inkDark : colour.brighter (0.12f);
    auto iconArea = bounds.withTrimmedBottom (24.0f).reduced (10.0f, 5.0f);
    if (selected)
    {
        // Halo del icono sobre el relleno.
        drawEffectIcon (g, effect, iconArea.translated (0.0f, 1.5f),
                        juce::Colours::white.withAlpha (0.35f));
    }
    drawEffectIcon (g, effect, iconArea, ink);

    g.setColour (ink);
    g.setFont (font (11.5f, true, 0.10f));
    g.drawText (trazo::effectName (effect),
                bounds.withTop (bounds.getBottom() - 24.0f).toNearestInt(),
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
    const double newDuration = buffer.duration();
    // Captura nueva (duracion muy distinta): volver a fit.
    if (std::abs (newDuration - durationSeconds) > 0.5)
    {
        viewStart = 0.0;
        viewDuration = 0.0;
    }
    durationSeconds = newDuration;
    bpm = newBpm;
    startPpq = newStartPpq;
    timeSigNumerator = juce::jmax (1, newTimeSigNumerator);
    // Picos cada 1 ms: a zoom maximo (0.25 s en pantalla) la onda
    // sigue siendo precisa, no una escalera de columnas gruesas.
    peaksPerSecond = 1000.0;
    const std::size_t columns = std::min<std::size_t> (
        600000, (std::size_t) std::ceil (durationSeconds * peaksPerSecond) + 1);
    peaks.assign (columns, 0.0f);
    if (buffer.length() > 0 && columns > 0)
    {
        const double samplesPerColumn = buffer.sampleRate / peaksPerSecond;
        for (std::size_t x = 0; x < columns; ++x)
        {
            const std::size_t a = (std::size_t) ((double) x * samplesPerColumn);
            const std::size_t b = std::min (buffer.length(),
                (std::size_t) ((double) (x + 1) * samplesPerColumn) + 1);
            float peak = 0.0f;
            const std::size_t step = std::max<std::size_t> (1, (b - a) / 32);
            for (std::size_t i = a; i < b; i += step)
                peak = std::max (peak, std::max (std::abs (buffer.ch[0][i]),
                                                 std::abs (buffer.ch[1][i])));
            peaks[x] = std::min (1.0f, peak);
        }
    }
    clampView();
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
    if (std::abs (offsetSeconds - playheadSeconds) > 0.004)
    {
        playheadSeconds = offsetSeconds;
        // Con zoom, la vista sigue al playhead por paginas (como un DAW).
        if (isZoomed() && playheadSeconds >= viewStart + viewDuration
            && playheadSeconds <= durationSeconds)
        {
            viewStart = playheadSeconds;
            clampView();
        }
        repaint();
    }
}

void TrazoEditor::WaveformView::clampView()
{
    if (durationSeconds <= 0.0 || viewDuration <= 0.0
        || viewDuration >= durationSeconds)
    {
        viewStart = 0.0;
        viewDuration = 0.0;
        return;
    }
    viewDuration = std::max (0.25, viewDuration);
    viewStart = juce::jlimit (0.0, durationSeconds - viewDuration, viewStart);
}

void TrazoEditor::WaveformView::zoomBy (double factor, double centreSeconds)
{
    if (durationSeconds <= 0.0)
        return;
    const double oldView = viewSeconds();
    const double centre = centreSeconds >= 0.0 ? centreSeconds
                                               : viewStart + oldView * 0.5;
    const double newView = juce::jlimit (0.25, durationSeconds,
                                         oldView / std::max (0.05, factor));
    const double ratio = oldView > 0.0
        ? (centre - viewStart) / oldView : 0.5;
    viewDuration = newView >= durationSeconds ? 0.0 : newView;
    viewStart = centre - ratio * newView;
    clampView();
    repaint();
}

void TrazoEditor::WaveformView::zoomFit()
{
    viewStart = 0.0;
    viewDuration = 0.0;
    repaint();
}

juce::Rectangle<float> TrazoEditor::WaveformView::rulerArea() const
{
    return getLocalBounds().toFloat().reduced (2.0f).withHeight (20.0f);
}

juce::Rectangle<float> TrazoEditor::WaveformView::scrollArea() const
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    return bounds.removeFromBottom (14.0f);
}

juce::Rectangle<float> TrazoEditor::WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().reduced (2.0f)
               .withTrimmedTop (20.0f).withTrimmedBottom (14.0f);
}

float TrazoEditor::WaveformView::secondsToX (double seconds) const
{
    const auto area = waveArea();
    const double view = viewSeconds();
    if (view <= 0.0)
        return area.getX();
    return area.getX() + (float) ((seconds - viewStart) / view) * area.getWidth();
}

double TrazoEditor::WaveformView::xToSeconds (int x) const
{
    const auto area = waveArea();
    if (area.getWidth() <= 0.0f || durationSeconds <= 0.0)
        return 0.0;
    return juce::jlimit (0.0, durationSeconds,
                         viewStart + (double) (x - area.getX())
                                         / area.getWidth() * viewSeconds());
}

double TrazoEditor::WaveformView::snapSeconds (double seconds) const
{
    if (snapMode == 0 || bpm <= 0.0)
        return seconds;
    const double beatSec = 60.0 / bpm;
    const double gridBeats = snapMode == 1 ? (double) timeSigNumerator
                             : snapMode == 2 ? 1.0 : 0.25;
    const double ppq = startPpq + seconds / beatSec;
    const double snappedPpq = std::round (ppq / gridBeats) * gridBeats;
    return juce::jlimit (0.0, durationSeconds,
                         (snappedPpq - startPpq) * beatSec);
}

void TrazoEditor::WaveformView::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg (juce::Colour (0xff0d0d14), bounds.getX(), bounds.getY(),
                             juce::Colour (0xff060608), bounds.getX(), bounds.getBottom(),
                             false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (bounds, 14.0f);
    // Aura ambiental: la onda es la firma, el fondo respira con ella.
    juce::ColourGradient aura (juce::Colour (0xff8b5cf6).withAlpha (0.09f),
                               bounds.getCentreX(), bounds.getCentreY(),
                               juce::Colours::transparentBlack,
                               bounds.getRight(), bounds.getCentreY(), true);
    g.setGradientFill (aura);
    g.fillRoundedRectangle (bounds, 14.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 14.0f, 1.0f);

    const auto area = waveArea();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.46f;
    const double view = viewSeconds();

    if (durationSeconds <= 0.0 || peaks.empty())
    {
        g.setColour (textMain);
        g.setFont (font (17.0f, true, 0.05f));
        g.drawText ("ARRASTRA TU VOZ ACA O DALE PLAY PARA CAPTURAR",
                    getLocalBounds().withTrimmedBottom (30),
                    juce::Justification::centredBottom, true);
        g.setColour (textMuted);
        g.setFont (font (13.5f));
        g.drawText ("Suelta un WAV, AIFF, FLAC o MP3 sobre la ventana, "
                    "o reproduce la pista y TRAZO captura la pasada",
                    getLocalBounds().withTrimmedTop (30),
                    juce::Justification::centredTop, true);
        setMouseCursor (juce::MouseCursor::NormalCursor);
        return;
    }
    setMouseCursor (tool == Tool::Eraser ? juce::MouseCursor::PointingHandCursor
                                         : juce::MouseCursor::CrosshairCursor);

    g.saveState();
    g.reduceClipRegion (bounds.toNearestInt());

    // Rejilla adaptativa: compases siempre, tiempos y 16avos al acercar.
    if (bpm > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const double pxPerBeat = area.getWidth() * beatSec / view;
        const double stepBeats = pxPerBeat > 90.0 ? 0.25
                                 : pxPerBeat > 26.0 ? 1.0
                                 : (double) timeSigNumerator;
        const double startBeat = startPpq + viewStart / beatSec;
        const double endBeat = startPpq + (viewStart + view) / beatSec;
        const long firstStep = (long) std::ceil (startBeat / stepBeats - 0.0001);
        const long lastStep = (long) std::floor (endBeat / stepBeats + 0.0001);
        for (long step = firstStep; step <= lastStep; ++step)
        {
            const double beat = (double) step * stepBeats;
            const double t = (beat - startPpq) * beatSec;
            const float x = secondsToX (t);
            const long beatInt = std::lround (beat);
            const bool isBeat = std::abs (beat - (double) beatInt) < 0.001;
            const bool isBar = isBeat
                && ((beatInt % timeSigNumerator) + timeSigNumerator)
                       % timeSigNumerator == 0;
            g.setColour (juce::Colours::white.withAlpha (
                isBar ? 0.16f : isBeat ? 0.07f : 0.035f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            if (isBar && pxPerBeat * timeSigNumerator > 34.0)
            {
                g.setColour (textMuted.withAlpha (0.95f));
                g.setFont (font (10.0f, true, 0.08f));
                g.drawText (juce::String (beatInt / timeSigNumerator + 1),
                            (int) x + 4, 3, 40, 14,
                            juce::Justification::topLeft, false);
            }
            else if (isBeat && pxPerBeat > 52.0)
            {
                const long beatInBar = ((beatInt % timeSigNumerator)
                                        + timeSigNumerator) % timeSigNumerator + 1;
                g.setColour (textMuted.withAlpha (0.65f));
                g.setFont (font (9.0f, true));
                g.drawText (juce::String (beatInt / timeSigNumerator + 1)
                                + "." + juce::String (beatInBar),
                            (int) x + 3, 4, 40, 12,
                            juce::Justification::topLeft, false);
            }
        }
    }
    else
    {
        const double step = view > 40.0 ? 10.0 : view > 16.0 ? 5.0
                            : view > 8.0 ? 2.0 : view > 2.0 ? 0.5 : 0.1;
        for (double t = std::floor (viewStart / step) * step;
             t <= viewStart + view; t += step)
        {
            const float x = secondsToX (t);
            g.setColour (juce::Colours::white.withAlpha (0.08f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            g.setColour (textMuted.withAlpha (0.9f));
            g.setFont (font (10.0f, true));
            g.drawText (juce::String (t, step < 1.0 ? 1 : 0) + "s",
                        (int) x + 4, 3, 44, 14,
                        juce::Justification::topLeft, false);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRect (area.getX(), midY, area.getWidth(), 1.0f);

    // Zonas pintadas: cristal translucido con borde luminoso y halo.
    auto drawRegion = [&] (double start, double end, juce::Colour colour,
                           bool isSelected, const juce::String& name)
    {
        const float x1 = secondsToX (start);
        const float x2 = secondsToX (end);
        if (x2 < area.getX() - 8.0f || x1 > area.getRight() + 8.0f)
            return;
        auto rect = juce::Rectangle<float> (x1, area.getY() + 2.0f,
                                            std::max (3.0f, x2 - x1),
                                            area.getHeight() - 4.0f);
        g.setColour (colour.withAlpha (isSelected ? 0.22f : 0.13f));
        g.fillRoundedRectangle (rect.expanded (5.0f, 2.0f), 12.0f);
        juce::ColourGradient fill (colour.withAlpha (isSelected ? 0.44f : 0.30f),
                                   rect.getX(), rect.getY(),
                                   colour.withAlpha (isSelected ? 0.18f : 0.12f),
                                   rect.getX(), rect.getBottom(), false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (rect, 8.0f);
        // Brillo de cristal arriba.
        g.setColour (juce::Colours::white.withAlpha (isSelected ? 0.16f : 0.08f));
        g.fillRoundedRectangle (rect.withHeight (rect.getHeight() * 0.36f), 8.0f);
        g.setColour (colour.brighter (0.25f).withAlpha (isSelected ? 1.0f : 0.85f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 8.0f, isSelected ? 2.0f : 1.2f);
        if (name.isNotEmpty() && rect.getWidth() > 58.0f)
        {
            const auto labelFont = font (10.0f, true, 0.08f);
            const float labelW = juce::GlyphArrangement::getStringWidth (labelFont, name) + 14.0f;
            auto chip = juce::Rectangle<float> (rect.getX() + 5.0f, rect.getY() + 5.0f,
                                                labelW, 17.0f);
            g.setColour (colour.withAlpha (0.40f));
            g.fillRoundedRectangle (chip.expanded (2.5f), 8.0f);
            g.setColour (colour.brighter (0.15f));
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
    if (dragging && dragErasing)
    {
        const float x1 = secondsToX (std::min (dragStart, dragNow));
        const float x2 = secondsToX (std::max (dragStart, dragNow));
        auto rect = juce::Rectangle<float> (x1, area.getY() + 2.0f,
                                            std::max (3.0f, x2 - x1),
                                            area.getHeight() - 4.0f);
        g.setColour (juce::Colour (0xffef4444).withAlpha (0.16f));
        g.fillRoundedRectangle (rect, 8.0f);
        g.setColour (juce::Colour (0xfffca5a5).withAlpha (0.9f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 8.0f, 1.6f);
        g.setFont (font (10.0f, true, 0.12f));
        g.drawText ("GOMA", rect.toNearestInt().withTrimmedTop (6),
                    juce::Justification::centredTop, false);
    }
    else if (dragging)
    {
        drawRegion (std::min (dragStart, dragNow), std::max (dragStart, dragNow),
                    colourFor ? colourFor (currentEffect) : juce::Colours::white,
                    true, trazo::effectName (currentEffect));
    }

    // Onda firma: barras por pixel con gradiente de energia
    // (lila -> rosa -> cian segun amplitud) y resplandor. La energia
    // se lee de un vistazo: eso comunica, no decora.
    const int pixelSteps = std::max (2, (int) area.getWidth());
    auto ampAtPixel = [&] (int px)
    {
        const double t0 = viewStart + view * (double) px / (double) pixelSteps;
        const double t1 = viewStart + view * (double) (px + 1) / (double) pixelSteps;
        std::size_t a = (std::size_t) std::max (0.0, t0 * peaksPerSecond);
        std::size_t b = (std::size_t) std::max (0.0, t1 * peaksPerSecond) + 1;
        a = std::min (a, peaks.size() - 1);
        b = std::min (b, peaks.size());
        float peak = 0.0f;
        for (std::size_t i = a; i < b; ++i)
            peak = std::max (peak, peaks[i]);
        return std::max (0.012f, peak);
    };
    auto energyColour = [] (float amp)
    {
        const auto low = juce::Colour (0xff7c6cf0);   // lila
        const auto mid = juce::Colour (0xfff6c9ff);   // rosa palido
        const auto high = juce::Colour (0xffffffff);  // blanco caliente
        return amp < 0.55f ? low.interpolatedWith (mid, amp / 0.55f)
                           : mid.interpolatedWith (high, (amp - 0.55f) / 0.45f);
    };
    // Resplandor: silueta suave detras.
    juce::Path silhouette;
    for (int px = 0; px <= pixelSteps; px += 3)
    {
        const float x = area.getX() + (float) px;
        const float y = midY - ampAtPixel (px) * halfH;
        if (px == 0) silhouette.startNewSubPath (x, y);
        else         silhouette.lineTo (x, y);
    }
    for (int px = pixelSteps; px >= 0; px -= 3)
    {
        const float x = area.getX() + (float) px;
        silhouette.lineTo (x, midY + ampAtPixel (px) * halfH);
    }
    silhouette.closeSubPath();
    g.setColour (juce::Colour (0xff8b5cf6).withAlpha (0.20f));
    stroke (g, silhouette, 7.0f);
    g.setColour (juce::Colour (0xffc084fc).withAlpha (0.14f));
    stroke (g, silhouette, 3.0f);
    // Barras de energia.
    for (int px = 0; px < pixelSteps; px += 2)
    {
        const float amp = ampAtPixel (px);
        const float x = area.getX() + (float) px;
        const float h = amp * halfH;
        auto col = energyColour (amp);
        juce::ColourGradient bar (col.withAlpha (0.96f), x, midY - h,
                                  col.withAlpha (0.38f), x, midY + h, false);
        g.setGradientFill (bar);
        g.fillRoundedRectangle (x, midY - h, 1.6f, h * 2.0f, 0.8f);
    }

    if (playheadSeconds >= viewStart && playheadSeconds <= viewStart + view)
    {
        const float x = secondsToX (playheadSeconds);
        const float breathe = 0.5f + 0.5f * std::sin (glowPhase * 1.6f);
        g.setColour (juce::Colours::white.withAlpha (0.06f + 0.05f * breathe));
        g.fillRect (x - 7.0f, area.getY(), 14.0f, area.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.26f));
        g.fillRect (x - 2.5f, area.getY(), 5.0f, area.getHeight());
        g.setColour (juce::Colours::white);
        g.fillRect (x - 0.75f, area.getY(), 1.5f, area.getHeight());
        juce::Path marker;
        marker.addTriangle ({ x - 5.0f, 2.0f }, { x + 5.0f, 2.0f }, { x, 10.0f });
        g.fillPath (marker);
    }
    g.restoreState();

    // Scrollbar de zoom: donde estas dentro de toda la voz.
    auto scroll = scrollArea().reduced (8.0f, 3.5f);
    g.setColour (juce::Colour (0xff1c1c24));
    g.fillRoundedRectangle (scroll, 3.5f);
    if (durationSeconds > 0.0)
    {
        const float thumbX = scroll.getX()
            + scroll.getWidth() * (float) (viewStart / durationSeconds);
        const float thumbW = std::max (26.0f, scroll.getWidth()
            * (float) (view / durationSeconds));
        auto thumb = juce::Rectangle<float> (thumbX, scroll.getY(),
                                             std::min (thumbW,
                                                        scroll.getRight() - thumbX),
                                             scroll.getHeight());
        g.setColour (juce::Colour (0xff8b5cf6).withAlpha (0.55f));
        g.fillRoundedRectangle (thumb.expanded (0.0f, 1.5f), 4.5f);
        g.setColour (juce::Colour (0xffc084fc).brighter (0.15f));
        g.fillRoundedRectangle (thumb, 3.5f);
    }
}

bool TrazoEditor::WaveformView::erasingNow (const juce::MouseEvent& e) const
{
    return tool == Tool::Eraser || e.mods.isRightButtonDown();
}

void TrazoEditor::WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (durationSeconds <= 0.0)
        return;
    if (scrollArea().contains (e.position))
    {
        scrolling = true;
        const auto scroll = scrollArea().reduced (8.0f, 3.5f);
        const double ratio = juce::jlimit (0.0, 1.0,
            (double) (e.position.x - scroll.getX()) / scroll.getWidth());
        viewStart = ratio * durationSeconds - viewSeconds() * 0.5;
        clampView();
        repaint();
        return;
    }
    if (rulerArea().contains (e.position))
    {
        // Arrastrar la regla = pan de la vista con zoom.
        panning = true;
        panStartX = e.x;
        panStartView = viewStart;
        setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        return;
    }
    dragging = true;
    dragErasing = erasingNow (e);
    dragStart = dragNow = lastErasePos = snapSeconds (xToSeconds (e.x));
    if (dragErasing && onEraseBegin)
        onEraseBegin();
    repaint();
}

void TrazoEditor::WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (scrolling)
    {
        const auto scroll = scrollArea().reduced (8.0f, 3.5f);
        const double ratio = juce::jlimit (0.0, 1.0,
            (double) (e.position.x - scroll.getX()) / scroll.getWidth());
        viewStart = ratio * durationSeconds - viewSeconds() * 0.5;
        clampView();
        repaint();
        return;
    }
    if (panning)
    {
        const auto area = waveArea();
        viewStart = panStartView
            - (double) (e.x - panStartX) / area.getWidth() * viewSeconds();
        clampView();
        repaint();
        return;
    }
    if (! dragging)
        return;
    dragNow = snapSeconds (xToSeconds (e.x));
    if (dragErasing && onEraseRange)
    {
        onEraseRange (std::min (lastErasePos, dragNow),
                      std::max (lastErasePos, dragNow));
        lastErasePos = dragNow;
    }
    repaint();
}

void TrazoEditor::WaveformView::mouseUp (const juce::MouseEvent& e)
{
    if (scrolling) { scrolling = false; return; }
    if (panning)
    {
        panning = false;
        setMouseCursor (juce::MouseCursor::CrosshairCursor);
        return;
    }
    if (! dragging)
        return;
    dragging = false;
    const double a = std::min (dragStart, dragNow);
    const double b = std::max (dragStart, dragNow);
    if (dragErasing)
    {
        if (b - a < 0.03 && onEraseRange)
            onEraseRange (std::max (0.0, a - 0.06), a + 0.06);
    }
    else if (b - a < 0.05)
    {
        if (onClickAt) onClickAt (xToSeconds (e.x));
    }
    else if (onPaintRegion)
    {
        onPaintRegion (a, b);
    }
    repaint();
}

void TrazoEditor::WaveformView::mouseWheelMove (const juce::MouseEvent& e,
                                                const juce::MouseWheelDetails& wheel)
{
    if (durationSeconds <= 0.0)
        return;
    if (e.mods.isShiftDown())
    {
        // Shift + rueda = pan horizontal.
        viewStart -= wheel.deltaY * viewSeconds() * 0.35;
        clampView();
        repaint();
        return;
    }
    // Rueda (con o sin Ctrl) = zoom centrado en el cursor.
    const double factor = std::pow (1.35, wheel.deltaY * 4.0);
    zoomBy (factor, xToSeconds (e.x));
}

void TrazoEditor::WaveformView::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (rulerArea().contains (e.position))
        zoomFit();
}

// ------------------------------------------------------------ DragClipButton

void TrazoEditor::DragClipButton::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    if (ready)
    {
        juce::ColourGradient fill (juce::Colour (0xff262633), bounds.getX(), bounds.getY(),
                                   juce::Colour (0xff15151c), bounds.getX(), bounds.getBottom(),
                                   false);
        g.setGradientFill (fill);
        g.fillRoundedRectangle (bounds, 9.0f);
        g.setColour (juce::Colour (0xff8b5cf6).withAlpha (isMouseOver() ? 0.30f : 0.14f));
        g.fillRoundedRectangle (bounds.expanded (2.5f), 11.0f);
        g.setColour (isMouseOver() ? juce::Colour (0xffa78bfa)
                                   : juce::Colour (0xff5b4396));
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
    g.drawText (title, getLocalBounds().withTrimmedBottom (14),
                juce::Justification::centredBottom, true);
    g.setFont (font (10.5f));
    g.setColour (ready ? textMuted : textMuted.withAlpha (0.7f));
    g.drawText (ready ? readyHint : idleHint,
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
    setSize (1180, 740);
    setResizeLimits (960, 620, 1560, 980);
    setResizable (true, true);
    setWantsKeyboardFocus (true);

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
        pushUndo();
        trazo::Region r;
        r.effect = currentEffect;
        r.start = start;
        r.end = end;
        const auto settings = processor.getEffectSettings (currentEffect);
        r.mix = settings.mix;
        r.params = settings.params;
        regions.push_back (r);
        selectedRegion = (int) regions.size() - 1;
        renderDirty = true;
        syncRegionsToProcessor();
        updateStatus();
    };
    waveform.onClickAt = [this] (double seconds)
    {
        selectedRegion = -1;
        for (std::size_t i = 0; i < regions.size(); ++i)
            if (seconds >= regions[i].start && seconds <= regions[i].end)
                selectedRegion = (int) i;
        if (selectedRegion >= 0)
            selectEffect (regions[(std::size_t) selectedRegion].effect);
        else
            loadKnobsForCurrentEffect();
        waveform.setRegions (regions, selectedRegion);
    };
    waveform.onEraseBegin = [this] { pushUndo(); };
    waveform.onEraseRange = [this] (double start, double end)
    {
        auto erased = trazo::eraseRange (regions, start, end);
        if (erased.size() != regions.size()
            || ! std::equal (erased.begin(), erased.end(), regions.begin(),
                             [] (const trazo::Region& a, const trazo::Region& b)
                             {
                                 return a.start == b.start && a.end == b.end
                                        && a.effect == b.effect;
                             }))
        {
            regions = std::move (erased);
            selectedRegion = -1;
            renderDirty = true;
            syncRegionsToProcessor();
            updateStatus();
        }
    };
    addAndMakeVisible (waveform);

    for (std::size_t i = 0; i < knobs.size(); ++i)
    {
        auto& knob = knobs[i];
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setRange (0.0, 1.0, 0.001);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setMouseDragSensitivity (180);
        knob.onValueChange = [this]
        {
            // Los knobs editan la zona seleccionada de este efecto; si
            // no hay, editan el ajuste recordado del efecto.
            trazo::EffectSettings settings;
            settings.mix = (float) knobs[0].getValue();
            for (int k = 0; k < 3; ++k)
                settings.params[(std::size_t) k] = (float) knobs[(std::size_t) k + 1].getValue();
            processor.setEffectSettings (currentEffect, settings);
            if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
                && regions[(std::size_t) selectedRegion].effect == currentEffect)
            {
                regions[(std::size_t) selectedRegion].mix = settings.mix;
                regions[(std::size_t) selectedRegion].params = settings.params;
                renderDirty = true;
                syncRegionsToProcessor();
            }
            updateKnobLabels();
        };
        addAndMakeVisible (knob);
        knobLabels[i].setColour (juce::Label::textColourId, textMuted);
        knobLabels[i].setFont (font (12.0f, true, 0.04f));
        knobLabels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (knobLabels[i]);
    }

    effectTitleLabel.setFont (font (16.0f, true, 0.14f));
    effectTitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (effectTitleLabel);
    hintLabel.setText ("Rueda: zoom. Regla: pan, doble clic: Fit. "
                       "Goma (E). DELTA (D): solo lo agregado. "
                       "Ctrl+Z deshace.",
                       juce::dontSendNotification);
    hintLabel.setColour (juce::Label::textColourId, textMuted);
    hintLabel.setFont (font (11.5f));
    hintLabel.setJustificationType (juce::Justification::topLeft);
    addAndMakeVisible (hintLabel);
    alignLabel.setColour (juce::Label::textColourId, textMuted);
    alignLabel.setFont (font (12.0f, true, 0.04f));
    alignLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (alignLabel);

    brushButton.setClickingTogglesState (true);
    eraserButton.setClickingTogglesState (true);
    brushButton.setColour (juce::TextButton::buttonOnColourId,
                           juce::Colour (0xff22d3ee));
    eraserButton.setColour (juce::TextButton::buttonOnColourId,
                            juce::Colour (0xffef4444));
    brushButton.onClick = [this] { setTool (WaveformView::Tool::Brush); };
    eraserButton.onClick = [this] { setTool (WaveformView::Tool::Eraser); };

    loadButton.onClick = [this] { chooseAudioFile(); };
    clearCaptureButton.onClick = [this]
    {
        processor.clearCapture();
        loadedFileName.clear();
        lastCaptureDuration = -1.0;
        renderDirty = true;
        refreshCapture();
        updateStatus();
    };
    clearRegionsButton.onClick = [this]
    {
        pushUndo();
        regions.clear();
        selectedRegion = -1;
        renderDirty = true;
        syncRegionsToProcessor();
        updateStatus();
    };
    saveButton.onClick = [this] { saveWavWithChooser(); };
    alignBarDown.onClick = [this] { nudgeAlignment (-processor.getTimeSignatureNumerator()); };
    alignBarUp.onClick = [this] { nudgeAlignment (processor.getTimeSignatureNumerator()); };
    alignBeatDown.onClick = [this] { nudgeAlignment (-1.0); };
    alignBeatUp.onClick = [this] { nudgeAlignment (1.0); };
    for (auto* button : { &brushButton, &eraserButton, &loadButton,
                          &clearCaptureButton, &clearRegionsButton, &saveButton,
                          &alignBarDown, &alignBeatDown, &alignBeatUp, &alignBarUp })
        addAndMakeVisible (*button);

    // Monitor MIX / DELTA / ORIGINAL: DELTA escucha solo lo agregado.
    for (auto* button : { &mixButton, &deltaButton, &originalButton })
    {
        button->setClickingTogglesState (true);
        button->setRadioGroupId (777);
        addAndMakeVisible (*button);
    }
    mixButton.setColour (juce::TextButton::buttonOnColourId,
                         juce::Colour (0xff34d399));
    deltaButton.setColour (juce::TextButton::buttonOnColourId,
                           juce::Colour (0xfffb923c));
    originalButton.setColour (juce::TextButton::buttonOnColourId,
                              juce::Colour (0xff38bdf8));
    mixButton.onClick = [this]
    { setMonitorMode (TrazoProcessor::MonitorMode::Mix); };
    deltaButton.onClick = [this]
    { setMonitorMode (TrazoProcessor::MonitorMode::Delta); };
    originalButton.onClick = [this]
    { setMonitorMode (TrazoProcessor::MonitorMode::Original); };

    zoomOutButton.onClick = [this] { waveform.zoomBy (0.6, -1.0); };
    zoomInButton.onClick = [this] { waveform.zoomBy (1.7, -1.0); };
    zoomFitButton.onClick = [this] { waveform.zoomFit(); };
    snapButton.onClick = [this]
    {
        waveform.snapMode = (waveform.snapMode + 1) % 4;
        updateSnapButton();
    };
    for (auto* button : { &zoomOutButton, &zoomInButton,
                          &zoomFitButton, &snapButton })
        addAndMakeVisible (*button);
    updateSnapButton();

    presetBox.setTextWhenNothingSelected ("Preset...");
    presetBox.setColour (juce::ComboBox::backgroundColourId,
                         juce::Colour (0xff14141a));
    presetBox.setColour (juce::ComboBox::textColourId, textMain);
    presetBox.setColour (juce::ComboBox::outlineColourId,
                         juce::Colour (0xff2e2e38));
    presetBox.setColour (juce::ComboBox::arrowColourId, textMuted);
    int presetId = 1;
    for (const auto& preset : trazo::presets())
        presetBox.addItem (preset.name, presetId++);
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            applyPreset (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    dragClip.title = "Exportar clip";
    dragClip.readyHint = "arrastrame a una pista";
    dragClip.idleHint = "pinta una zona primero";
    dragClip.onDragStart = [this]
    {
        if (renderDirty && ! renderToTempFile (false))
            return;
        if (renderedFile.existsAsFile())
            performExternalDragDropOfFiles ({ renderedFile.getFullPathName() },
                                            false, &dragClip);
    };
    dragFx.title = "Exportar solo FX";
    dragFx.readyHint = "wet only, para pista de FX";
    dragFx.idleHint = "pinta una zona primero";
    dragFx.onDragStart = [this]
    {
        if (! renderToTempFile (true))
            return;
        if (renderedFxFile.existsAsFile())
            performExternalDragDropOfFiles ({ renderedFxFile.getFullPathName() },
                                            false, &dragFx);
    };
    addAndMakeVisible (dragClip);
    addAndMakeVisible (dragFx);

    setTool (WaveformView::Tool::Brush);
    setMonitorMode (processor.getMonitorMode());
    selectEffect (trazo::Effect::Swell);
    waveform.setRegions (regions, selectedRegion);
    refreshCapture();
    updateStatus();
    startTimer (33);
}

TrazoEditor::~TrazoEditor()
{
    setLookAndFeel (nullptr);
}

void TrazoEditor::setTool (WaveformView::Tool tool)
{
    waveform.tool = tool;
    brushButton.setToggleState (tool == WaveformView::Tool::Brush,
                                juce::dontSendNotification);
    eraserButton.setToggleState (tool == WaveformView::Tool::Eraser,
                                 juce::dontSendNotification);
    waveform.repaint();
}

void TrazoEditor::setMonitorMode (TrazoProcessor::MonitorMode mode)
{
    processor.setMonitorMode (mode);
    mixButton.setToggleState (mode == TrazoProcessor::MonitorMode::Mix,
                              juce::dontSendNotification);
    deltaButton.setToggleState (mode == TrazoProcessor::MonitorMode::Delta,
                                juce::dontSendNotification);
    originalButton.setToggleState (mode == TrazoProcessor::MonitorMode::Original,
                                   juce::dontSendNotification);
    updateStatus();
    repaint (toolbarBounds);
}

void TrazoEditor::updateSnapButton()
{
    const char* names[4] = { "Snap off", "Snap compas",
                             "Snap tiempo", "Snap 1/16" };
    snapButton.setButtonText (names[juce::jlimit (0, 3, waveform.snapMode)]);
}

void TrazoEditor::applyPreset (int presetIndex)
{
    const auto& list = trazo::presets();
    if (presetIndex < 0 || presetIndex >= (int) list.size())
        return;
    const auto& preset = list[(std::size_t) presetIndex];
    processor.setEffectSettings (preset.effect, preset.settings);
    if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
        && regions[(std::size_t) selectedRegion].effect == preset.effect)
    {
        regions[(std::size_t) selectedRegion].mix = preset.settings.mix;
        regions[(std::size_t) selectedRegion].params = preset.settings.params;
        renderDirty = true;
        syncRegionsToProcessor();
    }
    selectEffect (preset.effect);
    presetBox.setSelectedId (0, juce::dontSendNotification);
    updateStatus();
}

void TrazoEditor::pushUndo()
{
    undoStack.push_back (regions);
    if (undoStack.size() > 60)
        undoStack.erase (undoStack.begin());
    redoStack.clear();
}

void TrazoEditor::undo()
{
    if (undoStack.empty())
        return;
    redoStack.push_back (regions);
    regions = undoStack.back();
    undoStack.pop_back();
    selectedRegion = -1;
    renderDirty = true;
    syncRegionsToProcessor();
    updateStatus();
}

void TrazoEditor::redo()
{
    if (redoStack.empty())
        return;
    undoStack.push_back (regions);
    regions = redoStack.back();
    redoStack.pop_back();
    selectedRegion = -1;
    renderDirty = true;
    syncRegionsToProcessor();
    updateStatus();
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
    for (auto& knob : knobs)
    {
        knob.setColour (juce::Slider::rotarySliderFillColourId, colour);
        knob.repaint();
    }
    effectTitleLabel.setText (trazo::effectName (effect),
                              juce::dontSendNotification);
    effectTitleLabel.setColour (juce::Label::textColourId, colour.brighter (0.15f));
    loadKnobsForCurrentEffect();
}

void TrazoEditor::loadKnobsForCurrentEffect()
{
    // Si hay una zona seleccionada de este efecto, los knobs muestran
    // su snapshot; si no, el ajuste recordado del efecto.
    trazo::EffectSettings settings = processor.getEffectSettings (currentEffect);
    if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
        && regions[(std::size_t) selectedRegion].effect == currentEffect)
    {
        settings.mix = regions[(std::size_t) selectedRegion].mix;
        settings.params = regions[(std::size_t) selectedRegion].params;
    }
    knobs[0].setValue (settings.mix, juce::dontSendNotification);
    knobs[0].setDoubleClickReturnValue (
        true, trazo::defaultSettings (currentEffect).mix);
    for (int k = 0; k < 3; ++k)
    {
        knobs[(std::size_t) k + 1].setValue (settings.params[(std::size_t) k],
                                             juce::dontSendNotification);
        knobs[(std::size_t) k + 1].setDoubleClickReturnValue (
            true, trazo::defaultSettings (currentEffect).params[(std::size_t) k]);
    }
    updateKnobLabels();
}

void TrazoEditor::updateKnobLabels()
{
    knobLabels[0].setText ("MIX  " + juce::String (
                               juce::roundToInt (knobs[0].getValue() * 100)) + "%",
                           juce::dontSendNotification);
    for (int k = 0; k < 3; ++k)
    {
        const auto name = juce::String (trazo::effectParamName (currentEffect, k))
                              .toUpperCase();
        const auto value = juce::String (
            trazo::effectParamDisplay (currentEffect, k,
                                       (float) knobs[(std::size_t) k + 1].getValue()));
        knobLabels[(std::size_t) k + 1].setText (name + "  " + value,
                                                 juce::dontSendNotification);
    }
}

void TrazoEditor::syncRegionsToProcessor()
{
    processor.setRegions (regions);
    waveform.setRegions (regions, selectedRegion);
    const bool ready = ! regions.empty() && processor.hasCapture();
    dragClip.ready = ready;
    dragFx.ready = ready;
    dragClip.repaint();
    dragFx.repaint();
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
    const bool ready = ! regions.empty() && processor.hasCapture();
    dragClip.ready = ready;
    dragFx.ready = ready;
    dragClip.repaint();
    dragFx.repaint();
}

void TrazoEditor::updateStatus()
{
    juce::String text;
    juce::Colour colour;
    const bool playing = processor.isTransportPlaying();
    const bool armed = processor.isCaptureArmed();
    const double duration = processor.getCaptureDurationSeconds();

    if (fileDragOver)
    {
        text = "Solta el audio y TRAZO lo carga al instante";
        colour = juce::Colour (0xffc084fc);
    }
    else if (playing && armed)
    {
        text = "Capturando... " + juce::String (duration, 1)
               + "s - para el transporte o pinta una zona";
        colour = juce::Colour (0xfff59e0b);
    }
    else if (! processor.hasCapture())
    {
        text = "Arrastra tu voz aca o dale play para capturar";
        colour = textMuted;
    }
    else if (regions.empty())
    {
        text = processor.isCaptureFromFile()
                   ? "Audio cargado: pinta sobre la onda y dale play"
                   : "Pinta sobre la onda: el efecto suena puesto en la pista";
        colour = juce::Colour (0xff22d3ee);
    }
    else if (processor.isRenderPending() && ! processor.isRenderReady())
    {
        text = "Aplicando efecto...";
        colour = juce::Colour (0xff8b5cf6);
    }
    else if (processor.getMonitorMode() == TrazoProcessor::MonitorMode::Delta
             && ! regions.empty())
    {
        text = "DELTA: escuchas solo lo que TRAZO agrega";
        colour = juce::Colour (0xfffb923c);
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

    // Etiqueta de alineacion: en que compas empieza el audio.
    const int numerator = juce::jmax (1, processor.getTimeSignatureNumerator());
    const double startPpq = processor.getCaptureStartPpq();
    const int bar = (int) std::floor (startPpq / numerator) + 1;
    const int beatInBar = (int) std::floor (std::fmod (startPpq, numerator)) + 1;
    auto alignText = processor.hasCapture()
        ? "Inicio: compas " + juce::String (bar) + "." + juce::String (beatInBar)
              + (loadedFileName.isNotEmpty() ? "  -  " + loadedFileName : "")
        : juce::String ("Inicio: -");
    if (alignText != lastAlignText)
    {
        lastAlignText = alignText;
        alignLabel.setText (alignText, juce::dontSendNotification);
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
    const auto bpmText = juce::String (processor.getDetectedBpm(), 1);
    if (bpmText != lastBpmText)
    {
        lastBpmText = bpmText;
        repaint (headerBounds);
    }
    // Pulso de glow de la tarjeta seleccionada (barato: 14 tarjetas chicas).
    glowPhase += 0.16f;
    waveform.glowPhase = glowPhase;
    if (processor.isTransportPlaying())
        waveform.repaint();
    repaint (meterBounds);
    for (auto& card : effectCards)
        if (card.selected)
        {
            card.glowPhase = glowPhase;
            card.repaint();
        }
}

bool TrazoEditor::keyPressed (const juce::KeyPress& key)
{
    const auto mods = key.getModifiers();
    if (mods.isCommandDown() || mods.isCtrlDown())
    {
        if (key.getKeyCode() == 'Z' || key.getKeyCode() == 'z')
        {
            if (mods.isShiftDown()) redo(); else undo();
            return true;
        }
        if (key.getKeyCode() == 'Y' || key.getKeyCode() == 'y')
        {
            redo();
            return true;
        }
    }
    if (key.getKeyCode() == 'E' || key.getKeyCode() == 'e')
    {
        setTool (waveform.tool == WaveformView::Tool::Eraser
                     ? WaveformView::Tool::Brush
                     : WaveformView::Tool::Eraser);
        return true;
    }
    if (key.getKeyCode() == 'B' || key.getKeyCode() == 'b')
    {
        setTool (WaveformView::Tool::Brush);
        return true;
    }
    if (key.getKeyCode() == 'D' || key.getKeyCode() == 'd')
    {
        setMonitorMode (processor.getMonitorMode()
                            == TrazoProcessor::MonitorMode::Delta
                        ? TrazoProcessor::MonitorMode::Mix
                        : TrazoProcessor::MonitorMode::Delta);
        return true;
    }
    if (key.getKeyCode() == 'O' || key.getKeyCode() == 'o')
    {
        setMonitorMode (TrazoProcessor::MonitorMode::Original);
        return true;
    }
    if (key.getKeyCode() == 'M' || key.getKeyCode() == 'm')
    {
        setMonitorMode (TrazoProcessor::MonitorMode::Mix);
        return true;
    }
    if (key.getKeyCode() == '+' || key.getKeyCode() == '=')
    {
        waveform.zoomBy (1.7, -1.0);
        return true;
    }
    if (key.getKeyCode() == '-')
    {
        waveform.zoomBy (0.6, -1.0);
        return true;
    }
    if (key.getKeyCode() == '0')
    {
        waveform.zoomFit();
        return true;
    }
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        && selectedRegion >= 0 && selectedRegion < (int) regions.size())
    {
        pushUndo();
        regions.erase (regions.begin() + selectedRegion);
        selectedRegion = -1;
        renderDirty = true;
        syncRegionsToProcessor();
        updateStatus();
        return true;
    }
    return false;
}

// ------------------------------------------------------------ carga de audio

bool TrazoEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (const auto& path : files)
    {
        const auto ext = juce::File (path).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac"
            || ext == ".mp3" || ext == ".ogg")
            return true;
    }
    return false;
}

void TrazoEditor::fileDragEnter (const juce::StringArray&, int, int)
{
    fileDragOver = true;
    updateStatus();
    repaint();
}

void TrazoEditor::fileDragExit (const juce::StringArray&)
{
    fileDragOver = false;
    updateStatus();
    repaint();
}

void TrazoEditor::filesDropped (const juce::StringArray& files, int, int)
{
    fileDragOver = false;
    for (const auto& path : files)
    {
        const juce::File file (path);
        if (isInterestedInFileDrag ({ path }))
        {
            loadAudioFile (file);
            break;
        }
    }
    updateStatus();
    repaint();
}

void TrazoEditor::chooseAudioFile()
{
    auto chooser = std::make_shared<juce::FileChooser> (
        "Cargar voz en TRAZO",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles,
                          [this, chooser] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (file != juce::File())
                                  loadAudioFile (file);
                          });
}

void TrazoEditor::loadAudioFile (const juce::File& file)
{
    const double projectSr = processor.getProjectSampleRate() > 0.0
                                 ? processor.getProjectSampleRate() : 44100.0;
    const double currentPpq = processor.getCurrentPpq();
    const int numerator = juce::jmax (1, processor.getTimeSignatureNumerator());
    // Alineacion por defecto: compas actual del playhead redondeado.
    const double startPpq = currentPpq >= 0.0
        ? std::floor (currentPpq / numerator) * numerator
        : 0.0;
    const auto fileName = file.getFileName();

    // Lectura y resampleo fuera del hilo de mensajes y del de audio.
    std::thread ([this, file, projectSr, startPpq, fileName]
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (
            formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0)
            return;
        const auto maxSamples = (juce::int64) (projectSr * 300.0);
        const auto fileSamples = juce::jmin (reader->lengthInSamples,
                                             (juce::int64) (reader->sampleRate * 300.0));
        juce::AudioBuffer<float> raw ((int) juce::jmax (1, (int) reader->numChannels),
                                      (int) fileSamples);
        reader->read (&raw, 0, (int) fileSamples, 0, true, true);

        trazo::StereoBuffer audio;
        audio.sampleRate = projectSr;
        const double ratio = reader->sampleRate / projectSr;
        const std::size_t outLen = std::min<std::size_t> (
            (std::size_t) maxSamples,
            (std::size_t) ((double) fileSamples / ratio));
        for (int c = 0; c < 2; ++c)
        {
            const int srcChannel = std::min (c, raw.getNumChannels() - 1);
            std::vector<float> channel (raw.getReadPointer (srcChannel),
                                        raw.getReadPointer (srcChannel) + fileSamples);
            audio.ch[(std::size_t) c].resize (outLen);
            for (std::size_t i = 0; i < outLen; ++i)
            {
                // Interpolacion cubica propia (misma que el DSP).
                const double pos = (double) i * ratio;
                const long idx = (long) pos;
                const float frac = (float) (pos - (double) idx);
                auto at = [&] (long k) -> float
                {
                    return (k < 0 || k >= (long) channel.size())
                               ? 0.0f : channel[(std::size_t) k];
                };
                const float x0 = at (idx - 1), x1 = at (idx),
                            x2 = at (idx + 1), x3 = at (idx + 2);
                audio.ch[(std::size_t) c][i] =
                    x1 + 0.5f * frac * (x2 - x0
                    + frac * (2.0f * x0 - 5.0f * x1 + 4.0f * x2 - x3
                    + frac * (3.0f * (x1 - x2) + x3 - x0)));
            }
        }

        juce::MessageManager::callAsync ([this, audio, startPpq, fileName]
        {
            processor.loadCaptureAudio (audio, startPpq);
            loadedFileName = fileName;
            lastCaptureDuration = -1.0;
            renderDirty = true;
            refreshCapture();
            updateStatus();
        });
    }).detach();
}

void TrazoEditor::nudgeAlignment (double beats)
{
    if (! processor.hasCapture())
        return;
    processor.setCaptureAlignmentPpq (
        std::max (0.0, processor.getCaptureStartPpq() + beats));
    lastCaptureDuration = -1.0; // refresca regla de compases
    refreshCapture();
    updateStatus();
}

// ------------------------------------------------------------ export

bool TrazoEditor::renderToTempFile (bool fxOnly)
{
    trazo::StereoBuffer capture;
    if (! processor.getCaptureSnapshot (capture) || regions.empty())
        return false;

    const double bpm = processor.getCaptureBpm() > 0.0 ? processor.getCaptureBpm()
                                                       : processor.getDetectedBpm();
    const auto rendered = trazo::renderRegions (capture, regions, bpm, fxOnly);

    juce::AudioBuffer<float> buffer (2, (int) rendered.length());
    for (int c = 0; c < 2; ++c)
        buffer.copyFrom (c, 0, rendered.ch[(std::size_t) c].data(),
                         (int) rendered.length());

    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile ("TRAZO");
    dir.createDirectory();
    const auto bar = juce::String (
        (int) std::floor (processor.getCaptureStartPpq()
                          / juce::jmax (1, processor.getTimeSignatureNumerator())) + 1);
    auto& target = fxOnly ? renderedFxFile : renderedFile;
    target = dir.getChildFile ((fxOnly ? "trazo-solo-fx-compas-"
                                       : "trazo-voz-compas-")
                               + bar + ".wav");
    target.deleteFile();

    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> stream =
        std::make_unique<juce::FileOutputStream> (target);
    if (! static_cast<juce::FileOutputStream*> (stream.get())->openedOk())
        return false;
    auto writer = wav.createWriterFor (stream,
                                       juce::AudioFormatWriterOptions()
                                           .withSampleRate (rendered.sampleRate)
                                           .withNumChannels (2)
                                           .withBitsPerSample (24));
    if (writer == nullptr)
        return false;
    writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
    writer.reset();
    if (! fxOnly)
        renderDirty = false;
    return true;
}

void TrazoEditor::saveWavWithChooser()
{
    if (renderDirty && ! renderToTempFile (false))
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

// ------------------------------------------------------------ paint/layout

void TrazoEditor::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    juce::ColourGradient bg (bgTop, bounds.getX(), bounds.getY(),
                             bgBottom, bounds.getX(), bounds.getBottom(), false);
    g.setGradientFill (bg);
    g.fillAll();
    // Resplandor ambiental muy sutil detras del header.
    juce::ColourGradient aura (juce::Colour (0xff8b5cf6).withAlpha (0.10f),
                               bounds.getCentreX(), -60.0f,
                               juce::Colours::transparentBlack,
                               bounds.getCentreX(), 260.0f, true);
    g.setGradientFill (aura);
    g.fillRect (bounds.withHeight (280.0f));
    if (grainImage.isValid())
    {
        g.setTiledImageFill (grainImage, 0, 0, 0.5f);
        g.fillRect (bounds);
    }
    g.setColour (panelEdge);
    g.drawRect (bounds.reduced (0.5f), 1.0f);

    auto panelBounds = bottomPanelBounds.toFloat();
    juce::ColourGradient panelFill (juce::Colour (0xff14141b), panelBounds.getX(),
                                    panelBounds.getY(), juce::Colour (0xff0b0b0f),
                                    panelBounds.getX(), panelBounds.getBottom(), false);
    g.setGradientFill (panelFill);
    g.fillRoundedRectangle (panelBounds, 14.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (panelBounds.reduced (0.5f), 14.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    g.fillRoundedRectangle (panelBounds.withHeight (panelBounds.getHeight() * 0.4f),
                            14.0f);

    drawScrew (g, 16.0f, 16.0f);
    drawScrew (g, bounds.getWidth() - 16.0f, 16.0f);
    drawScrew (g, 16.0f, bounds.getHeight() - 16.0f);
    drawScrew (g, bounds.getWidth() - 16.0f, bounds.getHeight() - 16.0f);

    // Logo TRAZO con pincelada brillante.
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
    juce::ColourGradient brushFill (colourForEffect (trazo::Effect::Throw).brighter (0.2f),
                                    logoX, 50.0f,
                                    colourForEffect (trazo::Effect::Stutter).brighter (0.2f),
                                    logoX + 160.0f, 50.0f, false);
    brushFill.addColour (0.5, colourForEffect (trazo::Effect::Swell).brighter (0.2f));
    g.setColour (juce::Colour (0xff8b5cf6).withAlpha (0.35f));
    g.fillPath (brush, juce::AffineTransform::translation (0.0f, 2.5f));
    g.setGradientFill (brushFill);
    g.fillPath (brush);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillPath (brush, juce::AffineTransform::translation (0.0f, -1.2f)
                           .scaled (1.0f, 0.45f, logoX, 52.0f));
    g.setColour (textMuted);
    g.setFont (font (9.5f, true, 0.30f));
    g.drawText ("PINTA EFECTOS DE VOZ", (int) logoX + 2, 60, 220, 14,
                juce::Justification::topLeft, false);

    // Pildora de estado con glow.
    if (statusText.isNotEmpty())
    {
        const auto statusFont = font (13.0f, true, 0.03f);
        const float pillW = juce::GlyphArrangement::getStringWidth (statusFont, statusText) + 48.0f;
        auto pill = juce::Rectangle<float> (pillW, 32.0f)
                        .withCentre ({ bounds.getCentreX(), 40.0f });
        g.setColour (statusColour.withAlpha (0.10f));
        g.fillRoundedRectangle (pill.expanded (4.0f), 20.0f);
        g.setColour (statusColour.withAlpha (0.14f));
        g.fillRoundedRectangle (pill, 16.0f);
        g.setColour (statusColour.withAlpha (0.75f));
        g.drawRoundedRectangle (pill.reduced (0.5f), 16.0f, 1.0f);
        g.setColour (statusColour.withAlpha (0.35f));
        g.fillEllipse (pill.getX() + 11.0f, pill.getCentreY() - 6.5f, 13.0f, 13.0f);
        g.setColour (statusColour.brighter (0.2f));
        g.fillEllipse (pill.getX() + 14.0f, pill.getCentreY() - 3.5f, 7.0f, 7.0f);
        g.setColour (textMain);
        g.setFont (statusFont);
        g.drawText (statusText,
                    pill.withTrimmedLeft (28.0f).withTrimmedRight (8.0f).toNearestInt(),
                    juce::Justification::centredLeft, true);
    }

    g.setColour (textMuted);
    g.setFont (font (10.0f, true, 0.22f));
    g.drawText ("BPM DEL DAW", (int) bounds.getWidth() - 174, 20, 140, 14,
                juce::Justification::topRight, false);
    g.setColour (textMain);
    g.setFont (font (22.0f, true, 0.04f));
    g.drawText (juce::String (processor.getDetectedBpm(), 1),
                (int) bounds.getWidth() - 174, 34, 140, 28,
                juce::Justification::topRight, false);

    // Medidores IN / OUT / DELTA: el nivel comunica, no decora.
    if (! meterBounds.isEmpty())
    {
        const float levels[3] = { processor.getInputLevel(),
                                  processor.getOutputLevel(),
                                  processor.getDeltaLevel() };
        const char* labels[3] = { "IN", "OUT", "DELTA" };
        const juce::Colour colours[3] = { juce::Colour (0xff38bdf8),
                                          juce::Colour (0xff34d399),
                                          juce::Colour (0xfffb923c) };
        auto area = meterBounds.toFloat();
        for (int i = 0; i < 3; ++i)
        {
            auto row = area.removeFromTop (13.0f);
            g.setColour (textMuted);
            g.setFont (font (8.5f, true, 0.10f));
            g.drawText (labels[i], row.removeFromLeft (38.0f).toNearestInt(),
                        juce::Justification::centredRight, false);
            row.removeFromLeft (5.0f);
            auto track = row.reduced (0.0f, 3.5f);
            g.setColour (juce::Colour (0xff1c1c24));
            g.fillRoundedRectangle (track, 3.0f);
            const float level = juce::jlimit (0.0f, 1.0f,
                std::pow (levels[i], 0.6f));
            if (level > 0.003f)
            {
                auto fill = track.withWidth (track.getWidth() * level);
                g.setColour (colours[i].withAlpha (0.35f));
                g.fillRoundedRectangle (fill.expanded (0.0f, 1.5f), 4.0f);
                juce::ColourGradient grad (colours[i].brighter (0.25f),
                                           fill.getX(), fill.getY(),
                                           colours[i].darker (0.1f),
                                           fill.getRight(), fill.getY(), false);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (fill, 3.0f);
            }
        }
    }

    // Overlay al arrastrar un archivo encima: borde luminoso.
    if (fileDragOver)
    {
        g.setColour (juce::Colour (0xffc084fc).withAlpha (0.10f));
        g.fillRect (bounds);
        g.setColour (juce::Colour (0xffc084fc).withAlpha (0.35f));
        g.drawRect (bounds.reduced (6.0f), 5.0f);
        g.setColour (juce::Colour (0xffc084fc).brighter (0.25f));
        g.drawRect (bounds.reduced (3.0f), 2.0f);
    }
}

void TrazoEditor::resized()
{
    auto area = getLocalBounds().reduced (22, 16);
    headerBounds = area.removeFromTop (66);
    meterBounds = juce::Rectangle<int> (headerBounds.getRight() - 330,
                                        headerBounds.getY() + 14, 138, 42);
    area.removeFromTop (8);

    // Grilla de efectos: 2 filas, 8 + 7 tarjetas.
    auto cardsArea = area.removeFromTop (164);
    const int rowHeight = cardsArea.getHeight() / 2;
    const int rowCounts[2] = { 8, 7 };
    int cardIndex = 0;
    for (int row = 0; row < 2; ++row)
    {
        auto rowArea = cardsArea.removeFromTop (rowHeight);
        const int count = rowCounts[row];
        const int cardWidth = rowArea.getWidth() / count;
        for (int col = 0; col < count; ++col)
        {
            auto cell = col == count - 1 ? rowArea
                                         : rowArea.removeFromLeft (cardWidth);
            effectCards[(std::size_t) cardIndex++].setBounds (cell);
        }
    }
    area.removeFromTop (10);

    // Toolbar: monitor MIX/DELTA/ORIGINAL, zoom, snap, preset.
    toolbarBounds = area.removeFromTop (38);
    {
        auto bar = toolbarBounds;
        auto monitorArea = bar.removeFromLeft (330);
        const int monitorW = monitorArea.getWidth() / 3;
        mixButton.setBounds (monitorArea.removeFromLeft (monitorW).reduced (3, 4));
        deltaButton.setBounds (monitorArea.removeFromLeft (monitorW).reduced (3, 4));
        originalButton.setBounds (monitorArea.reduced (3, 4));
        bar.removeFromLeft (14);
        auto presetArea = bar.removeFromRight (210);
        presetBox.setBounds (presetArea.reduced (3, 4));
        bar.removeFromRight (10);
        snapButton.setBounds (bar.removeFromRight (118).reduced (3, 4));
        zoomFitButton.setBounds (bar.removeFromRight (58).reduced (3, 4));
        zoomInButton.setBounds (bar.removeFromRight (44).reduced (3, 4));
        zoomOutButton.setBounds (bar.removeFromRight (44).reduced (3, 4));
    }
    area.removeFromTop (10);

    bottomPanelBounds = area.removeFromBottom (154);
    area.removeFromBottom (10);
    waveform.setBounds (area);

    auto panel = bottomPanelBounds.reduced (18, 12);
    auto buttonsArea = panel.removeFromRight (392);
    auto titleArea = panel.removeFromLeft (168);
    effectTitleLabel.setBounds (titleArea.removeFromTop (30));
    hintLabel.setBounds (titleArea.removeFromTop (66));
    alignLabel.setBounds (titleArea.removeFromTop (22));

    // 4 knobs grandes: MIX + 3 parametros del efecto.
    auto knobArea = panel;
    const int knobWidth = knobArea.getWidth() / 4;
    for (std::size_t i = 0; i < knobs.size(); ++i)
    {
        auto cell = knobArea.removeFromLeft (knobWidth);
        knobLabels[i].setBounds (cell.removeFromBottom (20));
        knobs[i].setBounds (cell.reduced (4, 0));
    }

    // Botones: herramientas, carga, alineacion, export.
    const int rowH = buttonsArea.getHeight() / 4;
    auto row1 = buttonsArea.removeFromTop (rowH);
    brushButton.setBounds (row1.removeFromLeft (row1.getWidth() / 3).reduced (4));
    eraserButton.setBounds (row1.removeFromLeft (row1.getWidth() / 2).reduced (4));
    clearRegionsButton.setBounds (row1.reduced (4));
    auto row2 = buttonsArea.removeFromTop (rowH);
    loadButton.setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (4));
    clearCaptureButton.setBounds (row2.reduced (4));
    auto row3 = buttonsArea.removeFromTop (rowH);
    const int alignW = row3.getWidth() / 4;
    alignBarDown.setBounds (row3.removeFromLeft (alignW).reduced (4));
    alignBeatDown.setBounds (row3.removeFromLeft (alignW).reduced (4));
    alignBeatUp.setBounds (row3.removeFromLeft (alignW).reduced (4));
    alignBarUp.setBounds (row3.reduced (4));
    auto row4 = buttonsArea;
    dragClip.setBounds (row4.removeFromLeft (row4.getWidth() / 3).reduced (4));
    dragFx.setBounds (row4.removeFromLeft (row4.getWidth() / 2).reduced (4));
    saveButton.setBounds (row4.reduced (4));
}
