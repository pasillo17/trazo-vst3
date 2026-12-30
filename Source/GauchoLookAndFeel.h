#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"
#include "TrazoDSP.h"

// GAUCHO PLUGINS - FACON V23: Boutique Hardware Premium /
// Ultra-Dark Luxury. Obsidiana, bronce y quebracho; solo piel.
// Design System "Gauchesco Minimalista" (El Pampero) evolucionado
// a la referencia oficial V18: serif editorial, guarda diamante,
// quebracho ancho, ambar mas naranja, knobs metalicos.
// Traduccion literal del CSS de Alejo: cada variable es un token
// juce::Colour. Dark matte, quebracho en los bordes, ambar calido,
// perillas hueso limpias. Profundidad solo con gradientes sutiles,
// bordes finos de 1px y glow ambar: sin texturas fotograficas ni
// skeuomorfismo recargado.
namespace gaucho
{
    // Paleta de fondos
    inline const juce::Colour bgChassis   { 0xff0a0a0d }; // obsidiana V23
    inline const juce::Colour bgHeader    { 0xff111115 }; // panel V23
    inline const juce::Colour bgDisplay   { 0xff060609 }; // visor hundido V23
    inline const juce::Colour bgKnobWell  { 0xff060609 }; // pozo V23
    inline const juce::Colour presetBar   { 0xff111115 }; // .preset-bar
    inline const juce::Colour footer      { 0xff0a0a0d }; // .footer
    inline const juce::Colour windowEdge  { 0xff0a0a0d }; // borde ventana
    inline const juce::Colour displayGlow { 0xff1c130c }; // radial display

    // Madera lateral (side cheeks de quebracho)
    inline const juce::Colour woodLight { 0xff2c1810 }; // quebracho claro V23
    inline const juce::Colour woodMid   { 0xff211109 }; // quebracho medio V23
    inline const juce::Colour woodDark  { 0xff180d08 }; // quebracho oscuro V23

    // Acentos y brillos (fuego / mate / cuero)
    inline const juce::Colour accentAmber    { 0xfff59e0b }; // ambar V22
    inline const juce::Colour accentAmberHot { 0xffffc987 }; // --accent-amber-hot
    inline const juce::Colour accentGlow =
        juce::Colour::fromRGBA (245, 158, 11, 115);          // rgba(...,0.35)
    inline const juce::Colour meterLow { 0xffc06a1e };       // medidor bajo

    // V17 glow up: capas de profundidad del mismo sistema. No son
    // colores nuevos de marca: son luz/sombra sobre carbon, hueso
    // y ambar para que cada superficie se lea como un objeto.
    inline const juce::Colour chassisTop    { 0xff111115 };
    inline const juce::Colour chassisBottom { 0xff0a0a0d };
    inline const juce::Colour panelTop      { 0xff111115 };
    inline const juce::Colour panelBottom   { 0xff0e0e12 };
    inline const juce::Colour insetTop      { 0xff060609 };
    inline const juce::Colour insetBottom   { 0xff0e0e12 };
    inline const juce::Colour copperEdge    { 0xffc59b58 };
    inline const juce::Colour paperTop      { 0xfffff2d8 };
    inline const juce::Colour paperBottom   { 0xffd9b172 };
    // Bronce antiguo / laton V23 (guarda, biseles, tornillos).
    inline const juce::Colour bronzeDark  { 0xff966b38 };
    inline const juce::Colour bronzeLight { 0xffc59b58 };
    inline const juce::Colour brass       { 0xffb8860b };
    inline const juce::Colour displayAbyss { 0xff050508 };

    // Textos y lineas
    inline const juce::Colour textPrimary   { 0xffe2e8f0 }; // --text-primary
    inline const juce::Colour textSecondary { 0xffb0a28f }; // --text-secondary
    inline const juce::Colour borderSubtle =
        juce::Colour::fromRGBA (234, 228, 217, 20);          // rgba(...,0.08)
    inline const juce::Colour gridLine =
        juce::Colour::fromRGBA (234, 228, 217, 15);          // rgba(...,0.06)

    // Perillas
    inline const juce::Colour knobCap       { 0xffe9e0cf }; // --knob-cap
    inline const juce::Colour knobCapShadow { 0xffb3a58f }; // --knob-cap-shadow
    inline const juce::Colour knobIndicator { 0xff2b2620 }; // --knob-indicator

    // Color por efecto (V11): tonos joya apagados que conviven
    // con carbon/ambar/hueso y se distinguen de un vistazo en la
    // pildora, la zona pintada y el panel de parametros. Nada de
    // neon: saturacion media, luminosidad pareja sobre el display.
    inline const juce::Colour fxSwell   { 0xfff59e0b }; // ambar (CSS)
    inline const juce::Colour fxThrow   { 0xfffb7185 }; // cobre
    inline const juce::Colour fxDelay   { 0xff10b981 }; // verde salvia
    inline const juce::Colour fxDelay2  { 0xff06b6d4 }; // turquesa
    inline const juce::Colour fxReverb  { 0xff8b5cf6 }; // violeta apagado
    inline const juce::Colour fxReverse { 0xff3b82f6 }; // azul acero
    inline const juce::Colour fxStutter { 0xffef4444 }; // rojo poncho
    inline const juce::Colour fxTape    { 0xffeab308 }; // ocre/mostaza
    inline const juce::Colour fxDoubler { 0xffec4899 }; // rosa viejo
    inline const juce::Colour fxOctave  { 0xff6366f1 }; // celeste grisaceo
    // V16: PHONE gris medio frio; el hueso anterior se confundia
    // con la onda blanca neutra de la voz.
    inline const juce::Colour fxPhone   { 0xff64748b }; // gris frio medio
    inline const juce::Colour fxScratch { 0xff84cc16 }; // lima apagado

