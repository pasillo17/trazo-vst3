#include "PluginEditor.h"

// FACON V7 (GAUCHO PLUGINS) — solo rediseño visual/UX desde las
// referencias: layout FACON/Voxgaucho, sobriedad El Pampero y de
// El Pampa solo guarda fina, cuero sutil y plata en los knobs.
// DSP, hilos y rendimiento V5/V6 intactos; onda en imagen cacheada.

namespace
{
    // Grafito calido casi negro + cuero marron muy oscuro + cobre
    // apagado y crema (El Pampero). Bordo poncho solo como acento.
    const juce::Colour bg        { 0xff14100d };
    const juce::Colour panel     { 0xff211812 }; // cuero oscuro
    const juce::Colour panel2    { 0xff2b1f17 };
    const juce::Colour panelEdge { 0xff4a3826 }; // cobre apagado
    const juce::Colour textMain  { 0xfff2e7d3 }; // crema
    const juce::Colour textMuted { 0xffa89478 };
    const juce::Colour accent    { 0xff8c2434 }; // bordo poncho
    const juce::Colour tierra    { 0xffb07a45 };
    const juce::Colour gold      { 0xffd9a441 };
    const juce::Colour cream     { 0xfff5ecd9 };
    // Escenario: dos tonos de seccion (bloques de 4 compases).
    const juce::Colour stageA    { 0xff17120e };
    const juce::Colour stageB    { 0xff261a12 };
    const juce::Colour stageEdge { 0xff3d2c1e };
    const juce::Colour stageText { 0xffcbbfa8 };
    const juce::Colour waveInk   { 0xfff7ecd2 }; // crema

    juce::Font font (float height, bool bold = false, float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions (height, bold ? juce::Font::bold
                                                      : juce::Font::plain));
        if (kerning != 0.0f)
            f.setExtraKerningFactor (kerning);
        return f;
    }

    // Picos cada 1 ms de un buffer (para carga de archivo).
    std::vector<float> peaksFromBuffer (const trazo::StereoBuffer& buffer)
    {
        const std::size_t columns = (std::size_t) std::ceil (buffer.duration() * 1000.0) + 1;
        std::vector<float> peaks (columns, 0.0f);
        if (buffer.length() == 0 || buffer.sampleRate <= 0.0)
            return peaks;
        const double spc = buffer.sampleRate / 1000.0;
        for (std::size_t x = 0; x < columns; ++x)
        {
            const std::size_t a = (std::size_t) ((double) x * spc);
            const std::size_t b = std::min (buffer.length(),
                (std::size_t) ((double) (x + 1) * spc) + 1);
            float peak = 0.0f;
            for (std::size_t i = a; i < b; ++i)
                peak = std::max (peak, std::max (std::abs (buffer.ch[0][i]),
                                                 std::abs (buffer.ch[1][i])));
            peaks[x] = std::min (1.0f, peak);
        }
        return peaks;
    }

    bool writeWav (const juce::File& target, const trazo::StereoBuffer& audio)
    {
        if (audio.length() == 0)
            return false;
        target.getParentDirectory().createDirectory();
        target.deleteFile();
        juce::AudioBuffer<float> buffer (2, (int) audio.length());
        for (int c = 0; c < 2; ++c)
            buffer.copyFrom (c, 0, audio.ch[(std::size_t) c].data(),
                             (int) audio.length());
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::OutputStream> stream =
            std::make_unique<juce::FileOutputStream> (target);
        if (! static_cast<juce::FileOutputStream*> (stream.get())->openedOk())
            return false;
        auto writer = wav.createWriterFor (stream,
            juce::AudioFormatWriterOptions()
                .withSampleRate (audio.sampleRate)
                .withNumChannels (2)
                .withBitsPerSample (24));
        if (writer == nullptr)
            return false;
        writer->writeFromAudioSampleBuffer (buffer, 0, buffer.getNumSamples());
        writer.reset();
        return target.existsAsFile();
    }

    // Iconos vectoriales por efecto, dibujados en codigo (sin
    // imagenes): cada uno cuenta el gesto del efecto de un vistazo.
    void drawEffectIcon (juce::Graphics& g, trazo::Effect effect,
                         juce::Rectangle<float> r, juce::Colour colour)
    {
        const float x = r.getX(), y = r.getY();
        const float w = r.getWidth(), h = r.getHeight();
        const float midY = r.getCentreY();
        const juce::PathStrokeType stroke (2.3f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded);
        g.setColour (colour);
        auto line = [&] (juce::Point<float> a, juce::Point<float> b)
        {
            juce::Path p;
            p.startNewSubPath (a);
            p.lineTo (b);
            g.strokePath (p, stroke);
        };
        auto arrowHead = [&] (juce::Point<float> tip, float dirX, float dirY)
        {
            juce::Path p;
            p.startNewSubPath (tip.x - dirX * 6.0f - dirY * 4.0f,
                               tip.y - dirY * 6.0f + dirX * 4.0f);
            p.lineTo (tip);
            p.lineTo (tip.x - dirX * 6.0f + dirY * 4.0f,
                      tip.y - dirY * 6.0f - dirX * 4.0f);
            g.strokePath (p, stroke);
        };

        switch (effect)
        {
            case trazo::Effect::Swell:
            {
                // Curva que crece y desemboca en el ataque (tick final).
                juce::Path p;
                p.startNewSubPath (x, y + h * 0.88f);
                p.cubicTo (x + w * 0.45f, y + h * 0.86f,
                           x + w * 0.72f, y + h * 0.55f,
                           x + w * 0.86f, y + h * 0.12f);
                g.strokePath (p, stroke);
                line ({ x + w * 0.94f, y + h * 0.08f },
                      { x + w * 0.94f, y + h * 0.92f });
                break;
            }
            case trazo::Effect::Throw:
            {
                // Flecha que salta y rebota cada vez mas bajo.
                juce::Path p;
                p.startNewSubPath (x, y + h * 0.85f);
                p.quadraticTo (x + w * 0.20f, y + h * 0.05f,
                               x + w * 0.42f, y + h * 0.85f);
                p.quadraticTo (x + w * 0.58f, y + h * 0.35f,
                               x + w * 0.74f, y + h * 0.85f);
                p.quadraticTo (x + w * 0.84f, y + h * 0.58f,
                               x + w * 0.94f, y + h * 0.85f);
                g.strokePath (p, stroke);
                break;
            }
            case trazo::Effect::Delay:
            {
                // Ecos: barras que se repiten y se apagan.
                const float heights[4] = { 1.0f, 0.72f, 0.48f, 0.28f };
                for (int i = 0; i < 4; ++i)
                {
                    g.setColour (colour.withAlpha (1.0f - 0.22f * (float) i));
                    const float bh = h * heights[i];
                    g.fillRoundedRectangle (x + w * (0.08f + 0.25f * (float) i),
                                            midY - bh * 0.5f, 3.4f, bh, 1.7f);
                }
                break;
            }
            case trazo::Effect::Reverb:
            {
                // Cola difusa: arcos que se abren y se desvanecen.
                for (int i = 0; i < 3; ++i)
                {
                    const float rad = h * (0.22f + 0.24f * (float) i);
                    juce::Path p;
                    p.addArc (x + w * 0.18f - rad, midY - rad,
                              rad * 2.0f, rad * 2.0f,
                              -0.9f, 0.9f, true);
                    g.setColour (colour.withAlpha (1.0f - 0.28f * (float) i));
                    g.strokePath (p, stroke);
                }
                g.setColour (colour);
                g.fillEllipse (x + w * 0.12f, midY - 2.6f, 5.2f, 5.2f);
                break;
            }
            case trazo::Effect::Reverse:
            {
                // Flecha que vuelve: curva invertida con punta atras.
                juce::Path p;
                p.startNewSubPath (x + w * 0.95f, y + h * 0.85f);
                p.cubicTo (x + w * 0.55f, y + h * 0.85f,
                           x + w * 0.45f, y + h * 0.15f,
                           x + w * 0.12f, y + h * 0.15f);
                g.strokePath (p, stroke);
                arrowHead ({ x + w * 0.08f, y + h * 0.15f }, -1.0f, 0.0f);
                break;
            }
            case trazo::Effect::Stutter:
            {
                // Barras repetidas iguales, como el corte al tempo.
                for (int i = 0; i < 4; ++i)
                    g.fillRoundedRectangle (x + w * (0.06f + 0.26f * (float) i),
                                            y + h * 0.14f, 4.2f, h * 0.72f, 2.0f);
                break;
            }
            case trazo::Effect::Tape:
            {
                // Carrete de cinta con buje y radios.
                const auto reel = juce::Rectangle<float> (h, h)
                                      .withCentre (r.getCentre());
                g.drawEllipse (reel.reduced (1.2f), 2.3f);
                g.fillEllipse (reel.getCentreX() - 2.4f,
                               reel.getCentreY() - 2.4f, 4.8f, 4.8f);
                for (int i = 0; i < 3; ++i)
                {
                    const float a = (float) i * 2.094f + 0.5f;
                    line ({ reel.getCentreX() + std::cos (a) * h * 0.16f,
                            reel.getCentreY() + std::sin (a) * h * 0.16f },
                          { reel.getCentreX() + std::cos (a) * h * 0.40f,
                            reel.getCentreY() + std::sin (a) * h * 0.40f });
                }
                break;
            }
            case trazo::Effect::Doubler:
            {
                // Dos ondas gemelas desfasadas.
                for (int voice = 0; voice < 2; ++voice)
                {
                    juce::Path p;
                    const float baseY = midY + (voice == 0 ? -h * 0.18f
                                                           : h * 0.18f);
                    const float phase = voice == 0 ? 0.0f : 1.4f;
                    for (int i = 0; i <= 24; ++i)
                    {
                        const float t = (float) i / 24.0f;
                        const float px = x + w * t;
                        const float py = baseY
                            + std::sin (t * 9.4f + phase) * h * 0.16f;
                        if (i == 0) p.startNewSubPath (px, py);
                        else        p.lineTo (px, py);
                    }
                    g.setColour (colour.withAlpha (voice == 0 ? 1.0f : 0.55f));
                    g.strokePath (p, stroke);
                }
                break;
            }
            case trazo::Effect::Octave:
            {
                // Flecha arriba (aire) y flecha abajo (peso).
                line ({ x + w * 0.32f, y + h * 0.88f },
                      { x + w * 0.32f, y + h * 0.16f });
                arrowHead ({ x + w * 0.32f, y + h * 0.10f }, 0.0f, -1.0f);
                g.setColour (colour.withAlpha (0.6f));
                line ({ x + w * 0.68f, y + h * 0.12f },
                      { x + w * 0.68f, y + h * 0.84f });
                arrowHead ({ x + w * 0.68f, y + h * 0.90f }, 0.0f, 1.0f);
                break;
            }
            case trazo::Effect::Phone:
            {
                // Banda angosta: campana entre dos paredes.
                line ({ x + w * 0.14f, y + h * 0.08f },
                      { x + w * 0.14f, y + h * 0.92f });
                line ({ x + w * 0.86f, y + h * 0.08f },
                      { x + w * 0.86f, y + h * 0.92f });
                juce::Path p;
                p.startNewSubPath (x + w * 0.14f, y + h * 0.88f);
                p.cubicTo (x + w * 0.38f, y + h * 0.88f,
                           x + w * 0.40f, y + h * 0.14f,
                           x + w * 0.50f, y + h * 0.14f);
                p.cubicTo (x + w * 0.60f, y + h * 0.14f,
                           x + w * 0.62f, y + h * 0.88f,
                           x + w * 0.86f, y + h * 0.88f);
                g.strokePath (p, stroke);
                break;
            }
            default:
                break;
        }
    }

    // Guarda pampas: rombos escalonados tejidos, franja firma de
    // GAUCHO PLUGINS. Se dibuja una vez en una imagen cacheada y se
    // repite arriba y abajo del panel. Bordo, negro, crema y tierra.
    juce::Image makeGuardaImage (int width, int height)
    {
        juce::Image image (juce::Image::ARGB, std::max (1, width),
                           std::max (1, height), true);
        juce::Graphics g (image);
        const juce::Colour bordo { 0xff7a1e2e };
        const juce::Colour negro { 0xff14100d };
        const juce::Colour crema { 0xfff0e6d2 };
        const juce::Colour tierraC { 0xffb07a45 };
        g.fillAll (negro);
        const float tile = 30.0f;
        const float cy = (float) height * 0.5f;
        auto diamond = [&] (float cx, float rx, float ry, juce::Colour c)
        {
            juce::Path p;
            p.startNewSubPath (cx, cy - ry);
            p.lineTo (cx + rx, cy);
            p.lineTo (cx, cy + ry);
            p.lineTo (cx - rx, cy);
            p.closeSubPath();
            g.setColour (c);
            g.fillPath (p);
        };
        // Lineas tejidas superior/inferior.
        g.setColour (negro);
        g.fillRect (0.0f, 0.0f, (float) width, 2.0f);
        g.fillRect (0.0f, (float) height - 2.0f, (float) width, 2.0f);
        g.setColour (crema.withAlpha (0.85f));
        g.fillRect (0.0f, 2.5f, (float) width, 1.0f);
        g.fillRect (0.0f, (float) height - 3.5f, (float) width, 1.0f);
        for (float cx = tile * 0.5f; cx < (float) width + tile; cx += tile)
        {
            // Rombos anidados con escalones: crema, negro, tierra, bordo.
            diamond (cx, 11.0f, cy - 2.0f, tierraC);
            diamond (cx, 8.0f, cy - 4.0f, bordo);
            diamond (cx, 5.0f, cy - 6.0f, crema);
            diamond (cx, 2.4f, 2.6f, negro);
            // Escalones laterales entre rombos (el tejido).
            for (int s = -1; s <= 1; s += 2)
            {
                const float sx = cx + (float) s * tile * 0.5f;
                g.setColour (crema);
                g.fillRect (sx - 1.6f, cy - 1.6f, 3.2f, 3.2f);
                g.setColour (negro);
                g.fillRect (sx - 4.6f, cy - 4.6f, 2.6f, 2.6f);
                g.fillRect (sx + 2.0f, cy + 2.0f, 2.6f, 2.6f);
                g.setColour (tierraC);
                g.fillRect (sx + 2.0f, cy - 4.6f, 2.6f, 2.6f);
                g.fillRect (sx - 4.6f, cy + 2.0f, 2.6f, 2.6f);
            }
        }
        return image;
    }

    // Ayuda de una linea para el knob que se esta tocando.
    juce::String knobHelp (trazo::Effect effect, int knobIndex)
    {
        if (knobIndex == 0)
            return "MIX: cuanto del efecto se mezcla sobre la voz seca. "
                   "Escuchalo solo con DELTA.";
        const auto name = juce::String (
            trazo::effectParamName (effect, knobIndex - 1));
        return juce::String (trazo::effectName (effect)) + " - " + name
               + ": ajusta y escucha en el lugar; la zona seleccionada "
                 "guarda su propio valor.";
    }
}

