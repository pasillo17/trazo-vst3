#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// GAUCHO PLUGINS - Design System "Gauchesco Minimalista" (El Pampero).
// Traduccion literal del CSS de Alejo: cada variable es un token
// juce::Colour. Dark matte, quebracho en los bordes, ambar calido,
// perillas hueso limpias. Profundidad solo con gradientes sutiles,
// bordes finos de 1px y glow ambar: sin texturas fotograficas ni
// skeuomorfismo recargado.
namespace gaucho
{
    // Paleta de fondos
    inline const juce::Colour bgChassis   { 0xff1d1c1a }; // --bg-chassis
    inline const juce::Colour bgHeader    { 0xff252320 }; // --bg-header
    inline const juce::Colour bgDisplay   { 0xff141311 }; // --bg-display
    inline const juce::Colour bgKnobWell  { 0xff121110 }; // --bg-knob-well
    inline const juce::Colour presetBar   { 0xff1f1e1c }; // .preset-bar
    inline const juce::Colour footer      { 0xff171614 }; // .footer
    inline const juce::Colour windowEdge  { 0xff33302c }; // borde ventana
    inline const juce::Colour displayGlow { 0xff241f1a }; // radial display

    // Madera lateral (side cheeks de quebracho)
    inline const juce::Colour woodLight { 0xff6b3a1e }; // --wood-light
    inline const juce::Colour woodMid   { 0xff4a2511 }; // --wood-mid
    inline const juce::Colour woodDark  { 0xff2b1408 }; // --wood-dark

    // Acentos y brillos (fuego / mate / cuero)
    inline const juce::Colour accentAmber    { 0xffe5a96d }; // --accent-amber
    inline const juce::Colour accentAmberHot { 0xfff5cfa0 }; // --accent-amber-hot
    inline const juce::Colour accentGlow =
        juce::Colour::fromRGBA (229, 169, 109, 89);          // rgba(...,0.35)
    inline const juce::Colour meterLow { 0xff9c5a25 };       // medidor bajo

    // Textos y lineas
    inline const juce::Colour textPrimary   { 0xffeae4d9 }; // --text-primary
    inline const juce::Colour textSecondary { 0xff8e877d }; // --text-secondary
    inline const juce::Colour borderSubtle =
        juce::Colour::fromRGBA (234, 228, 217, 20);          // rgba(...,0.08)
    inline const juce::Colour gridLine =
        juce::Colour::fromRGBA (234, 228, 217, 15);          // rgba(...,0.06)

    // Perillas
    inline const juce::Colour knobCap       { 0xffddd6c9 }; // --knob-cap
    inline const juce::Colour knobCapShadow { 0xffa69f92 }; // --knob-cap-shadow
    inline const juce::Colour knobIndicator { 0xff252320 }; // --knob-indicator

    // Proporciones del CSS (px)
    inline constexpr int sideCheekWidth = 14;
    inline constexpr int headerHeight = 48;
    inline constexpr int presetBarHeight = 36;
    inline constexpr int footerHeight = 28;
    inline constexpr float knobDiameter = 52.0f;
    inline constexpr float knobHeroDiameter = 68.0f;
    inline constexpr float knobCapDiameter = 34.0f;
    inline constexpr float meterWidth = 6.0f;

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