    inline juce::Colour effectColour (trazo::Effect e)
    {
        switch (e)
        {
            case trazo::Effect::Swell:   return fxSwell;
            case trazo::Effect::Throw:   return fxThrow;
            case trazo::Effect::Delay:   return fxDelay;
            case trazo::Effect::Delay2:  return fxDelay2;
            case trazo::Effect::Reverb:  return fxReverb;
            case trazo::Effect::Reverse: return fxReverse;
            case trazo::Effect::Stutter: return fxStutter;
            case trazo::Effect::Tape:    return fxTape;
            case trazo::Effect::Doubler: return fxDoubler;
            case trazo::Effect::Octave:  return fxOctave;
            case trazo::Effect::Phone:   return fxPhone;
            case trazo::Effect::Scratch: return fxScratch;
            default:                     return accentAmber;
        }
    }

    // Proporciones del CSS (px)
    inline constexpr int sideCheekWidth = 32;
    inline constexpr int headerHeight = 74;
    inline constexpr int presetBarHeight = 0;
    inline constexpr int footerHeight = 32;
    inline constexpr float knobDiameter = 72.0f;
    inline constexpr float knobHeroDiameter = 72.0f;
    inline constexpr float knobCapDiameter = 48.0f;
    inline constexpr float meterWidth = 10.0f;

    // Tipografia: Inter si esta en el sistema, fallback Helvetica/Arial;
    // lecturas en JetBrains Mono, fallback Consolas/Courier. La familia
    // se resuelve una sola vez (cache estatica), nunca por paint.
    inline juce::String sansFamily()
    {
        static const juce::String family = []
        {
            const auto names = juce::Font::findAllTypefaceNames();
            for (const char* candidate : { "Inter", "Helvetica Neue",
                                           "Helvetica", "Arial" })
                if (names.contains (candidate))
                    return juce::String (candidate);
            return juce::Font::getDefaultSansSerifFontName();
        }();
        return family;
    }

    inline juce::String monoFamily()
    {
        static const juce::String family = []
        {
            const auto names = juce::Font::findAllTypefaceNames();
            for (const char* candidate : { "JetBrains Mono", "Consolas",
                                           "Courier New", "Courier" })
                if (names.contains (candidate))
                    return juce::String (candidate);
            return juce::Font::getDefaultMonospacedFontName();
        }();
        return family;
    }