juce::Colour TrazoEditor::colourForEffect (trazo::Effect e)
{
    // Un color por efecto: tarjeta activa, zona pintada y knob.
    // Saturados para leerse sobre el panel claro y el escenario.
    switch (e)
    {
        case trazo::Effect::Swell:   return juce::Colour (0xff7c5cff);
        case trazo::Effect::Throw:   return juce::Colour (0xffec4899);
        case trazo::Effect::Delay:   return juce::Colour (0xff3b82f6);
        case trazo::Effect::Reverb:  return juce::Colour (0xffc026d3);
        case trazo::Effect::Reverse: return juce::Colour (0xff6366f1);
        case trazo::Effect::Stutter: return juce::Colour (0xff0891b2);
        case trazo::Effect::Tape:    return juce::Colour (0xffd97706);
        case trazo::Effect::Doubler: return juce::Colour (0xff059669);
        case trazo::Effect::Octave:  return juce::Colour (0xff64748b);
        case trazo::Effect::Phone:   return juce::Colour (0xffca8a04);
        default:                     return accent;
    }
}

// ------------------------------------------------------------ LookAndFeel

void TrazoEditor::TrazoLookAndFeel::drawRotarySlider (
    juce::Graphics& g, int x, int y, int width, int height,
    float pos, float startAngle, float endAngle, juce::Slider& slider)
{
    auto bounds = juce::Rectangle<float> ((float) x, (float) y,
                                          (float) width, (float) height).reduced (6.0f);
    const float diameter = std::min (bounds.getWidth(), bounds.getHeight());
    auto knob = juce::Rectangle<float> (diameter, diameter).withCentre (bounds.getCentre());
    const auto centre = knob.getCentre();
    const float radius = diameter * 0.5f;
    const auto colour = slider.findColour (juce::Slider::rotarySliderFillColourId);
    const float angle = startAngle + pos * (endAngle - startAngle);

    auto arc = [&] (float from, float to)
    {
        juce::Path p;
        p.addArc (centre.x - radius, centre.y - radius, radius * 2.0f, radius * 2.0f,
                  from, to, true);
        return p;
    };
    const juce::PathStrokeType stroke (3.0f, juce::PathStrokeType::curved,
                                       juce::PathStrokeType::rounded);
    g.setColour (juce::Colour (0xff3d2f22));
    g.strokePath (arc (startAngle, endAngle), stroke);
    if (pos > 0.001f)
    {
        g.setColour (colour);
        g.strokePath (arc (startAngle, angle), stroke);
    }
    auto body = knob.reduced (radius * 0.22f);
    const float r2 = body.getWidth() * 0.5f;
    // Plata/crema (El Pampa) con sombra barata, sin gradientes.
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (body.translated (0.0f, 2.0f));
    g.setColour (juce::Colour (0xffa89e8d));
    g.fillEllipse (body);
    g.setColour (juce::Colour (0xffe9e1d0));
    g.fillEllipse (body.reduced (r2 * 0.18f).translated (0.0f, -r2 * 0.10f));
    g.setColour (panelEdge);
    g.drawEllipse (body.reduced (0.5f), 1.0f);
    juce::Path pointer;
    pointer.startNewSubPath (centre.x + std::sin (angle) * r2 * 0.35f,
                             centre.y - std::cos (angle) * r2 * 0.35f);
    pointer.lineTo (centre.x + std::sin (angle) * r2 * 0.82f,
                    centre.y - std::cos (angle) * r2 * 0.82f);
    g.setColour (juce::Colour (0xff2a211a));
    g.strokePath (pointer, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
}

void TrazoEditor::TrazoLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    const float radius = bounds.getHeight() * 0.5f;
    if (button.getToggleState())
    {
        const auto fill = backgroundColour == juce::Colour() ? cream : backgroundColour;
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, radius);
        return;
    }
    g.setColour (down ? panelEdge
                      : highlighted ? panel2.brighter (0.25f) : panel2);
    g.fillRoundedRectangle (bounds, radius);
    g.setColour (panelEdge.withAlpha (0.8f));
    g.drawRoundedRectangle (bounds, radius, 1.0f);
}

void TrazoEditor::TrazoLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool highlighted, bool)
{
    const bool lightToggle = button.getToggleState()
        && button.findColour (juce::TextButton::buttonOnColourId)
               .getBrightness() > 0.6f;
    g.setColour (lightToggle ? juce::Colour (0xff241a12)
                 : button.getToggleState() ? juce::Colours::white
                 : highlighted ? textMain : textMuted);
    g.setFont (getTextButtonFont (button, button.getHeight()));
    g.drawText (button.getButtonText(), button.getLocalBounds(),
                juce::Justification::centred, true);
}

juce::Font TrazoEditor::TrazoLookAndFeel::getTextButtonFont (juce::TextButton&, int)
{
    return font (12.5f, true, 0.03f);
}

// ------------------------------------------------------------ EffectPill

