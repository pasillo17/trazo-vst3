#include "PluginEditor.h"

// FACON V23 (GAUCHO PLUGINS) - HECHO EN ARGENTINA.
// Referencia oficial: hardware analogico argentino. Serif
// Playfair embebida, guarda diamante, quebracho ancho, toolbar
// de iconos, transporte preview central, efectos lista 3x4,
// knobs metalicos. Solo visual/UX/layout sobre la V17: DSP,
// memoria, persistencia, IDs y funciones intactos.

namespace
{
    // Alias cortos de los tokens del CSS (GauchoLookAndFeel.h).
    const juce::Colour bg        = gaucho::bgChassis;
    const juce::Colour panel     = gaucho::presetBar;
    const juce::Colour panel2    = gaucho::bgHeader;
    const juce::Colour panelEdge = gaucho::borderSubtle;
    const juce::Colour textMain  = gaucho::textPrimary;
    const juce::Colour textMuted = gaucho::textSecondary;
    const juce::Colour accent    = gaucho::accentAmber;
    const juce::Colour tierra    = gaucho::woodLight;
    const juce::Colour gold      = gaucho::accentAmber;
    const juce::Colour cream     = gaucho::textPrimary;
    // Escenario: display oscuro y banda alterna de seccion.
    const juce::Colour stageA    = gaucho::bgDisplay;
    const juce::Colour stageB    = gaucho::bgChassis;
    const juce::Colour stageEdge = gaucho::borderSubtle;
    const juce::Colour stageText = gaucho::textSecondary;
    // V16: la onda de la voz es blanco/hueso neutro, de ningun
    // color de FX (el ambar se confundia con el SWELL). Solo
    // varia el brillo con la energia; los efectos pintan encima
    // en sus colores y se diferencian de la voz de un vistazo.
    const juce::Colour waveInk   { 0xfff8fafc }; // blanco luminoso V23
    const juce::Colour waveLow   { 0xffcbd5e1 };
    const juce::Colour waveHot   { 0xfffffbf0 };

    juce::Font font (float height, bool bold = false, float kerning = 0.0f)
    { return gaucho::font (height, bold, kerning); }
    juce::Font monoFont (float height, bool bold = false, float kerning = 0.0f)
    { return gaucho::monoFont (height, bold, kerning); }
    // V22 tildes seguras: UTF-8 explicito, nunca String(const char*)
    // con bytes altos (causa historica del FACON corrupto).
    juce::String utf8 (const char* text)
    { return juce::String (juce::CharPointer_UTF8 (text)); }
    juce::String compasWord()
    { return utf8 ("comp\xc3\xa1" "s"); }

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
        const juce::PathStrokeType stroke (1.5f, juce::PathStrokeType::curved,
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
                                            midY - bh * 0.5f, 1.5f, bh, 0.75f);
                }
                break;
            }
            case trazo::Effect::Delay2:
            {
                // Doble eco: dos filas de barras desfasadas, la
                // segunda capa repite entre los ecos de la primera.
                const float heights[3] = { 0.62f, 0.44f, 0.28f };
                for (int i = 0; i < 3; ++i)
                {
                    const float bh = h * heights[i];
                    g.setColour (colour.withAlpha (1.0f - 0.25f * (float) i));
                    g.fillRoundedRectangle (x + w * (0.04f + 0.30f * (float) i),
                                            midY - h * 0.34f - bh * 0.5f,
                                            1.5f, bh, 0.75f);
                    g.setColour (colour.withAlpha (0.75f - 0.22f * (float) i));
                    g.fillRoundedRectangle (x + w * (0.19f + 0.30f * (float) i),
                                            midY + h * 0.34f - bh * 0.5f,
                                            1.5f, bh, 0.75f);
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
                                            y + h * 0.14f, 1.5f, h * 0.72f, 0.75f);
                break;
            }
            case trazo::Effect::Tape:
            {
                // Carrete de cinta con buje y radios.
                const auto reel = juce::Rectangle<float> (h, h)
                                      .withCentre (r.getCentre());
                g.drawEllipse (reel.reduced (1.2f), 1.5f);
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
            case trazo::Effect::Scratch:
            {
                // Disco con flechas vaiven: la bandeja va y viene.
                const auto disc = juce::Rectangle<float> (h, h)
                                      .withCentre ({ x + w * 0.34f, midY });
                g.drawEllipse (disc.reduced (1.2f), 1.5f);
                g.fillEllipse (disc.getCentreX() - 2.2f,
                               disc.getCentreY() - 2.2f, 4.4f, 4.4f);
                line ({ x + w * 0.62f, y + h * 0.30f },
                      { x + w * 0.94f, y + h * 0.30f });
                arrowHead ({ x + w * 0.97f, y + h * 0.30f }, 1.0f, 0.0f);
                g.setColour (colour.withAlpha (0.65f));
                line ({ x + w * 0.94f, y + h * 0.70f },
                      { x + w * 0.62f, y + h * 0.70f });
                arrowHead ({ x + w * 0.59f, y + h * 0.70f }, -1.0f, 0.0f);
                break;
            }
            default:
                break;
        }
    }

    // Guarda pampa fina para la franja bajo el header: rombos en
    // linea de 1px, opacidad 0.20, sobre el chasis. Imagen cacheada.
    juce::Image makeGuardaImage (int width, int height)
    {
        juce::Image image (juce::Image::ARGB, std::max (1, width),
                           std::max (1, height), true);
        juce::Graphics g (image);
        g.fillAll (gaucho::bgChassis);
        gaucho::drawGuardaStrip (g, { 0.0f, 0.0f, (float) width,
                                      (float) height }, 0.20f);
        return image;
    }

    // Mapeo knob -> parametro. Delay/throw: MIX, Feedback, Low-cut,
    // High-cut, Ducking, Ancho (tiempo y modo van en pildoras).
    // El resto: MIX + sus 3 parametros de siempre.
    int knobParamIndex (trazo::Effect effect, int knobIndex)
    {
        if (knobIndex == 0)
            return -1;
        if (trazo::isEchoEffect (effect))
        {
            static const int map[5] = { 1, 3, 4, 5, 6 };
            return map[std::max (0, std::min (4, knobIndex - 1))];
        }
        if (trazo::isSwellEffect (effect))
        {
            // MIX, Volumen, Brillo, Gap (largo y curva en pildoras).
            static const int map[3] = { 3, 1, 2 };
            return map[std::max (0, std::min (2, knobIndex - 1))];
        }
        if (trazo::isScratchEffect (effect)
            || trazo::isStutterEffect (effect))
        {
            // SCRATCH: MIX, Recorrido, Empuje, Tiron, Corte, Vinilo.
            // STUTTER: MIX, Gate, Build, Pitch, Filtro, Pan.
            // (tiempo y patron/modo van en pildoras).
            static const int map[5] = { 2, 3, 4, 5, 6 };
            return map[std::max (0, std::min (4, knobIndex - 1))];
        }
        return knobIndex - 1;
    }
    int knobCountFor (trazo::Effect effect)
    {
        return trazo::isEchoEffect (effect)
                   || trazo::isScratchEffect (effect)
                   || trazo::isStutterEffect (effect) ? 6 : 4;
    }

    // Ayuda de una linea para el knob que se esta tocando.
    juce::String knobHelp (trazo::Effect effect, int knobIndex,
                           bool stutterBefore = false)
    {
        if (knobIndex == 0)
            return "MIX: cuanto del efecto se mezcla sobre la voz seca. "
                   "Escuchalo solo con DELTA.";
        const int param = knobParamIndex (effect, knobIndex);
        const auto name = juce::String (
            trazo::effectParamName (effect, param));
        if (trazo::isEchoEffect (effect) && param == 3)
            return "LOW-CUT: corta graves del eco en cada repeticion; "
                   "subilo para que no embarre la voz.";
        if (trazo::isEchoEffect (effect) && param == 4)
            return "HIGH-CUT: oscurece el eco en cada repeticion, "
                   "como cinta; bajalo para un eco calido y atras.";
        if (trazo::isEchoEffect (effect) && param == 5)
            return "DUCKING: cuanto se agacha el eco cuando la voz "
                   "suena; florece solo en los huecos.";
        if (trazo::isEchoEffect (effect) && param == 1)
            return "FEEDBACK: cuantas repeticiones; al 90% el loop "
                   "satura suave y no se descontrola.";
        if (trazo::isSwellEffect (effect) && param == 3)
            return "VOLUMEN del swell: -12 a +8 dB sobre el nivel "
                   "nuevo, mas presente sin tapar la palabra.";
        if (trazo::isSwellEffect (effect) && param == 1)
            return "BRILLO: cuanto abre el filtro al crecer; mas "
                   "brillo, mas cristal antes del ataque.";
        if (trazo::isScratchEffect (effect) && param == 2)
            return "RECORRIDO: cuanto audio barre la mano en cada "
                   "vaiven; mas recorrido, mas exagerado el gesto.";
        if (trazo::isScratchEffect (effect) && param == 3)
            return "EMPUJE: velocidad y fuerza del golpe hacia "
                   "adelante; mas empuje, golpe mas corto y filoso.";
        if (trazo::isScratchEffect (effect) && param == 4)
            return "TIRON: velocidad y fuerza de la vuelta hacia "
                   "atras; asimetria contra el empuje = caracter.";
        if (trazo::isScratchEffect (effect) && param == 5)
            return "CORTE: filo del crossfader en chirp y "
                   "transformer; a la derecha corta seco.";
        if (trazo::isScratchEffect (effect) && param == 6)
            return "VINILO: crackle y ruido de pua sutil, sin "
                   "samples; de fabrica apenas se insinua.";
        if (trazo::isStutterEffect (effect) && param == 2)
            return "GATE: cuanto del slice suena antes de apagarse; "
                   "corto = tartamudeo seco, largo = repeticion plena.";
        if (trazo::isStutterEffect (effect) && param == 3)
            return stutterBefore
                ? "BUILD: acelera y sube el nivel de las repeticiones "
                  "previas hasta desembocar en la silaba."
                : "BUILD: crece el nivel hacia el final y en modo "
                  "BUILD acelera los slices hasta el buzz.";
        if (trazo::isStutterEffect (effect) && param == 4)
            return "PITCH: rampa de tono en semitonos a lo largo de "
                   "la zona; al centro no desafina.";
        if (trazo::isStutterEffect (effect) && param == 5)
            return stutterBefore
                ? "LARGO: cuantas repeticiones suenan antes de la "
                  "silaba (x2 a x8); el gesto nace mas atras."
                : "FILTRO: izquierda oscurece, derecha adelgaza "
                  "las repeticiones; al centro no toca nada.";
        if (trazo::isStutterEffect (effect) && param == 6)
            return "PAN: cada slice rebota izquierda-derecha, "
                   "mono-seguro; a la derecha, rebote pleno.";
        if (trazo::isSwellEffect (effect) && param == 2)
            return "GAP: silencio entre el pico del swell y la "
                   "palabra; protege la consonante.";
        return juce::String (trazo::effectName (effect)) + " - " + name
               + ": ajusta y escucha en el lugar; la zona seleccionada "
                 "guarda su propio valor.";
    }
}

juce::Colour TrazoEditor::colourForEffect (trazo::Effect e)
{
    // V11: cada efecto con su color joya apagado (tokens en
    // GauchoLookAndFeel.h), claro a la vista en pildora, zona y
    // panel, dentro del sistema carbon/ambar/hueso.
    return gaucho::effectColour (e);
}

// ------------------------------------------------------------ EffectPill