    inline juce::Font font (float height, bool bold = false,
                            float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions (sansFamily(), height,
                                         bold ? juce::Font::bold
                                              : juce::Font::plain));
        if (kerning != 0.0f)
            f.setExtraKerningFactor (kerning);
        return f;
    }

    inline juce::Font monoFont (float height, bool bold = false,
                                float kerning = 0.0f)
    {
        juce::Font f (juce::FontOptions (monoFamily(), height,
                                         bold ? juce::Font::bold
                                              : juce::Font::plain));
        if (kerning != 0.0f)
            f.setExtraKerningFactor (kerning);
        return f;
    }

    // Serif display V18: Playfair Display embebida (SIL OFL 1.1,
    // licencia en Assets/PlayfairDisplay-OFL.txt), solo logo y
    // titulos. Fallback Georgia/serif del sistema si el typeface
    // embebido no cargara.
    inline juce::Font serifFont (float height, float kerning = 0.0f)
    {
        static const juce::Typeface::Ptr typeface = []
        {
            return juce::Typeface::createSystemTypefaceFor (
                BinaryData::PlayfairDisplay_ttf,
                BinaryData::PlayfairDisplay_ttfSize);
        }();
        juce::Font f = typeface != nullptr
            ? juce::Font (juce::FontOptions (typeface).withHeight (height))
            : juce::Font (juce::FontOptions ("Georgia", height,
                                             juce::Font::plain));
        if (kerning != 0.0f)
            f.setExtraKerningFactor (kerning);
        return f;
    }

    // Guarda diamante grande V18 (header/footer): rombos
    // concentricos escalonados en linea cobre, fondo tenue.
    inline void drawGuardaDiamond (juce::Graphics& g,
                                   juce::Point<float> centre,
                                   float radius, float alpha = 0.30f)
    {
        for (float scale : { 1.0f, 0.72f, 0.46f, 0.22f })
        {
            const float r = radius * scale;
            juce::Path diamond;
            diamond.startNewSubPath (centre.x, centre.y - r);
            diamond.lineTo (centre.x + r * 1.35f, centre.y);
            diamond.lineTo (centre.x, centre.y + r);
            diamond.lineTo (centre.x - r * 1.35f, centre.y);
            diamond.closeSubPath();
            g.setColour ((scale > 0.6f ? bronzeDark : bronzeLight)
                             .withAlpha (alpha * (1.15f - scale * 0.5f)));
            g.strokePath (diamond, juce::PathStrokeType (1.2f));
        }
        // Escalones del tejido a los lados del diamante.
        g.setColour (accentAmber.withAlpha (alpha * 0.8f));
        for (float dir : { -1.0f, 1.0f })
            for (int step = 0; step < 3; ++step)
            {
                const float x = centre.x + dir * radius * (1.55f + 0.28f * (float) step);
                const float h = radius * (0.55f - 0.14f * (float) step);
                g.drawLine (x, centre.y - h, x, centre.y + h, 1.2f);
            }
        g.setColour (accentAmber.withAlpha (alpha));
        g.fillRect (centre.x - 2.0f, centre.y - 2.0f, 4.0f, 4.0f);
    }

    // Superficie premium V17: sombra suave, gradiente vertical,
    // luz de borde superior de 1px y borde fino. Se usa en
    // paneles y placas; todo vectorial, sin costo por frame nuevo
    // (los paneles solo repintan cuando cambia su contenido).
    inline void drawPanelSurface (juce::Graphics& g,
                                  juce::Rectangle<float> area,
                                  float radius = 10.0f,
                                  float shadowAlpha = 0.34f)
    {
        if (area.isEmpty())
            return;
        g.setColour (juce::Colours::black.withAlpha (shadowAlpha));
        g.fillRoundedRectangle (area.translated (0.0f, 3.0f), radius);
        g.setColour (juce::Colours::black.withAlpha (shadowAlpha * 0.45f));
        g.fillRoundedRectangle (area.translated (0.0f, 1.0f)
                                    .expanded (1.0f, 0.0f), radius);
        juce::ColourGradient grad (panelTop, area.getCentreX(), area.getY(),
                                   panelBottom, area.getCentreX(),
                                   area.getBottom(), false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (area, radius);
        // Luz cenital: filo claro arriba, se apaga hacia los lados.
        juce::ColourGradient light (
            textPrimary.withAlpha (0.0f), area.getX(), area.getY(),
            juce::Colours::white.withAlpha (0.08f), area.getCentreX(), area.getY(),
            false);
        light.addColour (1.0, textPrimary.withAlpha (0.0f));
        g.setGradientFill (light);
        g.fillRect (area.getX() + radius, area.getY() + 0.5f,
                    area.getWidth() - radius * 2.0f, 1.0f);
        // Bisel V23: luz cenital arriba, negro abajo, sin borde gris.
        g.setColour (juce::Colours::black.withAlpha (0.65f));
        g.fillRect (area.getX() + radius, area.getBottom() - 1.0f,
                    area.getWidth() - radius * 2.0f, 1.0f);
    }

    // Pozo/inset V17 para lecturas, monitor, medidores y preset:
    // oscuro arriba, leve rebote de luz abajo, borde fino.
    inline void drawInsetWell (juce::Graphics& g,
                               juce::Rectangle<float> area,
                               float radius,
                               float alpha = 1.0f)
    {
        if (area.isEmpty())
            return;
        juce::ColourGradient grad (insetTop.withAlpha (alpha),
                                   area.getCentreX(), area.getY(),
                                   insetBottom.withAlpha (alpha),
                                   area.getCentreX(), area.getBottom(),
                                   false);
        g.setGradientFill (grad);
        g.fillRoundedRectangle (area, radius);
        juce::ColourGradient innerShadow (
            juce::Colours::black.withAlpha (0.45f * alpha),
            area.getCentreX(), area.getY(),
            juce::Colours::black.withAlpha (0.0f),
            area.getCentreX(), area.getY() + 8.0f, false);
        g.setGradientFill (innerShadow);
        g.fillRoundedRectangle (area.withHeight (
            juce::jmin (8.0f, area.getHeight())), radius);
        g.setColour (juce::Colours::white.withAlpha (0.05f * alpha));
        g.drawLine (area.getX() + radius, area.getBottom() - 0.5f,
                    area.getRight() - radius, area.getBottom() - 0.5f,
                    1.0f);
    }

    // Guarda pampa vectorial fina: rombo ESCALONADO (pieza de
    // PampaUI.h de El Pampa: tres rectangulos apilados que forman
    // el rombo tejido), refinado a linea/relleno tenue de baja
    // opacidad para la piel minimalista. Sin la franja pesada
    // tinta/rojo del saturador: aca es un susurro ambar.
    inline void drawGuardaStrip (juce::Graphics& g,
                                 juce::Rectangle<float> strip,
                                 float alpha = 0.20f)
    {
        const float cy = strip.getCentreY();
        const float ry = juce::jmin (strip.getHeight() * 0.42f, 5.0f);
        const float tile = 24.0f;
        g.setColour (bronzeLight.withAlpha (alpha));
        g.drawLine (strip.getX(), strip.getY() + 0.5f,
                    strip.getRight(), strip.getY() + 0.5f, 1.0f);
        g.drawLine (strip.getX(), strip.getBottom() - 0.5f,
                    strip.getRight(), strip.getBottom() - 0.5f, 1.0f);
        for (float cx = strip.getX() + tile * 0.5f;
             cx < strip.getRight(); cx += tile)
        {
            // Rombo escalonado: anchos 22/14/6 y altos 6/14/22 del
            // original, escalados al alto de la franja.
            const float widths[3]  = { ry * 2.6f, ry * 1.7f, ry * 0.8f };
            const float heights[3] = { ry * 0.55f, ry * 1.15f, ry * 1.9f };
            g.setColour (bronzeDark.withAlpha (alpha * 0.75f));
            for (int step = 0; step < 3; ++step)
                g.fillRect (cx - widths[step] * 0.5f,
                            cy - heights[step] * 0.5f,
                            widths[step], heights[step]);
            g.setColour (accentAmber.withAlpha (alpha));
            g.drawRect (cx - widths[0] * 0.5f, cy - heights[2] * 0.5f,
                        widths[0], heights[2], 1.0f);
            // Centro tinta del original, aca hueco oscuro minimo.
            g.setColour (bgDisplay.withAlpha (0.85f));
            g.fillRect (cx - 1.0f, cy - 1.0f, 2.0f, 2.0f);
            // Escalones del tejido entre rombos, apenas insinuados.
            const float sx = cx + tile * 0.5f;
            if (sx < strip.getRight())
            {
                g.setColour (textSecondary.withAlpha (alpha * 0.8f));
                g.drawLine (sx - 2.5f, cy - 2.5f, sx + 2.5f, cy - 2.5f, 1.0f);
                g.drawLine (sx - 2.5f, cy + 2.5f, sx + 2.5f, cy + 2.5f, 1.0f);
            }
        }
    }

    // Esquinas de plateria minimas (pieza de PampaUI.h): solo la
    // filigrana en espiral de linea fina plata, opacidad 0.12-0.25,
    // sin las placas metalicas grandes del saturador. Para las
    // esquinas del display (en su cache) y paneles.
    inline void drawPlateriaCorners (juce::Graphics& g,
                                     juce::Rectangle<float> area,
                                     float alpha = 0.16f)
    {
        const juce::Colour plata { 0xffc9c4b8 }; // plata de PampaUI
        const float arm = juce::jmin (46.0f,
            juce::jmin (area.getWidth(), area.getHeight()) * 0.22f);
        if (arm < 18.0f)
            return;
        // Una esquina (superior izquierda) y se espeja a las 4.
        auto corner = [&] (float ox, float oy, float sx, float sy)
        {
            auto pt = [&] (float fx, float fy)
            { return juce::Point<float> (ox + sx * fx * arm,
                                         oy + sy * fy * arm); };
            juce::Path filigree;
            // Filo que se curva hacia adentro, como la placa.
            filigree.startNewSubPath (pt (1.0f, 0.06f));
            filigree.cubicTo (pt (0.72f, 0.20f), pt (0.42f, 0.05f),
                              pt (0.30f, 0.24f));
            filigree.cubicTo (pt (0.18f, 0.30f), pt (0.16f, 0.42f),
                              pt (0.24f, 0.50f));
            filigree.cubicTo (pt (0.06f, 0.58f), pt (0.14f, 0.80f),
                              pt (0.06f, 1.0f));
            // Espirales (curls) del original, en linea fina.
            for (auto c : { juce::Point<float> (0.20f, 0.20f),
                            juce::Point<float> (0.52f, 0.12f),
                            juce::Point<float> (0.12f, 0.52f) })
            {
                const auto centre = pt (c.x, c.y);
                filigree.startNewSubPath (centre);
                for (float a = 0.0f; a < 11.0f; a += 0.35f)
                {
                    const float r = a * arm * 0.011f;
                    filigree.lineTo (centre.x + sx * r * std::cos (a),
                                     centre.y + sy * r * std::sin (a));
                }
            }
            g.setColour (plata.withAlpha (alpha));
            g.strokePath (filigree, juce::PathStrokeType (
                1.0f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        };
        const float inset = 3.0f;
        corner (area.getX() + inset, area.getY() + inset, 1.0f, 1.0f);
        corner (area.getRight() - inset, area.getY() + inset, -1.0f, 1.0f);
        corner (area.getX() + inset, area.getBottom() - inset, 1.0f, -1.0f);
        corner (area.getRight() - inset, area.getBottom() - inset,
                -1.0f, -1.0f);
    }

    // Silueta del gaucho en linea fina de 1px (sombrero, poncho,
    // facon al cinto), vectorial y discreta: opacidad 0.12-0.25.
    // Lineas esenciales, sin caricatura. Se dibuja en la cache del
    // display, nunca por frame.
    inline void drawGauchoSilhouette (juce::Graphics& g,
                                      juce::Rectangle<float> area,
                                      float alpha = 0.16f)
    {
        const float x = area.getX(), y = area.getY();
        const float w = area.getWidth(), h = area.getHeight();
        auto pt = [&] (float fx, float fy)
        { return juce::Point<float> (x + w * fx, y + h * fy); };
        const juce::PathStrokeType stroke (1.0f, juce::PathStrokeType::curved,
                                           juce::PathStrokeType::rounded);
        g.setColour (bronzeDark.withAlpha (alpha));

        // Sombrero: ala ancha apenas curva + copa.
        juce::Path hat;
        hat.startNewSubPath (pt (0.16f, 0.13f));
        hat.quadraticTo (pt (0.50f, 0.07f), pt (0.84f, 0.13f));
        hat.startNewSubPath (pt (0.34f, 0.11f));
        hat.quadraticTo (pt (0.38f, 0.02f), pt (0.50f, 0.02f));
        hat.quadraticTo (pt (0.62f, 0.02f), pt (0.66f, 0.11f));
        g.strokePath (hat, stroke);

        // Cabeza y panuelo al cuello.
        juce::Path head;
        head.startNewSubPath (pt (0.42f, 0.14f));
        head.quadraticTo (pt (0.42f, 0.24f), pt (0.50f, 0.25f));
        head.quadraticTo (pt (0.58f, 0.24f), pt (0.58f, 0.14f));
        head.startNewSubPath (pt (0.44f, 0.27f));
        head.lineTo (pt (0.50f, 0.33f));
        head.lineTo (pt (0.56f, 0.27f));
        g.strokePath (head, stroke);

        // Poncho: hombros caidos, borde inferior con flecos minimos.
        juce::Path poncho;
        poncho.startNewSubPath (pt (0.50f, 0.28f));
        poncho.quadraticTo (pt (0.30f, 0.32f), pt (0.20f, 0.52f));
        poncho.quadraticTo (pt (0.17f, 0.60f), pt (0.24f, 0.62f));
        poncho.lineTo (pt (0.76f, 0.62f));
        poncho.quadraticTo (pt (0.83f, 0.60f), pt (0.80f, 0.52f));
        poncho.quadraticTo (pt (0.70f, 0.32f), pt (0.50f, 0.28f));
        // Guarda del poncho: dos lineas finas cerca del borde.
        poncho.startNewSubPath (pt (0.23f, 0.56f));
        poncho.lineTo (pt (0.77f, 0.56f));
        g.strokePath (poncho, stroke);

        // Cinto con facon cruzado a la espalda/cintura.
        juce::Path belt;
        belt.startNewSubPath (pt (0.34f, 0.66f));
        belt.lineTo (pt (0.66f, 0.66f));
        belt.startNewSubPath (pt (0.60f, 0.63f));
        belt.lineTo (pt (0.80f, 0.78f));       // hoja del facon
        belt.startNewSubPath (pt (0.60f, 0.63f));
        belt.lineTo (pt (0.55f, 0.59f));       // cabo
        g.strokePath (belt, stroke);

        // Bombacha y botas: dos lineas que caen y cierran.
        juce::Path legs;
        legs.startNewSubPath (pt (0.38f, 0.66f));
        legs.quadraticTo (pt (0.35f, 0.82f), pt (0.37f, 0.94f));
        legs.lineTo (pt (0.30f, 0.98f));
        legs.startNewSubPath (pt (0.62f, 0.66f));
        legs.quadraticTo (pt (0.65f, 0.82f), pt (0.63f, 0.94f));
        legs.lineTo (pt (0.70f, 0.98f));
        legs.startNewSubPath (pt (0.50f, 0.72f));
        legs.lineTo (pt (0.50f, 0.86f));
        g.strokePath (legs, stroke);
    }

    // CustomLookAndFeel del sistema: perillas del CSS (52px, hero
    // 68px, anillo ambar 2px, tapa hueso 34px con indicador),
    // botones pildora planos con borde fino y glow solo en activo.
    class CustomLookAndFeel final : public juce::LookAndFeel_V4
    {
    public:
        CustomLookAndFeel()
        {
            setColour (juce::Slider::rotarySliderFillColourId, accentAmber);
            setColour (juce::Slider::rotarySliderOutlineColourId, bgKnobWell);
            setColour (juce::TextButton::buttonColourId, bgHeader);
            setColour (juce::TextButton::buttonOnColourId, accentAmber);
            setColour (juce::TextButton::textColourOffId,
                       textSecondary.brighter (0.45f));
            setColour (juce::TextButton::textColourOnId, knobIndicator);
            setColour (juce::ComboBox::backgroundColourId, bgHeader);
            setColour (juce::ComboBox::textColourId, textPrimary);
            setColour (juce::ComboBox::outlineColourId, borderSubtle);
            setColour (juce::ComboBox::arrowColourId, accentAmber);
            setColour (juce::Label::textColourId, textPrimary);
            setColour (juce::PopupMenu::backgroundColourId, bgHeader);
            setColour (juce::PopupMenu::textColourId, textPrimary);
            setColour (juce::PopupMenu::highlightedBackgroundColourId,
                       accentAmber.withAlpha (0.25f));
            setColour (juce::PopupMenu::highlightedTextColourId, textPrimary);
            // Tooltips V13 en la piel del sistema.
            setColour (juce::TooltipWindow::backgroundColourId, bgHeader);
            setColour (juce::TooltipWindow::textColourId, textPrimary);
            setColour (juce::TooltipWindow::outlineColourId,
                       accentAmber.withAlpha (0.45f));
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y,
                               int width, int height, float pos,
                               float startAngle, float endAngle,
                               juce::Slider& slider) override
        {
            // Perilla V13 con piezas de PampaUI.h (El Pampa) dentro
            // de la piel minimalista: ticks alrededor, borde
            // estriado sutil, tapa metal/plata vieja con anillos
            // concentricos tenues e indicador en el color del
            // efecto activo (no el rojo fijo del saturador).
            // Tamanos CSS intactos: 52px, hero MIX 68px.
            const bool hero = (bool) slider.getProperties()
                                  .getWithDefault ("hero", false);
            const float wanted = hero ? knobHeroDiameter : knobDiameter;
            const float diameter = juce::jmin (wanted,
                (float) juce::jmin (width, height));
            const juce::Point<float> centre { x + width * 0.5f,
                                              y + height * 0.5f };
            const float radius = diameter * 0.5f;
            const float angle = startAngle + pos * (endAngle - startAngle);
            const auto fxColour = slider.findColour (
                juce::Slider::rotarySliderFillColourId);
            const auto ring = fxColour.getAlpha() > 0 ? fxColour
                                                       : accentAmber;
            auto onCircle = [&] (float r, float a)
            {
                return juce::Point<float> (centre.x + std::sin (a) * r,
                                           centre.y - std::cos (a) * r);
            };

            // Pozo mecanizado V17: hueco oscuro con rebote inferior
            // para que la perilla se asiente en el panel.
            {
                auto well = juce::Rectangle<float> (diameter, diameter)
                                .withCentre (centre).expanded (2.0f);
                juce::ColourGradient wellGrad (
                    insetTop, centre.x, well.getY(),
                    insetBottom, centre.x, well.getBottom(), false);
                g.setGradientFill (wellGrad);
                g.fillEllipse (well);
                g.setColour (juce::Colours::black.withAlpha (0.50f));
                g.drawEllipse (well.reduced (0.5f), 1.0f);
                g.setColour (textPrimary.withAlpha (0.10f));
                juce::Path wellLight;
                auto wellArc = well.reduced (1.0f);
                wellLight.addArc (wellArc.getX(), wellArc.getY(),
                                  wellArc.getWidth(),
                                  wellArc.getHeight(),
                                  2.35f, 3.93f, true);
                g.strokePath (wellLight, juce::PathStrokeType (1.0f));
            }
            // Glow sutil del color del efecto (hero mas presente).
            g.setColour (ring.withAlpha (0.20f));
            g.fillEllipse (juce::Rectangle<float> (diameter, diameter)
                               .withCentre (centre)
                               .expanded (5.0f));
            // Ticks de PampaUI: 11 marcas plata tenue alrededor.
            g.setColour (bronzeDark.withAlpha (0.55f));
            for (int i = 0; i <= 10; ++i)
            {
                const float a = startAngle
                    + (endAngle - startAngle) * (float) i / 10.0f;
                const bool major = i == 0 || i == 5 || i == 10;
                g.drawLine ({ onCircle (radius * (major ? 0.88f : 0.92f), a),
                              onCircle (radius * 0.995f, a) },
                            major ? 1.4f : 1.0f);
            }
            // Pista del arco: recorrido completo apenas visible.
            {
                juce::Path track;
                const float trackR = radius * 0.845f;
                track.addArc (centre.x - trackR, centre.y - trackR,
                              trackR * 2.0f, trackR * 2.0f,
                              startAngle, endAngle, true);
                g.setColour (textPrimary.withAlpha (0.13f));
                g.strokePath (track, juce::PathStrokeType (
                    2.0f, juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
            }
            // Arco de valor en el color del efecto, entre ticks y cuerpo.
            if (pos > 0.001f)
            {
                juce::Path arc;
                const float arcR = radius * 0.845f;
                arc.addArc (centre.x - arcR, centre.y - arcR,
                            arcR * 2.0f, arcR * 2.0f,
                            startAngle, angle, true);
                g.setColour (ring.withAlpha (0.28f));
                g.strokePath (arc, juce::PathStrokeType (9.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
                g.setColour (ring.withAlpha (0.95f));
                g.strokePath (arc, juce::PathStrokeType (
                    5.0f, juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
                // Estela luminosa: tramo final mas caliente.
                juce::Path trail;
                trail.addArc (centre.x - arcR, centre.y - arcR,
                              arcR * 2.0f, arcR * 2.0f,
                              juce::jmax (startAngle, angle - 0.45f),
                              angle, true);
                g.setColour (ring.brighter (0.65f).withAlpha (0.85f));
                g.strokePath (trail, juce::PathStrokeType (
                    2.0f, juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
            }
            // Cuerpo con borde estriado sutil (estrella de PampaUI,
            // mas fina: 28 dientes apenas insinuados, sin grano).
            const float bodyR = radius * 0.80f;
            g.setColour (juce::Colours::black.withAlpha (0.62f));
            g.fillEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f)
                               .withCentre (centre.translated (1.0f, 2.5f)));
            juce::Path grip;
            grip.addStar (centre, 28, bodyR * 0.955f, bodyR, angle);
            juce::ColourGradient bodyGrad (juce::Colour (0xff332b25),
                                           centre.x - bodyR * 0.45f, centre.y - bodyR * 0.55f,
                                           juce::Colour (0xff141210),
                                           centre.x + bodyR, centre.y + bodyR,
                                           true);
            g.setGradientFill (bodyGrad);
            g.fillPath (grip);
            g.setColour (bronzeLight.withAlpha (0.55f));
            g.drawEllipse (juce::Rectangle<float> (bodyR * 2.0f, bodyR * 2.0f)
                               .withCentre (centre).reduced (0.5f), 1.0f);
            // Tapa metal/plata vieja con anillos concentricos tenues
            // (metal() + anillos de PampaUI, en hueso/plata del CSS).
            const float capD = diameter * knobCapDiameter / knobDiameter
                               * 1.06f;
            auto cap = juce::Rectangle<float> (capD, capD).withCentre (centre);
            juce::ColourGradient capGrad (juce::Colour (0xff3a3129),
                                          cap.getX(), cap.getY(),
                                          juce::Colour (0xff141210),
                                          cap.getRight(), cap.getBottom(),
                                          false);
            g.setGradientFill (capGrad);
            g.fillEllipse (cap);
            g.setColour (juce::Colours::white.withAlpha (0.16f));
            for (float d = capD * 0.30f; d < capD * 0.96f; d += capD * 0.17f)
                g.drawEllipse (cap.withSizeKeepingCentre (d, d), 0.6f);
            // Brillo cenital de la tapa: luz de taller, no plastico.
            {
                juce::Graphics::ScopedSaveState save (g);
                juce::Path capClip;
                capClip.addEllipse (cap);
                g.reduceClipRegion (capClip);
                juce::ColourGradient sheen (
                    juce::Colours::white.withAlpha (0.46f),
                    cap.getX(), cap.getY(),
                    juce::Colours::white.withAlpha (0.0f),
                    cap.getCentreX(), cap.getCentreY(), false);
                g.setGradientFill (sheen);
                g.fillEllipse (cap.reduced (1.0f)
                                   .withHeight (capD * 0.58f));
            }
            g.setColour (knobIndicator.withAlpha (0.16f));
            g.drawEllipse (cap.reduced (0.5f), 1.0f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            juce::Path capLight;
            auto capArc = cap.reduced (1.0f);
            capLight.addArc (capArc.getX(), capArc.getY(),
                             capArc.getWidth(), capArc.getHeight(),
                             -0.9f, 0.9f, true);
            g.strokePath (capLight, juce::PathStrokeType (1.0f));
            // Indicador en el color del efecto activo.
            const float rIn = capD * 0.5f - 10.0f * diameter / knobDiameter;
            const float rOut = capD * 0.5f - 2.0f;
            g.setColour (ring.withAlpha (0.35f));
            g.drawLine ({ onCircle (rIn, angle), onCircle (rOut, angle) }, 5.0f);
            g.setColour (ring);
            g.drawLine ({ onCircle (rIn, angle), onCircle (rOut, angle) },
                        2.6f);
            g.setColour (juce::Colours::white.withAlpha (0.35f));
            g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f)
                               .withCentre (centre));
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                   const juce::Colour& backgroundColour,
                                   bool highlighted, bool down) override
        {
            auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
            const bool round = (bool) button.getProperties()
                                   .getWithDefault ("round", false);
            const float radius = round ? bounds.getHeight() * 0.5f
                                 : juce::jmin (bounds.getHeight() * 0.5f,
                                               14.0f);
            const bool enabled = button.isEnabled();
            const float lift = down ? 0.0f : 1.0f;
            if (enabled && ! down)
            {
                g.setColour (juce::Colours::black.withAlpha (0.32f));
                g.fillRoundedRectangle (bounds.translated (0.0f, 2.0f),
                                        radius);
            }
            if (button.getToggleState())
            {
                const auto fill = backgroundColour == juce::Colour()
                                      ? accentAmber : backgroundColour;
                // Glow del propio color activo, controlado: ambar
                // solo para CAPTURAR, hueso/color FX en el resto.
                g.setColour (fill.withAlpha (highlighted ? 0.30f : 0.20f));
                g.fillRoundedRectangle (bounds.expanded (2.0f),
                                        radius + 2.0f);
                juce::ColourGradient grad (
                    fill.brighter (highlighted ? 0.16f : 0.10f),
                    bounds.getCentreX(), bounds.getY(),
                    fill.darker (down ? 0.16f : 0.08f),
                    bounds.getCentreX(), bounds.getBottom(), false);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (bounds, radius);
                g.setColour (juce::Colours::white.withAlpha (0.38f));
                g.drawLine (bounds.getX() + radius, bounds.getY() + 1.0f,
                            bounds.getRight() - radius,
                            bounds.getY() + 1.0f, 1.0f);
                const bool capture = (bool) button.getProperties()
                                         .getWithDefault ("capture", false);
                g.setColour (capture ? bronzeLight
                                     : fill.brighter (0.55f).withAlpha (0.90f));
                g.drawRoundedRectangle (bounds.reduced (0.75f), radius,
                                        capture ? 1.5f : 1.0f);
                return;
            }
            const auto top = ! enabled ? bgHeader.darker (0.25f)
                             : down ? insetBottom
                             : highlighted ? panelTop.brighter (0.22f)
                                           : panelTop;
            const auto bottom = ! enabled ? bgHeader.darker (0.35f)
                                : down ? insetTop
                                : highlighted ? panelBottom.brighter (0.18f)
                                              : panelBottom;
            juce::ColourGradient grad (top, bounds.getCentreX(),
                                       bounds.getY() + lift,
                                       bottom, bounds.getCentreX(),
                                       bounds.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (bounds, radius);
            if (! down && enabled)
            {
                g.setColour (textPrimary.withAlpha (
                    highlighted ? 0.14f : 0.08f));
                g.drawLine (bounds.getX() + radius, bounds.getY() + 1.0f,
                            bounds.getRight() - radius,
                            bounds.getY() + 1.0f, 1.0f);
            }
            if (highlighted && enabled)
            {
                g.setColour (accentAmber.withAlpha (0.55f));
                g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
            }
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                             bool highlighted, bool) override
        {
            // Iconos vectoriales V18: undo/redo y play/pausa del
            // preview central, sin texto ni glifos de fuente.
            const auto icon = button.getProperties()
                                  .getWithDefault ("icon", "").toString();
            if (icon.isNotEmpty())
            {
                const auto b = button.getLocalBounds().toFloat();
                const auto c = b.getCentre();
                const float r = juce::jmin (b.getWidth(), b.getHeight())
                                * 0.30f;
                const auto ink = button.getToggleState()
                    ? knobIndicator
                    : highlighted ? textPrimary
                                  : textSecondary.brighter (0.55f);
                g.setColour (ink);
                if (icon == "play")
                {
                    juce::Path tri;
                    tri.addTriangle ({ c.x - r * 0.55f, c.y - r },
                                     { c.x - r * 0.55f, c.y + r },
                                     { c.x + r * 0.95f, c.y });
                    g.fillPath (tri);
                }
                else if (icon == "pause")
                {
                    g.fillRoundedRectangle (c.x - r * 0.75f, c.y - r,
                                            r * 0.55f, r * 2.0f, 2.0f);
                    g.fillRoundedRectangle (c.x + r * 0.20f, c.y - r,
                                            r * 0.55f, r * 2.0f, 2.0f);
                }
                else // undo / redo: arco con flecha
                {
                    const float dir = icon == "redo" ? 1.0f : -1.0f;
                    juce::Path arc;
                    arc.addCentredArc (c.x, c.y, r, r, 0.0f,
                                       dir * -2.35f, dir * 1.15f, true);
                    g.strokePath (arc, juce::PathStrokeType (
                        2.0f, juce::PathStrokeType::curved,
                        juce::PathStrokeType::rounded));
                    const float a = dir * -2.35f;
                    const juce::Point<float> tip {
                        c.x + std::sin (a) * r, c.y - std::cos (a) * r };
                    juce::Path head;
                    head.startNewSubPath (tip.x - dir * r * 0.55f,
                                          tip.y - r * 0.10f);
                    head.lineTo (tip);
                    head.lineTo (tip.x + dir * r * 0.05f,
                                 tip.y + r * 0.62f);
                    g.strokePath (head, juce::PathStrokeType (
                        2.0f, juce::PathStrokeType::curved,
                        juce::PathStrokeType::rounded));
                }
                return;
            }
            const bool lightToggle = button.getToggleState()
                && button.findColour (juce::TextButton::buttonOnColourId)
                       .getBrightness() > 0.5f;
            g.setColour (! button.isEnabled()
                             ? textSecondary.withAlpha (0.45f)
                         : lightToggle ? knobIndicator
                         : button.getToggleState() ? textPrimary
                         : highlighted ? textPrimary
                                       : textSecondary.brighter (0.55f));
            g.setFont (getTextButtonFont (button, button.getHeight()));
            g.drawText (button.getButtonText(), button.getLocalBounds(),
                        juce::Justification::centred, true);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override
        {
            return font (12.0f, true, 0.06f);
        }

        void drawComboBox (juce::Graphics& g, int width, int height,
                           bool isButtonDown, int, int, int, int,
                           juce::ComboBox& box) override
        {
            auto bounds = juce::Rectangle<float> (0.0f, 0.0f,
                                                  (float) width,
                                                  (float) height)
                              .reduced (0.5f);
            const float radius = juce::jmin (bounds.getHeight() * 0.5f,
                                             12.0f);
            g.setColour (juce::Colours::black.withAlpha (0.30f));
            g.fillRoundedRectangle (bounds.translated (0.0f, 2.0f),
                                    radius);
            drawInsetWell (g, bounds, radius);
            // Placa central del preset: filo ambar tenue y luz arriba.
            g.setColour (accentAmber.withAlpha (
                box.isMouseOver() || isButtonDown ? 0.55f : 0.28f));
            g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
            g.setColour (textPrimary.withAlpha (0.14f));
            g.drawLine (bounds.getX() + radius, bounds.getY() + 1.0f,
                        bounds.getRight() - radius - 18.0f,
                        bounds.getY() + 1.0f, 1.0f);
            const float ax = bounds.getRight() - 16.0f;
            const float ay = bounds.getCentreY();
            g.setColour (textPrimary.withAlpha (0.10f));
            g.drawLine (bounds.getRight() - 30.0f, bounds.getY() + 5.0f,
                        bounds.getRight() - 30.0f,
                        bounds.getBottom() - 5.0f, 1.0f);
            juce::Path arrow;
            arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
            arrow.lineTo (ax, ay + 2.5f);
            arrow.lineTo (ax + 4.0f, ay - 2.0f);
            g.setColour (accentAmber);
            g.strokePath (arrow, juce::PathStrokeType (
                1.5f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override
        {
            return font (12.0f, false, 0.04f);
        }
    };
}