void TrazoEditor::EffectPill::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const float radius = bounds.getHeight() * 0.5f;
    if (selected)
    {
        g.setColour (cream);
        g.fillRoundedRectangle (bounds, radius);
    }
    else
    {
        g.setColour (isMouseOver() ? panel2.brighter (0.3f) : panel2);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (panelEdge.withAlpha (isMouseOver() ? 1.0f : 0.65f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
    }
    const float iconH = std::min (22.0f, bounds.getHeight() * 0.58f);
    auto iconArea = juce::Rectangle<float> (30.0f, iconH)
        .withCentre ({ bounds.getX() + 24.0f, bounds.getCentreY() });
    drawEffectIcon (g, effect, iconArea,
                    selected ? juce::Colour (0xff241a12) : colour);
    g.setColour (selected ? juce::Colour (0xff241a12) : textMain);
    g.setFont (font (11.0f, true, 0.05f));
    g.drawText (trazo::effectName (effect),
                bounds.withTrimmedLeft (44.0f).toNearestInt(),
                juce::Justification::centredLeft, false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void TrazoEditor::EffectPill::mouseDown (const juce::MouseEvent&)
{
    if (onSelect)
        onSelect (effect);
}

// ------------------------------------------------------------ WaveformView

void TrazoEditor::WaveformView::rebuildPyramid()
{
    // Niveles superiores desde el base: O(n) total, una vez por cambio
    // de captura, nunca por frame ni por zoom.
    while (pyramid.size() > 1)
        pyramid.pop_back();
    if (pyramid.empty() || pyramid[0].size() < 2)
        return;
    while (pyramid.back().size() > 256)
    {
        const auto& prev = pyramid.back();
        std::vector<float> next ((prev.size() + 1) / 2);
        for (std::size_t i = 0; i < next.size(); ++i)
            next[i] = std::max (prev[i * 2],
                                i * 2 + 1 < prev.size() ? prev[i * 2 + 1] : 0.0f);
        pyramid.push_back (std::move (next));
    }
}

void TrazoEditor::WaveformView::setPeaks (std::vector<float> basePeaks,
                                          double durationSec, double newBpm,
                                          double newStartPpq, int newTimeSig)
{
    if (std::abs (durationSec - durationSeconds) > 0.5)
    {
        viewStart = 0.0;
        viewDuration = 0.0;
    }
    durationSeconds = durationSec;
    bpm = newBpm;
    startPpq = newStartPpq;
    timeSigNumerator = juce::jmax (1, newTimeSig);
    pyramid.clear();
    pyramid.push_back (std::move (basePeaks));
    rebuildPyramid();
    clampView();
    invalidate();
}

void TrazoEditor::WaveformView::appendPeaks (const std::vector<float>& more,
                                             double durationSec)
{
    if (pyramid.empty())
        pyramid.emplace_back();
    pyramid[0].insert (pyramid[0].end(), more.begin(), more.end());
    durationSeconds = durationSec;
    rebuildPyramid();
    clampView();
    invalidate();
}

void TrazoEditor::WaveformView::setTiming (double newBpm, double newStartPpq,
                                           int newTimeSig)
{
    bpm = newBpm;
    startPpq = newStartPpq;
    timeSigNumerator = juce::jmax (1, newTimeSig);
    invalidate();
}

void TrazoEditor::WaveformView::setRegions (
    const std::vector<trazo::Region>& newRegions, int selectedIndex)
{
    regions = newRegions;
    selected = selectedIndex;
    invalidate();
}

void TrazoEditor::WaveformView::setPlayhead (double offsetSeconds)
{
    if (std::abs (offsetSeconds - playheadSeconds) < 0.004)
        return;
    const float oldX = playheadSeconds >= 0.0 ? secondsToX (playheadSeconds) : -100.0f;
    playheadSeconds = offsetSeconds;
    if (isZoomed() && playheadSeconds >= viewStart + viewDuration
        && playheadSeconds <= durationSeconds)
    {
        viewStart = playheadSeconds;
        clampView();
        invalidate();
        return;
    }
    // Si el playhead cruzo a otro bloque de 4 compases, el resaltado
    // de seccion se mueve: repintar todo una vez por bloque (es solo
    // blitear la imagen cacheada, sigue siendo barato).
    if (bpm > 0.0 && playheadSeconds >= 0.0)
    {
        const double ppq = startPpq + playheadSeconds / (60.0 / bpm);
        const int block = trazo::barBlockForBar (
            trazo::barForPpq (ppq, timeSigNumerator)).index;
        if (block != currentBlockIndex)
        {
            currentBlockIndex = block;
            repaint();
            return;
        }
    }
    else if (currentBlockIndex != -1000000)
    {
        currentBlockIndex = -1000000;
        repaint();
        return;
    }
    // Solo se repinta la franja del playhead, no la onda entera.
    const float newX = playheadSeconds >= 0.0 ? secondsToX (playheadSeconds) : -100.0f;
    const int x1 = (int) std::floor (std::min (oldX, newX)) - 3;
    const int x2 = (int) std::ceil (std::max (oldX, newX)) + 3;
    repaint (x1, 0, std::max (1, x2 - x1), getHeight());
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
    const double ratio = oldView > 0.0 ? (centre - viewStart) / oldView : 0.5;
    viewDuration = newView >= durationSeconds ? 0.0 : newView;
    viewStart = centre - ratio * newView;
    clampView();
    invalidate(); // zoom = redibujar desde la piramide, O(pixels)
}

void TrazoEditor::WaveformView::zoomFit()
{
    viewStart = 0.0;
    viewDuration = 0.0;
    invalidate();
}

juce::Rectangle<float> TrazoEditor::WaveformView::rulerArea() const
{
    return getLocalBounds().toFloat().withHeight (32.0f);
}

juce::Rectangle<float> TrazoEditor::WaveformView::scrollArea() const
{
    return getLocalBounds().toFloat().removeFromBottom (12.0f);
}

juce::Rectangle<float> TrazoEditor::WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().withTrimmedTop (32.0f).withTrimmedBottom (12.0f);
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
    return juce::jlimit (0.0, durationSeconds, (snappedPpq - startPpq) * beatSec);
}

float TrazoEditor::WaveformView::peakInRange (double t0, double t1) const
{
    if (pyramid.empty() || pyramid[0].empty())
        return 0.0f;
    // Nivel cuyo bucket (2^n ms) no supera el ancho del pixel:
    // como mucho unos pocos buckets por pixel, siempre.
    const double spanMs = std::max (0.001, (t1 - t0) * 1000.0);
    std::size_t level = 0;
    while (level + 1 < pyramid.size()
           && (double) (1u << (level + 1)) <= spanMs)
        ++level;
    const double bucketMs = (double) (1u << level);
    const auto& peaks = pyramid[level];
    long a = (long) std::floor (t0 * 1000.0 / bucketMs);
    long b = (long) std::floor (t1 * 1000.0 / bucketMs);
    a = std::max (0L, std::min (a, (long) peaks.size() - 1));
    b = std::max (a, std::min (b, (long) peaks.size() - 1));
    float peak = 0.0f;
    for (long i = a; i <= b; ++i)
        peak = std::max (peak, peaks[(std::size_t) i]);
    return peak;
}

void TrazoEditor::WaveformView::rebuildCache()
{
    cacheDirty = false;
    const auto bounds = getLocalBounds();
    if (bounds.isEmpty())
        return;
    const float scale = juce::jlimit (1.0f, 2.0f,
        juce::Component::getApproximateScaleFactorForComponent (this));
    cache = juce::Image (juce::Image::ARGB,
                         (int) (bounds.getWidth() * scale),
                         (int) (bounds.getHeight() * scale), true);
    juce::Graphics g (cache);
    g.addTransform (juce::AffineTransform::scale (scale));

    auto area = waveArea();
    const auto full = getLocalBounds().toFloat();
    // Escenario oscuro sobre el panel claro, con sombra suave.
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (full.translated (0.0f, 3.0f), 14.0f);
    g.setColour (stageA);
    g.fillRoundedRectangle (full, 14.0f);

    if (durationSeconds <= 0.0 || pyramid.empty() || pyramid[0].empty())
    {
        g.setColour (juce::Colours::white);
        g.setFont (font (19.0f, true));
        g.drawText ("Arrastra tu voz aca o dale play para capturar",
                    getLocalBounds().withTrimmedBottom (24),
                    juce::Justification::centredBottom, true);
        g.setColour (stageText);
        g.setFont (font (13.0f));
        g.drawText ("Suelta un WAV, AIFF, FLAC o MP3, o reproduce la pista "
                    "y el plugin captura la pasada",
                    getLocalBounds().withTrimmedTop (24),
                    juce::Justification::centredTop, true);
        g.setColour (stageEdge);
        g.drawRoundedRectangle (full.reduced (0.5f), 14.0f, 1.0f);
        return;
    }

    const double view = viewSeconds();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.44f;

    // ---- Secciones de 4 compases: fondo alternado segun la
    // numeracion real del DAW (1-4, 5-8, 9-12, 13-16...). Va en la
    // imagen cacheada: cero costo por frame, correcto en todo zoom.
    if (bpm > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const double blockBeats = 4.0 * (double) timeSigNumerator;
        const double startBeat = startPpq + viewStart / beatSec;
        const double endBeat = startPpq + (viewStart + view) / beatSec;
        const long firstBlock = (long) std::floor (startBeat / blockBeats);
        const long lastBlock = (long) std::floor (endBeat / blockBeats);
        // Recorte a las esquinas redondeadas del escenario.
        juce::Path stageClip;
        stageClip.addRoundedRectangle (full, 14.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (stageClip);
        for (long block = firstBlock; block <= lastBlock; ++block)
        {
            const double blockStartBeat = (double) block * blockBeats;
            const float x1 = secondsToX ((blockStartBeat - startPpq) * beatSec);
            const float x2 = secondsToX (
                (blockStartBeat + blockBeats - startPpq) * beatSec);
            const int firstBar = (int) block * 4 + 1;
            const bool alternate = trazo::barBlockForBar (firstBar).alternate;
            g.setColour (alternate ? stageB : stageA);
            g.fillRect (std::max (x1, full.getX()), full.getY(),
                        std::min (x2, full.getRight())
                            - std::max (x1, full.getX()),
                        full.getHeight());
            // Linea divisoria marcada al empezar cada seccion.
            if (x1 > full.getX() + 1.0f && x1 < full.getRight())
            {
                g.setColour (juce::Colours::white.withAlpha (0.22f));
                g.fillRect (x1 - 0.75f, full.getY(), 1.5f, full.getHeight());
            }
            // Rombito guarda marcando el inicio de cada bloque.
            if (x1 > full.getX() + 6.0f && x1 < full.getRight() - 6.0f)
            {
                juce::Path rombo;
                rombo.startNewSubPath (x1, 3.0f);
                rombo.lineTo (x1 + 5.0f, 9.0f);
                rombo.lineTo (x1, 15.0f);
                rombo.lineTo (x1 - 5.0f, 9.0f);
                rombo.closeSubPath();
                g.setColour (gold.withAlpha (0.9f));
                g.strokePath (rombo, juce::PathStrokeType (1.1f));
                g.fillEllipse (x1 - 1.2f, 7.8f, 2.4f, 2.4f);
            }
            // Etiqueta del bloque en la regla: "9-12", "13-16"...
            const float labelX = std::max (x1, full.getX());
            if (x2 - labelX > 52.0f)
            {
                g.setColour (stageText);
                g.setFont (font (10.5f, true, 0.05f));
                g.drawText (juce::String (
                                trazo::barBlockLabel (firstBar)),
                            (int) labelX + 7, 4, 64, 14,
                            juce::Justification::topLeft, false);
            }
        }
    }

    // Rejilla de compases/tiempos (fina, sobre las bandas).
    if (bpm > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const double pxPerBeat = area.getWidth() * beatSec / view;
        const double stepBeats = pxPerBeat > 90.0 ? 0.25
                                 : pxPerBeat > 26.0 ? 1.0
                                 : (double) timeSigNumerator;
        const double startBeat = startPpq + viewStart / beatSec;
        const double endBeat = startPpq + (viewStart + view) / beatSec;
        const long first = (long) std::ceil (startBeat / stepBeats - 0.0001);
        const long last = (long) std::floor (endBeat / stepBeats + 0.0001);
        for (long step = first; step <= last; ++step)
        {
            const double beat = (double) step * stepBeats;
            const float x = secondsToX ((beat - startPpq) * beatSec);
            const long beatInt = std::lround (beat);
            const bool isBeat = std::abs (beat - (double) beatInt) < 0.001;
            const bool isBar = isBeat
                && ((beatInt % timeSigNumerator) + timeSigNumerator)
                       % timeSigNumerator == 0;
            g.setColour (juce::Colours::white.withAlpha (
                isBar ? 0.13f : isBeat ? 0.05f : 0.025f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            if (isBar && pxPerBeat * timeSigNumerator > 34.0)
            {
                // Numero de compas bajo la etiqueta del bloque.
                g.setColour (stageText.withAlpha (0.85f));
                g.setFont (font (10.0f, true));
                g.drawText (juce::String (
                                trazo::barForPpq (beat, timeSigNumerator)),
                            (int) x + 5, 17, 40, 13,
                            juce::Justification::topLeft, false);
            }
            else if (isBeat && pxPerBeat > 52.0)
            {
                const long inBar = ((beatInt % timeSigNumerator)
                                    + timeSigNumerator) % timeSigNumerator + 1;
                g.setColour (stageText.withAlpha (0.6f));
                g.setFont (font (9.5f, true));
                g.drawText (juce::String (
                                trazo::barForPpq (beat, timeSigNumerator))
                                + "." + juce::String (inBar),
                            (int) x + 4, 18, 40, 12,
                            juce::Justification::topLeft, false);
            }
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.fillRect (area.getX(), midY, area.getWidth(), 1.0f);

    // Zonas: bloque de color translucido con nombre. Nada mas.
    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        const auto& r = regions[i];
        const float x1 = secondsToX (r.start);
        const float x2 = secondsToX (r.end);
        if (x2 < area.getX() || x1 > area.getRight())
            continue;
        const auto colour = colourFor ? colourFor (r.effect) : accent;
        const bool isSelected = (int) i == selected;
        auto rect = juce::Rectangle<float> (x1, area.getY() + 3.0f,
                                            std::max (3.0f, x2 - x1),
                                            area.getHeight() - 6.0f);
        // Zona dorada translucida; el color del efecto queda en el
        // borde y en el punto del chip (referencias FACON/Voxgaucho).
        g.setColour (gold.withAlpha (isSelected ? 0.30f : 0.20f));
        g.fillRoundedRectangle (rect, 6.0f);
        g.setColour (colour.withAlpha (isSelected ? 1.0f : 0.8f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 6.0f, isSelected ? 1.6f : 1.0f);
        if (rect.getWidth() > 74.0f)
        {
            auto chip = juce::Rectangle<float> (rect.getX() + 6.0f,
                                                rect.getY() + 6.0f,
                                                std::min (118.0f, rect.getWidth() - 12.0f),
                                                19.0f);
            g.setColour (gold.withAlpha (0.92f));
            g.fillRoundedRectangle (chip, 9.5f);
            g.setColour (colour);
            g.fillEllipse (chip.getX() + 7.0f, chip.getCentreY() - 3.0f, 6.0f, 6.0f);
            g.setColour (juce::Colour (0xff241a12));
            g.setFont (font (9.5f, true, 0.07f));
            g.drawText (trazo::effectName (r.effect),
                        chip.withTrimmedLeft (17.0f).toNearestInt(),
                        juce::Justification::centredLeft, false);
        }
    }

    // Onda dorada/crema: columnas desde la piramide, O(pixels),
    // tierra -> dorado -> crema segun energia, en la cache.
    const int columns = std::max (2, (int) (area.getWidth() / 2.0f));
    const juce::Colour lowInk  { 0xff8a6a42 };
    const juce::Colour midInk  { 0xffd9a441 };
    for (int px = 0; px < columns; ++px)
    {
        const double t0 = viewStart + view * (double) px / (double) columns;
        const double t1 = viewStart + view * (double) (px + 1) / (double) columns;
        const float amp = std::max (0.012f, peakInRange (t0, t1));
        const float x = area.getX() + (float) px * 2.0f;
        const float h = amp * halfH;
        const auto ink = amp < 0.45f
            ? lowInk.interpolatedWith (midInk, amp / 0.45f)
            : midInk.interpolatedWith (waveInk,
                                       std::min (1.0f, (amp - 0.45f) / 0.55f));
        g.setColour (ink);
        g.fillRect (x, midY - h, 1.4f, h * 2.0f);
    }

    // Scrollbar de zoom.
    auto scroll = scrollArea().reduced (10.0f, 3.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.fillRoundedRectangle (scroll, 3.0f);
    const float thumbX = scroll.getX()
        + scroll.getWidth() * (float) (viewStart / durationSeconds);
    const float thumbW = std::max (28.0f,
        scroll.getWidth() * (float) (view / durationSeconds));
    g.setColour (gold.withAlpha (0.8f));
    g.fillRoundedRectangle (thumbX, scroll.getY(),
                            std::min (thumbW, scroll.getRight() - thumbX),
                            scroll.getHeight(), 3.0f);
    g.setColour (stageEdge);
    g.drawRoundedRectangle (full.reduced (0.5f), 14.0f, 1.0f);
}

void TrazoEditor::WaveformView::paint (juce::Graphics& g)
{
    if (cacheDirty || ! cache.isValid())
        rebuildCache();
    if (cache.isValid())
        g.drawImage (cache, getLocalBounds().toFloat());
    setMouseCursor (tool == Tool::Eraser ? juce::MouseCursor::PointingHandCursor
                                         : juce::MouseCursor::CrosshairCursor);

    auto area = waveArea();
    // Seccion actual (bloque de 4 compases del playhead): tinte
    // apenas mas claro + borde superior luminoso. Overlay barato;
    // al cruzar de bloque se repinta todo una vez (ver setPlayhead).
    if (bpm > 0.0 && playheadSeconds >= 0.0 && durationSeconds > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const double blockBeats = 4.0 * (double) timeSigNumerator;
        const double ppq = startPpq + playheadSeconds / beatSec;
        const double blockStartBeat =
            std::floor (ppq / blockBeats) * blockBeats;
        const float x1 = std::max (secondsToX (
            (blockStartBeat - startPpq) * beatSec), 0.0f);
        const float x2 = std::min (secondsToX (
            (blockStartBeat + blockBeats - startPpq) * beatSec),
            (float) getWidth());
        if (x2 > x1)
        {
            g.setColour (juce::Colours::white.withAlpha (0.055f));
            g.fillRect (x1, 0.0f, x2 - x1, (float) getHeight() - 12.0f);
            g.setColour (gold.withAlpha (0.9f));
            g.fillRect (x1, 0.0f, x2 - x1, 2.0f);
        }
    }
    // Arrastre en curso (pincel o goma): overlay barato sobre la cache.
    if (dragging)
    {
        const float x1 = secondsToX (std::min (dragStart, dragNow));
        const float x2 = secondsToX (std::max (dragStart, dragNow));
        auto rect = juce::Rectangle<float> (x1, area.getY() + 3.0f,
                                            std::max (3.0f, x2 - x1),
                                            area.getHeight() - 6.0f);
        const auto colour = dragErasing ? juce::Colour (0xffef4444)
            : (colourFor ? colourFor (currentEffect) : accent);
        g.setColour (colour.withAlpha (0.28f));
        g.fillRoundedRectangle (rect, 6.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (rect.reduced (0.5f), 6.0f, 1.4f);
        if (rect.getWidth() > 64.0f)
        {
            g.setFont (font (10.0f, true, 0.08f));
            g.drawText (dragErasing ? "GOMA" : trazo::effectName (currentEffect),
                        rect.reduced (7.0f, 5.0f).toNearestInt(),
                        juce::Justification::topLeft, false);
        }
    }
    // Playhead rojo poncho fino.
    if (playheadSeconds >= viewStart && playheadSeconds <= viewStart + viewSeconds())
    {
        const float x = secondsToX (playheadSeconds);
        g.setColour (juce::Colour (0xffc1272d));
        g.fillRect (x - 0.75f, area.getY(), 1.5f, area.getHeight());
        juce::Path marker;
        marker.addTriangle ({ x - 5.0f, 20.0f }, { x + 5.0f, 20.0f }, { x, 29.0f });
        g.fillPath (marker);
    }
}

bool TrazoEditor::WaveformView::erasingNow (const juce::MouseEvent& e) const
{
    return tool == Tool::Eraser || e.mods.isRightButtonDown();
}

void TrazoEditor::WaveformView::repaintDragArea (double a, double b)
{
    const int x1 = (int) std::floor (secondsToX (std::min (a, b))) - 4;
    const int x2 = (int) std::ceil (secondsToX (std::max (a, b))) + 4;
    repaint (x1, 0, std::max (1, x2 - x1), getHeight());
}

void TrazoEditor::WaveformView::mouseDown (const juce::MouseEvent& e)
{
    if (durationSeconds <= 0.0)
        return;
    if (scrollArea().contains (e.position))
    {
        scrolling = true;
        const auto scroll = scrollArea().reduced (10.0f, 3.0f);
        const double ratio = juce::jlimit (0.0, 1.0,
            (double) (e.position.x - scroll.getX()) / scroll.getWidth());
        viewStart = ratio * durationSeconds - viewSeconds() * 0.5;
        clampView();
        invalidate();
        return;
    }
    if (rulerArea().contains (e.position))
    {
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
    repaintDragArea (dragStart, dragNow);
}

void TrazoEditor::WaveformView::mouseDrag (const juce::MouseEvent& e)
{
    if (scrolling)
    {
        const auto scroll = scrollArea().reduced (10.0f, 3.0f);
        const double ratio = juce::jlimit (0.0, 1.0,
            (double) (e.position.x - scroll.getX()) / scroll.getWidth());
        viewStart = ratio * durationSeconds - viewSeconds() * 0.5;
        clampView();
        invalidate();
        return;
    }
    if (panning)
    {
        viewStart = panStartView
            - (double) (e.x - panStartX) / waveArea().getWidth() * viewSeconds();
        clampView();
        invalidate();
        return;
    }
    if (! dragging)
        return;
    const double old = dragNow;
    dragNow = snapSeconds (xToSeconds (e.x));
    if (dragErasing && onEraseRange)
    {
        onEraseRange (std::min (lastErasePos, dragNow),
                      std::max (lastErasePos, dragNow));
        lastErasePos = dragNow;
    }
    repaintDragArea (std::min ({ dragStart, old, dragNow }),
                     std::max ({ dragStart, old, dragNow }));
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
        if (onEraseEnd)
            onEraseEnd(); // recien aca se sincroniza y re-renderiza
    }
    else if (b - a < 0.05)
    {
        if (onClickAt) onClickAt (xToSeconds (e.x));
    }
    else if (onPaintRegion)
    {
        onPaintRegion (a, b);
    }
    repaintDragArea (a, b);
}

void TrazoEditor::WaveformView::mouseWheelMove (const juce::MouseEvent& e,
                                                const juce::MouseWheelDetails& wheel)
{
    if (durationSeconds <= 0.0)
        return;
    if (e.mods.isShiftDown())
    {
        viewStart -= wheel.deltaY * viewSeconds() * 0.35;
        clampView();
        invalidate();
        return;
    }
    zoomBy (std::pow (1.35, wheel.deltaY * 4.0), xToSeconds (e.x));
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
    const float radius = bounds.getHeight() * 0.5f;
    if (primary && ready)
    {
        // Protagonista bordo con borde dorado: agarrar y soltar.
        g.setColour (isMouseOver() ? accent.brighter (0.15f) : accent);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (gold.withAlpha (0.85f));
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.2f);
    }
    else
    {
        g.setColour (ready && isMouseOver() ? panel2.brighter (0.3f) : panel2);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (ready ? gold.withAlpha (0.8f) : panelEdge);
        g.drawRoundedRectangle (bounds, radius, ready ? 1.3f : 1.0f);
    }
    const bool onAccent = primary && ready;
    const auto ink = onAccent ? juce::Colours::white
                              : ready ? textMain : textMuted;

    // Icono de arrastre: agarre de puntos + flecha que sale.
    const float ix = bounds.getX() + 14.0f;
    const float cy = bounds.getCentreY();
    g.setColour (ink.withAlpha (0.85f));
    for (int col = 0; col < 2; ++col)
        for (int row = 0; row < 3; ++row)
            g.fillEllipse (ix + (float) col * 6.0f,
                           cy - 8.0f + (float) row * 6.5f, 3.2f, 3.2f);
    juce::Path arrow;
    arrow.startNewSubPath (ix + 18.0f, cy);
    arrow.lineTo (ix + 30.0f, cy);
    arrow.startNewSubPath (ix + 25.0f, cy - 4.5f);
    arrow.lineTo (ix + 30.5f, cy);
    arrow.lineTo (ix + 25.0f, cy + 4.5f);
    g.setColour (ink);
    g.strokePath (arrow, juce::PathStrokeType (
        2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    auto textArea = bounds.withTrimmedLeft (52.0f).reduced (2.0f, 3.0f);
    g.setColour (ink);
    g.setFont (font (primary ? 13.5f : 12.5f, true, 0.02f));
    g.drawText (title,
                textArea.withHeight (textArea.getHeight() * 0.55f)
                    .toNearestInt(),
                juce::Justification::bottomLeft, true);
    if (subtitle.isNotEmpty())
    {
        g.setColour (ink.withAlpha (0.75f));
        g.setFont (font (10.5f));
        g.drawText (subtitle,
                    textArea.withTrimmedTop (textArea.getHeight() * 0.55f)
                        .toNearestInt(),
                    juce::Justification::topLeft, true);
    }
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
    setSize (1320, 800);
    setResizeLimits (1080, 660, 1760, 1080);
    setResizable (true, true);
    setWantsKeyboardFocus (true);

    for (std::size_t i = 0; i < effectPills.size(); ++i)
    {
        auto& pill = effectPills[i];
        pill.effect = trazo::kEffects[i];
        pill.colour = colourForEffect (pill.effect);
        pill.onSelect = [this] (trazo::Effect e) { selectEffect (e); };
        addAndMakeVisible (pill);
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
        // Solo local mientras arrastra: sincronizar/renderizar en cada
        // mouse-move era parte de la lentitud. Se sincroniza al soltar.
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
            waveform.setRegions (regions, selectedRegion);
        }
    };
    waveform.onEraseEnd = [this]
    {
        syncRegionsToProcessor();
        updateStatus();
    };
    addAndMakeVisible (waveform);

    for (std::size_t i = 0; i < knobs.size(); ++i)
    {
        auto& knob = knobs[i];
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setRange (0.0, 1.0, 0.001);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setMouseDragSensitivity (180);
        knob.onDragStart = [this, i]
        { setHelp (knobHelp (currentEffect, (int) i)); };
        knob.onValueChange = [this, i]
        {
            setHelp (knobHelp (currentEffect, (int) i));
            trazo::EffectSettings settings;
            settings.mix = (float) knobs[0].getValue();
            for (int k = 0; k < 3; ++k)
                settings.params[(std::size_t) k] =
                    (float) knobs[(std::size_t) k + 1].getValue();
            processor.setEffectSettings (currentEffect, settings);
            if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
                && regions[(std::size_t) selectedRegion].effect == currentEffect)
            {
                regions[(std::size_t) selectedRegion].mix = settings.mix;
                regions[(std::size_t) selectedRegion].params = settings.params;
                // No re-renderizar en cada tick del knob: se sincroniza
                // cuando el gesto se aquieta (timer) o al soltar.
                pendingKnobSync = true;
                lastKnobChangeMs = juce::Time::getMillisecondCounter();
            }
            updateKnobLabels();
        };
        knob.onDragEnd = [this]
        {
            if (pendingKnobSync)
            {
                pendingKnobSync = false;
                syncRegionsToProcessor();
            }
        };
        addAndMakeVisible (knob);
        knobLabels[i].setColour (juce::Label::textColourId, textMain);
        knobLabels[i].setFont (font (11.5f, true, 0.03f));
        knobLabels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (knobLabels[i]);
    }

    effectTitleLabel.setFont (font (15.0f, true, 0.12f));
    effectTitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (effectTitleLabel);
    statusLabel.setColour (juce::Label::textColourId, textMain);
    statusLabel.setFont (font (13.0f, true));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);
    alignLabel.setColour (juce::Label::textColourId, textMuted);
    alignLabel.setFont (font (12.0f));
    alignLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (alignLabel);
    // Ayuda contextual de una linea (efecto/knob seleccionado).
    helpLabel.setColour (juce::Label::textColourId, textMuted);
    helpLabel.setFont (font (12.5f));
    helpLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (helpLabel);

    brushButton.setClickingTogglesState (true);
    eraserButton.setClickingTogglesState (true);
    brushButton.setColour (juce::TextButton::buttonOnColourId, cream);
    eraserButton.setColour (juce::TextButton::buttonOnColourId, accent);
    brushButton.onClick = [this] { setTool (WaveformView::Tool::Brush); };
    eraserButton.onClick = [this] { setTool (WaveformView::Tool::Eraser); };
    loadButton.onClick = [this] { chooseAudioFile(); };
    clearCaptureButton.onClick = [this]
    {
        processor.clearCapture();
        loadedFileName.clear();
        peaksBuiltSamples = 0;
        lastCaptureGeneration = -1;
        exportDirty = true;
        rebuildPeaksFromCapture();
        syncRegionsToProcessor();
        updateStatus();
    };
    clearRegionsButton.onClick = [this]
    {
        pushUndo();
        regions.clear();
        selectedRegion = -1;
        syncRegionsToProcessor();
        updateStatus();
    };
    saveButton.onClick = [this] { saveWavWithChooser(); };
    alignBarDown.onClick = [this]
    { nudgeAlignment (-processor.getTimeSignatureNumerator()); };
    alignBarUp.onClick = [this]
    { nudgeAlignment (processor.getTimeSignatureNumerator()); };
    alignBeatDown.onClick = [this] { nudgeAlignment (-1.0); };
    alignBeatUp.onClick = [this] { nudgeAlignment (1.0); };
    for (auto* button : { &brushButton, &eraserButton, &loadButton,
                          &clearCaptureButton, &clearRegionsButton, &saveButton,
                          &alignBarDown, &alignBeatDown, &alignBeatUp, &alignBarUp })
        addAndMakeVisible (*button);

    for (auto* button : { &mixButton, &deltaButton, &originalButton })
    {
        button->setClickingTogglesState (true);
        button->setRadioGroupId (777);
        button->setColour (juce::TextButton::buttonOnColourId, cream);
        addAndMakeVisible (*button);
    }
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

    presetBox.setTextWhenNothingSelected ("Preset");
    presetBox.setColour (juce::ComboBox::backgroundColourId, panel2);
    presetBox.setColour (juce::ComboBox::textColourId, textMain);
    presetBox.setColour (juce::ComboBox::outlineColourId, panelEdge);
    presetBox.setColour (juce::ComboBox::arrowColourId, gold);
    int presetId = 1;
    for (const auto& preset : trazo::presets())
        presetBox.addItem (preset.name, presetId++);
    presetBox.onChange = [this]
    {
        if (presetBox.getSelectedId() > 0)
            applyPreset (presetBox.getSelectedId() - 1);
    };
    addAndMakeVisible (presetBox);

    // Flechas de preset: recorren los presets reales existentes.
    auto stepPreset = [this] (int step)
    {
        const int count = (int) trazo::presets().size();
        if (count == 0) return;
        const int current = presetBox.getSelectedId() - 1;
        const int next = ((current + step) % count + count) % count;
        presetBox.setSelectedId (next + 1, juce::dontSendNotification);
        applyPreset (next);
        presetBox.setSelectedId (next + 1, juce::dontSendNotification);
    };
    presetPrevButton.onClick = [stepPreset] { stepPreset (-1); };
    presetNextButton.onClick = [stepPreset] { stepPreset (1); };
    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    captureButton.setColour (juce::TextButton::buttonOnColourId, cream);
    captureButton.setClickingTogglesState (true);
    captureButton.setToggleState (true, juce::dontSendNotification);
    captureButton.onClick = [this]
    {
        captureButton.setToggleState (true, juce::dontSendNotification);
        clearCaptureButton.onClick();
    };
    newTakeButton.onClick = [this]
    {
        pushUndo();
        regions.clear();
        selectedRegion = -1;
        clearCaptureButton.onClick();
    };
    for (auto* button : { &presetPrevButton, &presetNextButton,
                          &undoButton, &redoButton,
                          &captureButton, &newTakeButton })
        addAndMakeVisible (*button);

    dragFx.title = "Arrastrar solo FX";
    dragFx.primary = true;
    dragClip.title = "Arrastrar al DAW";
    updateDragButtons();
    dragClip.onDragStart = [this]
    {
        if (renderedFile.existsAsFile())
            performExternalDragDropOfFiles ({ renderedFile.getFullPathName() },
                                            false, &dragClip);
    };
    dragFx.onDragStart = [this]
    {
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
    rebuildPeaksFromCapture();
    updateStatus();
    startTimer (33);
}

TrazoEditor::~TrazoEditor()
{
    stopTimer();
    loadGeneration.fetch_add (1);
    if (loadThread.joinable())
        loadThread.join();
    if (exportThread.joinable())
        exportThread.join();
    setLookAndFeel (nullptr);
}

void TrazoEditor::setTool (WaveformView::Tool tool)
{
    waveform.tool = tool;
    brushButton.setToggleState (tool == WaveformView::Tool::Brush,
                                juce::dontSendNotification);
    eraserButton.setToggleState (tool == WaveformView::Tool::Eraser,
                                 juce::dontSendNotification);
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
}

void TrazoEditor::updateSnapButton()
{
    const char* names[4] = { "Snap off", "Snap compas",
                             "Snap tiempo", "Snap 1/16" };
    snapButton.setButtonText (names[juce::jlimit (0, 3, waveform.snapMode)]);
}

void TrazoEditor::setHelp (const juce::String& text)
{
    if (text == lastHelpText)
        return;
    lastHelpText = text;
    helpLabel.setText (text, juce::dontSendNotification);
}

// Estado visible de los botones de arrastre: listo (con donde
// soltarlo para que caiga en tiempo), preparando o sin zonas.
void TrazoEditor::updateDragButtons()
{
    juce::String fxSub, clipSub;
    if (dragFx.ready)
    {
        fxSub = "solo lo agregado";
        clipSub = "voz + efectos";
        if (dragDropHint.isNotEmpty())
        {
            fxSub += " - " + dragDropHint;
            clipSub += " - " + dragDropHint;
        }
    }
    else if (regions.empty())
    {
        fxSub = "pinta una zona primero";
        clipSub = "pinta una zona primero";
    }
    else
    {
        fxSub = "Preparando...";
        clipSub = "Preparando...";
    }
    if (fxSub != dragFx.subtitle)
    {
        dragFx.subtitle = fxSub;
        dragFx.repaint();
    }
    if (clipSub != dragClip.subtitle)
    {
        dragClip.subtitle = clipSub;
        dragClip.repaint();
    }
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
    syncRegionsToProcessor();
    updateStatus();
}

void TrazoEditor::selectEffect (trazo::Effect effect)
{
    currentEffect = effect;
    waveform.setCurrentEffect (effect);
    for (auto& pill : effectPills)
    {
        const bool now = pill.effect == effect;
        if (pill.selected != now)
        {
            pill.selected = now;
            pill.repaint();
        }
    }
    for (auto& knob : knobs)
        knob.setColour (juce::Slider::rotarySliderFillColourId, gold);
    effectTitleLabel.setText (trazo::effectName (effect),
                              juce::dontSendNotification);
    effectTitleLabel.setColour (juce::Label::textColourId, textMain);
    setHelp (trazo::effectHelp (effect));
    loadKnobsForCurrentEffect();
}

void TrazoEditor::loadKnobsForCurrentEffect()
{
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
    knobLabels[0].setText ("MIX " + juce::String (
                               juce::roundToInt (knobs[0].getValue() * 100)) + "%",
                           juce::dontSendNotification);
    for (int k = 0; k < 3; ++k)
    {
        const auto name = juce::String (trazo::effectParamName (currentEffect, k))
                              .toUpperCase();
        const auto value = juce::String (
            trazo::effectParamDisplay (currentEffect, k,
                                       (float) knobs[(std::size_t) k + 1].getValue()));
        knobLabels[(std::size_t) k + 1].setText (name + " " + value,
                                                 juce::dontSendNotification);
    }
}

void TrazoEditor::syncRegionsToProcessor (bool)
{
    processor.setRegions (regions);
    waveform.setRegions (regions, selectedRegion);
    exportDirty = true;
    dragClip.ready = false;
    dragFx.ready = false;
    dragDropHint.clear();
    updateDragButtons();
    dragClip.repaint();
    dragFx.repaint();
}

// Picos desde la captura en pedazos de 1 s: nunca copiarla entera.
// (V4 copiaba toda la captura y recalculaba picos cada 33 ms mientras
// capturaba: esa era la traba principal y el zoom lento.)
void TrazoEditor::rebuildPeaksFromCapture()
{
    const double bpm = processor.getCaptureBpm() > 0.0 ? processor.getCaptureBpm()
                                                       : processor.getDetectedBpm();
    const int total = processor.getCapturedSamples();
    std::vector<float> peaks;
    peaks.reserve ((std::size_t) (processor.getCaptureDurationSeconds() * 1000.0) + 1);
    const int chunk = (int) std::max (1024.0, processor.getProjectSampleRate());
    for (int start = 0; start < total; start += chunk)
    {
        trazo::StereoBuffer part;
        if (! processor.readCaptureRange (start, chunk, part))
            break;
        auto partPeaks = peaksFromBuffer (part);
        peaks.insert (peaks.end(), partPeaks.begin(), partPeaks.end());
    }
    peaksBuiltSamples = total;
    lastCaptureGeneration = processor.getCaptureGeneration();
    waveform.setPeaks (std::move (peaks), processor.getCaptureDurationSeconds(),
                       bpm, processor.getCaptureStartPpq(),
                       processor.getTimeSignatureNumerator());
    waveform.setRegions (regions, selectedRegion);
}

void TrazoEditor::updateStatus()
{
    juce::String text;
    const bool playing = processor.isTransportPlaying();
    const bool armed = processor.isCaptureArmed();

    const int numeratorNow = juce::jmax (1,
        processor.getTimeSignatureNumerator());
    const double ppqNow = processor.getCurrentPpq();
    const auto section = ppqNow >= 0.0
        ? " - seccion " + juce::String (trazo::barBlockLabel (
              trazo::barForPpq (ppqNow, numeratorNow)))
        : juce::String();
    if (fileDragOver)
        text = "Solta el audio y " + juce::String (trazo::kProductName)
               + " lo carga";
    else if (playing && armed)
        text = "Capturando... " + juce::String (processor.getCaptureDurationSeconds(), 1)
               + "s";
    else if (! processor.hasCapture())
        text = "Carga tu voz o dale play para capturar";
    else if (regions.empty())
        text = "Pinta sobre la onda: el efecto suena puesto en la pista";
    else if (processor.isRenderPending() && ! processor.isRenderReady())
        text = "Aplicando efecto...";
    else if (processor.getMonitorMode() == TrazoProcessor::MonitorMode::Delta)
        text = "DELTA: solo lo que " + juce::String (trazo::kProductName)
               + " agrega" + (playing ? section : juce::String());
    else if (playing && processor.isWetActive())
        text = "Efecto activo en la pista" + section;
    else if (playing)
        text = "Fuera de la zona capturada: suena original" + section;
    else
        text = "Listo: play desde el mismo compas y suena con efecto";

    if (text != lastStatusText)
    {
        lastStatusText = text;
        statusLabel.setText (text, juce::dontSendNotification);
    }

    const int numerator = juce::jmax (1, processor.getTimeSignatureNumerator());
    const double startPpq = processor.getCaptureStartPpq();
    const int bar = (int) std::floor (startPpq / numerator) + 1;
    const int beatInBar = (int) std::floor (std::fmod (startPpq, numerator)) + 1;
    auto alignText = processor.hasCapture()
        ? "Inicio compas " + juce::String (bar) + "." + juce::String (beatInBar)
              + (loadedFileName.isNotEmpty() ? "  " + loadedFileName : "")
        : juce::String ("Inicio -");
    if (alignText != lastAlignText)
    {
        lastAlignText = alignText;
        alignLabel.setText (alignText, juce::dontSendNotification);
    }

    const double bpmNow = processor.getDetectedBpm();
    const auto tempoText = juce::String (juce::roundToInt (bpmNow))
        + "/" + juce::String (numeratorNow);
    if (tempoText != lastTempoText)
    {
        lastTempoText = tempoText;
        repaint (headerBounds);
    }
}

void TrazoEditor::timerCallback()
{
    // Timer liviano: playhead (franja), estado, medidores si suena,
    // picos incrementales si captura, sync de knobs aquietado.
    // Parado y sin cambios: no repinta nada.
    const int generation = processor.getCaptureGeneration();
    const int captured = processor.getCapturedSamples();
    if (generation != lastCaptureGeneration)
    {
        rebuildPeaksFromCapture();
    }
    else if (captured > peaksBuiltSamples)
    {
        const double sr = std::max (1.0, processor.getProjectSampleRate());
        const bool capturing = processor.isCaptureArmed()
                               && processor.isTransportPlaying();
        if (! capturing || captured - peaksBuiltSamples > (int) (sr * 0.25))
        {
            trazo::StereoBuffer part;
            if (processor.readCaptureRange (peaksBuiltSamples,
                                            captured - peaksBuiltSamples, part))
            {
                waveform.appendPeaks (peaksFromBuffer (part),
                                      processor.getCaptureDurationSeconds());
                peaksBuiltSamples = captured;
            }
        }
    }
    else if (captured < peaksBuiltSamples)
    {
        rebuildPeaksFromCapture();
    }

    waveform.setPlayhead (processor.getPlayheadOffsetSeconds());
    updateStatus();

    if (pendingKnobSync
        && juce::Time::getMillisecondCounter() - lastKnobChangeMs > 160)
    {
        pendingKnobSync = false;
        syncRegionsToProcessor();
    }

    if (exportDirty && ! exportBusy.load() && processor.isRenderReady()
        && ! regions.empty())
        prepareExportFilesAsync();

    if (processor.isTransportPlaying()
        || processor.getOutputLevel() > 0.002f
        || processor.getDeltaLevel() > 0.002f)
        repaint (meterBounds);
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
    switch (key.getKeyCode())
    {
        case 'E': case 'e':
            setTool (waveform.tool == WaveformView::Tool::Eraser
                         ? WaveformView::Tool::Brush
                         : WaveformView::Tool::Eraser);
            return true;
        case 'B': case 'b': setTool (WaveformView::Tool::Brush); return true;
        case 'D': case 'd':
            setMonitorMode (processor.getMonitorMode()
                                == TrazoProcessor::MonitorMode::Delta
                            ? TrazoProcessor::MonitorMode::Mix
                            : TrazoProcessor::MonitorMode::Delta);
            return true;
        case 'O': case 'o':
            setMonitorMode (TrazoProcessor::MonitorMode::Original); return true;
        case 'M': case 'm':
            setMonitorMode (TrazoProcessor::MonitorMode::Mix); return true;
        case '+': case '=': waveform.zoomBy (1.7, -1.0); return true;
        case '-': waveform.zoomBy (0.6, -1.0); return true;
        case '0': waveform.zoomFit(); return true;
        default: break;
    }
    if ((key == juce::KeyPress::deleteKey || key == juce::KeyPress::backspaceKey)
        && selectedRegion >= 0 && selectedRegion < (int) regions.size())
    {
        pushUndo();
        regions.erase (regions.begin() + selectedRegion);
        selectedRegion = -1;
        syncRegionsToProcessor();
        updateStatus();
        return true;
    }
    return false;
}

// ------------------------------------------------------------ carga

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
        if (isInterestedInFileDrag ({ path }))
        {
            loadAudioFile (juce::File (path));
            break;
        }
    updateStatus();
    repaint();
}

void TrazoEditor::chooseAudioFile()
{
    auto chooser = std::make_shared<juce::FileChooser> (
        "Cargar voz en FACON",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory),
        "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg");
    juce::Component::SafePointer<TrazoEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode
                              | juce::FileBrowserComponent::canSelectFiles,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();
                              if (safe != nullptr && file != juce::File())
                                  safe->loadAudioFile (file);
                          });
}

void TrazoEditor::loadAudioFile (const juce::File& file)
{
    const double projectSr = processor.getProjectSampleRate() > 0.0
                                 ? processor.getProjectSampleRate() : 44100.0;
    const double currentPpq = processor.getCurrentPpq();
    const int numerator = juce::jmax (1, processor.getTimeSignatureNumerator());
    const double startPpq = currentPpq >= 0.0
        ? std::floor (currentPpq / numerator) * numerator : 0.0;
    const auto fileName = file.getFileName();
    const int generation = loadGeneration.fetch_add (1) + 1;

    if (loadThread.joinable())
        loadThread.join();
    juce::Component::SafePointer<TrazoEditor> safe (this);
    loadThread = std::thread ([safe, file, projectSr, startPpq, fileName, generation]
    {
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader (
            formats.createReaderFor (file));
        if (reader == nullptr || reader->lengthInSamples <= 0
            || reader->sampleRate <= 0.0)
            return;
        const auto fileSamples = juce::jmin (reader->lengthInSamples,
            (juce::int64) (reader->sampleRate * 300.0));
        juce::AudioBuffer<float> raw (
            (int) juce::jmax (1, (int) reader->numChannels), (int) fileSamples);
        reader->read (&raw, 0, (int) fileSamples, 0, true, true);

        trazo::StereoBuffer audio;
        audio.sampleRate = projectSr;
        const double ratio = reader->sampleRate / projectSr;
        const std::size_t outLen = std::min<std::size_t> (
            (std::size_t) (projectSr * 300.0),
            (std::size_t) ((double) fileSamples / ratio));
        for (int c = 0; c < 2; ++c)
        {
            const int srcChannel = std::min (c, raw.getNumChannels() - 1);
            const float* in = raw.getReadPointer (srcChannel);
            audio.ch[(std::size_t) c].resize (outLen);
            for (std::size_t i = 0; i < outLen; ++i)
            {
                const double pos = (double) i * ratio;
                const long idx = (long) pos;
                const float frac = (float) (pos - (double) idx);
                auto at = [&] (long k) -> float
                {
                    return (k < 0 || k >= (long) fileSamples)
                               ? 0.0f : in[(std::size_t) k];
                };
                const float x0 = at (idx - 1), x1 = at (idx),
                            x2 = at (idx + 1), x3 = at (idx + 2);
                audio.ch[(std::size_t) c][i] =
                    x1 + 0.5f * frac * (x2 - x0
                    + frac * (2.0f * x0 - 5.0f * x1 + 4.0f * x2 - x3
                    + frac * (3.0f * (x1 - x2) + x3 - x0)));
            }
        }
        auto peaks = peaksFromBuffer (audio);
        juce::MessageManager::callAsync (
            [safe, audio, peaks, startPpq, fileName, generation]
            {
                if (safe == nullptr
                    || generation != safe->loadGeneration.load())
                    return; // editor cerrado o carga superada: nada que tocar
                safe->processor.loadCaptureAudio (audio, startPpq);
                safe->loadedFileName = fileName;
                safe->peaksBuiltSamples = (int) audio.length();
                safe->lastCaptureGeneration =
                    safe->processor.getCaptureGeneration();
                const double bpm = safe->processor.getCaptureBpm() > 0.0
                    ? safe->processor.getCaptureBpm()
                    : safe->processor.getDetectedBpm();
                safe->waveform.setPeaks (peaks, audio.duration(), bpm, startPpq,
                    safe->processor.getTimeSignatureNumerator());
                safe->waveform.setRegions (safe->regions, safe->selectedRegion);
                safe->exportDirty = true;
                safe->updateStatus();
            });
    });
}

void TrazoEditor::nudgeAlignment (double beats)
{
    if (! processor.hasCapture())
        return;
    const double startPpq = std::max (0.0, processor.getCaptureStartPpq() + beats);
    processor.setCaptureAlignmentPpq (startPpq);
    waveform.setTiming (processor.getCaptureBpm() > 0.0
                            ? processor.getCaptureBpm()
                            : processor.getDetectedBpm(),
                        startPpq, processor.getTimeSignatureNumerator());
    exportDirty = true;
    updateStatus();
}

// ------------------------------------------------------------ export
// Los WAV se preparan en fondo desde el clip ya renderizado por el
// procesador. V4 re-renderizaba todo el DSP en el hilo de mensajes
// al arrastrar/guardar: congelaba el DAW. Ahora arrastrar es instantaneo.

void TrazoEditor::prepareExportFilesAsync()
{
    if (exportBusy.exchange (true))
        return;
    if (exportThread.joinable())
        exportThread.join();
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                   .getChildFile ("FACON");
    // El archivo incluye el pre-roll del swell y silencio donde no
    // hay FX: empieza ANTES de la captura. Nombre e indicacion dicen
    // en que compas soltarlo en la playlist para que caiga en tiempo.
    const int numerator = juce::jmax (1, processor.getTimeSignatureNumerator());
    const double bpm = processor.getCaptureBpm() > 0.0
                           ? processor.getCaptureBpm()
                           : processor.getDetectedBpm();
    const double preRollBeats = bpm > 0.0
        ? trazo::renderPreRollSeconds (regions, bpm) * bpm / 60.0 : 0.0;
    const double clipStartPpq = processor.getCaptureStartPpq() - preRollBeats;
    const int bar = trazo::barForPpq (clipStartPpq, numerator);
    const double beatInBar = clipStartPpq
        - std::floor (clipStartPpq / numerator) * numerator;
    const int beat = (int) std::floor (beatInBar) + 1;
    dragDropHint = clipStartPpq < 0.0
        ? juce::String ("arranca antes del compas 1")
        : "soltalo en el compas " + juce::String (bar)
              + (beat > 1 ? "." + juce::String (beat) : "");
    const auto where = juce::String (bar)
        + (beat > 1 ? "-" + juce::String (beat) : "");
    renderedFile = dir.getChildFile (
        "FACON-clip-desde-compas-" + where + ".wav");
    renderedFxFile = dir.getChildFile (
        "FACON-fx-desde-compas-" + where + ".wav");
    const auto clipFile = renderedFile;
    const auto fxFile = renderedFxFile;
    juce::Component::SafePointer<TrazoEditor> safe (this);
    exportThread = std::thread ([safe, clipFile, fxFile]
    {
        bool ok = false;
        if (safe != nullptr)
            if (auto clip = safe->processor.getExportClip())
                ok = writeWav (clipFile, clip->audio)
                     && writeWav (fxFile, clip->delta);
        juce::MessageManager::callAsync ([safe, ok]
        {
            if (safe == nullptr)
                return;
            safe->exportBusy.store (false);
            safe->exportDirty = ! ok;
            safe->dragClip.ready = ok;
            safe->dragFx.ready = ok;
            safe->updateDragButtons();
            safe->dragClip.repaint();
            safe->dragFx.repaint();
        });
    });
}

void TrazoEditor::saveWavWithChooser()
{
    if (! renderedFile.existsAsFile())
        return;
    auto chooser = std::make_shared<juce::FileChooser> (
        "Guardar clip con efectos",
        juce::File::getSpecialLocation (juce::File::userMusicDirectory)
            .getChildFile ("FACON-voz-con-efectos.wav"),
        "*.wav");
    juce::Component::SafePointer<TrazoEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode
                              | juce::FileBrowserComponent::canSelectFiles,
                          [safe, chooser] (const juce::FileChooser& fc)
                          {
                              const auto target = fc.getResult();
                              if (safe != nullptr && target != juce::File()
                                  && safe->renderedFile.existsAsFile())
                                  safe->renderedFile.copyFileTo (target);
                          });
}

// ------------------------------------------------------------ paint/layout

void TrazoEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);

    auto panelRect = [&] (juce::Rectangle<int> r, juce::Colour fill)
    {
        if (r.isEmpty()) return;
        auto f = r.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (f.translated (0.0f, 3.0f), 16.0f);
        g.setColour (fill);
        g.fillRoundedRectangle (f, 16.0f);
        g.setColour (panelEdge.withAlpha (0.75f));
        g.drawRoundedRectangle (f.reduced (0.5f), 16.0f, 1.0f);
        // Esquina apenas insinuada (plateria contenida, sin filigrana).
        g.setColour (gold.withAlpha (0.35f));
        juce::Path corner;
        corner.startNewSubPath (f.getX() + 10.0f, f.getY() + 22.0f);
        corner.lineTo (f.getX() + 10.0f, f.getY() + 10.0f);
        corner.lineTo (f.getX() + 22.0f, f.getY() + 10.0f);
        g.strokePath (corner, juce::PathStrokeType (1.1f));
    };
    panelRect (actionBarBounds, panel);
    panelRect (effectsPanel, panel);
    panelRect (paramsPanel, panel);
    panelRect (outputPanel, panel);

    auto panelTitle = [&] (juce::Rectangle<int> r, const char* title)
    {
        g.setColour (textMuted);
        g.setFont (font (10.5f, true, 0.28f));
        g.drawText (title, r.reduced (18, 10).withHeight (16),
                    juce::Justification::topLeft, false);
    };
    panelTitle (effectsPanel, "PINCELES / EFECTOS");
    panelTitle (outputPanel, "SALIDA");

    // Header: FACON grande en crema + motor vocal criollo + marca.
    const float logoX = 24.0f, logoY = 14.0f;
    g.setColour (cream);
    g.setFont (font (38.0f, true, 0.02f));
    g.drawText (trazo::kProductName, (int) logoX, (int) logoY, 230, 44,
                juce::Justification::topLeft, false);
    // Filo del facon: linea cobre bajo el nombre.
    g.setColour (gold);
    g.fillRect (logoX + 2.0f, logoY + 46.0f, 54.0f, 2.0f);
    g.setColour (textMuted);
    g.setFont (font (9.5f, true, 0.24f));
    g.drawText ("MOTOR VOCAL CRIOLLO", (int) logoX + 64, (int) logoY + 42,
                190, 14, juce::Justification::topLeft, false);
    g.setColour (tierra);
    g.setFont (font (9.0f, true, 0.30f));
    g.drawText (trazo::kBrandName, (int) logoX + 2, (int) logoY + 58,
                220, 13, juce::Justification::topLeft, false);

    // Pildoras BPM / compas reales del DAW (solo lectura).
    if (! headerBounds.isEmpty())
    {
        const double bpm = processor.getDetectedBpm();
        const int numerator = juce::jmax (1,
            processor.getTimeSignatureNumerator());
        auto pills = headerBounds.reduced (0, 14);
        pills.removeFromLeft (getWidth() / 2 + 170);
        auto pill = [&] (const char* label, const juce::String& value, int w)
        {
            auto r = pills.removeFromLeft (w).toFloat().reduced (3.0f, 4.0f);
            g.setColour (panel2);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
            g.setColour (panelEdge.withAlpha (0.8f));
            g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.0f);
            g.setColour (textMuted);
            g.setFont (font (8.0f, true, 0.22f));
            g.drawText (label, r.withHeight (13.0f).translated (0.0f, 3.0f)
                                    .toNearestInt(),
                        juce::Justification::centred, false);
            g.setColour (cream);
            g.setFont (font (15.0f, true));
            g.drawText (value, r.withTrimmedTop (15.0f).toNearestInt(),
                        juce::Justification::centredTop, false);
        };
        pill ("BPM", bpm > 0.0 ? juce::String (juce::roundToInt (bpm))
                               : juce::String ("-"), 76);
        pill ("COMPAS", juce::String (numerator) + "/4", 84);
    }

    // Guarda pampas fina bajo el header (imagen cacheada).
    const int guardaH = 10;
    if (! guardaCache.isValid() || guardaCache.getWidth() != getWidth())
        guardaCache = makeGuardaImage (getWidth(), guardaH);
    g.drawImageAt (guardaCache, 0, 84);

    // Medidores finos verticales IN / OUT / DELTA (panel SALIDA).
    if (! meterBounds.isEmpty())
    {
        const float levels[3] = { processor.getInputLevel(),
                                  processor.getOutputLevel(),
                                  processor.getDeltaLevel() };
        const char* labels[3] = { "IN", "OUT", "DELTA" };
        const juce::Colour colours[3] = { textMuted, gold, accent.brighter (0.3f) };
        auto area = meterBounds.toFloat();
        const float colW = area.getWidth() / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            auto col = juce::Rectangle<float> (area.getX() + colW * (float) i,
                                               area.getY(), colW,
                                               area.getHeight());
            auto track = juce::Rectangle<float> (7.0f, col.getHeight() - 22.0f)
                             .withCentre ({ col.getCentreX(),
                                            col.getY() + (col.getHeight() - 22.0f) * 0.5f });
            g.setColour (juce::Colour (0xff17120e));
            g.fillRoundedRectangle (track, 3.5f);
            const float level = juce::jlimit (0.0f, 1.0f,
                                              std::pow (levels[i], 0.6f));
            if (level > 0.003f)
            {
                auto filled = track.withTop (track.getBottom()
                                             - track.getHeight() * level);
                g.setColour (colours[i]);
                g.fillRoundedRectangle (filled, 3.5f);
            }
            g.setColour (textMuted);
            g.setFont (font (8.5f, true, 0.14f));
            g.drawText (labels[i],
                        col.withTop (col.getBottom() - 18.0f).toNearestInt(),
                        juce::Justification::centredTop, false);
        }
    }

    if (fileDragOver)
    {
        g.setColour (gold.withAlpha (0.08f));
        g.fillRect (getLocalBounds());
        g.setColour (gold);
        g.drawRect (getLocalBounds().reduced (3), 2);
    }
}