    // Guarda pampa vectorial fina: rombos en linea de 1px con
    // opacidad 0.12-0.25, para los bordes del display y la franja
    // bajo el header. Sin rellenos pesados: minimalismo.
    inline void drawGuardaStrip (juce::Graphics& g,
                                 juce::Rectangle<float> strip,
                                 float alpha = 0.20f)
    {
        const float cy = strip.getCentreY();
        const float ry = juce::jmin (strip.getHeight() * 0.42f, 5.0f);
        const float tile = 24.0f;
        const juce::PathStrokeType stroke (1.0f);
        g.setColour (accentAmber.withAlpha (alpha));
        g.drawLine (strip.getX(), strip.getY() + 0.5f,
                    strip.getRight(), strip.getY() + 0.5f, 1.0f);
        g.drawLine (strip.getX(), strip.getBottom() - 0.5f,
                    strip.getRight(), strip.getBottom() - 0.5f, 1.0f);
        for (float cx = strip.getX() + tile * 0.5f;
             cx < strip.getRight(); cx += tile)
        {
            juce::Path rombo;
            rombo.startNewSubPath (cx, cy - ry);
            rombo.lineTo (cx + ry * 1.4f, cy);
            rombo.lineTo (cx, cy + ry);
            rombo.lineTo (cx - ry * 1.4f, cy);
            rombo.closeSubPath();
            g.setColour (accentAmber.withAlpha (alpha));
            g.strokePath (rombo, stroke);
            g.setColour (textPrimary.withAlpha (alpha * 0.7f));
            g.fillEllipse (cx - 1.0f, cy - 1.0f, 2.0f, 2.0f);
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
        g.setColour (accentAmber.withAlpha (alpha));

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
            setColour (juce::TextButton::textColourOffId, textSecondary);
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
        }

        void drawRotarySlider (juce::Graphics& g, int x, int y,
                               int width, int height, float pos,
                               float startAngle, float endAngle,
                               juce::Slider& slider) override
        {
            const bool hero = (bool) slider.getProperties()
                                  .getWithDefault ("hero", false);
            const float wanted = hero ? knobHeroDiameter : knobDiameter;
            const float diameter = juce::jmin (wanted,
                (float) juce::jmin (width, height));
            auto knob = juce::Rectangle<float> (diameter, diameter)
                            .withCentre ({ x + width * 0.5f,
                                           y + height * 0.5f });
            const auto centre = knob.getCentre();
            const float radius = diameter * 0.5f;
            const float angle = startAngle + pos * (endAngle - startAngle);

            // Glow ambar sutil (hero mas presente, como .knob-hero).
            g.setColour (accentGlow.withAlpha (hero ? 0.35f : 0.16f));
            g.fillEllipse (knob.expanded (hero ? 7.0f : 4.0f));
            // Hueco + anillo ambar de 2px (.knob).
            g.setColour (bgKnobWell);
            g.fillEllipse (knob);
            g.setColour (accentAmber);
            g.drawEllipse (knob.reduced (1.0f), 2.0f);
            // Arco de valor en ambar caliente sobre el anillo.
            if (pos > 0.001f)
            {
                juce::Path arc;
                arc.addArc (centre.x - radius + 1.0f, centre.y - radius + 1.0f,
                            (radius - 1.0f) * 2.0f, (radius - 1.0f) * 2.0f,
                            startAngle, angle, true);
                g.setColour (accentAmberHot);
                g.strokePath (arc, juce::PathStrokeType (
                    2.0f, juce::PathStrokeType::curved,
                    juce::PathStrokeType::rounded));
            }
            // Tapa hueso 34/52 con gradiente 145 grados (.knob-cap).
            const float capD = diameter * knobCapDiameter / knobDiameter;
            auto cap = juce::Rectangle<float> (capD, capD).withCentre (centre);
            juce::ColourGradient grad (knobCap,
                                       cap.getX(), cap.getY(),
                                       knobCapShadow,
                                       cap.getRight(), cap.getBottom(),
                                       false);
            g.setGradientFill (grad);
            g.fillEllipse (cap);
            // Indicador: linea de 2x8 desde el borde de la tapa.
            const float rIn = capD * 0.5f - 9.0f * diameter / knobDiameter;
            const float rOut = capD * 0.5f - 2.0f;
            juce::Path pointer;
            pointer.startNewSubPath (centre.x + std::sin (angle) * rIn,
                                     centre.y - std::cos (angle) * rIn);
            pointer.lineTo (centre.x + std::sin (angle) * rOut,
                            centre.y - std::cos (angle) * rOut);
            g.setColour (knobIndicator);
            g.strokePath (pointer, juce::PathStrokeType (
                2.0f, juce::PathStrokeType::curved,
                juce::PathStrokeType::rounded));
        }

        void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                                   const juce::Colour& backgroundColour,
                                   bool highlighted, bool down) override
        {
            auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
            const float radius = bounds.getHeight() * 0.5f;
            if (button.getToggleState())
            {
                const auto fill = backgroundColour == juce::Colour()
                                      ? accentAmber : backgroundColour;
                g.setColour (accentGlow.withAlpha (0.22f));
                g.fillRoundedRectangle (bounds.expanded (2.0f), radius + 2.0f);
                juce::ColourGradient grad (fill.brighter (0.08f),
                                           bounds.getCentreX(), bounds.getY(),
                                           fill.darker (0.08f),
                                           bounds.getCentreX(),
                                           bounds.getBottom(), false);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (bounds, radius);
                g.setColour (accentAmberHot.withAlpha (0.7f));
                g.drawRoundedRectangle (bounds.reduced (0.5f), radius, 1.0f);
                return;
            }
            const auto base = down ? bgKnobWell
                              : highlighted ? bgHeader.brighter (0.25f)
                                            : bgHeader;
            g.setColour (base);
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (highlighted ? accentAmber.withAlpha (0.45f)
                                     : borderSubtle);
            g.drawRoundedRectangle (bounds, radius, 1.0f);
        }

        void drawButtonText (juce::Graphics& g, juce::TextButton& button,
                             bool highlighted, bool) override
        {
            const bool lightToggle = button.getToggleState()
                && button.findColour (juce::TextButton::buttonOnColourId)
                       .getBrightness() > 0.5f;
            g.setColour (lightToggle ? knobIndicator
                         : button.getToggleState() ? textPrimary
                         : highlighted ? textPrimary : textSecondary);
            g.setFont (getTextButtonFont (button, button.getHeight()));
            g.drawText (button.getButtonText(), button.getLocalBounds(),
                        juce::Justification::centred, true);
        }

        juce::Font getTextButtonFont (juce::TextButton&, int) override
        {
            return font (11.0f, true, 0.08f);
        }

        void drawComboBox (juce::Graphics& g, int width, int height,
                           bool, int, int, int, int,
                           juce::ComboBox& box) override
        {
            auto bounds = juce::Rectangle<float> (0.0f, 0.0f,
                                                  (float) width,
                                                  (float) height)
                              .reduced (0.5f);
            const float radius = bounds.getHeight() * 0.5f;
            g.setColour (box.findColour (
                juce::ComboBox::backgroundColourId));
            g.fillRoundedRectangle (bounds, radius);
            g.setColour (borderSubtle);
            g.drawRoundedRectangle (bounds, radius, 1.0f);
            const float ax = bounds.getRight() - 16.0f;
            const float ay = bounds.getCentreY();
            juce::Path arrow;
            arrow.startNewSubPath (ax - 4.0f, ay - 2.0f);
            arrow.lineTo (ax, ay + 2.5f);
            arrow.lineTo (ax + 4.0f, ay - 2.0f);
            g.setColour (accentAmber);
            g.strokePath (arrow, juce::PathStrokeType (1.4f));
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override
        {
            return font (12.0f, false, 0.04f);
        }
    };
}