void TrazoEditor::EffectPill::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (2.0f);
    const float radius = 8.0f; // pad matriz hardware V23
    // Marco de metal oscuro empotrado alrededor del pad.
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (bounds.expanded (1.5f), radius + 1.5f);
    g.setColour (gaucho::bronzeDark.withAlpha (0.35f));
    g.drawRoundedRectangle (bounds.expanded (1.0f), radius + 1.0f, 1.0f);
    // Sombra de asiento: la pildora apoya sobre el panel.
    g.setColour (juce::Colours::black.withAlpha (0.30f));
    g.fillRoundedRectangle (bounds.translated (0.0f, 2.0f), radius);
    if (selected)
    {
        // Activa: llena del color del efecto, con su glow propio
        // y brillo superior de cristal.
        g.setColour (colour.withAlpha (0.22f));
        g.fillRoundedRectangle (bounds.expanded (4.0f), radius + 3.0f); // glow 4px
        juce::ColourGradient grad (colour.withAlpha (0.28f),
                                   bounds.getCentreX(), bounds.getCentreY(),
                                   colour.withAlpha (0.10f),
                                   bounds.getRight(), bounds.getBottom(),
                                   true);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bounds, radius);
        juce::ColourGradient sheen (
            juce::Colours::white.withAlpha (0.08f),
            bounds.getCentreX(), bounds.getY(),
            juce::Colours::white.withAlpha (0.0f),
            bounds.getCentreX(), bounds.getCentreY(), false);
        g.setGradientFill (sheen);
        g.fillRoundedRectangle (bounds.withHeight (
                                    bounds.getHeight() * 0.52f),
                                radius);
        g.setColour (colour.withAlpha (1.0f));
        g.drawRoundedRectangle (bounds.reduced (0.75f), radius, 1.5f);
    }
    else
    {
        // Inactiva: cristal oscuro con tinte del efecto, borde e
        // icono en su color; hover levanta la luz.
        const bool hover = isMouseOver();
        g.setColour (gaucho::bgHeader);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (colour.withAlpha (hover ? 0.18f : 0.12f));
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (textMain.withAlpha (hover ? 0.22f : 0.10f));
        g.drawLine (bounds.getX() + radius, bounds.getY() + 1.0f,
                    bounds.getRight() - radius, bounds.getY() + 1.0f,
                    1.0f);
        g.setColour (colour.withAlpha (hover ? 0.70f : 0.40f));
        g.drawRoundedRectangle (bounds.reduced (0.6f), radius, 1.2f);
    }
    const float iconH = std::min (26.0f, bounds.getHeight() * 0.78f);
    auto iconArea = juce::Rectangle<float> (28.0f, iconH)
        .withCentre ({ bounds.getX() + 17.0f, bounds.getCentreY() });
    drawEffectIcon (g, effect, iconArea, colour);
    g.setColour (textMain);
    g.setFont (font (bounds.getWidth() < 112.0f ? 10.0f : 11.5f,
                     true, 0.04f));
    g.drawText (trazo::effectName (effect),
                bounds.withTrimmedLeft (32.0f)
                    .withTrimmedRight (zoneCount > 0 ? 26.0f : 2.0f)
                    .toNearestInt(),
                juce::Justification::centredLeft, false);
    // Cuantas zonas tiene pintadas este efecto: badge con anillo,
    // solo si hay alguna.
    if (zoneCount > 0)
    {
        auto badge = juce::Rectangle<float> (20.0f, 15.0f)
            .withCentre ({ bounds.getRight() - 14.0f,
                           bounds.getCentreY() });
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.fillRoundedRectangle (badge.translated (0.0f, 1.0f), 8.0f);
        juce::ColourGradient badgeGrad (gaucho::bronzeLight,
                                        badge.getCentreX(), badge.getY(),
                                        gaucho::bronzeDark,
                                        badge.getCentreX(),
                                        badge.getBottom(), false);
        g.setGradientFill (badgeGrad);
        g.fillRoundedRectangle (badge, 8.0f);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (badge.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (gaucho::knobIndicator);
        g.setFont (font (9.0f, true, 0.04f));
        g.drawText (juce::String (zoneCount), badge.toNearestInt(),
                    juce::Justification::centred, false);
    }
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
    if (std::abs (durationSec - durationSeconds) > 0.5 && fitMode)
    {
        // Vista inicial / Fit: encuadrar contenido cuando lleguen
        // cobertura y zonas (setCoverage/setRegions re-aplican).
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
    if (fitMode) applyContentFit(); else clampView();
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
    if (fitMode) applyContentFit();
    invalidate();
}


void TrazoEditor::WaveformView::updateRegion (int index,
                                              const trazo::Region& region)
{
    if (index < 0 || index >= (int) regions.size())
        return;
    regions[(std::size_t) index] = region;
    invalidate(); // la cola se redibuja con los parametros nuevos
}

juce::Rectangle<int> TrazoEditor::WaveformView::swellStrip (int index) const
{
    if (index < 0 || index >= (int) regions.size())
        return {};
    const auto& r = regions[(std::size_t) index];
    double start = 0.0, attack = 0.0;
    if (r.effect == trazo::Effect::Swell)
    {
        const auto v = trazo::swellVisual (r, bpm, timeSigNumerator);
        start = v.start; attack = v.attack;
    }
    else if (r.effect == trazo::Effect::Stutter
             && trazo::isStutterBeforeMode (r.params))
    {
        const auto v = trazo::stutterBeforeVisual (r, bpm);
        start = v.start; attack = v.attack;
    }
    else
        return {};
    const int x1 = (int) std::floor (secondsToX (start)) - 8;
    const int x2 = (int) std::ceil (secondsToX (attack)) + 8;
    return { std::max (0, x1), 0,
             std::max (1, std::min (getWidth(), x2) - std::max (0, x1)),
             getHeight() };
}

void TrazoEditor::WaveformView::triggerSwellAnimation (int index)
{
    if (index < 0 || index >= (int) regions.size())
        return;
    const auto& r = regions[(std::size_t) index];
    if (r.effect != trazo::Effect::Swell
        && ! (r.effect == trazo::Effect::Stutter
              && trazo::isStutterBeforeMode (r.params)))
        return;
    const auto now = juce::Time::getMillisecondCounter();
    // Al girar un knob no reiniciar el barrido en cada tick.
    if (index == swellAnimIndex && now - lastSwellAnimMs < 220)
        return;
    swellAnimIndex = index;
    swellAnimStartMs = now;
    lastSwellAnimMs = now;
    repaint (swellStrip (index));
}

void TrazoEditor::WaveformView::tickSwellAnimation()
{
    if (swellAnimIndex < 0)
        return;
    const auto strip = swellStrip (swellAnimIndex);
    if (juce::Time::getMillisecondCounter() - swellAnimStartMs > 850)
        swellAnimIndex = -1; // una pasada y listo, sin loop molesto
    repaint (strip); // solo la franja del swell, nunca la onda entera
}

// Cola fantasma del SWELL (V12): muestra DESDE DONDE viene el
// crecimiento. Geometria y envolvente salen de trazo::swellVisual /
// swellEnvelopeAt: la misma cuenta que el audio (inicio = ataque -
// gap - largo en compases al BPM, pico justo antes del gap).
// curvesOnly=false: relleno fantasma con gradiente (bajo la onda).
// curvesOnly=true: curva de crecimiento + marcadores (sobre la onda).
void TrazoEditor::WaveformView::drawSwellGhosts (juce::Graphics& g,
                                                 juce::Rectangle<float> area,
                                                 float midY, float halfH,
                                                 bool curvesOnly)
{
    const auto colour = colourFor ? colourFor (trazo::Effect::Swell)
                                  : gaucho::accentAmber;
    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        const auto& r = regions[i];
        if (r.effect != trazo::Effect::Swell)
            continue;
        const auto v = trazo::swellVisual (r, bpm, timeSigNumerator);
        const float xStart = secondsToX (v.start);
        const float xPeak = secondsToX (v.peak);
        const float xAttack = secondsToX (v.attack);
        if (xAttack < area.getX() - 4.0f || xStart > area.getRight() + 4.0f)
            continue;
        const bool isSelected = (int) i == selected;
        const int curve = trazo::swellCurveIndex (r.params[4]);
        const double volumeDb = trazo::swellVolumeDb (r.params[3]);
        // Altura de la curva segun volumen y mix: mas volumen, mas alta.
        const float peakH = halfH * juce::jlimit (0.16f, 0.92f,
            (0.30f + 0.52f * (float) ((volumeDb + 12.0) / 24.0))
                * (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, r.mix)));
        constexpr int kPoints = 72;
        auto envAt = [&] (double t)
        {
            return trazo::swellEnvelopeAt (t, curve, v.lengthSec);
        };
        auto pointAt = [&] (double t, float sign)
        {
            return juce::Point<float> (
                xStart + (xPeak - xStart) * (float) t,
                midY + sign * envAt (t) * peakH);
        };

        if (! curvesOnly)
        {
            // Relleno fantasma: casi invisible al nacer, brillante
            // al desembocar en la frase.
            juce::Path ghost;
            ghost.startNewSubPath (pointAt (0.0, -1.0f));
            for (int k = 1; k <= kPoints; ++k)
                ghost.lineTo (pointAt ((double) k / kPoints, -1.0f));
            for (int k = kPoints; k >= 0; --k)
                ghost.lineTo (pointAt ((double) k / kPoints, 1.0f));
            ghost.closeSubPath();
            juce::ColourGradient grad (
                colour.withAlpha (isSelected ? 0.05f : 0.03f), xStart, midY,
                colour.withAlpha (isSelected ? 0.42f : 0.26f), xPeak, midY,
                false);
            g.setGradientFill (grad);
            g.fillPath (ghost);
            // Contorno superior/inferior del fantasma: la cola se
            // lee como volumen, no como mancha.
            juce::Path outline;
            outline.startNewSubPath (pointAt (0.0, -1.0f));
            for (int k = 1; k <= kPoints; ++k)
                outline.lineTo (pointAt ((double) k / kPoints, -1.0f));
            outline.startNewSubPath (pointAt (0.0, 1.0f));
            for (int k = 1; k <= kPoints; ++k)
                outline.lineTo (pointAt ((double) k / kPoints, 1.0f));
            g.setColour (colour.withAlpha (isSelected ? 0.42f : 0.24f));
            g.strokePath (outline, juce::PathStrokeType (
                1.0f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
            // Donde falta aire (antes de la captura o hueco de la
            // memoria) la cola va rayada y tenue: ahi no hay audio.
            std::vector<std::pair<double, double>> missing;
            if (v.start < 0.0)
                missing.push_back ({ v.start, std::min (v.peak, 0.0) });
            if (! coverage.empty())
            {
                double cursor = std::max (v.start, 0.0);
                for (const auto& iv : coverage)
                {
                    if (iv.second <= cursor)
                        continue;
                    if (iv.first > cursor && cursor < v.peak)
                        missing.push_back ({ cursor,
                                             std::min (iv.first, v.peak) });
                    cursor = std::max (cursor, iv.second);
                    if (cursor >= v.peak)
                        break;
                }
                if (cursor < v.peak)
                    missing.push_back ({ cursor, v.peak });
            }
            for (const auto& m : missing)
            {
                const float mx1 = std::max (secondsToX (m.first), area.getX());
                const float mx2 = std::min (secondsToX (m.second), area.getRight());
                if (mx2 <= mx1)
                    continue;
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (juce::Rectangle<int> (
                    (int) mx1, (int) area.getY(),
                    (int) std::ceil (mx2 - mx1), (int) area.getHeight()));
                g.setColour (gaucho::woodLight.withAlpha (0.35f));
                for (float hx = mx1 - area.getHeight();
                     hx < mx2; hx += 7.0f)
                    g.drawLine (hx, area.getBottom(),
                                hx + area.getHeight(), area.getY(), 1.0f);
            }
            // Tick de nacimiento de la cola.
            if (xStart >= area.getX() && xStart <= area.getRight())
            {
                g.setColour (colour.withAlpha (isSelected ? 0.8f : 0.45f));
                g.fillRect (xStart - 0.5f, midY - 7.0f, 1.0f, 14.0f);
            }
            continue;
        }

        // Curva de crecimiento sobre la onda.
        juce::Path curvePath;
        curvePath.startNewSubPath (pointAt (0.0, -1.0f));
        for (int k = 1; k <= kPoints; ++k)
            curvePath.lineTo (pointAt ((double) k / kPoints, -1.0f));
        const float brillo = juce::jlimit (0.0f, 1.0f, r.params[1]);
        if (isSelected)
        {
            g.setColour (colour.withAlpha (0.28f + 0.22f * brillo));
            g.strokePath (curvePath, juce::PathStrokeType (
                4.5f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
            g.setColour (gaucho::accentAmberHot.withAlpha (0.95f));
            g.strokePath (curvePath, juce::PathStrokeType (
                1.6f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }
        else
        {
            g.setColour (colour.withAlpha (0.62f));
            g.strokePath (curvePath, juce::PathStrokeType (
                1.6f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
            continue; // marcadores solo en la seleccionada
        }

        // Marcadores: inicio, pico, gap y ataque.
        auto diamond = [&] (juce::Point<float> c, float rad, bool filled)
        {
            juce::Path d;
            d.startNewSubPath (c.x, c.y - rad);
            d.lineTo (c.x + rad, c.y);
            d.lineTo (c.x, c.y + rad);
            d.lineTo (c.x - rad, c.y);
            d.closeSubPath();
            g.setColour (gaucho::accentAmberHot);
            if (filled) g.fillPath (d);
            else g.strokePath (d, juce::PathStrokeType (1.1f));
        };
        if (xStart >= area.getX() - 2.0f)
            diamond ({ xStart, midY }, 4.0f, false);
        diamond ({ xPeak, midY - peakH }, 4.5f, true);
        // Ataque: linea + rombito con flecha de direccion.
        g.setColour (gaucho::accentAmberHot.withAlpha (0.9f));
        g.fillRect (xAttack - 0.75f, area.getY() + 4.0f, 1.5f,
                    area.getHeight() - 8.0f);
        juce::Path arrow;
        arrow.startNewSubPath (xAttack - 9.0f, midY - 5.0f);
        arrow.lineTo (xAttack - 2.0f, midY);
        arrow.lineTo (xAttack - 9.0f, midY + 5.0f);
        g.strokePath (arrow, juce::PathStrokeType (
            1.6f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
        // Gap: corchete entre el pico y el ataque.
        const float gapY = area.getBottom() - 16.0f;
        g.setColour (colour.withAlpha (0.85f));
        g.drawLine (xPeak, gapY, xAttack, gapY, 1.0f);
        g.drawLine (xPeak, gapY - 3.0f, xPeak, gapY + 3.0f, 1.0f);
        g.drawLine (xAttack, gapY - 3.0f, xAttack, gapY + 3.0f, 1.0f);
        if (xAttack - xPeak > 30.0f)
        {
            g.setFont (monoFont (8.5f));
            g.drawText ("gap " + juce::String (
                            juce::roundToInt (v.gapSec * 1000.0)) + " ms",
                        (int) xPeak - 14, (int) gapY + 3, 64, 11,
                        juce::Justification::centred, false);
        }
        // Etiqueta: desde donde viene y cuanto crece.
        const int lengthIdx = trazo::swellLengthIndex (r.params[0]);
        auto label = juce::String ("SWELL ")
            + trazo::swellLengthName (lengthIdx) + " " + compasWord();
        if (std::abs (volumeDb) >= 0.5)
            label += (volumeDb > 0.0 ? " +" : " ")
                     + juce::String (volumeDb, 0) + " dB";
        const float labelW = 132.0f;
        const float labelX = juce::jlimit (area.getX() + 4.0f,
            std::max (area.getX() + 4.0f, area.getRight() - labelW - 4.0f),
            xStart + 6.0f);
        auto chip = juce::Rectangle<float> (labelX, area.getY() + 24.0f,
                                            labelW, 18.0f);
        g.setColour (colour.withAlpha (0.95f));
        g.fillRoundedRectangle (chip, 9.0f);
        g.setColour (gaucho::knobIndicator);
        g.setFont (font (9.0f, true, 0.06f));
        g.drawText (label + " >", chip.toNearestInt(),
                    juce::Justification::centred, false);
    }
}

// Fantasma del STUTTER ANTES (V16): el tartamudeo previo se ve
// nacer atras de la silaba y crecer hacia su ataque, como la cola
// del swell pero en ticks de slice rojos. Geometria y ticks salen
// de trazo::stutterBeforeVisual / stutterSchedule: lo dibujado es
// lo que suena. curvesOnly=false: relleno + rayado sin aire bajo
// la onda; true: ticks, flecha y etiqueta sobre la onda blanca.
void TrazoEditor::WaveformView::drawStutterBeforeGhosts (
    juce::Graphics& g, juce::Rectangle<float> area,
    float midY, float halfH, bool curvesOnly)
{
    const auto colour = colourFor ? colourFor (trazo::Effect::Stutter)
                                  : gaucho::fxStutter;
    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        const auto& r = regions[i];
        if (r.effect != trazo::Effect::Stutter
            || ! trazo::isStutterBeforeMode (r.params))
            continue;
        const auto v = trazo::stutterBeforeVisual (r, bpm);
        const float xStart = secondsToX (v.start);
        const float xEnd = secondsToX (v.end);
        const float xAttack = secondsToX (v.attack);
        if (xAttack < area.getX() - 4.0f || xStart > area.getRight() + 4.0f)
            continue;
        const bool isSelected = (int) i == selected;
        const auto schedule = trazo::stutterSchedule (
            std::max (0.01, r.end - r.start), bpm, r.params,
            trazo::stutterSeedForZone (r.start, r.end));
        if (! curvesOnly)
        {
            // Relleno fantasma: tenue al nacer, firme al desembocar.
            juce::ColourGradient grad (
                colour.withAlpha (isSelected ? 0.05f : 0.03f), xStart, midY,
                colour.withAlpha (isSelected ? 0.38f : 0.24f), xEnd, midY,
                false);
            g.setGradientFill (grad);
            const float ghostX1 = std::max (xStart, area.getX());
            const float ghostX2 = std::min (xEnd, area.getRight());
            if (ghostX2 > ghostX1)
            {
                g.fillRect (ghostX1, area.getY() + 3.0f,
                            ghostX2 - ghostX1, area.getHeight() - 6.0f);
                g.setColour (colour.withAlpha (isSelected ? 0.50f
                                                          : 0.30f));
                g.drawLine (ghostX1, area.getY() + 3.5f,
                            ghostX2, area.getY() + 3.5f, 1.0f);
                g.drawLine (ghostX1, area.getBottom() - 3.5f,
                            ghostX2, area.getBottom() - 3.5f, 1.0f);
            }
            // Donde falta aire (antes de la captura o hueco de la
            // memoria) va rayado: ahi el gesto igual suena en el
            // export, pero en la pista no hay captura previa.
            std::vector<std::pair<double, double>> missing;
            if (v.start < 0.0)
                missing.push_back ({ v.start, std::min (v.end, 0.0) });
            if (! coverage.empty())
            {
                double cursor = std::max (v.start, 0.0);
                for (const auto& iv : coverage)
                {
                    if (iv.second <= cursor)
                        continue;
                    if (iv.first > cursor && cursor < v.end)
                        missing.push_back ({ cursor,
                                             std::min (iv.first, v.end) });
                    cursor = std::max (cursor, iv.second);
                    if (cursor >= v.end)
                        break;
                }
                if (cursor < v.end)
                    missing.push_back ({ cursor, v.end });
            }
            for (const auto& m : missing)
            {
                const float mx1 = std::max (secondsToX (m.first), area.getX());
                const float mx2 = std::min (secondsToX (m.second), area.getRight());
                if (mx2 <= mx1)
                    continue;
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (juce::Rectangle<int> (
                    (int) mx1, (int) area.getY(),
                    (int) std::ceil (mx2 - mx1), (int) area.getHeight()));
                g.setColour (gaucho::woodLight.withAlpha (0.35f));
                for (float hx = mx1 - area.getHeight();
                     hx < mx2; hx += 7.0f)
                    g.drawLine (hx, area.getBottom(),
                                hx + area.getHeight(), area.getY(), 1.0f);
            }
            continue;
        }
        // Ticks de slice que crecen en altura y brillo hacia el
        // ataque, con la marca del ancho audible (gate).
        for (const auto& slice : schedule)
        {
            const float tx = secondsToX (r.start + slice.startSec
                                         + slice.timingOffsetSec);
            if (tx < area.getX() || tx > area.getRight())
                continue;
            const float level = juce::jlimit (0.0f, 1.0f, slice.gain);
            const float tickH = halfH * 2.0f
                * (0.30f + 0.62f * level);
            // Ping-pong visible: tick corrido arriba/abajo segun
            // el pan del slice (izquierda arriba, derecha abajo).
            const float tickY = midY + slice.pan * halfH * 0.20f;
            g.setColour (colour.withAlpha (
                (isSelected ? 0.98f : 0.82f)
                * (0.40f + 0.60f * level)));
            g.fillRect (tx - (isSelected ? 1.0f : 0.75f),
                        tickY - tickH * 0.5f,
                        isSelected ? 2.0f : 1.5f, tickH);
            const float gateW = (float) (slice.durationSec
                * trazo::stutterGateWidth (r.params[2])
                / std::max (0.01, viewSeconds()))
                * area.getWidth();
            if (gateW > 3.0f)
            {
                g.setColour (colour.withAlpha (
                    isSelected ? 0.55f : 0.35f));
                g.fillRect (tx, tickY - 1.0f,
                            std::min (gateW, xAttack - tx), 2.0f);
            }
        }
        if (! isSelected)
            continue;
        // Desembocadura: linea de ataque + flecha hacia la silaba.
        g.setColour (colour.withAlpha (0.95f));
        g.fillRect (xAttack - 0.75f, area.getY() + 4.0f, 1.5f,
                    area.getHeight() - 8.0f);
        juce::Path arrow;
        arrow.startNewSubPath (xAttack - 9.0f, midY - 5.0f);
        arrow.lineTo (xAttack - 2.0f, midY);
        arrow.lineTo (xAttack - 9.0f, midY + 5.0f);
        g.strokePath (arrow, juce::PathStrokeType (
            1.6f, juce::PathStrokeType::curved,
            juce::PathStrokeType::rounded));
        // Etiqueta del gesto previo.
        const auto label = juce::String (
                trazo::stutterModeIndex (r.params[1])
                        == trazo::kStutterModeBeforeRev
                    ? "STUTTER ANTES REV x" : "STUTTER ANTES x")
            + juce::String (v.repeats) + " >";
        const float labelW = 148.0f;
        const float labelX = juce::jlimit (area.getX() + 4.0f,
            std::max (area.getX() + 4.0f, area.getRight() - labelW - 4.0f),
            xStart + 6.0f);
        auto chip = juce::Rectangle<float> (labelX, area.getY() + 24.0f,
                                            labelW, 20.0f);
        g.setColour (colour.withAlpha (0.97f));
        g.fillRoundedRectangle (chip, 10.0f);
        g.setColour (gaucho::knobIndicator);
        g.setFont (font (10.0f, true, 0.06f));
        g.drawText (label, chip.toNearestInt(),
                    juce::Justification::centred, false);
    }
}

void TrazoEditor::WaveformView::setCoverage (
    std::vector<std::pair<double, double>> intervals)
{
    if (intervals == coverage)
        return;
    coverage = std::move (intervals);
    if (fitMode) applyContentFit();
    invalidate();
}

void TrazoEditor::WaveformView::splicePeaks (
    double startSec, const std::vector<float>& peaks, double durationSec)
{
    if (pyramid.empty())
        pyramid.emplace_back();
    auto& base = pyramid[0];
    const std::size_t startMs = (std::size_t) std::max (0.0, startSec * 1000.0);
    const std::size_t need = std::max (base.size(), startMs + peaks.size());
    if (need > base.size())
        base.resize (need, 0.0f);
    std::copy (peaks.begin(), peaks.end(),
               base.begin() + (long) startMs);
    durationSeconds = durationSec;
    rebuildPyramid();
    clampView();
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
        fitMode = false;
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

void TrazoEditor::WaveformView::setPreviewPlayhead (double offsetSeconds)
{
    if (std::abs (offsetSeconds - previewSeconds) < 0.004)
        return;
    const float oldX = previewSeconds >= 0.0 ? secondsToX (previewSeconds) : -100.0f;
    previewSeconds = offsetSeconds;
    const float newX = previewSeconds >= 0.0 ? secondsToX (previewSeconds) : -100.0f;
    const int x1 = (int) std::floor (std::min (oldX, newX)) - 4;
    const int x2 = (int) std::ceil (std::max (oldX, newX)) + 4;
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
    fitMode = false; // zoom manual: la vista es del usuario
    viewStart = centre - ratio * newView;
    clampView();
    invalidate(); // zoom = redibujar desde la piramide, O(pixels)
}

void TrazoEditor::WaveformView::applyContentFit()
{
    if (durationSeconds <= 0.0)
        return;
    std::vector<std::pair<double, double>> zones;
    for (const auto& r : regions)
        zones.push_back ({ r.start, r.end });
    const double margin = bpm > 0.0
        ? (60.0 / bpm) * timeSigNumerator * 0.5 : 0.5;
    const auto range = trazo::contentFitRange (
        coverage, zones, durationSeconds, margin);
    if (range.second - range.first >= durationSeconds * 0.98)
    {
        viewStart = 0.0;
        viewDuration = 0.0;
    }
    else
    {
        viewStart = range.first;
        viewDuration = range.second - range.first;
    }
}

void TrazoEditor::WaveformView::zoomFit()
{
    fitMode = true;
    applyContentFit();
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
    // Display del CSS: radial calido #241F1A -> #141311, radio 4,
    // borde fino. Todo en la cache: cero costo por frame.
    {
        juce::Path clip;
        clip.addRoundedRectangle (full, 10.0f);
        juce::Graphics::ScopedSaveState save (g);
        g.reduceClipRegion (clip);
        juce::ColourGradient radial (gaucho::displayGlow,
                                     full.getCentreX(),
                                     full.getY() + full.getHeight() * 0.6f,
                                     gaucho::displayAbyss,
                                     full.getRight(), full.getBottom(),
                                     true);
        g.setGradientFill (radial);
        g.fillRect (full);
        // Vineta calida V17 + banda de regla con filo.
        juce::ColourGradient topShade (
            juce::Colours::black.withAlpha (0.34f),
            full.getCentreX(), full.getY(),
            juce::Colours::black.withAlpha (0.0f),
            full.getCentreX(), full.getY() + full.getHeight() * 0.22f,
            false);
        g.setGradientFill (topShade);
        g.fillRect (full.withHeight (full.getHeight() * 0.22f));
        juce::ColourGradient bottomShade (
            juce::Colours::black.withAlpha (0.0f),
            full.getCentreX(),
            full.getBottom() - full.getHeight() * 0.20f,
            juce::Colours::black.withAlpha (0.38f),
            full.getCentreX(), full.getBottom(), false);
        g.setGradientFill (bottomShade);
        g.fillRect (full.withTop (full.getBottom()
                                  - full.getHeight() * 0.20f));
        g.setColour (gaucho::textPrimary.withAlpha (0.035f));
        g.fillRect (full.getX(), full.getY(), full.getWidth(), 34.0f);
        g.setColour (gaucho::textPrimary.withAlpha (0.09f));
        g.fillRect (full.getX(), full.getY() + 33.0f, full.getWidth(),
                    1.0f);
        // V21: sin grilla decorativa vertical (tantas lineas
        // confunden); solo horizontales apenas insinuadas.
        g.setColour (gaucho::gridLine.withAlpha (0.15f));
        for (int i = 1; i < 4; ++i)
            g.fillRect (full.getX(),
                        full.getY() + full.getHeight() * (float) i / 4.0f,
                        full.getWidth(), 1.0f);
        // Silueta gaucha V23: linea bronce tenue detras de la
        // onda, centrada en el display de cristal.
        const float silH = juce::jmin (190.0f, full.getHeight() * 0.72f);
        gaucho::drawGauchoSilhouette (g,
            { full.getCentreX() - silH * 0.36f,
              full.getCentreY() - silH * 0.5f, silH * 0.72f, silH },
            0.10f);
        // Guarda pampa fina en los bordes del display.
        gaucho::drawGuardaStrip (g, { full.getX(), full.getY(),
                                      full.getWidth(), 12.0f }, 0.10f);
        gaucho::drawGuardaStrip (g, { full.getX(),
                                      full.getBottom() - 12.0f,
                                      full.getWidth(), 12.0f }, 0.10f);
        // Esquinas de plateria minimas (V13, pieza de El Pampa):
        // filigrana plata en linea fina, en la cache del display.
        gaucho::drawPlateriaCorners (g, full, 0.15f);
    }

    if (durationSeconds <= 0.0 || pyramid.empty() || pyramid[0].empty())
    {
        g.setColour (textMain);
        g.setFont (font (17.0f, true, 0.04f));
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
        g.drawRoundedRectangle (full.reduced (0.5f), 10.0f, 1.0f);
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
        stageClip.addRoundedRectangle (full, 10.0f);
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
            g.setColour ((alternate ? stageB : stageA).withAlpha (0.08f));
            g.fillRect (std::max (x1, full.getX()), full.getY(),
                        std::min (x2, full.getRight())
                            - std::max (x1, full.getX()),
                        full.getHeight());
            // Linea divisoria marcada al empezar cada seccion.
            if (x1 > full.getX() + 1.0f && x1 < full.getRight())
            {
                g.setColour (gaucho::accentAmber.withAlpha (0.10f));
                g.fillRect (x1 - 0.5f, full.getY(), 1.0f, full.getHeight());
                g.setColour (gaucho::textPrimary.withAlpha (0.06f));
                g.fillRect (x1 + 0.5f, full.getY(), 1.0f, full.getHeight());
            }
            // Rombito guarda: LLENO dorado si el bloque esta en la
            // memoria, hueco tenue si falta grabarlo (mapa V9).
            const double blockStartSec = (blockStartBeat - startPpq) * beatSec;
            const double blockEndSec = blockStartSec + blockBeats * beatSec;
            double coveredSec = 0.0;
            for (const auto& iv : coverage)
                coveredSec += std::max (0.0,
                    std::min (iv.second, blockEndSec)
                        - std::max (iv.first, blockStartSec));
            const bool blockCaptured = coveredSec
                > (blockEndSec - blockStartSec) * 0.5;
            if (x2 - x1 > 36.0f
                && x1 > full.getX() + 6.0f && x1 < full.getRight() - 6.0f)
            {
                juce::Path rombo;
                rombo.startNewSubPath (x1, 3.0f);
                rombo.lineTo (x1 + 5.0f, 9.0f);
                rombo.lineTo (x1, 15.0f);
                rombo.lineTo (x1 - 5.0f, 9.0f);
                rombo.closeSubPath();
                if (blockCaptured)
                {
                    g.setColour (gold.withAlpha (0.28f));
                    g.strokePath (rombo, juce::PathStrokeType (3.0f));
                    g.setColour (gold);
                    g.fillPath (rombo);
                    g.setColour (gaucho::knobIndicator);
                    g.fillEllipse (x1 - 1.2f, 7.8f, 2.4f, 2.4f);
                }
                else
                {
                    g.setColour (stageText.withAlpha (0.35f));
                    g.strokePath (rombo, juce::PathStrokeType (1.0f));
                }
            }
            // Etiqueta del bloque en la regla: "9-12", "13-16"...
            const float labelX = std::max (x1, full.getX());
            // Etiqueta de bloque solo si entra sin saturar: en
            // vista amplia, una cada 2/4 bloques (V21).
            const double pxPerBarLbl = (x2 - x1) / 4.0;
            const long blockStep = pxPerBarLbl >= 18.0 ? 1
                                   : pxPerBarLbl >= 9.0 ? 2 : 4;
            if (x2 - labelX > 52.0f
                && ((block % blockStep) + blockStep) % blockStep == 0)
            {
                auto labelPlate = juce::Rectangle<float> (
                    labelX + 8.0f, 4.0f, 44.0f, 15.0f);
                gaucho::drawInsetWell (g, labelPlate, 7.5f, 0.72f);
                g.setColour (blockCaptured
                                 ? gaucho::accentAmberHot.withAlpha (0.95f)
                                 : stageText.withAlpha (0.78f));
                g.setFont (monoFont (10.5f, true, 0.05f));
                g.drawText (juce::String (
                                trazo::barBlockLabel (firstBar)),
                            labelPlate.toNearestInt(),
                            juce::Justification::centred, false);
            }
        }
    }

    // Rejilla de compases/tiempos (fina, sobre las bandas).
    if (bpm > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const double pxPerBeat = area.getWidth() * beatSec / view;
        const double pxPerBar = pxPerBeat * timeSigNumerator;
        const double stepBeats = trazo::gridStepBeats (
            pxPerBeat, timeSigNumerator);
        const int labelStep = trazo::rulerLabelStepBars (pxPerBar);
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
            // Jerarquia clara y escasa: compas suave, tiempo
            // apenas, subdivisiones solo con zoom cercano.
            g.setColour (gaucho::textPrimary.withAlpha (
                isBar ? 0.038f : isBeat ? 0.015f : 0.006f));
            g.fillRect (x, area.getY(), 1.0f, area.getHeight());
            const int barNum = trazo::barForPpq (beat, timeSigNumerator);
            if (isBar && ((barNum - 1) % labelStep + labelStep)
                             % labelStep == 0)
            {
                g.setColour (gaucho::textPrimary.withAlpha (0.82f));
                g.setFont (monoFont (10.5f, true));
                g.drawText (juce::String (barNum),
                            std::max (2, (int) x + 5), 17, 44, 13,
                            juce::Justification::topLeft, false);
            }
            else if (isBeat && pxPerBeat > 72.0)
            {
                const long inBar = ((beatInt % timeSigNumerator)
                                    + timeSigNumerator) % timeSigNumerator + 1;
                g.setColour (stageText.withAlpha (0.85f));
                g.setFont (monoFont (10.0f));
                g.drawText (juce::String (
                                trazo::barForPpq (beat, timeSigNumerator))
                                + "." + juce::String (inBar),
                            std::max (2, (int) x + 4), 18, 40, 12,
                            juce::Justification::topLeft, false);
            }
        }
    }
    g.setColour (gaucho::textPrimary.withAlpha (0.14f));
    g.fillRect (area.getX(), midY, area.getWidth(), 1.0f);

    // Lo que falta grabar se ve apagado: velo sobre los huecos de
    // la memoria dentro de la vista (la onda ahi es silencio).
    if (! coverage.empty())
    {
        double cursor = viewStart;
        const double viewEnd = viewStart + view;
        auto veil = [&] (double a, double b)
        {
            const float vx1 = std::max (secondsToX (a), area.getX());
            const float vx2 = std::min (secondsToX (b), area.getRight());
            if (vx2 > vx1)
            {
                g.setColour (gaucho::bgDisplay.withAlpha (0.55f));
                g.fillRect (vx1, area.getY(), vx2 - vx1, area.getHeight());
            }
        };
        for (const auto& iv : coverage)
        {
            if (iv.second <= cursor)
                continue;
            if (iv.first > cursor)
                veil (cursor, std::min (iv.first, viewEnd));
            cursor = std::max (cursor, iv.second);
            if (cursor >= viewEnd)
                break;
        }
        if (cursor < viewEnd)
            veil (cursor, viewEnd);
    }

    // Cola fantasma del SWELL bajo las zonas y la onda (V12).
    drawSwellGhosts (g, area, midY, halfH, false);
    // Fantasma del STUTTER ANTES bajo la onda (V16).
    drawStutterBeforeGhosts (g, area, midY, halfH, false);

    // Zonas: bloque de color translucido con nombre. Nada mas.
    std::vector<juce::Rectangle<float>> drawnChips;
    for (std::size_t i = 0; i < regions.size(); ++i)
    {
        const auto& r = regions[i];
        const float x1 = secondsToX (r.start);
        const float x2 = secondsToX (r.end);
        if (x2 < area.getX() || x1 > area.getRight())
            continue;
        const auto colour = colourFor ? colourFor (r.effect) : accent;
        const bool isSelected = (int) i == selected;
        // Ancho minimo visual 8 px centrado en la zona (el timing
        // no cambia): una zona angosta se ve y se puede clickear.
        const float zoneW = std::max (8.0f, x2 - x1);
        const float zoneX = juce::jlimit (area.getX(),
            std::max (area.getX(), area.getRight() - zoneW),
            0.5f * (x1 + x2) - zoneW * 0.5f);
        auto rect = juce::Rectangle<float> (zoneX, area.getY() + 3.0f,
                                            zoneW,
                                            area.getHeight() - 6.0f);
        // Zona en el color del efecto: relleno translucido +
        // borde firme + chip de su color. Al solaparse, las
        // opacidades medias dejan ver ambas capas sin ensuciarse.
        // Cristal de color V17: sombra, gradiente, brillo superior.
        if (isSelected)
        {
            g.setColour (colour.withAlpha (0.38f));
            g.fillRoundedRectangle (rect.expanded (4.0f), 10.0f);
        }
        g.setColour (juce::Colours::black.withAlpha (0.26f));
        g.fillRoundedRectangle (rect.translated (0.0f, 2.0f), 7.0f);
        juce::ColourGradient crystal (
            colour.withAlpha (isSelected ? 0.25f : 0.22f),
            rect.getCentreX(), rect.getY(),
            colour.withAlpha (isSelected ? 0.20f : 0.10f),
            rect.getCentreX(), rect.getBottom(), false);
        g.setGradientFill (crystal);
        g.fillRoundedRectangle (rect, 10.0f);
        juce::ColourGradient zoneSheen (
            juce::Colours::white.withAlpha (isSelected ? 0.20f : 0.12f),
            rect.getCentreX(), rect.getY(),
            juce::Colours::white.withAlpha (0.0f),
            rect.getCentreX(), rect.getY() + rect.getHeight() * 0.34f,
            false);
        g.setGradientFill (zoneSheen);
        g.fillRoundedRectangle (rect.withHeight (
                                    rect.getHeight() * 0.34f), 7.0f);
        g.setColour (colour.brighter (isSelected ? 0.45f : 0.25f)
                         .withAlpha (isSelected ? 1.0f : 0.95f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 10.0f,
                                isSelected ? 2.4f : 1.9f);
        g.setColour (colour.withAlpha (isSelected ? 1.0f : 0.92f));
        g.fillRoundedRectangle (rect.getX(), rect.getY(),
                                rect.getWidth(), 3.0f, 1.5f);
        if (area.getWidth() > 180.0f)
        {
            // Chip siempre legible (auditoria captura V15): ancho
            // por nombre y sujeto al display aunque la zona sea
            // angosta, sin tapar la onda blanca mas de lo justo.
            const float chipW = std::min (128.0f,
                34.0f + 7.2f * (float) std::strlen (
                    trazo::effectName (r.effect)));
            const float chipX = juce::jlimit (area.getX() + 4.0f,
                std::max (area.getX() + 4.0f,
                          area.getRight() - chipW - 4.0f),
                rect.getX() + 6.0f);
            auto chip = juce::Rectangle<float> (chipX,
                                                rect.getY() + 6.0f,
                                                chipW, 21.0f);
            bool chipClash = false;
            for (const auto& drawn : drawnChips)
                if (drawn.intersects (chip.expanded (2.0f, 0.0f)))
                    chipClash = true;
            if (! chipClash)
            {
            drawnChips.push_back (chip);
            g.setColour (juce::Colours::black.withAlpha (0.34f));
            g.fillRoundedRectangle (chip.translated (0.0f, 1.5f), 9.5f);
            juce::ColourGradient chipGrad (
                colour.brighter (0.20f).withAlpha (0.97f),
                chip.getCentreX(), chip.getY(),
                colour.darker (0.12f).withAlpha (0.97f),
                chip.getCentreX(), chip.getBottom(), false);
            g.setGradientFill (chipGrad);
            g.fillRoundedRectangle (chip, 9.5f);
            g.setColour (juce::Colours::white.withAlpha (0.38f));
            g.drawRoundedRectangle (chip.reduced (0.5f), 9.5f, 1.0f);
            g.setColour (gaucho::knobIndicator.withAlpha (0.90f));
            g.fillEllipse (chip.getX() + 7.0f, chip.getCentreY() - 3.0f, 6.0f, 6.0f);
            g.setColour (juce::Colours::white.withAlpha (0.55f));
            g.fillEllipse (chip.getX() + 8.2f, chip.getCentreY() - 2.2f,
                           2.0f, 2.0f);
            g.setColour (gaucho::knobIndicator);
            g.setFont (font (10.0f, true, 0.08f));
            g.drawText (trazo::effectName (r.effect),
                        chip.withTrimmedLeft (17.0f).toNearestInt(),
                        juce::Justification::centredLeft, false);
            }
        }
        // SCRATCH V14: zigzag del recorrido adelante-atras sobre
        // la zona, con la misma cuenta que el audio
        // (scratchPointAt): se ve el gesto antes de escucharlo.
        if (r.effect == trazo::Effect::Scratch && rect.getWidth() > 26.0f)
        {
            const double beatSec = bpm > 0.0 ? 60.0 / bpm : 0.5;
            const double cycleSec = trazo::scratchDivisionBeats (
                trazo::scratchDivisionIndex (r.params[0])) * beatSec;
            const double zoneSec = std::max (0.01, r.end - r.start);
            const int points = std::max (24, std::min (220,
                (int) (rect.getWidth() / 3.0f)));
            juce::Path zig;
            for (int k = 0; k <= points; ++k)
            {
                const double frac = (double) k / (double) points;
                const auto point = trazo::scratchPointAt (
                    frac * zoneSec, cycleSec, r.params);
                const float px = rect.getX() + rect.getWidth() * (float) frac;
                const float py = midY - juce::jlimit (-1.0f, 1.0f,
                    (float) (point.offsetSec
                             / std::max (0.01, cycleSec)))
                    * halfH * 0.55f;
                if (k == 0) zig.startNewSubPath (px, py);
                else        zig.lineTo (px, py);
            }
            g.setColour (colour.withAlpha (isSelected ? 0.95f : 0.65f));
            g.strokePath (zig, juce::PathStrokeType (
                isSelected ? 1.8f : 1.3f,
                juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }
        // STUTTER V15: lineas de corte de slice bien legibles
        // dentro de la zona (prioridad visual de la referencia):
        // tick vertical por slice, altura y brillo segun el nivel
        // del build; en BUILD se juntan hacia el final mostrando
        // la aceleracion. Misma schedule que el audio.
        if (r.effect == trazo::Effect::Stutter
            && ! trazo::isStutterBeforeMode (r.params)
            && rect.getWidth() > 7.0f)
        {
            const auto schedule = trazo::stutterSchedule (
                std::max (0.01, r.end - r.start), bpm, r.params,
                trazo::stutterSeedForZone (r.start, r.end));
            const int stride = std::max (1,
                (int) schedule.size() / 220);
            for (std::size_t k = 0; k < schedule.size();
                 k += (std::size_t) stride)
            {
                const auto& slice = schedule[k];
                const float tx = secondsToX (r.start + slice.startSec);
                if (tx < rect.getX() || tx > rect.getRight())
                    continue;
                const float level = juce::jlimit (0.0f, 1.0f,
                    slice.gain);
                const float tickH = rect.getHeight()
                    * (0.30f + 0.62f * level);
                const float heat = juce::jlimit (0.0f, 1.0f,
                    std::abs ((float) slice.pitchSemitones) / 6.0f
                    + slice.filterSweep * 0.6f);
                g.setColour (colour.interpolatedWith (
                                 gaucho::accentAmberHot, heat * 0.55f)
                             .withAlpha ((isSelected ? 1.0f : 0.85f)
                                         * (0.40f + 0.60f * level)));
                g.fillRect (tx - (isSelected ? 1.0f : 0.75f),
                            midY - tickH * 0.5f,
                            isSelected ? 2.0f : 1.5f, tickH);
                // Marca del ancho audible (gate) sobre el eje.
                const float gateW = (float) (slice.durationSec
                    * trazo::stutterGateWidth (r.params[2])
                    / std::max (0.01, r.end - r.start))
                    * rect.getWidth();
                if (gateW > 3.0f && slice.gain > 0.001f)
                {
                    g.setColour (colour.withAlpha (
                        isSelected ? 0.55f : 0.35f));
                    g.fillRect (tx, midY - 1.0f,
                                std::min (gateW,
                                    rect.getRight() - tx), 2.0f);
                }
            }
        }
    }

    // Marcador del slice fuente STUTTER V20: rombo claro en la
    // consonante elegida cerca del inicio pintado (aprox. desde
    // picos; el DSP busca con energia+agudos sobre el audio).
    for (const auto& r : regions)
    {
        if (r.effect != trazo::Effect::Stutter
            || trazo::stutterModeIndex (r.params[1]) == 4)
            continue;
        double bestT = r.start;
        float bestRise = 0.0f;
        for (double t = r.start - 0.045; t <= r.start + 0.190;
             t += 0.005)
        {
            const float rise = peakInRange (t, t + 0.010)
                               - peakInRange (t - 0.010, t)
                               - (float) std::abs (t - r.start) * 0.55f;
            if (rise > bestRise) { bestRise = rise; bestT = t; }
        }
        if (bestRise < 0.10f)
            continue;
        const float mx = secondsToX (bestT);
        if (mx < area.getX() || mx > area.getRight())
            continue;
        const auto colour = colourFor ? colourFor (r.effect) : accent;
        g.setColour (colour.withAlpha (0.35f));
        g.fillRect (mx - 2.5f, area.getY() + 4.0f, 5.0f,
                    area.getHeight() - 8.0f);
        g.setColour (gaucho::accentAmberHot);
        g.fillRect (mx - 1.0f, area.getY() + 4.0f, 2.0f,
                    area.getHeight() - 8.0f);
        juce::Path diamond;
        const float dy = area.getY() + 14.0f;
        diamond.startNewSubPath (mx, dy - 7.0f);
        diamond.lineTo (mx + 6.0f, dy);
        diamond.lineTo (mx, dy + 7.0f);
        diamond.lineTo (mx - 6.0f, dy);
        diamond.closeSubPath();
        g.setColour (colour.brighter (0.35f));
        g.fillPath (diamond);
        g.setColour (gaucho::knobIndicator);
        g.fillEllipse (mx - 1.6f, dy - 1.6f, 3.2f, 3.2f);
    }

    // Guarda y silueta sobre las bandas pero bajo la onda: se
    // leen sin tapar zonas ni forma de onda.
    {
        gaucho::drawGuardaStrip (g, { full.getX(), full.getY(),
                                      full.getWidth(), 12.0f }, 0.10f);
        gaucho::drawGuardaStrip (g, { full.getX(),
                                      full.getBottom() - 12.0f,
                                      full.getWidth(), 12.0f }, 0.10f);
    }

    // Onda blanca neutra: columnas desde la piramide, O(pixels),
    // gris hueso -> blanco calido segun energia, en la cache.
    // Ningun tinte de efecto: la voz se lee separada de las zonas.
    const int columns = std::max (2, (int) (area.getWidth() / 2.1f));
    for (int px = 0; px < columns; ++px)
    {
        const double t0 = viewStart + view * (double) px / (double) columns;
        const double t1 = viewStart + view * (double) (px + 1) / (double) columns;
        const float amp = std::max (0.012f, peakInRange (t0, t1));
        const float x = area.getX() + (float) px * 2.1f;
        // Headroom V16 (captura real): pico pleno a ~86% de la
        // altura util, sin tocar techo ni piso del display.
        const float h = amp * halfH * 0.977f;
        const auto ink = amp < 0.45f
            ? waveLow.interpolatedWith (waveInk, amp / 0.45f)
            : waveInk.interpolatedWith (waveHot,
                                       std::min (1.0f, (amp - 0.45f) / 0.55f));
        if (amp > 0.22f)
        {
            // Halo neutro apenas: sin tinte de efecto.
            g.setColour (waveHot.withAlpha (0.10f + 0.12f * amp));
            g.fillRect (x - 0.55f, midY - h, 2.2f, h * 2.0f);
        }
        g.setColour (ink);
        g.fillRect (x, midY - h, 1.35f, h * 2.0f);
        // Micro-filamento central luminoso de la onda.
        g.setColour (waveHot.withAlpha (0.18f + 0.30f * amp));
        g.fillRect (x + 0.45f, midY - h * 0.92f, 0.45f, h * 1.84f);
        if (amp > 0.55f)
        {
            g.setColour (waveHot.withAlpha (0.55f));
            g.fillRect (x, midY - h, 1.1f, 1.2f);
            g.fillRect (x, midY + h - 1.2f, 1.1f, 1.2f);
        }
    }

    // Curva de crecimiento del SWELL sobre la onda (V12).
    drawSwellGhosts (g, area, midY, halfH, true);
    // Ticks del STUTTER ANTES sobre la onda blanca (V16).
    drawStutterBeforeGhosts (g, area, midY, halfH, true);

    // Scrollbar de zoom.
    auto scroll = scrollArea().reduced (10.0f, 3.0f);
    gaucho::drawInsetWell (g, scroll, 3.0f, 0.85f);
    const float thumbX = scroll.getX()
        + scroll.getWidth() * (float) (viewStart / durationSeconds);
    const float thumbW = std::max (28.0f,
        scroll.getWidth() * (float) (view / durationSeconds));
    auto thumb = juce::Rectangle<float> (
        thumbX, scroll.getY(),
        std::min (thumbW, scroll.getRight() - thumbX),
        scroll.getHeight());
    juce::ColourGradient thumbGrad (gaucho::accentAmberHot,
                                    thumb.getCentreX(), thumb.getY(),
                                    gold.darker (0.18f),
                                    thumb.getCentreX(),
                                    thumb.getBottom(), false);
    g.setGradientFill (thumbGrad);
    g.fillRoundedRectangle (thumb, 3.0f);
    // Marco V17: sombra interna, luz superior, borde fino.
    g.setColour (juce::Colours::black.withAlpha (0.42f));
    g.drawRoundedRectangle (full.reduced (1.5f), 9.0f, 2.0f);
    g.setColour (gaucho::textPrimary.withAlpha (0.16f));
    g.drawLine (full.getX() + 10.0f, full.getY() + 0.5f,
                full.getRight() - 10.0f, full.getY() + 0.5f, 1.0f);
    g.setColour (gaucho::windowEdge.brighter (0.25f));
    g.drawRoundedRectangle (full.reduced (0.5f), 10.0f, 1.0f);
}

void TrazoEditor::WaveformView::paint (juce::Graphics& g)
{
    if (cacheDirty || ! cache.isValid())
        rebuildCache();
    if (cache.isValid())
        g.drawImage (cache, getLocalBounds().toFloat());
    // Izquierdo pinta, derecho despinta: cursor de goma mientras
    // se borra con cualquier boton, sin cambiar de herramienta.
    setMouseCursor ((tool == Tool::Eraser || (dragging && dragErasing))
                        ? juce::MouseCursor::PointingHandCursor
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
            g.setColour (gaucho::accentAmber.withAlpha (0.045f));
            g.fillRect (x1, 0.0f, x2 - x1, (float) getHeight() - 12.0f);
            g.setColour (gold.withAlpha (0.55f));
            g.fillRect (x1, 0.0f, x2 - x1, 1.0f);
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
        const auto colour = dragErasing ? gaucho::woodLight
            : (colourFor ? colourFor (currentEffect) : accent);
        juce::ColourGradient dragGrad (
            colour.brighter (0.20f).withAlpha (0.36f),
            rect.getCentreX(), rect.getY(),
            colour.darker (0.15f).withAlpha (0.24f),
            rect.getCentreX(), rect.getBottom(), false);
        g.setGradientFill (dragGrad);
        g.fillRoundedRectangle (rect, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawLine (rect.getX() + 7.0f, rect.getY() + 1.0f,
                    rect.getRight() - 7.0f, rect.getY() + 1.0f, 1.0f);
        g.setColour (colour.brighter (0.35f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 10.0f, 1.6f);
        // Pintando un SWELL: la cola ya se ve creciendo desde
        // atras de la frase antes de soltar el mouse.
        if (! dragErasing && currentEffect == trazo::Effect::Swell)
        {
            trazo::Region temp;
            temp.effect = trazo::Effect::Swell;
            temp.start = std::min (dragStart, dragNow);
            temp.end = std::max (dragStart, dragNow);
            temp.mix = swellPreviewMix;
            temp.params = swellPreviewParams;
            const auto v = trazo::swellVisual (temp, bpm, timeSigNumerator);
            const float midY = area.getCentreY();
            const float halfH = area.getHeight() * 0.44f;
            const float xS = secondsToX (v.start);
            const float xP = secondsToX (v.peak);
            juce::Path ghost, curvePath;
            for (int k = 0; k <= 48; ++k)
            {
                const double t = (double) k / 48.0;
                const float env = trazo::swellEnvelopeAt (
                    t, trazo::swellCurveIndex (temp.params[4]), v.lengthSec);
                const juce::Point<float> pt {
                    xS + (xP - xS) * (float) t,
                    midY - env * halfH * 0.62f };
                if (k == 0) { ghost.startNewSubPath (pt); curvePath.startNewSubPath (pt); }
                else { ghost.lineTo (pt); curvePath.lineTo (pt); }
            }
            for (int k = 48; k >= 0; --k)
            {
                const double t = (double) k / 48.0;
                const float env = trazo::swellEnvelopeAt (
                    t, trazo::swellCurveIndex (temp.params[4]), v.lengthSec);
                ghost.lineTo (xS + (xP - xS) * (float) t,
                              midY + env * halfH * 0.62f);
            }
            ghost.closeSubPath();
            juce::ColourGradient grad (
                colour.withAlpha (0.02f), xS, midY,
                colour.withAlpha (0.30f), xP, midY, false);
            g.setGradientFill (grad);
            g.fillPath (ghost);
            g.setColour (gaucho::accentAmberHot.withAlpha (0.9f));
            g.strokePath (curvePath, juce::PathStrokeType (
                1.6f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }
        // Pintando STUTTER ANTES: los ticks previos ya se ven
        // creciendo hacia la silaba antes de soltar el mouse.
        if (! dragErasing && currentEffect == trazo::Effect::Stutter
            && trazo::isStutterBeforeMode (stutterPreviewParams))
        {
            trazo::Region temp;
            temp.effect = trazo::Effect::Stutter;
            temp.start = std::min (dragStart, dragNow);
            temp.end = std::max (dragStart, dragNow);
            temp.mix = stutterPreviewMix;
            temp.params = stutterPreviewParams;
            const auto v = trazo::stutterBeforeVisual (temp, bpm);
            const auto schedule = trazo::stutterSchedule (
                std::max (0.01, temp.end - temp.start), bpm,
                temp.params,
                trazo::stutterSeedForZone (temp.start, temp.end));
            const float midY = area.getCentreY();
            const float halfH = area.getHeight() * 0.44f;
            const float xS = secondsToX (v.start);
            const float xE = secondsToX (v.end);
            juce::ColourGradient grad (
                colour.withAlpha (0.02f), xS, midY,
                colour.withAlpha (0.28f), xE, midY, false);
            g.setGradientFill (grad);
            g.fillRect (std::max (xS, area.getX()), area.getY() + 3.0f,
                        std::min (xE, area.getRight())
                            - std::max (xS, area.getX()),
                        area.getHeight() - 6.0f);
            for (const auto& slice : schedule)
            {
                const float tx = secondsToX (temp.start + slice.startSec);
                if (tx < area.getX() || tx > area.getRight())
                    continue;
                const float level = juce::jlimit (0.0f, 1.0f,
                                                  slice.gain);
                const float tickH = halfH * 2.0f
                    * (0.30f + 0.62f * level);
                g.setColour (colour.withAlpha (
                    0.95f * (0.35f + 0.65f * level)));
                g.fillRect (tx - 1.0f, midY - tickH * 0.5f,
                            2.0f, tickH);
            }
        }
        if (rect.getWidth() > 64.0f)
        {
            g.setFont (font (10.0f, true, 0.08f));
            g.drawText (dragErasing ? "GOMA" : trazo::effectName (currentEffect),
                        rect.reduced (7.0f, 5.0f).toNearestInt(),
                        juce::Justification::topLeft, false);
        }
    }
    // Barrido del SWELL (V12): al pintar/seleccionar/ajustar, una
    // pasada luminosa recorre la cola desde atras hacia la frase
    // mostrando como crece. Overlay sobre la cache, franja sola.
    {
        const float midY = area.getCentreY();
        const float halfH = area.getHeight() * 0.44f;
        auto swellPoint = [&] (const trazo::Region& r,
                               const trazo::SwellVisual& v, double t)
        {
            const double volumeDb = trazo::swellVolumeDb (r.params[3]);
            const float peakH = halfH * juce::jlimit (0.16f, 0.92f,
                (0.30f + 0.52f * (float) ((volumeDb + 12.0) / 24.0))
                    * (0.55f + 0.45f * juce::jlimit (0.0f, 1.0f, r.mix)));
            const float env = trazo::swellEnvelopeAt (
                t, trazo::swellCurveIndex (r.params[4]), v.lengthSec);
            return std::pair<juce::Point<float>, float> {
                { secondsToX (v.start + v.lengthSec * t),
                  midY - env * peakH }, env };
        };
        if (swellAnimIndex >= 0
            && swellAnimIndex < (int) regions.size())
        {
            const auto& r = regions[(std::size_t) swellAnimIndex];
            if (r.effect == trazo::Effect::Swell)
            {
                const double elapsed = (double) (
                    juce::Time::getMillisecondCounter() - swellAnimStartMs);
                const double raw = juce::jlimit (0.0, 1.0, elapsed / 800.0);
                const double t = 1.0 - std::pow (1.0 - raw, 2.0); // ease-out
                const auto v = trazo::swellVisual (r, bpm, timeSigNumerator);
                const auto [dot, env] = swellPoint (r, v, t);
                // Segmento ya recorrido, mas brillante.
                juce::Path travelled;
                travelled.startNewSubPath (swellPoint (r, v, 0.0).first);
                for (int k = 1; k <= 48; ++k)
                    travelled.lineTo (swellPoint (
                        r, v, t * (double) k / 48.0).first);
                g.setColour (gaucho::accentAmber.withAlpha (
                    0.18f + 0.30f * env));
                g.strokePath (travelled, juce::PathStrokeType (
                    5.0f, juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
                // Banda luminosa del barrido + punto sobre la curva.
                juce::ColourGradient band (
                    gaucho::accentAmber.withAlpha (0.0f), dot.x - 26.0f, midY,
                    gaucho::accentAmberHot.withAlpha (0.22f * (1.0f - (float) raw) + 0.05f),
                    dot.x, midY, false);
                g.setGradientFill (band);
                g.fillRect (dot.x - 26.0f, area.getY(), 26.0f,
                            area.getHeight());
                g.setColour (gaucho::accentAmberHot.withAlpha (0.35f));
                g.fillEllipse (dot.x - 8.0f, dot.y - 8.0f, 16.0f, 16.0f);
                g.setColour (gaucho::accentAmberHot);
                g.fillEllipse (dot.x - 3.0f, dot.y - 3.0f, 6.0f, 6.0f);
            }
            else if (r.effect == trazo::Effect::Stutter
                     && trazo::isStutterBeforeMode (r.params))
            {
                // Barrido del gesto ANTES: banda roja que recorre
                // los ticks previos y desemboca en la silaba.
                const double elapsed = (double) (
                    juce::Time::getMillisecondCounter() - swellAnimStartMs);
                const double raw = juce::jlimit (0.0, 1.0, elapsed / 800.0);
                const double t = 1.0 - std::pow (1.0 - raw, 2.0);
                const auto v = trazo::stutterBeforeVisual (r, bpm);
                const float dotX = secondsToX (
                    v.start + (v.attack - v.start) * t);
                const auto colour = colourFor
                    ? colourFor (trazo::Effect::Stutter)
                    : gaucho::fxStutter;
                juce::ColourGradient band (
                    colour.withAlpha (0.0f), dotX - 26.0f, midY,
                    colour.withAlpha (0.22f * (1.0f - (float) raw)
                                      + 0.05f),
                    dotX, midY, false);
                g.setGradientFill (band);
                g.fillRect (dotX - 26.0f, area.getY(), 26.0f,
                            area.getHeight());
                g.setColour (colour.withAlpha (0.35f));
                g.fillEllipse (dotX - 8.0f, midY - 8.0f, 16.0f, 16.0f);
                g.setColour (colour);
                g.fillEllipse (dotX - 3.0f, midY - 3.0f, 6.0f, 6.0f);
            }
        }
        // Durante preview/DAW, el brillo sigue la envolvente real:
        // punto luminoso sobre la curva donde va el playhead.
        for (const double head : { playheadSeconds, previewSeconds })
        {
            if (head < 0.0)
                continue;
            for (const auto& r : regions)
            {
                if (r.effect != trazo::Effect::Swell)
                    continue;
                const auto v = trazo::swellVisual (r, bpm, timeSigNumerator);
                if (head < v.start || head > v.peak || v.lengthSec <= 0.0)
                    continue;
                const double t = (head - v.start) / v.lengthSec;
                const auto [dot, env] = swellPoint (r, v, t);
                g.setColour (gaucho::accentAmber.withAlpha (
                    0.10f + 0.35f * env));
                g.fillEllipse (dot.x - 9.0f, dot.y - 9.0f, 18.0f, 18.0f);
                g.setColour (gaucho::accentAmberHot.withAlpha (
                    0.45f + 0.55f * env));
                g.fillEllipse (dot.x - 2.5f, dot.y - 2.5f, 5.0f, 5.0f);
            }
        }
    }
    // SCRATCH V14: punto vaiven que sigue la posicion real de
    // lectura mientras suena (preview o DAW), con el brillo del
    // gate del crossfader.
    for (const double head : { playheadSeconds, previewSeconds })
    {
        if (head < 0.0)
            continue;
        for (const auto& r : regions)
        {
            if (r.effect != trazo::Effect::Scratch
                || head < r.start || head > r.end)
                continue;
            const double beatSec = bpm > 0.0 ? 60.0 / bpm : 0.5;
            const double cycleSec = trazo::scratchDivisionBeats (
                trazo::scratchDivisionIndex (r.params[0])) * beatSec;
            const auto point = trazo::scratchPointAt (
                head - r.start, cycleSec, r.params);
            const float px = secondsToX (head + point.offsetSec);
            const float py = area.getCentreY()
                - juce::jlimit (-1.0f, 1.0f,
                      (float) (point.offsetSec
                               / std::max (0.01, cycleSec)))
                  * area.getHeight() * 0.44f * 0.55f;
            const auto colour = colourFor
                ? colourFor (trazo::Effect::Scratch) : accent;
            g.setColour (colour.withAlpha (0.12f + 0.30f * point.gate));
            g.fillEllipse (px - 9.0f, py - 9.0f, 18.0f, 18.0f);
            g.setColour (colour.withAlpha (0.35f + 0.65f * point.gate));
            g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);
        }
    }
    // STUTTER V15: punto que salta de slice en slice siguiendo
    // la fuente que suena, con el pan del slice en la altura.
    for (const double head : { playheadSeconds, previewSeconds })
    {
        if (head < 0.0)
            continue;
        for (const auto& r : regions)
        {
            if (r.effect != trazo::Effect::Stutter)
                continue;
            // ANTES: el punto recorre el gesto previo y desemboca
            // en el ataque; en el lugar, recorre la zona.
            const bool before = trazo::isStutterBeforeMode (r.params);
            const double gestureStart = before
                ? trazo::stutterBeforeVisual (r, bpm).start : r.start;
            if (head < gestureStart || head > r.end)
                continue;
            const auto schedule = trazo::stutterSchedule (
                std::max (0.01, r.end - r.start), bpm, r.params,
                trazo::stutterSeedForZone (r.start, r.end));
            const double local = head - r.start;
            for (const auto& slice : schedule)
            {
                if (local < slice.startSec
                    || local >= slice.startSec + slice.durationSec)
                    continue;
                if (slice.gain <= 0.001f)
                    break; // hueco de gate: no suena nada
                const double within = slice.durationSec > 0.0
                    ? (local - slice.startSec) / slice.durationSec
                    : 0.0;
                const double sourceAt = slice.reversed
                    ? slice.sourceSec
                          + slice.durationSec * (1.0 - within)
                    : slice.sourceSec + slice.durationSec * within;
                const float px = before ? secondsToX (head)
                                        : secondsToX (r.start + sourceAt);
                const float py = area.getCentreY()
                    + slice.pan * area.getHeight() * 0.20f;
                const auto colour = colourFor
                    ? colourFor (trazo::Effect::Stutter) : accent;
                g.setColour (colour.withAlpha (0.30f));
                g.fillEllipse (px - 9.0f, py - 9.0f, 18.0f, 18.0f);
                g.setColour (colour);
                g.fillEllipse (px - 3.0f, py - 3.0f, 6.0f, 6.0f);
                break;
            }
        }
    }
    // Playhead de preview: crema/dorado, distinto del rojo del DAW.
    if (previewSeconds >= viewStart
        && previewSeconds <= viewStart + viewSeconds())
    {
        const float x = secondsToX (previewSeconds);
        g.setColour (cream.withAlpha (0.18f));
        g.fillRect (x - 3.0f, area.getY(), 6.0f, area.getHeight());
        g.setColour (cream);
        g.fillRect (x - 1.0f, area.getY(), 2.0f, area.getHeight());
        g.setColour (gold);
        juce::Path marker;
        marker.addTriangle ({ x - 6.0f, 18.0f }, { x + 6.0f, 18.0f },
                            { x, 30.0f });
        g.fillPath (marker);
    }
    // Playhead del DAW en ambar caliente fino.
    if (playheadSeconds >= viewStart && playheadSeconds <= viewStart + viewSeconds())
    {
        const float x = secondsToX (playheadSeconds);
        g.setColour (gaucho::accentAmber.withAlpha (0.20f));
        g.fillRect (x - 3.0f, area.getY(), 6.0f, area.getHeight());
        g.setColour (gaucho::accentAmberHot);
        g.fillRect (x - 0.75f, area.getY(), 1.5f, area.getHeight());
        juce::Path marker;
        marker.addTriangle ({ x - 5.0f, 20.0f }, { x + 5.0f, 20.0f }, { x, 29.0f });
        g.fillPath (marker);
        g.fillEllipse (x - 3.0f, area.getBottom() - 6.0f, 6.0f, 6.0f);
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
        fitMode = false;
        viewStart = ratio * durationSeconds - viewSeconds() * 0.5;
        clampView();
        invalidate();
        return;
    }
    if (rulerArea().contains (e.position))
    {
        panning = true;
        rulerRightButton = e.mods.isRightButtonDown();
        rulerMoved = false;
        rulerDownX = e.x;
        panStartX = e.x;
        panStartView = viewStart;
        return;
    }
    dragging = true;
    dragErasing = erasingNow (e);
    if (dragErasing)
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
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
        fitMode = false;
        viewStart = ratio * durationSeconds - viewSeconds() * 0.5;
        clampView();
        invalidate();
        return;
    }
    if (panning)
    {
        if (std::abs (e.x - rulerDownX) > 4)
        {
            rulerMoved = true;
            setMouseCursor (juce::MouseCursor::DraggingHandCursor);
        }
        if (rulerMoved)
        {
            fitMode = false;
            viewStart = panStartView
                - (double) (e.x - panStartX) / waveArea().getWidth()
                      * viewSeconds();
            clampView();
            invalidate();
        }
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
        // Click izquierdo en la regla sin arrastrar: escuchar desde
        // aca (preview interno). Arrastrar sigue siendo pan/zoom.
        if (! rulerMoved && ! rulerRightButton && onPreviewAt)
            onPreviewAt (xToSeconds (e.x));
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
    // Doble click izquierdo (regla u onda, sin pintar): escuchar
    // desde ese punto. El zoom sigue en botones/Fit/tecla 0.
    if (! e.mods.isRightButtonDown() && onPreviewAt
        && ! scrollArea().contains (e.position))
        onPreviewAt (xToSeconds (e.x));
}

// ------------------------------------------------------------ DragClipButton

void TrazoEditor::DragClipButton::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat().reduced (0.5f);
    const float radius = juce::jmin (bounds.getHeight() * 0.5f, 14.0f);
    const bool hover = ready && isMouseOver();
    g.setColour (juce::Colours::black.withAlpha (0.34f));
    g.fillRoundedRectangle (bounds.translated (0.0f, 2.0f), radius);
    if (primary && ready)
    {
        // Solo si algun dia vuelve a primario: ambar con glow.
        g.setColour (gaucho::accentGlow.withAlpha (0.25f));
        g.fillRoundedRectangle (bounds.expanded (2.0f), radius + 2.0f);
        juce::ColourGradient grad (
            (hover ? accent.brighter (0.14f) : accent.brighter (0.06f)),
            bounds.getCentreX(), bounds.getY(),
            accent.darker (0.12f), bounds.getCentreX(),
            bounds.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (gaucho::accentAmberHot.withAlpha (0.85f));
        g.drawRoundedRectangle (bounds.reduced (0.75f), radius, 1.5f);
    }
    else if (title.contains ("solo FX"))
    {
        // Arrastrar solo FX V17: hueso firme destacado, sin competir
        // con el unico primario ambar (CAPTURAR).
        if (ready)
        {
            g.setColour (gaucho::textPrimary.withAlpha (
                hover ? 0.24f : 0.15f));
            g.fillRoundedRectangle (bounds.expanded (2.0f),
                                    radius + 2.0f);
        }
        juce::ColourGradient grad (
            ready ? (hover ? juce::Colour (0xfff3ecdf)
                           : gaucho::textPrimary)
                  : gaucho::panelTop,
            bounds.getCentreX(), bounds.getY(),
            ready ? gaucho::knobCapShadow.darker (0.08f)
                  : gaucho::panelBottom,
            bounds.getCentreX(), bounds.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (ready ? juce::Colours::white.withAlpha (0.55f)
                           : panelEdge);
        g.drawRoundedRectangle (bounds.reduced (0.75f), radius, 1.5f);
    }
    else
    {
        juce::ColourGradient grad (
            hover ? gaucho::panelTop.brighter (0.22f)
                  : gaucho::panelTop,
            bounds.getCentreX(), bounds.getY(),
            gaucho::panelBottom, bounds.getCentreX(),
            bounds.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (bounds, radius);
        g.setColour (ready ? gaucho::textPrimary.withAlpha (
                                 hover ? 0.75f : 0.45f)
                           : panelEdge);
        g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
    }
    if (ready)
    {
        g.setColour (juce::Colours::white.withAlpha (0.30f));
        g.drawLine (bounds.getX() + radius, bounds.getY() + 1.0f,
                    bounds.getRight() - radius, bounds.getY() + 1.0f,
                    1.0f);
    }
    const bool onLight = ready && (primary || title.contains ("solo FX"));
    const auto ink = onLight ? gaucho::knobIndicator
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
    float titleSize = primary ? 12.0f : 11.5f;
    while (titleSize > 8.5f
           && juce::GlyphArrangement::getStringWidth (
                  font (titleSize, true, 0.08f), title)
                  > textArea.getWidth() - 2.0f)
        titleSize -= 0.5f;
    g.setFont (font (titleSize, true, 0.08f));
    g.drawText (title,
                textArea.withHeight (textArea.getHeight() * 0.55f)
                    .toNearestInt(),
                juce::Justification::bottomLeft, false);
    if (subtitle.isNotEmpty())
    {
        g.setColour (ink.withAlpha (0.72f));
        auto subArea = textArea.withTrimmedTop (
            textArea.getHeight() * 0.55f);
        float subSize = 9.0f;
        while (subSize > 6.0f
               && juce::GlyphArrangement::getStringWidth (monoFont (subSize), subtitle)
                      > subArea.getWidth() - 4.0f)
            subSize -= 0.5f;
        g.setFont (monoFont (subSize));
        g.drawText (subtitle, subArea.toNearestInt(),
                    juce::Justification::topLeft, false);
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
        waveform.triggerSwellAnimation (selectedRegion);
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
        waveform.triggerSwellAnimation (selectedRegion);
    };
    waveform.onPreviewAt = [this] (double seconds)
    { startPreviewAt (seconds); };
    waveform.onEraseBegin = [this]
    {
        pushUndo(); // un solo undo para todo el trazo de goma
        setHelp ("GOMA: izquierdo pinta, derecho despinta. "
                 "Ctrl+Z deshace el trazo completo.");
    };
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
            updatePillZoneCounts();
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
        // MIX es la perilla hero del CSS (68px); el resto 52px.
        knob.getProperties().set ("hero", i == 0);
        knob.onDragStart = [this, i]
        {
            setHelp (knobHelp (currentEffect, (int) i,
                               stutterBeforeActive()));
            // Undo cubre el gesto completo de knob sobre una zona.
            if (selectedRegion >= 0
                && selectedRegion < (int) regions.size()
                && regions[(std::size_t) selectedRegion].effect
                       == currentEffect)
                pushUndo();
        };
        knob.onValueChange = [this, i]
        {
            setHelp (knobHelp (currentEffect, (int) i,
                               stutterBeforeActive()));
            // Preservar tiempo/modo (pildoras) y todo lo no-knob.
            trazo::EffectSettings settings =
                processor.getEffectSettings (currentEffect);
            if (selectedRegion >= 0
                && selectedRegion < (int) regions.size()
                && regions[(std::size_t) selectedRegion].effect
                       == currentEffect)
            {
                settings.mix = regions[(std::size_t) selectedRegion].mix;
                settings.params =
                    regions[(std::size_t) selectedRegion].params;
            }
            settings.mix = (float) knobs[0].getValue();
            for (int k = 1; k < knobCountFor (currentEffect); ++k)
                settings.params[(std::size_t) knobParamIndex (
                    currentEffect, k)] =
                    (float) knobs[(std::size_t) k].getValue();
            processor.setEffectSettings (currentEffect, settings);
            if (trazo::isSwellEffect (currentEffect))
                waveform.setSwellPreview (settings.mix, settings.params);
            if (trazo::isStutterEffect (currentEffect))
                waveform.setStutterPreview (settings.mix, settings.params);
            if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
                && regions[(std::size_t) selectedRegion].effect == currentEffect)
            {
                regions[(std::size_t) selectedRegion].mix = settings.mix;
                regions[(std::size_t) selectedRegion].params = settings.params;
                // No re-renderizar en cada tick del knob: se sincroniza
                // cuando el gesto se aquieta (timer) o al soltar.
                pendingKnobSync = true;
                lastKnobChangeMs = juce::Time::getMillisecondCounter();
                // Cola del swell en vivo mientras gira el knob.
                waveform.updateRegion (selectedRegion,
                    regions[(std::size_t) selectedRegion]);
                waveform.triggerSwellAnimation (selectedRegion);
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
        knobLabels[i].setFont (font (11.5f, true, 0.10f));
        knobLabels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (knobLabels[i]);
        // Valor separado en naranja, como la referencia V18.
        knobValueLabels[i].setColour (juce::Label::textColourId,
                                      gaucho::accentAmber);
        knobValueLabels[i].setFont (monoFont (17.0f, true));
        knobValueLabels[i].setJustificationType (
            juce::Justification::centred);
        addAndMakeVisible (knobValueLabels[i]);
    }

    // Pildoras DELAY/THROW V8: tiempo musical, modo y filtro rapido.
    for (int i = 0; i < trazo::kDelayDivisionCount; ++i)
    {
        auto& button = divisionButtons[(std::size_t) i];
        // V22: "1 comp." completo, sin truncar.
        button.setButtonText (i == trazo::kDelayDivisionCount - 1
                                  ? "1 comp."
                                  : trazo::delayDivisionName (i));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            const double bpm = processor.getCaptureBpm() > 0.0
                ? processor.getCaptureBpm() : processor.getDetectedBpm();
            const double ms = bpm > 0.0
                ? trazo::delayDivisionBeats (
                      i, processor.getTimeSignatureNumerator())
                      * 60000.0 / bpm
                : 0.0;
            applyEchoParam (0, trazo::delayDivisionParam (i),
                "TIEMPO " + juce::String (trazo::delayDivisionName (i))
                    + " = " + juce::String (juce::roundToInt (ms))
                    + " ms al tempo del proyecto.");
        };
        addAndMakeVisible (button);
    }
    for (int i = 0; i < 3; ++i)
    {
        auto& button = modeButtons[(std::size_t) i];
        button.setButtonText (i == 1 ? juce::String (juce::CharPointer_UTF8 ("Est\xc3\xa9" "reo")) : juce::String (trazo::delayModeName (i)));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            applyEchoParam (2, trazo::delayModeParam (i),
                juce::String ("MODO ") + trazo::delayModeName (i)
                    + (i == 2 ? ": el eco rebota de izquierda a derecha."
                       : i == 1 ? ": cada canal repite en su lado."
                                : ": un eco central, firme y mono."));
        };
        addAndMakeVisible (button);
    }
    {
        const juce::String names[4] = { "Abierto", juce::String (juce::CharPointer_UTF8 ("C\xc3\xa1" "lido")), juce::String (juce::CharPointer_UTF8 ("Tel\xc3\xa9" "fono")), "Oscuro" };
        const double lows[4] = { 20.0, 250.0, 500.0, 350.0 };
        const double highs[4] = { 18000.0, 4500.0, 3000.0, 1800.0 };
        for (int i = 0; i < 4; ++i)
        {
            auto& button = filterPresetButtons[(std::size_t) i];
            button.setButtonText (names[i]);
            button.setClickingTogglesState (true);
            button.setColour (juce::TextButton::buttonOnColourId, gold);
            button.onClick = [this, i, lows, highs, names]
            {
                const auto help = juce::String ("Filtro ") + names[i]
                    + ": cada repeticion se filtra mas que la anterior.";
                applyEchoParam (3, trazo::delayLowCutParam (lows[i]),
                                help, true);
                applyEchoParam (4, trazo::delayHighCutParam (highs[i]),
                                help, false);
            };
            addAndMakeVisible (button);
        }
    }

    // Pildoras SWELL V8: largo en compases y curva de crecimiento.
    for (int i = 0; i < trazo::kSwellLengthCount; ++i)
    {
        auto& button = swellLengthButtons[(std::size_t) i];
        button.setButtonText (juce::String (trazo::swellLengthName (i))
                              + (i == 3 ? juce::String (juce::CharPointer_UTF8 (" comp\xc3\xa1" "s")) : juce::String()));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            const double bpm = processor.getCaptureBpm() > 0.0
                ? processor.getCaptureBpm() : processor.getDetectedBpm();
            const double seconds = bpm > 0.0
                ? trazo::swellLengthBars (i)
                      * processor.getTimeSignatureNumerator() * 60.0 / bpm
                : 0.0;
            applyEchoParam (0, trazo::swellLengthParam (i),
                "LARGO " + juce::String (trazo::swellLengthName (i))
                    + " compas = " + juce::String (seconds, 1)
                    + " s creciendo antes de la palabra.");
        };
        addAndMakeVisible (button);
    }
    for (int i = 0; i < 3; ++i)
    {
        auto& button = curveButtons[(std::size_t) i];
        button.setButtonText (trazo::swellCurveName (i));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            applyEchoParam (4, i == 0 ? 0.0f : (i == 1 ? 0.5f : 1.0f),
                juce::String ("CURVA ") + trazo::swellCurveName (i)
                    + (i == 2 ? ": aguanta bajo y explota al final."
                       : i == 1 ? ": crece parejo de principio a fin."
                                : ": crecimiento clasico, sin bombeo."));
        };
        addAndMakeVisible (button);
    }

    // Pildoras SCRATCH V14: division del ciclo y patron.
    for (int i = 0; i < trazo::kScratchDivisionCount; ++i)
    {
        auto& button = scratchDivisionButtons[(std::size_t) i];
        button.setButtonText (trazo::scratchDivisionName (i));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            const double bpm = processor.getCaptureBpm() > 0.0
                ? processor.getCaptureBpm() : processor.getDetectedBpm();
            const double ms = bpm > 0.0
                ? trazo::scratchDivisionBeats (i) * 60000.0 / bpm : 0.0;
            applyEchoParam (0, trazo::scratchDivisionParam (i),
                "TIEMPO " + juce::String (trazo::scratchDivisionName (i))
                    + " = " + juce::String (juce::roundToInt (ms))
                    + " ms por vaiven completo, al tempo.");
        };
        addAndMakeVisible (button);
    }
    for (int i = 0; i < trazo::kScratchPatternCount; ++i)
    {
        auto& button = scratchPatternButtons[(std::size_t) i];
        button.setButtonText (trazo::scratchPatternName (i));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            applyEchoParam (1, trazo::scratchPatternParam (i),
                juce::String ("PATRON ") + trazo::scratchPatternName (i)
                    + (i == 0 ? ": ida y vuelta suave, el clasico."
                       : i == 1 ? ": empuja sonando y corta al volver."
                       : i == 2 ? ": cortes de crossfader ritmicos."
                                : ": vaiven rapido y corto, nervioso."));
        };
        addAndMakeVisible (button);
    }

    // Pildoras STUTTER V15: division del slice y modo.
    for (int i = 0; i < trazo::kStutterDivisionCount; ++i)
    {
        auto& button = stutterDivisionButtons[(std::size_t) i];
        button.setButtonText (trazo::stutterDivisionName (i));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            const double bpm = processor.getCaptureBpm() > 0.0
                ? processor.getCaptureBpm() : processor.getDetectedBpm();
            const double ms = bpm > 0.0
                ? trazo::stutterDivisionBeats (i) * 60000.0 / bpm : 0.0;
            applyEchoParam (0, trazo::stutterDivisionParam (i),
                "TIEMPO " + juce::String (trazo::stutterDivisionName (i))
                    + " = " + juce::String (juce::roundToInt (ms))
                    + " ms por slice, al tempo del proyecto.");
        };
        addAndMakeVisible (button);
    }
    for (int i = 0; i < trazo::kStutterModeCount; ++i)
    {
        auto& button = stutterModeButtons[(std::size_t) i];
        button.setButtonText (trazo::stutterModeName (i));
        button.setClickingTogglesState (true);
        button.setColour (juce::TextButton::buttonOnColourId, gold);
        button.onClick = [this, i]
        {
            applyEchoParam (1, trazo::stutterModeParam (i),
                juce::String ("MODO ") + trazo::stutterModeName (i)
                    + (i == 0 ? ": repite el primer slice, el clasico."
                       : i == 1 ? ": acelera los slices hasta el buzz, con hueco antes del drop."
                       : i == 2 ? ": los slices van y vuelven, reversa al volver."
                       : i == 3 ? ": slices al azar con semilla fija: mismo gesto siempre."
                       : i == 4 ? ": corta la frase en ritmo, sin repetir."
                       : i == 5 ? ": tartamudea ANTES de la silaba pintada y desemboca en ella intacta."
                                : ": repeticiones al reves ANTES de la silaba, desemboca en ella intacta."));
        };
        addAndMakeVisible (button);
    }

    effectTitleLabel.setFont (gaucho::serifFont (24.0f, 0.04f));
    effectTitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (effectTitleLabel);
    statusLabel.setColour (juce::Label::textColourId, textMain);
    statusLabel.setFont (monoFont (12.0f));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);
    alignLabel.setColour (juce::Label::textColourId,
                          gaucho::textPrimary.withAlpha (0.88f));
    alignLabel.setFont (monoFont (11.0f));
    alignLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (alignLabel);
    // Ayuda contextual de una linea (efecto/knob seleccionado).
    helpLabel.setColour (juce::Label::textColourId, textMuted);
    helpLabel.setFont (font (11.0f));
    helpLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (helpLabel);

    brushButton.setClickingTogglesState (true);
    eraserButton.setClickingTogglesState (true);
    brushButton.setColour (juce::TextButton::buttonOnColourId, gold);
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
        // Monitor activo ambar como la referencia V18; CAPTURAR
        // sigue siendo el primario de la barra de memoria.
        button->setColour (juce::TextButton::buttonOnColourId, accent);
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

    presetBox.setTextWhenNothingSelected ("Sin preset");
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
    undoButton.getProperties().set ("icon", "undo");
    redoButton.getProperties().set ("icon", "redo");
    undoButton.setButtonText ("");
    redoButton.setButtonText ("");
    undoButton.onClick = [this] { undo(); };
    redoButton.onClick = [this] { redo(); };
    captureButton.setColour (juce::TextButton::buttonOnColourId, accent);
    captureButton.getProperties().set ("capture", true); // reborde bronce V23
    captureButton.setClickingTogglesState (true);
    captureButton.setToggleState (processor.isCaptureArmed(),
                                  juce::dontSendNotification);
    captureButton.onClick = [this]
    {
        const bool armed = captureButton.getToggleState();
        processor.setCaptureArmed (armed);
        setHelp (armed
            ? "CAPTURAR armado: cada seccion que suene queda en la "
              "memoria, sin olvidar las anteriores."
            : "CAPTURAR apagado: la memoria no se toca al reproducir.");
        updateStatus();
    };
    forgetButton.onClick = [this]
    {
        // Olvida solo el bloque de 4 compases donde esta el
        // playhead (o el primero capturado si esta parado).
        const int numerator = juce::jmax (1,
            processor.getTimeSignatureNumerator());
        const double bpm = processor.getCaptureBpm() > 0.0
            ? processor.getCaptureBpm() : processor.getDetectedBpm();
        if (! processor.hasCapture() || bpm <= 0.0)
        {
            setHelp ("Nada que olvidar: la memoria esta vacia.");
            return;
        }
        const double beatSec = 60.0 / bpm;
        const double blockBeats = 4.0 * (double) numerator;
        const double ppqNow = processor.getCurrentPpq() >= 0.0
            ? processor.getCurrentPpq() : processor.getCaptureStartPpq();
        const double blockStartBeat =
            std::floor (ppqNow / blockBeats) * blockBeats;
        const double startSec = (blockStartBeat
            - processor.getCaptureStartPpq()) * beatSec;
        processor.forgetMemoryRangeSeconds (
            startSec, startSec + blockBeats * beatSec);
        exportDirty = true;
        setHelp ("Seccion " + juce::String (trazo::barBlockLabel (
                     trazo::barForPpq (ppqNow, numerator)))
                 + " olvidada. El resto de la memoria queda.");
        rebuildPeaksFromCapture();
        updateStatus();
    };
    newTakeButton.onClick = [this]
    {
        pushUndo();
        regions.clear();
        selectedRegion = -1;
        clearCaptureButton.onClick();
        captureButton.setToggleState (true, juce::dontSendNotification);
        setHelp ("Nueva toma: memoria y zonas limpias, CAPTURAR "
                 "armado. Dale play y graba seccion por seccion.");
    };
    previewButton.setClickingTogglesState (true);
    previewButton.setColour (juce::TextButton::buttonOnColourId, gold);
    // Transporte central V18: play/pausa circular del preview
    // interno (no controla Ableton), sin anterior/siguiente.
    previewButton.getProperties().set ("round", true);
    previewButton.getProperties().set ("icon", "play");
    previewButton.setButtonText ("");
    previewButton.onClick = [this]
    {
        if (processor.isPreviewPlaying())
        {
            processor.stopPreview();
            setHelp ("Preview detenido. Click en la regla para "
                     "escuchar desde ese punto.");
        }
        else
            startPreviewAt (lastPreviewStartSeconds);
        updatePreviewButtons();
    };
    loopButton.setClickingTogglesState (true);
    loopButton.setColour (juce::TextButton::buttonOnColourId, gold);
    loopButton.onClick = [this]
    {
        setHelp (loopButton.getToggleState()
            ? "LOOP 4 COMPASES: repite el bloque donde clickeaste "
              "(9-12, 13-16...) para pulir el efecto."
            : "Loop apagado: el preview sigue hasta el final.");
        if (processor.isPreviewPlaying())
            startPreviewAt (std::max (0.0,
                                      processor.getPreviewOffsetSeconds()));
    };
    for (auto* button : { &presetPrevButton, &presetNextButton,
                          &undoButton, &redoButton,
                          &captureButton, &newTakeButton, &forgetButton,
                          &previewButton, &loopButton })
        addAndMakeVisible (*button);

    dragFx.title = "Arrastrar solo FX";
    dragFx.primary = false; // hueso firme; primario ambar: CAPTURAR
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

    // Tooltips V13 de una linea, mismo tono que la ayuda
    // contextual: que se descubra sin leer el README el click
    // derecho = goma, doble click en la onda = preview y doble
    // click en perilla = reset.
    {
        const char* keys[trazo::kNumEffects] = {
            "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=" };
        for (std::size_t i = 0; i < effectPills.size(); ++i)
            effectPills[i].setTooltip (
                juce::String (trazo::effectHelp (effectPills[i].effect))
                + " Tecla " + keys[i] + ".");
    }
    waveform.setTooltip (
        "Izquierdo pinta, derecho despinta (goma). Click en la "
        "regla o doble click en la onda: escuchar desde ahi. "
        "Rueda: zoom. E: goma, B: pincel.");
    brushButton.setTooltip ("PINCEL (B): arrastra sobre la onda para pintar el efecto activo.");
    eraserButton.setTooltip ("GOMA (E): arrastra para despintar. Igual con click derecho, sin cambiar de herramienta.");
    snapButton.setTooltip ("SNAP: el trazo se pega a la grilla (compas, tiempo o 1/16).");
    zoomOutButton.setTooltip ("Alejar la onda. Rueda del mouse: zoom donde apuntas.");
    zoomInButton.setTooltip ("Acercar la onda para pintar con precision (+).");
    zoomFitButton.setTooltip ("Ver toda la memoria de una vez.");
    captureButton.setTooltip ("CAPTURAR (C): arma la memoria. Cada seccion que suena queda guardada en su compas, sin olvidar las anteriores.");
    newTakeButton.setTooltip ("NUEVA TOMA: limpia memoria y zonas, y deja CAPTURAR armado.");
    forgetButton.setTooltip ("OLVIDAR: borra solo el bloque de 4 compases del playhead.");
    loadButton.setTooltip ("CARGAR AUDIO: trae el archivo de voz a la memoria, sin esperar la pasada.");
    previewButton.setTooltip ("ESCUCHAR (P): preview interno desde el ultimo click en la regla. No mueve el playhead de Ableton.");
    loopButton.setTooltip ("LOOP 4 COMPASES: repite el bloque clickeado (9-12, 13-16...) para pulir el efecto.");
    mixButton.setTooltip ("MIX (M): voz con los efectos puestos, como suena en la pista.");
    deltaButton.setTooltip ("DELTA (D): solo lo que FACON agrega. Ideal para no pasarte.");
    originalButton.setTooltip ("ORIGINAL (O): la voz seca, para comparar.");
    dragFx.setTooltip ("ARRASTRAR SOLO FX: solta en la playlist solo lo agregado, con colas. El nombre dice en que compas va.");
    dragClip.setTooltip ("ARRASTRAR AL DAW: el clip completo con efectos, listo para la pista.");
    presetBox.setTooltip ("PRESETS: punto de partida musical por efecto. Flechas para recorrerlos.");
    presetPrevButton.setTooltip ("Preset anterior.");
    presetNextButton.setTooltip ("Preset siguiente.");
    undoButton.setTooltip ("DESHACER (Ctrl+Z): vuelve el trazo o ajuste anterior.");
    redoButton.setTooltip ("REHACER (Ctrl+Shift+Z).");
    saveButton.setTooltip ("GUARDAR WAV: exporta el render completo a un archivo.");
    clearRegionsButton.setTooltip ("BORRAR ZONAS: despinta todo (con undo). La memoria queda.");
    alignBarDown.setTooltip ("Corre la memoria un compas para atras.");
    alignBarUp.setTooltip ("Corre la memoria un compas para adelante.");
    alignBeatDown.setTooltip ("Corre la memoria un tiempo para atras.");
    alignBeatUp.setTooltip ("Corre la memoria un tiempo para adelante.");
    for (int i = 0; i < trazo::kDelayDivisionCount; ++i)
        divisionButtons[(std::size_t) i].setTooltip (
            "TIEMPO " + juce::String (trazo::delayDivisionName (i))
            + ": cada cuanto repite el eco, al tempo del proyecto.");
    for (int i = 0; i < 3; ++i)
        modeButtons[(std::size_t) i].setTooltip (
            juce::String ("MODO ") + trazo::delayModeName (i)
            + (i == 2 ? ": el eco rebota de izquierda a derecha."
               : i == 1 ? ": cada canal repite en su lado."
                        : ": un eco central, firme y mono."));
    {
        const char* filterTips[4] = {
            "Filtro ABIERTO: repeticiones brillantes, casi sin filtro.",
            "Filtro CALIDO: cada repeticion se oscurece como cinta.",
            "Filtro TELEFONO: eco angosto, bien atras de la voz.",
            "Filtro OSCURO: eco grave y lejano, para no tapar nada." };
        for (int i = 0; i < 4; ++i)
            filterPresetButtons[(std::size_t) i].setTooltip (filterTips[i]);
    }
    for (int i = 0; i < trazo::kSwellLengthCount; ++i)
        swellLengthButtons[(std::size_t) i].setTooltip (
            "LARGO " + juce::String (trazo::swellLengthName (i))
            + " compas: cuanto crece antes de la palabra.");
    for (int i = 0; i < trazo::kScratchDivisionCount; ++i)
        scratchDivisionButtons[(std::size_t) i].setTooltip (
            "TIEMPO " + juce::String (trazo::scratchDivisionName (i))
            + ": duracion del vaiven completo, al tempo del proyecto.");
    for (int i = 0; i < trazo::kScratchPatternCount; ++i)
        scratchPatternButtons[(std::size_t) i].setTooltip (
            juce::String ("PATRON ") + trazo::scratchPatternName (i)
            + (i == 0 ? ": ida y vuelta suave, el clasico."
               : i == 1 ? ": empuja sonando y corta al volver."
               : i == 2 ? ": cortes de crossfader ritmicos."
                        : ": vaiven rapido y corto, nervioso."));
    for (int i = 0; i < trazo::kStutterDivisionCount; ++i)
        stutterDivisionButtons[(std::size_t) i].setTooltip (
            "TIEMPO " + juce::String (trazo::stutterDivisionName (i))
            + ": largo de cada slice, al tempo del proyecto.");
    for (int i = 0; i < trazo::kStutterModeCount; ++i)
        stutterModeButtons[(std::size_t) i].setTooltip (
            juce::String ("MODO ") + trazo::stutterModeName (i)
            + (i == 0 ? ": repite el primer slice."
               : i == 1 ? ": acelera hasta el buzz con hueco final."
               : i == 2 ? ": ida y vuelta con reversa."
               : i == 3 ? ": azar determinista por zona."
               : i == 4 ? ": cortes ritmicos sobre la frase."
               : i == 5 ? ": repeticiones antes de la silaba, desemboca en ella."
                        : ": repeticiones al reves antes de la silaba."));
    for (int i = 0; i < 3; ++i)
        curveButtons[(std::size_t) i].setTooltip (
            juce::String ("CURVA ") + trazo::swellCurveName (i)
            + (i == 2 ? ": aguanta bajo y explota al final."
               : i == 1 ? ": crece parejo de principio a fin."
                        : ": crecimiento clasico, sin bombeo."));

    setTool (WaveformView::Tool::Brush);
    setMonitorMode (processor.getMonitorMode());
    selectEffect (trazo::Effect::Swell);
    waveform.setRegions (regions, selectedRegion);
    updatePillZoneCounts();
    lastRegionsVersion = processor.getRegionsVersion();
    rebuildPeaksFromCapture();
    updateStatus();
    startTimer (33);
}

TrazoEditor::~TrazoEditor()
{
    processor.stopPreview(); // cerrar el editor detiene el preview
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
    setHelp (tool == WaveformView::Tool::Eraser
        ? "GOMA: arrastra para despintar. Igual con click derecho, "
          "sin cambiar de herramienta."
        : "PINCEL: izquierdo pinta, derecho despinta. Click en la "
          "regla para escuchar desde ahi.");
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
    const juce::String names[4] = { "Snap off", "Snap " + compasWord(),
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
        // Texto completo V23 con el compas destino real:
        // "antes del compas" + numero, o "antes del 1".
        const auto destino = dragDropHint.isEmpty()
            ? compasWord()
            : dragDropHint.startsWith ("antes")
                  ? utf8 ("comp\xc3\xa1" "s 1")
                  : dragDropHint.fromFirstOccurrenceOf (" ", false, false)
                        .isNotEmpty()
                        ? compasWord() + " "
                              + dragDropHint.fromFirstOccurrenceOf (
                                    " ", false, false)
                        : dragDropHint;
        fxSub = utf8 ("solo lo agregado - antes del ") + destino;
        clipSub = utf8 ("voz + efectos - antes del ") + destino;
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
    if (preset.hasCompanion)
    {
        // Doble capa (Doble eco criollo): el otro delay queda
        // ajustado al mismo tiempo, listo para pintar encima.
        processor.setEffectSettings (preset.companionEffect,
                                     preset.companionSettings);
        setHelp ("DOBLE ECO CRIOLLO: DELAY 3/16 calido + DELAY 2 "
                 "1/4 oscuro. Pinta cada capa con su pincel sobre "
                 "la misma frase y suenan las dos.");
    }
    if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
        && regions[(std::size_t) selectedRegion].effect == preset.effect)
    {
        regions[(std::size_t) selectedRegion].mix = preset.settings.mix;
        regions[(std::size_t) selectedRegion].params = preset.settings.params;
        syncRegionsToProcessor();
    }
    selectEffect (preset.effect);
    presetBox.setSelectedId (presetIndex + 1,
                             juce::dontSendNotification);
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
    // Acento del panel: color del efecto activo en arcos de
    // perilla, titulo y pildoras de tiempo/modo/filtro/curva.
    const auto fxColour = colourForEffect (effect);
    for (auto& knob : knobs)
    {
        knob.setColour (juce::Slider::rotarySliderFillColourId, fxColour);
        knob.repaint();
    }
    effectTitleLabel.setColour (juce::Label::textColourId,
                                fxColour.brighter (0.25f));
    for (auto& b : divisionButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : modeButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : filterPresetButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : swellLengthButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : curveButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : scratchDivisionButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : scratchPatternButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : stutterDivisionButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    for (auto& b : stutterModeButtons)
        b.setColour (juce::TextButton::buttonOnColourId, fxColour);
    setHelp (trazo::effectHelp (effect));
    loadKnobsForCurrentEffect();
    resized(); // el panel crece solo para DELAY/THROW, onda intacta
    repaint();
}

bool TrazoEditor::isEchoSelected() const
{
    return trazo::isEchoEffect (currentEffect);
}

void TrazoEditor::startPreviewAt (double seconds)
{
    if (! processor.hasCapture())
    {
        setHelp ("Primero captura o carga la voz; despues click en "
                 "la regla para escuchar desde ahi.");
        return;
    }
    if (processor.isTransportPlaying())
    {
        setHelp ("El DAW esta sonando: el preview no se suma encima. "
                 "Para el transporte y clickea la regla.");
        return;
    }
    lastPreviewStartSeconds = std::max (0.0, seconds);
    const double bpm = processor.getCaptureBpm() > 0.0
        ? processor.getCaptureBpm() : processor.getDetectedBpm();
    const int numerator = juce::jmax (1,
        processor.getTimeSignatureNumerator());
    double loopStart = 0.0, loopEnd = 0.0;
    juce::String blockText;
    if (bpm > 0.0)
    {
        const double beatSec = 60.0 / bpm;
        const double blockBeats = 4.0 * (double) numerator;
        const double startPpq = processor.getCaptureStartPpq();
        const double ppq = startPpq + seconds / beatSec;
        const double blockStartBeat =
            std::floor (ppq / blockBeats) * blockBeats;
        loopStart = (blockStartBeat - startPpq) * beatSec;
        loopEnd = loopStart + blockBeats * beatSec;
        blockText = " bloque " + juce::String (trazo::barBlockLabel (
            trazo::barForPpq (ppq, numerator)));
    }
    processor.startPreview (seconds, loopButton.getToggleState(),
                            loopStart, loopEnd);
    setHelp (juce::String ("Escuchando desde ahi (preview interno")
             + blockText
             + (loopButton.getToggleState() ? ", en loop" : "")
             + "). No mueve el playhead de Ableton.");
    updatePreviewButtons();
    updateStatus();
}

void TrazoEditor::updatePreviewButtons()
{
    const bool playing = processor.isPreviewPlaying();
    previewButton.setToggleState (playing, juce::dontSendNotification);
    previewButton.getProperties().set ("icon",
                                       playing ? "pause" : "play");
    previewButton.repaint();
    lastPreviewPlaying = playing;
}

// Cambia un parametro de pildora (tiempo/modo/filtro) preservando
// todo lo demas, en el ajuste recordado y en la zona seleccionada.
void TrazoEditor::applyEchoParam (int paramIndex, float value,
                                  const juce::String& help,
                                  bool pushUndoFirst)
{
    if (! isEchoSelected() && ! trazo::isSwellEffect (currentEffect)
        && ! trazo::isScratchEffect (currentEffect)
        && ! trazo::isStutterEffect (currentEffect))
        return;
    const bool hasZone = selectedRegion >= 0
        && selectedRegion < (int) regions.size()
        && regions[(std::size_t) selectedRegion].effect == currentEffect;
    if (hasZone && pushUndoFirst)
        pushUndo();
    trazo::EffectSettings settings =
        processor.getEffectSettings (currentEffect);
    if (hasZone)
    {
        settings.mix = regions[(std::size_t) selectedRegion].mix;
        settings.params = regions[(std::size_t) selectedRegion].params;
    }
    settings.params[(std::size_t) paramIndex] = value;
    processor.setEffectSettings (currentEffect, settings);
    if (hasZone)
    {
        regions[(std::size_t) selectedRegion].mix = settings.mix;
        regions[(std::size_t) selectedRegion].params = settings.params;
        syncRegionsToProcessor();
        waveform.triggerSwellAnimation (selectedRegion);
    }
    setHelp (help);
    loadKnobsForCurrentEffect();
}

void TrazoEditor::updateEchoControls (const trazo::EffectSettings& settings)
{
    const bool echo = isEchoSelected();
    const int division = trazo::delayDivisionIndex (settings.params[0]);
    const int mode = trazo::delayModeIndex (settings.params[2]);
    for (int i = 0; i < trazo::kDelayDivisionCount; ++i)
    {
        divisionButtons[(std::size_t) i].setVisible (echo);
        divisionButtons[(std::size_t) i].setToggleState (
            echo && i == division, juce::dontSendNotification);
    }
    for (int i = 0; i < 3; ++i)
    {
        modeButtons[(std::size_t) i].setVisible (echo);
        modeButtons[(std::size_t) i].setToggleState (
            echo && i == mode, juce::dontSendNotification);
    }
    // Preset de filtro activo si low/high coinciden con uno.
    const double lows[4] = { 20.0, 250.0, 500.0, 350.0 };
    const double highs[4] = { 18000.0, 4500.0, 3000.0, 1800.0 };
    const double lowNow = trazo::delayLowCutHz (settings.params[3]);
    const double highNow = trazo::delayHighCutHz (settings.params[4]);
    const bool swell = trazo::isSwellEffect (currentEffect);
    const int swellLength = trazo::swellLengthIndex (settings.params[0]);
    const int curve = trazo::swellCurveIndex (settings.params[4]);
    for (int i = 0; i < trazo::kSwellLengthCount; ++i)
    {
        swellLengthButtons[(std::size_t) i].setVisible (swell);
        swellLengthButtons[(std::size_t) i].setToggleState (
            swell && i == swellLength, juce::dontSendNotification);
    }
    for (int i = 0; i < 3; ++i)
    {
        curveButtons[(std::size_t) i].setVisible (swell);
        curveButtons[(std::size_t) i].setToggleState (
            swell && i == curve, juce::dontSendNotification);
    }
    const bool scratch = trazo::isScratchEffect (currentEffect);
    const int scratchDivision = trazo::scratchDivisionIndex (settings.params[0]);
    const int scratchPattern = trazo::scratchPatternIndex (settings.params[1]);
    for (int i = 0; i < trazo::kScratchDivisionCount; ++i)
    {
        scratchDivisionButtons[(std::size_t) i].setVisible (scratch);
        scratchDivisionButtons[(std::size_t) i].setToggleState (
            scratch && i == scratchDivision, juce::dontSendNotification);
    }
    for (int i = 0; i < trazo::kScratchPatternCount; ++i)
    {
        scratchPatternButtons[(std::size_t) i].setVisible (scratch);
        scratchPatternButtons[(std::size_t) i].setToggleState (
            scratch && i == scratchPattern, juce::dontSendNotification);
    }
    const bool stutter = trazo::isStutterEffect (currentEffect);
    const int stutterDivision = trazo::stutterDivisionIndex (settings.params[0]);
    const int stutterMode = trazo::stutterModeIndex (settings.params[1]);
    for (int i = 0; i < trazo::kStutterDivisionCount; ++i)
    {
        stutterDivisionButtons[(std::size_t) i].setVisible (stutter);
        stutterDivisionButtons[(std::size_t) i].setToggleState (
            stutter && i == stutterDivision, juce::dontSendNotification);
    }
    for (int i = 0; i < trazo::kStutterModeCount; ++i)
    {
        stutterModeButtons[(std::size_t) i].setVisible (stutter);
        stutterModeButtons[(std::size_t) i].setToggleState (
            stutter && i == stutterMode, juce::dontSendNotification);
    }
    for (int i = 0; i < 4; ++i)
    {
        filterPresetButtons[(std::size_t) i].setVisible (echo);
        filterPresetButtons[(std::size_t) i].setToggleState (
            echo && std::abs (std::log (lowNow / lows[i])) < 0.08
                 && std::abs (std::log (highNow / highs[i])) < 0.08,
            juce::dontSendNotification);
    }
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
    const auto defaults = trazo::defaultSettings (currentEffect);
    const int count = knobCountFor (currentEffect);
    knobs[0].setValue (settings.mix, juce::dontSendNotification);
    knobs[0].setDoubleClickReturnValue (true, defaults.mix);
    for (int k = 1; k < (int) knobs.size(); ++k)
    {
        const bool visible = k < count;
        knobs[(std::size_t) k].setVisible (visible);
        knobLabels[(std::size_t) k].setVisible (visible);
        knobValueLabels[(std::size_t) k].setVisible (visible);
        if (! visible)
            continue;
        const int param = knobParamIndex (currentEffect, k);
        knobs[(std::size_t) k].setValue (
            settings.params[(std::size_t) param],
            juce::dontSendNotification);
        knobs[(std::size_t) k].setDoubleClickReturnValue (
            true, (stutterBeforeActive() && param == 5)
                      ? trazo::stutterBeforeParam (4)
                      : defaults.params[(std::size_t) param]);
    }
    for (int k = 0; k < (int) knobs.size(); ++k)
        knobs[(std::size_t) k].setTooltip (
            knobHelp (currentEffect, k,
                      stutterBeforeActive())
            + " Doble click: vuelve al valor de fabrica.");
    updateEchoControls (settings);
    updateKnobLabels();
    if (trazo::isSwellEffect (currentEffect))
        waveform.setSwellPreview (settings.mix, settings.params);
    if (trazo::isStutterEffect (currentEffect))
        waveform.setStutterPreview (settings.mix, settings.params);
}

void TrazoEditor::updateKnobLabels()
{
    knobLabels[0].setText ("MIX", juce::dontSendNotification);
    knobValueLabels[0].setText (
        juce::String (juce::roundToInt (knobs[0].getValue() * 100)) + "%",
        juce::dontSendNotification);
    const int count = knobCountFor (currentEffect);
    for (int k = 1; k < count; ++k)
    {
        const int param = knobParamIndex (currentEffect, k);
        // En modo ANTES el knob Filtro es LARGO (repeticiones).
        const bool largo = stutterBeforeActive() && param == 5;
        const auto name = largo ? juce::String ("LARGO")
            : juce::String (
                  trazo::effectParamName (currentEffect, param))
                  .toUpperCase();
        const auto value = largo
            ? "x" + juce::String (trazo::stutterBeforeRepeats (
                  (float) knobs[(std::size_t) k].getValue()))
            : juce::String (trazo::effectParamDisplay (
                  currentEffect, param,
                  (float) knobs[(std::size_t) k].getValue()));
        knobLabels[(std::size_t) k].setText (name,
                                             juce::dontSendNotification);
        knobValueLabels[(std::size_t) k].setText (
            value, juce::dontSendNotification);
    }
    // Titulo: en DELAY/THROW muestra division y ms al tempo.
    juce::String title = trazo::effectName (currentEffect);
    if (isEchoSelected())
    {
        trazo::EffectSettings settings =
            processor.getEffectSettings (currentEffect);
        if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
            && regions[(std::size_t) selectedRegion].effect == currentEffect)
            settings.params = regions[(std::size_t) selectedRegion].params;
        const int division = trazo::delayDivisionIndex (settings.params[0]);
        const double bpm = processor.getCaptureBpm() > 0.0
            ? processor.getCaptureBpm() : processor.getDetectedBpm();
        title += "  " + juce::String (trazo::delayDivisionName (division));
        if (bpm > 0.0)
            title += "  " + juce::String (juce::roundToInt (
                trazo::delayDivisionBeats (
                    division, processor.getTimeSignatureNumerator())
                * 60000.0 / bpm)) + " ms";
    }
    else if (trazo::isScratchEffect (currentEffect))
    {
        trazo::EffectSettings settings =
            processor.getEffectSettings (currentEffect);
        if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
            && regions[(std::size_t) selectedRegion].effect == currentEffect)
            settings.params = regions[(std::size_t) selectedRegion].params;
        const int division = trazo::scratchDivisionIndex (settings.params[0]);
        const double bpm = processor.getCaptureBpm() > 0.0
            ? processor.getCaptureBpm() : processor.getDetectedBpm();
        title += "  " + juce::String (trazo::scratchPatternName (
                     trazo::scratchPatternIndex (settings.params[1])))
                 + "  " + juce::String (trazo::scratchDivisionName (division));
        if (bpm > 0.0)
            title += "  " + juce::String (juce::roundToInt (
                trazo::scratchDivisionBeats (division) * 60000.0 / bpm))
                + " ms";
    }
    else if (trazo::isStutterEffect (currentEffect))
    {
        trazo::EffectSettings settings =
            processor.getEffectSettings (currentEffect);
        if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
            && regions[(std::size_t) selectedRegion].effect == currentEffect)
            settings.params = regions[(std::size_t) selectedRegion].params;
        const int division = trazo::stutterDivisionIndex (settings.params[0]);
        const double bpm = processor.getCaptureBpm() > 0.0
            ? processor.getCaptureBpm() : processor.getDetectedBpm();
        title += "  " + juce::String (trazo::stutterModeName (
                     trazo::stutterModeIndex (settings.params[1])));
        if (trazo::isStutterBeforeMode (settings.params))
            title += " x" + juce::String (
                trazo::stutterBeforeRepeats (settings.params[5]));
        title += "  " + juce::String (trazo::stutterDivisionName (division));
        if (bpm > 0.0)
            title += "  " + juce::String (juce::roundToInt (
                trazo::stutterDivisionBeats (division) * 60000.0 / bpm))
                + " ms";
    }
    else if (trazo::isSwellEffect (currentEffect))
    {
        trazo::EffectSettings settings =
            processor.getEffectSettings (currentEffect);
        if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
            && regions[(std::size_t) selectedRegion].effect == currentEffect)
            settings.params = regions[(std::size_t) selectedRegion].params;
        const int length = trazo::swellLengthIndex (settings.params[0]);
        const double bpm = processor.getCaptureBpm() > 0.0
            ? processor.getCaptureBpm() : processor.getDetectedBpm();
        title += "  " + juce::String (trazo::swellLengthName (length))
                 + " " + compasWord();
        if (bpm > 0.0)
            title += "  " + juce::String (
                trazo::swellLengthBars (length)
                    * processor.getTimeSignatureNumerator() * 60.0 / bpm,
                1) + " s";
    }
    effectTitleLabel.setText (title, juce::dontSendNotification);
}

void TrazoEditor::updatePillZoneCounts()
{
    for (auto& pill : effectPills)
    {
        int count = 0;
        for (const auto& r : regions)
            if (r.effect == pill.effect)
                ++count;
        if (pill.zoneCount != count)
        {
            pill.zoneCount = count;
            pill.repaint();
        }
    }
    if (! transportBounds.isEmpty())
        repaint (transportBounds); // leyenda dinamica V18
}

void TrazoEditor::syncRegionsToProcessor (bool)
{
    processor.setRegions (regions);
    lastRegionsVersion = processor.getRegionsVersion();
    waveform.setRegions (regions, selectedRegion);
    updatePillZoneCounts();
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
    lastCoverageVersion = processor.getCoverageVersion();
    waveform.setPeaks (std::move (peaks), processor.getCaptureDurationSeconds(),
                       bpm, processor.getCaptureStartPpq(),
                       processor.getTimeSignatureNumerator());
    waveform.setCoverage (processor.getCoverageIntervals());
    waveform.setRegions (regions, selectedRegion);
}

bool TrazoEditor::swellNeedsAir() const
{
    const double bpm = processor.getCaptureBpm() > 0.0
        ? processor.getCaptureBpm() : processor.getDetectedBpm();
    if (bpm <= 0.0)
        return false;
    const double beat = 60.0 / bpm;
    for (const auto& r : regions)
        if (r.effect == trazo::Effect::Swell)
        {
            const double need = trazo::swellLengthBars (
                    trazo::swellLengthIndex (r.params[0]))
                    * processor.getTimeSignatureNumerator() * beat
                + trazo::detail::swellGapSeconds (r.params[2]);
            if (need > r.start + 0.01)
                return true;
        }
    return false;
}

bool TrazoEditor::stutterBeforeNeedsAir() const
{
    const double bpm = processor.getCaptureBpm() > 0.0
        ? processor.getCaptureBpm() : processor.getDetectedBpm();
    if (bpm <= 0.0)
        return false;
    for (const auto& r : regions)
        if (r.effect == trazo::Effect::Stutter
            && trazo::isStutterBeforeMode (r.params)
            && trazo::stutterBeforeVisual (r, bpm).start < -0.01)
            return true;
    return false;
}

bool TrazoEditor::stutterBeforeActive() const
{
    if (! trazo::isStutterEffect (currentEffect))
        return false;
    if (selectedRegion >= 0 && selectedRegion < (int) regions.size()
        && regions[(std::size_t) selectedRegion].effect == currentEffect)
        return trazo::isStutterBeforeMode (
            regions[(std::size_t) selectedRegion].params);
    return trazo::isStutterBeforeMode (
        processor.getEffectSettings (currentEffect).params);
}

void TrazoEditor::updateStatus()
{
    juce::String text;
    const bool playing = processor.isTransportPlaying();
    const bool armed = processor.isCaptureArmed();

    const int numeratorNow = juce::jmax (1,
        processor.getTimeSignatureNumerator());
    const double ppqNow = processor.getCurrentPpq();
    const auto section = processor.hasCurrentPpq()
        ? " - seccion " + juce::String (trazo::barBlockLabel (
              trazo::barForPpq (ppqNow, numeratorNow)))
        : juce::String();
    const auto memoryLabel = processor.getMemoryLabel();
    const auto memoryText = memoryLabel.isNotEmpty()
        ? "Memoria: " + memoryLabel + " capturados" : juce::String();
    if (fileDragOver)
        text = "Solta el audio y " + juce::String (trazo::kProductName)
               + " lo carga en la memoria";
    else if (processor.isMemoryFull())
        text = "Memoria llena (5 min): olvida una seccion o Nueva toma";
    else if (processor.isPreviewPlaying())
        text = "Preview interno: escuchando desde ahi" + section;
    else if (playing && armed)
        text = "Grabando en la memoria" + section
               + (memoryText.isNotEmpty() ? " - " + memoryText : "");
    else if (! processor.hasCapture())
        text = "Dale play con CAPTURAR armado o carga tu voz";
    else if (processor.isMemoryStateOmitted())
        text = memoryText + " (audio muy grande para guardar en el "
               "proyecto: zonas si se guardan)";
    else if (regions.empty())
        text = memoryText + " - pinta sobre la onda";
    else if (swellNeedsAir() && ! playing
             && ! processor.isPreviewPlaying())
        text = "SWELL: falta aire antes de la palabra; el crecimiento "
               "arranca antes de la captura";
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
        text = memoryText.isNotEmpty()
            ? memoryText + " - listo, suena puesto en la pista"
            : "Listo: play desde el mismo " + compasWord() + " y suena con efecto";

    // V13: el aviso de falta de aire tambien durante play (antes
    // solo parado; la cola rayada de la V12 ayuda, esto lo dice).
    if (swellNeedsAir() && (playing || processor.isPreviewPlaying()))
        text += " - SWELL sin aire antes de la palabra";
    if (stutterBeforeNeedsAir())
        text += " - STUTTER ANTES sin aire antes de la silaba";
    if (text != lastStatusText)
    {
        lastStatusText = text;
        statusLabel.setText (text, juce::dontSendNotification);
    }

    // Estado legible: rangos reales capturados, no el origen
    // crudo del lienzo (V21: nada de "desde compas -23.-3").
    auto alignText = processor.hasCapture()
        ? (memoryLabel.isNotEmpty()
               ? "Memoria: " + memoryLabel + " capturados"
               : juce::String ("Memoria capturada"))
              + (loadedFileName.isNotEmpty() ? "  " + loadedFileName : "")
        : juce::String ("Sin memoria todavia");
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
        if (isEchoSelected() || trazo::isSwellEffect (currentEffect)
            || trazo::isScratchEffect (currentEffect)
            || trazo::isStutterEffect (currentEffect))
            updateKnobLabels(); // ms/segundos segun BPM nuevo
    }
}

void TrazoEditor::timerCallback()
{
    // Timer liviano: playhead (franja), estado, medidores si suena,
    // picos del rango ensuciado (captura/punch-in), cobertura y
    // resync de zonas si el procesador las corrio (rebase).
    if (processor.getRegionsVersion() != lastRegionsVersion
        && lastRegionsVersion >= 0)
    {
        regions = processor.getRegions();
        selectedRegion = -1;
        lastRegionsVersion = processor.getRegionsVersion();
        waveform.setRegions (regions, selectedRegion);
        updatePillZoneCounts();
        exportDirty = true;
    }
    const int generation = processor.getCaptureGeneration();
    if (generation != lastCaptureGeneration)
    {
        rebuildPeaksFromCapture();
        double a = 0.0, b = 0.0;
        processor.consumeDirtyRange (a, b); // ya reconstruido entero
    }
    else
    {
        const auto nowMs = juce::Time::getMillisecondCounter();
        double dirtyA = 0.0, dirtyB = 0.0;
        if (nowMs - lastPeakSyncMs > 200
            && processor.consumeDirtyRange (dirtyA, dirtyB))
        {
            lastPeakSyncMs = nowMs;
            const double sr = std::max (1.0,
                processor.getProjectSampleRate());
            trazo::StereoBuffer part;
            if (processor.readCaptureRange (
                    (int) (dirtyA * sr),
                    (int) std::ceil ((dirtyB - dirtyA) * sr) + 1, part))
            {
                waveform.splicePeaks (
                    dirtyA, peaksFromBuffer (part),
                    processor.getCaptureDurationSeconds());
                peaksBuiltSamples = processor.getCapturedSamples();
            }
            waveform.setCoverage (processor.getCoverageIntervals());
            lastCoverageVersion = processor.getCoverageVersion();
        }
        else if (processor.getCoverageVersion() != lastCoverageVersion)
        {
            lastCoverageVersion = processor.getCoverageVersion();
            waveform.setCoverage (processor.getCoverageIntervals());
        }
    }
    if (captureButton.getToggleState() != processor.isCaptureArmed())
        captureButton.setToggleState (processor.isCaptureArmed(),
                                      juce::dontSendNotification);

    waveform.tickSwellAnimation();
    waveform.setPlayhead (processor.getPlayheadOffsetSeconds());
    waveform.setPreviewPlayhead (processor.getPreviewOffsetSeconds());
    if (processor.isPreviewPlaying() != lastPreviewPlaying)
        updatePreviewButtons();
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

    // Mini VU V13: balistica suave de la aguja (pieza de El
    // Pampa). 0 VU = -18 dBFS, escala -20..+3.
    {
        const float level = processor.getOutputLevel();
        const float target = level > 0.0001f
            ? juce::jlimit (-20.0f, 3.0f,
                            20.0f * std::log10 (level) + 18.0f)
            : -20.0f;
        vuValue += (target - vuValue) * (target > vuValue ? 0.45f : 0.12f);
    }
    if (processor.isTransportPlaying() || processor.isPreviewPlaying()
        || processor.getOutputLevel() > 0.002f
        || processor.getDeltaLevel() > 0.002f
        || vuValue > -19.5f)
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
    if (mods.isAltDown())
        return false; // no robar atajos del DAW con Alt
    // V14: 1-9/0/-/= eligen los 12 efectos en orden de grilla
    // (antes 0 y - eran zoom: el zoom sigue en +/-, rueda y Fit).
    {
        const int code = key.getKeyCode();
        int effectIndex = -1;
        if (code >= '1' && code <= '9')
            effectIndex = code - '1';
        else if (code == '0')
            effectIndex = 9;
        else if (code == '-')
            effectIndex = 10;
        else if (code == '=')
            effectIndex = 11; // SCRATCH (zoom sigue en + y rueda)
        if (effectIndex >= 0)
        {
            selectEffect (trazo::effectFromIndex (effectIndex));
            return true;
        }
    }
    switch (key.getKeyCode())
    {
        case 'C': case 'c':
            captureButton.triggerClick();
            return true;
        case 'P': case 'p':
            previewButton.triggerClick();
            return true;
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
        case '+': waveform.zoomBy (1.7, -1.0); return true;
        case '_': waveform.zoomBy (0.6, -1.0); return true;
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
    const double startPpq = processor.hasCurrentPpq()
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
                juce::ignoreUnused (peaks);
                safe->processor.loadCaptureAudio (audio, startPpq);
                safe->loadedFileName = fileName;
                safe->rebuildPeaksFromCapture();
                safe->regions = safe->processor.getRegions();
                safe->lastRegionsVersion =
                    safe->processor.getRegionsVersion();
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
    const double startPpq = processor.getCaptureStartPpq() + beats;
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
        ? trazo::renderPreRollSeconds (regions, bpm,
              processor.getTimeSignatureNumerator()) * bpm / 60.0 : 0.0;
    const double clipStartPpq = processor.getCaptureStartPpq() - preRollBeats;
    const int bar = trazo::barForPpq (clipStartPpq, numerator);
    const double beatInBar = clipStartPpq
        - std::floor (clipStartPpq / numerator) * numerator;
    const int beat = (int) std::floor (beatInBar) + 1;
    dragDropHint = clipStartPpq < 0.0
        ? juce::String ("antes del 1")
        : compasWord() + " " + juce::String (bar)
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
    const auto full = getLocalBounds().toFloat();
    const bool narrow = getWidth() < 1150;
    {
        juce::ColourGradient chassis (gaucho::chassisTop,
                                      full.getCentreX(), full.getY(),
                                      gaucho::chassisBottom,
                                      full.getCentreX(),
                                      full.getBottom(), false);
        g.setGradientFill (chassis);
        g.fillRect (full);
        // V22 textura procedural aluminio anodizado, cacheada 128.
        if (! noiseCache.isValid())
        {
            noiseCache = juce::Image (juce::Image::ARGB, 128, 128, true);
            juce::Random rng (0x4641434f);
            juce::Image::BitmapData bits (noiseCache,
                juce::Image::BitmapData::writeOnly);
            for (int yy = 0; yy < 128; ++yy)
                for (int xx = 0; xx < 128; ++xx)
                {
                    const auto v = (juce::uint8) (110 + rng.nextInt (36));
                    bits.setPixelColour (xx, yy,
                        juce::Colour::fromRGBA (v, v, v, 255));
                }
        }
        g.setOpacity (0.02f);
        g.setFillType (juce::FillType (noiseCache, juce::AffineTransform()));
        g.fillRect (full);
        g.setOpacity (1.0f);
    }

    // Laterales de quebracho anchos V18 (24 default / 18 minimo):
    // veta vectorial, guarda vertical grabada, filo cobre.
    for (int side = 0; side < 2; ++side)
    {
        auto cheek = side == 0
            ? juce::Rectangle<float> (0.0f, 0.0f, (float) sideCheekPx,
                                      full.getHeight())
            : juce::Rectangle<float> (full.getRight() - (float) sideCheekPx,
                                      0.0f, (float) sideCheekPx,
                                      full.getHeight());
        juce::ColourGradient wood (side == 0 ? gaucho::woodDark
                                             : gaucho::woodLight,
                                   cheek.getX(), cheek.getCentreY(),
                                   side == 0 ? gaucho::woodLight
                                             : gaucho::woodDark,
                                   cheek.getRight(), cheek.getCentreY(),
                                   false);
        wood.addColour (0.55, gaucho::woodMid);
        g.setGradientFill (wood);
        g.fillRect (cheek);
        g.setColour (gaucho::woodDark.withAlpha (0.20f));
        for (int i = 1; i <= 4; ++i)
        {
            const float vx = cheek.getX()
                + cheek.getWidth() * (float) i / 5.0f;
            g.drawLine (vx, 0.0f, vx + (side == 0 ? 2.0f : -2.0f),
                        full.getHeight(), 1.0f);
        }
        // Guarda vertical grabada en la madera.
        const float gx = cheek.getCentreX();
        for (float cy = 34.0f; cy < full.getHeight() - 20.0f; cy += 46.0f)
        {
            juce::Path diamond;
            diamond.startNewSubPath (gx, cy - 13.0f);
            diamond.lineTo (gx + cheek.getWidth() * 0.30f, cy);
            diamond.lineTo (gx, cy + 13.0f);
            diamond.lineTo (gx - cheek.getWidth() * 0.30f, cy);
            diamond.closeSubPath();
            g.setColour (gaucho::woodDark.withAlpha (0.72f));
            g.strokePath (diamond, juce::PathStrokeType (1.4f));
            g.setColour (gaucho::accentAmberHot.withAlpha (0.42f));
            g.strokePath (diamond, juce::PathStrokeType (0.7f));
            g.setColour (gaucho::woodDark.withAlpha (0.50f));
            g.fillRect (gx - 1.5f, cy - 1.5f, 3.0f, 3.0f);
        }
        g.setColour (gaucho::copperEdge.withAlpha (0.90f));
        g.fillRect (side == 0 ? cheek.getRight() - 1.5f : cheek.getX(),
                    0.0f, 1.5f, full.getHeight());
    }
    for (int side = 0; side < 2; ++side)
    {
        const float jx = side == 0 ? (float) sideCheekPx
                                    : full.getRight() - (float) sideCheekPx;
        juce::ColourGradient shadow (
            juce::Colours::black.withAlpha (0.45f), jx, 0.0f,
            juce::Colours::black.withAlpha (0.0f),
            jx + (side == 0 ? 10.0f : -10.0f), 0.0f, false);
        g.setGradientFill (shadow);
        g.fillRect (side == 0 ? jx : jx - 10.0f, 0.0f, 10.0f,
                    full.getHeight());
    }

    // Tornillos hexagonales de laton V23: 2 por lateral, en las
    // esquinas de la madera, vectoriales con ranura y brillo.
    for (int side = 0; side < 2; ++side)
        for (float sy : { 18.0f, full.getHeight() - 18.0f })
        {
            const float sx = side == 0 ? (float) sideCheekPx * 0.5f
                : full.getRight() - (float) sideCheekPx * 0.5f;
            juce::Path hex;
            for (int k = 0; k < 6; ++k)
            {
                const float a = (float) k * 1.0472f + 0.5236f;
                const juce::Point<float> pt { sx + std::cos (a) * 6.0f,
                                              sy + std::sin (a) * 6.0f };
                if (k == 0) hex.startNewSubPath (pt); else hex.lineTo (pt);
            }
            hex.closeSubPath();
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.fillPath (hex, juce::AffineTransform::translation (0.0f, 1.5f));
            juce::ColourGradient brassGrad (gaucho::bronzeLight,
                                            sx - 5.0f, sy - 5.0f,
                                            gaucho::brass.darker (0.45f),
                                            sx + 5.0f, sy + 5.0f, false);
            g.setGradientFill (brassGrad);
            g.fillPath (hex);
            g.setColour (gaucho::bronzeDark.withAlpha (0.90f));
            g.strokePath (hex, juce::PathStrokeType (1.0f));
            g.setColour (juce::Colour (0xff2a1c08).withAlpha (0.85f));
            g.drawLine (sx - 3.4f, sy, sx + 3.4f, sy, 1.4f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillEllipse (sx - 3.0f, sy - 4.2f, 2.4f, 1.6f);
        }
    // Guarda pampa en relieve de bronce: borde superior e
    // inferior de la ventana, con brillo cenital de 1px.
    gaucho::drawGuardaStrip (g, { (float) sideCheekPx, 0.0f,
                                  full.getWidth() - (float) sideCheekPx * 2.0f,
                                  11.0f }, 0.55f);
    gaucho::drawGuardaStrip (g, { (float) sideCheekPx,
                                  full.getHeight() - 11.0f,
                                  full.getWidth() - (float) sideCheekPx * 2.0f,
                                  11.0f }, 0.55f);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.fillRect ((float) sideCheekPx, 0.0f,
                full.getWidth() - (float) sideCheekPx * 2.0f, 1.0f);

    const float innerX = (float) sideCheekPx;
    const float innerW = full.getWidth() - innerX * 2.0f;

    // Header editorial V18: una banda alta con guarda diamante
    // de fondo en el centro (detras del preset, sin taparlo).
    {
        juce::ColourGradient headerGrad (
            gaucho::panelTop.brighter (0.08f), innerX + innerW * 0.5f,
            0.0f, gaucho::bgHeader, innerX + innerW * 0.5f,
            (float) headerPx, false);
        g.setGradientFill (headerGrad);
        g.fillRect (innerX, 0.0f, innerW, (float) headerPx);
        g.setColour (gaucho::textPrimary.withAlpha (0.12f));
        g.fillRect (innerX, 0.0f, innerW, 1.0f);
        gaucho::drawGuardaDiamond (
            g, { innerX + innerW * 0.5f, (float) headerPx * 0.5f },
            narrow ? 38.0f : 48.0f, 0.62f);
        g.setColour (gaucho::copperEdge.withAlpha (0.45f));
        g.fillRect (innerX, (float) headerPx - 1.0f, innerW, 1.0f);
    }

    // Paneles y barras.
    gaucho::drawPanelSurface (g, actionBarBounds.toFloat(), 12.0f);
    gaucho::drawPanelSurface (g, effectsPanel.toFloat(), 10.0f);
    gaucho::drawPanelSurface (g, paramsPanel.toFloat(), 10.0f);
    gaucho::drawPanelSurface (g, outputPanel.toFloat(), 10.0f);
    if (! toolbarBounds.isEmpty())
    {
        auto sep = [&] (int x)
        {
            g.setColour (gaucho::textPrimary.withAlpha (0.10f));
            g.drawLine ((float) x, (float) toolbarBounds.getY() + 8.0f,
                        (float) x,
                        (float) toolbarBounds.getBottom() - 8.0f, 1.0f);
        };
        sep (eraserButton.getRight() + 6);
        sep (zoomFitButton.getRight() + 8);
        sep (mixButton.getX() - 8);
        sep (originalButton.getRight() + 8);
        auto capsule = [&] (juce::Rectangle<float> r)
        { gaucho::drawInsetWell (g, r, r.getHeight() * 0.5f, 0.90f); };
        capsule ({ (float) brushButton.getX() - 3.0f,
                   (float) brushButton.getY() - 3.0f,
                   (float) (eraserButton.getRight() - brushButton.getX() + 6),
                   (float) brushButton.getHeight() + 6.0f });
        capsule ({ (float) zoomOutButton.getX() - 3.0f,
                   (float) zoomOutButton.getY() - 3.0f,
                   (float) (zoomFitButton.getRight() - zoomOutButton.getX() + 6),
                   (float) zoomOutButton.getHeight() + 6.0f });
        auto monitorWell = juce::Rectangle<float> (
            (float) mixButton.getX() - 3.0f,
            (float) mixButton.getY() - 3.0f,
            (float) (originalButton.getRight() - mixButton.getX() + 6),
            (float) mixButton.getHeight() + 6.0f);
        gaucho::drawInsetWell (g, monitorWell, 14.0f, 0.80f);
    }
    if (! actionBarBounds.isEmpty())
    {
        g.setColour (gaucho::textPrimary.withAlpha (0.10f));
        g.drawLine ((float) loadButton.getRight() + 7,
                    (float) actionBarBounds.getY() + 9.0f,
                    (float) loadButton.getRight() + 7,
                    (float) actionBarBounds.getBottom() - 9.0f, 1.0f);
    }

    auto panelTitle = [&] (juce::Rectangle<int> r, const char* title)
    {
        if (r.isEmpty()) return;
        auto titleArea = r.reduced (16, 9).withHeight (18);
        g.setColour (gaucho::textPrimary.withAlpha (0.92f));
        g.setFont (font (12.0f, true, 0.14f));
        g.drawText (title, titleArea, juce::Justification::topLeft, false);
        g.setColour (gaucho::copperEdge.withAlpha (0.35f));
        g.fillRect ((float) r.getX() + 16.0f, (float) r.getY() + 31.0f,
                    (float) r.getWidth() - 32.0f, 1.0f);
    };
    panelTitle (effectsPanel, "EFECTOS (12)");
    panelTitle (outputPanel, "SALIDA");
    gaucho::drawPlateriaCorners (g, effectsPanel.toFloat(), 0.08f);
    gaucho::drawPlateriaCorners (g, paramsPanel.toFloat(), 0.08f);
    gaucho::drawPlateriaCorners (g, outputPanel.toFloat(), 0.08f);
    // Guarda fina en el borde inferior del panel de parametros.
    if (! paramsPanel.isEmpty())
        gaucho::drawGuardaStrip (
            g, paramsPanel.toFloat().reduced (14.0f, 0.0f)
                   .removeFromBottom (14.0f), 0.30f);
    // Barra de color del efecto activo junto al titulo.
    if (! paramsPanel.isEmpty())
    {
        g.setColour (colourForEffect (currentEffect));
        g.fillRoundedRectangle ((float) paramsPanel.getX() + 14.0f,
                                (float) paramsPanel.getY() + 13.0f,
                                4.0f, 24.0f, 2.0f);
        // Pildora con cuantas zonas tiene el efecto activo.
        int count = 0;
        for (const auto& r : regions)
            if (r.effect == currentEffect) ++count;
        if (count > 0)
        {
            const auto text = juce::String (count)
                + (count == 1 ? " zona" : " zonas");
            auto pill = juce::Rectangle<float> (
                (float) paramsPanel.getRight() - 86.0f,
                (float) paramsPanel.getY() + 14.0f, 70.0f, 22.0f);
            gaucho::drawInsetWell (g, pill, 11.0f);
            g.setColour (colourForEffect (currentEffect)
                             .withAlpha (0.70f));
            g.drawRoundedRectangle (pill.reduced (0.5f), 11.0f, 1.0f);
            g.setColour (textMain);
            g.setFont (font (10.5f, true, 0.04f));
            g.drawText (text, pill.toNearestInt(),
                        juce::Justification::centred, false);
        }
    }

    // Logo serif + marca + tagline (izquierda del header).
    const float logoX = innerX + (narrow ? 14.0f : 22.0f);
    {
        juce::ColourGradient logoGrad (juce::Colour (0xfff7ecd8),
                                       logoX, 6.0f,
                                       gaucho::knobCapShadow,
                                       logoX, (float) headerPx - 12.0f,
                                       false);
        g.setGradientFill (logoGrad);
        g.setFont (gaucho::serifFont (narrow ? 30.0f : 36.0f, 0.10f));
        g.drawText (trazo::kProductName, (int) logoX, narrow ? 6 : 8,
                    190, 38, juce::Justification::topLeft, false);
        g.setColour (textMuted);
        g.setFont (font (8.5f, false, 0.22f));
        g.drawText ("by GAUCHO PLUGINS", (int) logoX + 2,
                    headerPx - 20, 190, 12,
                    juce::Justification::topLeft, false);
        const float sepX = logoX + (narrow ? 150.0f : 178.0f);
        g.setColour (gaucho::copperEdge.withAlpha (0.55f));
        g.fillRect (sepX, 14.0f, 1.0f, (float) headerPx - 28.0f);
        g.setColour (gaucho::textPrimary.withAlpha (0.88f));
        g.setFont (font (narrow ? 9.5f : 11.0f, false, 0.14f));
        g.drawText ("MOTOR VOCAL CRIOLLO", (int) sepX + 14,
                    headerPx / 2 - 20, 210, 16,
                    juce::Justification::topLeft, false);
        g.setColour (textMuted);
        g.drawText ("PARA EL TOQUE FINAL", (int) sepX + 14,
                    headerPx / 2 + 2, 210, 16,
                    juce::Justification::topLeft, false);
    }

    // Derecha del header: origen, BPM, compas (sin bandera).
    if (! headerBounds.isEmpty())
    {
        const double bpm = processor.getDetectedBpm();
        const int numerator = juce::jmax (1,
            processor.getTimeSignatureNumerator());
        const float rightEdge = (float) undoButton.getX() - 14.0f;
        auto vsep = [&] (float x)
        {
            g.setColour (gaucho::copperEdge.withAlpha (0.45f));
            g.fillRect (x, 14.0f, 1.0f, (float) headerPx - 28.0f);
        };
        // Compas
        g.setColour (textMain);
        g.setFont (monoFont (15.0f, true));
        g.drawText (juce::String (numerator) + "/4",
                    (int) rightEdge - 52, headerPx / 2 - 12, 52, 24,
                    juce::Justification::centred, false);
        vsep (rightEdge - 60.0f);
        // BPM
        g.setColour (textMuted);
        g.setFont (font (10.0f, true, 0.14f));
        g.drawText ("BPM", (int) rightEdge - 140, headerPx / 2 - 11,
                    38, 22, juce::Justification::centredRight, false);
        g.setColour (gaucho::accentAmberHot);
        g.setFont (monoFont (17.0f, true));
        g.drawText (bpm > 0.0 ? juce::String (juce::roundToInt (bpm))
                              : juce::String ("-"),
                    (int) rightEdge - 98, headerPx / 2 - 13, 36, 26,
                    juce::Justification::centredLeft, false);
        vsep (rightEdge - 148.0f);
        // Origen en dos lineas, como la referencia.
        g.setColour (textMain.withAlpha (0.92f));
        g.setFont (font (9.5f, true, 0.16f));
        g.drawText ("HECHO EN", (int) rightEdge - 248,
                    headerPx / 2 - 18, 92, 14,
                    juce::Justification::topRight, false);
        g.drawText ("ARGENTINA", (int) rightEdge - 248,
                    headerPx / 2 + 2, 92, 14,
                    juce::Justification::topRight, false);
    }

    // Leyenda dinamica del transporte: efectos con zonas (max 4).
    if (! transportBounds.isEmpty())
    {
        std::vector<trazo::Effect> present;
        for (auto e : trazo::kEffects)
        {
            bool has = false;
            for (const auto& r : regions)
                if (r.effect == e) { has = true; break; }
            if (has) present.push_back (e);
            if (present.size() >= 4) break;
        }
        float lx = (float) transportBounds.getRight() - 8.0f;
        g.setFont (font (10.0f, true, 0.08f));
        for (int i = (int) present.size() - 1; i >= 0; --i)
        {
            const auto name = juce::String (
                trazo::effectName (present[(std::size_t) i]));
            const float w = juce::GlyphArrangement::getStringWidth (
                                g.getCurrentFont(), name) + 26.0f;
            lx -= w;
            g.setColour (colourForEffect (present[(std::size_t) i]));
            g.fillEllipse (lx, (float) transportBounds.getCentreY() - 4.0f,
                           8.0f, 8.0f);
            g.setColour (textMain.withAlpha (0.88f));
            g.drawText (name, (int) lx + 12,
                        transportBounds.getY(), (int) w - 12,
                        transportBounds.getHeight(),
                        juce::Justification::centredLeft, false);
        }
        if (present.empty() && ! narrow)
        {
            g.setColour (textMuted.withAlpha (0.75f));
            g.setFont (font (10.0f, false, 0.06f));
            g.drawText ("PREVIEW INTERNO - NO MUEVE ABLETON",
                        transportBounds.reduced (8, 0),
                        juce::Justification::centredRight, false);
        }
    }

    // Mini VU de papel (V13, pieza de El Pampa) arriba y
    // medidores verticales de 6px IN / OUT / DELTA abajo, todo
    // dentro del panel SALIDA: la onda no se achica. Papel crema
    // apagado para la piel minimalista, aguja con balistica.
    if (! meterBounds.isEmpty())
    {
        auto vuArea = meterBounds.toFloat();
        const float vuH = juce::jmin (92.0f, vuArea.getHeight() * 0.58f);
        auto face = vuArea.removeFromTop (vuH).reduced (6.0f, 2.0f);
        {
            // Marco oscuro de instrumento + papel calido integrado.
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.fillRoundedRectangle (face.expanded (3.0f)
                                        .translated (0.0f, 2.0f), 7.0f);
            juce::ColourGradient bezel (gaucho::panelTop,
                                        face.getCentreX(), face.getY(),
                                        gaucho::insetTop,
                                        face.getCentreX(),
                                        face.getBottom(), false);
            g.setGradientFill (bezel);
            g.fillRoundedRectangle (face.expanded (3.0f), 7.0f);
            g.setColour (gaucho::textPrimary.withAlpha (0.14f));
            g.drawRoundedRectangle (face.expanded (2.5f), 7.0f, 1.0f);
            juce::ColourGradient paper (gaucho::paperTop,
                                        face.getCentreX(),
                                        face.getBottom(),
                                        gaucho::paperBottom.darker (0.35f),
                                        face.getX(), face.getY(), true);
            g.setGradientFill (paper);
            g.fillRoundedRectangle (face, 4.0f);
            juce::ColourGradient paperShade (
                juce::Colours::black.withAlpha (0.16f),
                face.getCentreX(), face.getY(),
                juce::Colours::black.withAlpha (0.0f),
                face.getCentreX(), face.getY() + 12.0f, false);
            g.setGradientFill (paperShade);
            g.fillRoundedRectangle (face.withHeight (12.0f), 4.0f);
            {
                juce::Graphics::ScopedSaveState clipSave (g);
                juce::Path faceClip; faceClip.addRoundedRectangle (face, 4.0f);
                g.reduceClipRegion (faceClip);
                for (int e = 0; e < 4; ++e)
                {
                    juce::ColourGradient inner (
                        juce::Colours::black.withAlpha (0.38f),
                        e == 0 ? face.getCentreX() : e == 1 ? face.getCentreX() : e == 2 ? face.getX() : face.getRight(),
                        e == 0 ? face.getY() : e == 1 ? face.getBottom() : face.getCentreY(),
                        juce::Colours::black.withAlpha (0.0f),
                        e == 0 ? face.getCentreX() : e == 1 ? face.getCentreX() : e == 2 ? face.getX() + 8.0f : face.getRight() - 8.0f,
                        e == 0 ? face.getY() + 8.0f : e == 1 ? face.getBottom() - 8.0f : face.getCentreY(), false);
                    g.setGradientFill (inner); g.fillRect (face);
                }
                juce::Path glass;
                glass.addTriangle (face.getX(), face.getBottom(),
                                   face.getX() + face.getWidth() * 0.55f, face.getY(),
                                   face.getX() + face.getWidth() * 0.85f, face.getY());
                glass.lineTo (face.getX() + face.getWidth() * 0.30f, face.getBottom());
                glass.closeSubPath();
                g.setColour (juce::Colours::white.withAlpha (0.04f));
                g.fillPath (glass);
            }
            const juce::Colour tinta { 0xff231a14 };
            const juce::Point<float> pivot { face.getCentreX(),
                                             face.getBottom() + 14.0f };
            const float radius = face.getHeight() - 16.0f; // padding: -10/-5 no tocan borde
            auto angleFor = [] (float db)
            { return juce::jmap (db, -20.0f, 3.0f, -0.72f, 0.72f); };
            auto onArc = [&] (float r, float db)
            {
                const float a = angleFor (db);
                return juce::Point<float> (pivot.x + std::sin (a) * r,
                                           pivot.y - std::cos (a) * r);
            };
            juce::Path arc, red;
            arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f,
                               angleFor (-20.0f), angleFor (0.0f), true);
            red.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f,
                               angleFor (0.0f), angleFor (3.0f), true);
            g.setColour (tinta.withAlpha (0.85f));
            g.strokePath (arc, juce::PathStrokeType (1.4f));
            g.setColour (gaucho::fxStutter);
            g.strokePath (red, juce::PathStrokeType (3.0f));
            g.setFont (monoFont (8.5f, true));
            for (int db : { -20, -15, -10, -7, -5, -3, -1, 0, 1, 2, 3 })
            {
                g.setColour (db >= 0 ? gaucho::fxStutter : tinta);
                g.drawLine ({ onArc (radius, (float) db),
                              onArc (radius + 5.0f, (float) db) }, 1.1f);
                const auto labelPos = onArc (radius + 9.0f, (float) db);
                g.drawText (juce::String (db),
                            juce::Rectangle<float> (24.0f, 10.0f)
                                .withCentre (labelPos).toNearestInt(),
                            juce::Justification::centred, false);
            }
            g.setColour (tinta.withAlpha (0.75f));
            g.setFont (font (10.0f, true, 0.12f));
            g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.52f),
                        juce::Justification::centredTop, false);
            {
                juce::Graphics::ScopedSaveState save (g);
                g.reduceClipRegion (face.toNearestInt());
                g.setColour (juce::Colours::black.withAlpha (0.28f));
                g.drawLine ({ pivot.translated (1.5f, 1.5f),
                              onArc (radius + 2.0f, vuValue)
                                  .translated (1.5f, 1.5f) }, 1.6f);
                g.setColour (tinta);
                g.drawLine ({ pivot, onArc (radius + 2.0f, vuValue) },
                            1.1f);
            }
            g.setColour (tinta);
            g.fillEllipse (juce::Rectangle<float> (5.0f, 5.0f)
                               .withCentre ({ pivot.x,
                                              face.getBottom() - 3.0f }));
        }
        const float levels[3] = { processor.getInputLevel(),
                                  processor.getOutputLevel(),
                                  processor.getDeltaLevel() };
        const char* labels[3] = { "IN", "OUT", "DELTA" };
        auto area = vuArea;
        const float colW = area.getWidth() / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            auto col = juce::Rectangle<float> (area.getX() + colW * (float) i,
                                               area.getY(), colW,
                                               area.getHeight());
            auto track = juce::Rectangle<float> (
                             gaucho::meterWidth + 4.0f,
                             col.getHeight() - 22.0f)
                             .withCentre ({ col.getCentreX(),
                                            col.getY() + (col.getHeight()
                                                          - 22.0f) * 0.5f });
            gaucho::drawInsetWell (g, track, 3.0f);
            g.setColour (gaucho::textPrimary.withAlpha (0.16f));
            g.setFont (monoFont (7.5f));
            for (auto [db, frac] : { std::pair<const char*, float> { "0", 0.0f },
                                     { "-6", 0.25f }, { "-12", 0.5f },
                                     { "-24", 0.75f } })
            {
                const float ty = track.getY() + track.getHeight() * frac;
                g.setColour (gaucho::textPrimary.withAlpha (0.28f));
                g.drawLine (track.getX() - 4.0f, ty, track.getX() - 1.0f, ty, 1.0f);
                g.drawText (db, (int) track.getX() - 24, (int) ty - 5, 19, 10,
                            juce::Justification::centredRight, false);
            }
            const float level = juce::jlimit (0.0f, 1.0f,
                                              std::pow (levels[i], 0.6f));
            if (level > 0.003f)
            {
                const int segments = 18;
                const float segH = track.getHeight() / (float) segments;
                for (int seg = 0; seg < segments; ++seg)
                {
                    const float frac = (float) (seg + 1) / (float) segments;
                    if (frac > level + 0.02f) break;
                    auto segRect = juce::Rectangle<float> (
                        track.getX() + 1.0f,
                        track.getBottom() - segH * (float) (seg + 1) + 1.0f,
                        track.getWidth() - 2.0f, segH - 2.0f);
                    g.setColour ((frac > 0.88f ? gaucho::fxStutter
                                  : frac > 0.68f ? gaucho::accentAmber
                                                 : gaucho::fxDelay)
                                     .withAlpha (0.95f));
                    g.fillRoundedRectangle (segRect, 1.5f);
                }
            }
            g.setColour (gaucho::textPrimary.withAlpha (0.90f));
            g.setFont (monoFont (10.0f, true, 0.08f));
            g.drawText (labels[i],
                        col.withTop (col.getBottom() - 18.0f).toNearestInt(),
                        juce::Justification::centredTop, false);
        }
    }


    // Footer institucional V18: ayuda (label) a la izquierda,
    // diamante guarda al centro, marca y version a la derecha.
    {
        const float fy = full.getHeight() - (float) footerPx;
        juce::ColourGradient footerGrad (
            gaucho::footer.brighter (0.10f), innerX + innerW * 0.5f, fy,
            gaucho::footer.darker (0.18f), innerX + innerW * 0.5f,
            full.getHeight(), false);
        g.setGradientFill (footerGrad);
        g.fillRect (innerX, fy, innerW, (float) footerPx);
        g.setColour (gaucho::copperEdge.withAlpha (0.40f));
        g.fillRect (innerX, fy, innerW, 1.0f);
        gaucho::drawGuardaDiamond (
            g, { innerX + innerW * 0.5f, fy + (float) footerPx * 0.5f },
            11.0f, 0.55f);
        g.setColour (textMuted.withAlpha (0.90f));
        g.setFont (font (9.0f, true, 0.16f));
        g.drawText ("GAUCHO PLUGINS - HECHO EN ARGENTINA - FACON V23",
                    getLocalBounds().reduced (sideCheekPx + 16, 0)
                        .removeFromBottom (footerPx),
                    juce::Justification::centredRight, false);
    }

    if (fileDragOver)
    {
        g.setColour (gold.withAlpha (0.08f));
        g.fillRect (getLocalBounds());
        g.setColour (gold);
        g.drawRect (getLocalBounds().reduced (3), 1);
    }
}

void TrazoEditor::resized()
{
    // V18: laterales 24/18, header editorial, toolbar, display,
    // transporte preview, memoria/acciones, paneles, footer.
    const bool narrow = getWidth() < 1150;
    const bool short_ = getHeight() < 720;
    sideCheekPx = narrow ? 22 : 32;
    headerPx = narrow ? 64 : 78;
    footerPx = short_ ? 26 : 32;
    auto area = getLocalBounds().reduced (sideCheekPx + (narrow ? 8 : 12), 0);

    headerBounds = area.removeFromTop (headerPx);
    {
        auto headerRow = headerBounds;
        redoButton.setBounds (headerRow.removeFromRight (42)
                                  .reduced (3, headerPx / 2 - 17));
        undoButton.setBounds (headerRow.removeFromRight (42)
                                  .reduced (3, headerPx / 2 - 17));
        // Preset placa centrada sobre el diamante guarda.
        const int presetW = juce::jmin (narrow ? 340 : 430,
                                        headerRow.getWidth() - 560);
        auto preset = juce::Rectangle<int> (
            headerBounds.getCentreX() - presetW / 2,
            headerPx / 2 - 16, presetW, 32);
        presetPrevButton.setBounds (preset.removeFromLeft (36)
                                        .reduced (2, 2));
        presetNextButton.setBounds (preset.removeFromRight (36)
                                        .reduced (2, 2));
        presetBox.setBounds (preset.reduced (3, 2));
    }

    // Toolbar V18: herramientas, snap/zoom, estado, monitor,
    // alineacion completa (-/+ compas y tiempo).
    toolbarBounds = area.removeFromTop (narrow ? 40 : 44);
    {
        auto t = toolbarBounds;
        brushButton.setBounds (t.removeFromLeft (narrow ? 76 : 88)
                                   .reduced (1, 6));
        eraserButton.setBounds (t.removeFromLeft (narrow ? 66 : 76)
                                    .reduced (1, 6));
        t.removeFromLeft (8);
        snapButton.setBounds (t.removeFromLeft (narrow ? 92 : 104)
                                  .reduced (2, 6));
        zoomOutButton.setBounds (t.removeFromLeft (36).reduced (1, 6));
        zoomInButton.setBounds (t.removeFromLeft (36).reduced (1, 6));
        zoomFitButton.setBounds (t.removeFromLeft (48).reduced (1, 6));
        t.removeFromLeft (10);
        const int alignW = narrow ? 46 : 56;
        alignBarUp.setBounds (t.removeFromRight (alignW).reduced (2, 6));
        alignBeatUp.setBounds (t.removeFromRight (alignW).reduced (2, 6));
        alignBeatDown.setBounds (t.removeFromRight (alignW).reduced (2, 6));
        alignBarDown.setBounds (t.removeFromRight (alignW).reduced (2, 6));
        t.removeFromRight (10);
        auto monitor = t.removeFromRight (narrow ? 186 : 216);
        const int mw = monitor.getWidth() / 3;
        mixButton.setBounds (monitor.removeFromLeft (mw).reduced (1, 6));
        deltaButton.setBounds (monitor.removeFromLeft (mw).reduced (1, 6));
        originalButton.setBounds (monitor.reduced (1, 6));
        t.removeFromRight (10);
        statusLabel.setBounds (t.reduced (2, 6));
    }
    area.removeFromTop (4);

    auto footerRow = area.removeFromBottom (footerPx);
    helpLabel.setBounds (footerRow.removeFromLeft (
        juce::jmax (0, footerRow.getWidth() / 2 - 60)));
    area.removeFromBottom (4);

    // Paneles inferiores mas altos que V17 (knobs grandes).
    auto bottom = area.removeFromBottom (short_ ? 238 : 264);
    area.removeFromBottom (8);

    // Barra memoria/acciones: CAPTURAR primario + drag separado.
    actionBarBounds = area.removeFromBottom (short_ ? 42 : 46);
    area.removeFromBottom (6);
    {
        auto a = actionBarBounds.reduced (10, 5);
        captureButton.setBounds (a.removeFromLeft (narrow ? 104 : 122)
                                     .reduced (3, 1));
        newTakeButton.setBounds (a.removeFromLeft (narrow ? 86 : 98)
                                     .reduced (3, 1));
        forgetButton.setBounds (a.removeFromLeft (narrow ? 72 : 84)
                                    .reduced (3, 1));
        loadButton.setBounds (a.removeFromLeft (narrow ? 104 : 118)
                                  .reduced (3, 1));
        a.removeFromLeft (12);
        dragFx.setBounds (a.removeFromRight (narrow ? 196 : 228)
                              .reduced (3, 0));
        dragClip.setBounds (a.removeFromRight (narrow ? 176 : 204)
                                .reduced (3, 0));
        clearCaptureButton.setBounds (juce::Rectangle<int>());
    }

    // Transporte preview central + alineacion + leyenda pintada.
    transportBounds = area.removeFromBottom (40);
    {
        auto tr = transportBounds;
        alignLabel.setBounds (tr.removeFromLeft (narrow ? 170 : 220)
                                  .reduced (2, 8));
        loopButton.setBounds (juce::Rectangle<int> (
            transportBounds.getCentreX() - 178, tr.getY() + 6,
            118, 28));
        const int playD = 42;
        previewButton.setBounds (juce::Rectangle<int> (
            transportBounds.getCentreX() - playD / 2,
            transportBounds.getY() + 1, playD, playD));
    }
    area.removeFromBottom (2);

    // Display protagonista con lo que queda.
    waveform.setBounds (area);

    // 3 paneles: efectos lista | parametros | salida.
    {
        const int bottomW = bottom.getWidth();
        effectsPanel = bottom.removeFromLeft (bottomW * 32 / 100);
        outputPanel = bottom.removeFromRight (bottomW * 22 / 100);
        paramsPanel = bottom.reduced (8, 0);

        auto fx = effectsPanel.reduced (12, 0).withTrimmedTop (36)
                      .withTrimmedBottom (10);
        clearRegionsButton.setBounds (
            effectsPanel.reduced (12, 6).removeFromRight (96)
                .withHeight (22));
        // 12 efectos en lista 3 columnas x 4 filas (referencia).
        const int rows = 4, cols = 3;
        const int rowH = fx.getHeight() / rows;
        for (std::size_t i = 0; i < effectPills.size(); ++i)
        {
            const int col = (int) i % cols;
            const int row = (int) i / cols;
            auto cell = juce::Rectangle<int> (
                fx.getX() + col * fx.getWidth() / cols,
                fx.getY() + row * rowH,
                fx.getWidth() / cols, rowH);
            effectPills[i].setBounds (cell.reduced (3, 3));
        }

        const bool echo = isEchoSelected();
        auto pp = paramsPanel.reduced (16, 0).withTrimmedTop (10)
                      .withTrimmedBottom (16);
        effectTitleLabel.setBounds (pp.removeFromTop (32).withTrimmedLeft (12).withTrimmedRight (84));
        if (trazo::isSwellEffect (currentEffect))
        {
            // Largo en compases + curva, como el panel delay.
            auto lengths = pp.removeFromTop (28);
            const int lw = lengths.getWidth()
                           / trazo::kSwellLengthCount;
            for (auto& button : swellLengthButtons)
                button.setBounds (lengths.removeFromLeft (lw).reduced (2, 3));
            auto curves = pp.removeFromTop (28);
            auto curveArea = curves.removeFromLeft (
                curves.getWidth() * 60 / 100);
            const int cw = curveArea.getWidth() / 3;
            for (auto& button : curveButtons)
                button.setBounds (
                    curveArea.removeFromLeft (cw).reduced (2, 3));
        }
        else if (trazo::isScratchEffect (currentEffect))
        {
            // Division del ciclo + patron del gesto.
            auto divisions = pp.removeFromTop (28);
            const int dw = divisions.getWidth()
                           / trazo::kScratchDivisionCount;
            for (auto& button : scratchDivisionButtons)
                button.setBounds (
                    divisions.removeFromLeft (dw).reduced (2, 3));
            auto patterns = pp.removeFromTop (28);
            const int pw = patterns.getWidth()
                           / trazo::kScratchPatternCount;
            for (auto& button : scratchPatternButtons)
                button.setBounds (
                    patterns.removeFromLeft (pw).reduced (2, 3));
        }
        else if (trazo::isStutterEffect (currentEffect))
        {
            // Division del slice + modo del gesto.
            auto divisions = pp.removeFromTop (28);
            const int dw = divisions.getWidth()
                           / trazo::kStutterDivisionCount;
            for (auto& button : stutterDivisionButtons)
                button.setBounds (
                    divisions.removeFromLeft (dw).reduced (2, 3));
            auto modes = pp.removeFromTop (28);
            const int mw = modes.getWidth()
                           / trazo::kStutterModeCount;
            for (auto& button : stutterModeButtons)
                button.setBounds (
                    modes.removeFromLeft (mw).reduced (2, 3));
        }
        else if (echo)
        {
            // Fila de tiempos musicales (12 pildoras).
            auto divisions = pp.removeFromTop (28);
            const int dw = divisions.getWidth()
                           / trazo::kDelayDivisionCount;
            for (auto& button : divisionButtons)
                button.setBounds (
                    divisions.removeFromLeft (dw).reduced (2, 3));
            // Modo + presets de filtro.
            auto second = pp.removeFromTop (28);
            auto modes = second.removeFromLeft (second.getWidth() * 46 / 100);
            const int mw = modes.getWidth() / 3;
            for (auto& button : modeButtons)
                button.setBounds (modes.removeFromLeft (mw).reduced (2, 3));
            const int fw = second.getWidth() / 4;
            for (auto& button : filterPresetButtons)
                button.setBounds (second.removeFromLeft (fw).reduced (2, 3));
        }
        const int count = knobCountFor (currentEffect);
        const int knobWidth = pp.getWidth() / std::max (1, count);
        for (int i = 0; i < (int) knobs.size(); ++i)
        {
            if (i >= count)
            {
                knobs[(std::size_t) i].setBounds (juce::Rectangle<int>());
                knobLabels[(std::size_t) i].setBounds (
                    juce::Rectangle<int>());
                knobValueLabels[(std::size_t) i].setBounds (
                    juce::Rectangle<int>());
                continue;
            }
            auto cell = pp.removeFromLeft (knobWidth);
            knobValueLabels[(std::size_t) i].setBounds (
                cell.removeFromBottom (22));
            knobLabels[(std::size_t) i].setBounds (
                cell.removeFromBottom (16));
            knobs[(std::size_t) i].setBounds (cell.reduced (2, 1));
        }


        auto out = outputPanel.reduced (14, 0).withTrimmedTop (36)
                       .withTrimmedBottom (10);
        saveButton.setBounds (out.removeFromBottom (40).reduced (2, 3));
        meterBounds = out.reduced (6, 2);
    }
}