void TrazoEditor::resized()
{
    auto area = getLocalBounds().reduced (18, 0);

    // Header: logo (pintado) | preset con flechas | BPM/compas | undo.
    headerBounds = area.removeFromTop (84);
    {
        auto h = headerBounds;
        h.removeFromLeft (300);
        undoButton.setBounds (h.removeFromRight (86).reduced (3, 24));
        redoButton.setBounds (h.removeFromRight (86).reduced (3, 24));
        h.removeFromRight (176); // pildoras BPM/compas pintadas
        auto preset = h.reduced (10, 22);
        presetPrevButton.setBounds (preset.removeFromLeft (38).reduced (2, 2));
        presetNextButton.setBounds (preset.removeFromRight (38).reduced (2, 2));
        presetBox.setBounds (preset.reduced (3, 2));
    }
    area.removeFromTop (16); // guarda fina en y=84

    // Toolbar discreta: pincel/goma, snap/zoom, estado, alineacion.
    auto toolbar = area.removeFromTop (38);
    {
        auto t = toolbar;
        brushButton.setBounds (t.removeFromLeft (92).reduced (2, 5));
        eraserButton.setBounds (t.removeFromLeft (92).reduced (2, 5));
        t.removeFromLeft (10);
        snapButton.setBounds (t.removeFromLeft (112).reduced (2, 5));
        zoomOutButton.setBounds (t.removeFromLeft (40).reduced (2, 5));
        zoomInButton.setBounds (t.removeFromLeft (40).reduced (2, 5));
        zoomFitButton.setBounds (t.removeFromLeft (54).reduced (2, 5));
        t.removeFromLeft (14);
        alignBarDown.setBounds (t.removeFromRight (70).reduced (2, 5));
        alignBeatDown.setBounds (t.removeFromRight (76).reduced (2, 5));
        alignBeatUp.setBounds (t.removeFromRight (76).reduced (2, 5));
        alignBarUp.setBounds (t.removeFromRight (70).reduced (2, 5));
        alignLabel.setBounds (t.removeFromRight (190).reduced (4, 5));
        statusLabel.setBounds (t.reduced (2, 5));
    }
    area.removeFromTop (6);

    // Ayuda contextual al pie.
    helpLabel.setBounds (area.removeFromBottom (22));
    area.removeFromBottom (4);

    // 3 paneles: pinceles | parametros del activo | salida.
    auto bottom = area.removeFromBottom (212);
    area.removeFromBottom (10);
    {
        effectsPanel = bottom.removeFromLeft (bottom.getWidth() * 38 / 100);
        outputPanel = bottom.removeFromRight (bottom.getWidth() * 30 / 100);
        paramsPanel = bottom.reduced (10, 0);
        effectsPanel = effectsPanel.reduced (0, 0);
        outputPanel = outputPanel.reduced (0, 0);

        auto fx = effectsPanel.reduced (14, 0).withTrimmedTop (34)
                      .withTrimmedBottom (12);
        clearRegionsButton.setBounds (
            effectsPanel.reduced (14, 8).removeFromRight (92)
                .withHeight (24));
        const int rows = 5;
        const int rowH = fx.getHeight() / rows;
        for (std::size_t i = 0; i < effectPills.size(); ++i)
        {
            const int col = (int) i % 2;
            const int row = (int) i / 2;
            auto cell = juce::Rectangle<int> (
                fx.getX() + col * fx.getWidth() / 2,
                fx.getY() + row * rowH,
                fx.getWidth() / 2, rowH);
            effectPills[i].setBounds (cell.reduced (3, 3));
        }

        auto pp = paramsPanel.reduced (16, 0).withTrimmedTop (12)
                      .withTrimmedBottom (12);
        effectTitleLabel.setBounds (pp.removeFromTop (26));
        const int knobWidth = pp.getWidth() / 4;
        for (std::size_t i = 0; i < knobs.size(); ++i)
        {
            auto cell = pp.removeFromLeft (knobWidth);
            knobLabels[i].setBounds (cell.removeFromBottom (22));
            knobs[i].setBounds (cell.reduced (2, 2));
        }

        auto out = outputPanel.reduced (16, 0).withTrimmedTop (34)
                       .withTrimmedBottom (12);
        saveButton.setBounds (out.removeFromBottom (34).reduced (2, 3));
        meterBounds = out.reduced (10, 4);
    }

    // Barra de acciones redondeada.
    actionBarBounds = area.removeFromBottom (58);
    area.removeFromBottom (10);
    {
        auto a = actionBarBounds.reduced (12, 8);
        captureButton.setBounds (a.removeFromLeft (132).reduced (3, 2));
        newTakeButton.setBounds (a.removeFromLeft (112).reduced (3, 2));
        loadButton.setBounds (a.removeFromLeft (112).reduced (3, 2));
        a.removeFromLeft (12);
        auto monitor = a.removeFromLeft (300);
        const int mw = monitor.getWidth() / 3;
        mixButton.setBounds (monitor.removeFromLeft (mw).reduced (3, 2));
        deltaButton.setBounds (monitor.removeFromLeft (mw).reduced (3, 2));
        originalButton.setBounds (monitor.reduced (3, 2));
        dragFx.setBounds (a.removeFromRight (252).reduced (3, 0));
        dragClip.setBounds (a.removeFromRight (228).reduced (3, 0));
        clearCaptureButton.setBounds (juce::Rectangle<int>()); // vive en CAPTURAR
    }

    // Centro: la onda dorada, protagonista.
    waveform.setBounds (area);
}
