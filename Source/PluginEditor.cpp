#include "PluginEditor.h"

// TRAZO V5 — interfaz nueva: grafito mate, un acento, cero adorno.
// La onda es la protagonista y se dibuja desde una imagen cacheada.

namespace
{
    const juce::Colour bg        { 0xff16161a }; // grafito mate
    const juce::Colour panel     { 0xff1e1e24 };
    const juce::Colour panelEdge { 0xff2c2c34 };
    const juce::Colour textMain  { 0xfff2f2f5 };
    const juce::Colour textMuted { 0xff8e8e99 };
    const juce::Colour accent    { 0xff7c5cff }; // unico acento
    const juce::Colour waveInk   { 0xffc9c9d4 };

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
}

juce::Colour TrazoEditor::colourForEffect (trazo::Effect e)
{
    // Color solo para identificar zonas/efecto activo, tonos apagados.
    switch (e)
    {
        case trazo::Effect::Swell:   return juce::Colour (0xffa78bfa);
        case trazo::Effect::Throw:   return juce::Colour (0xfff472b6);
        case trazo::Effect::Delay:   return juce::Colour (0xff60a5fa);
        case trazo::Effect::Reverb:  return juce::Colour (0xffe879f9);
        case trazo::Effect::Reverse: return juce::Colour (0xff818cf8);
        case trazo::Effect::Stutter: return juce::Colour (0xff22d3ee);
        case trazo::Effect::Tape:    return juce::Colour (0xfffbbf24);
        case trazo::Effect::Doubler: return juce::Colour (0xff34d399);
        case trazo::Effect::Octave:  return juce::Colour (0xff94a3b8);
        case trazo::Effect::Phone:   return juce::Colour (0xfffacc15);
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
    g.setColour (panelEdge);
    g.strokePath (arc (startAngle, endAngle), stroke);
    if (pos > 0.001f)
    {
        g.setColour (colour);
        g.strokePath (arc (startAngle, angle), stroke);
    }
    auto body = knob.reduced (radius * 0.22f);
    g.setColour (juce::Colour (0xff26262e));
    g.fillEllipse (body);
    g.setColour (panelEdge);
    g.drawEllipse (body.reduced (0.5f), 1.0f);
    const float r2 = body.getWidth() * 0.5f;
    juce::Path pointer;
    pointer.startNewSubPath (centre.x + std::sin (angle) * r2 * 0.35f,
                             centre.y - std::cos (angle) * r2 * 0.35f);
    pointer.lineTo (centre.x + std::sin (angle) * r2 * 0.82f,
                    centre.y - std::cos (angle) * r2 * 0.82f);
    g.setColour (textMain);
    g.strokePath (pointer, juce::PathStrokeType (2.4f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
}

void TrazoEditor::TrazoLookAndFeel::drawButtonBackground (
    juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
    bool highlighted, bool down)
{
    auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
    if (button.getToggleState())
    {
        const auto fill = backgroundColour == juce::Colour() ? accent : backgroundColour;
        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 8.0f);
        return;
    }
    g.setColour (down ? juce::Colour (0xff2a2a32)
                      : highlighted ? juce::Colour (0xff24242c) : panel);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);
}

void TrazoEditor::TrazoLookAndFeel::drawButtonText (
    juce::Graphics& g, juce::TextButton& button, bool highlighted, bool)
{
    g.setColour (button.getToggleState() ? juce::Colours::white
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
    auto bounds = getLocalBounds().toFloat().reduced (2.5f);
    if (selected)
    {
        g.setColour (colour.withAlpha (0.18f));
        g.fillRoundedRectangle (bounds, 10.0f);
        g.setColour (colour);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.4f);
    }
    else
    {
        g.setColour (isMouseOver() ? juce::Colour (0xff24242c) : panel);
        g.fillRoundedRectangle (bounds, 10.0f);
        g.setColour (panelEdge);
        g.drawRoundedRectangle (bounds.reduced (0.5f), 10.0f, 1.0f);
    }
    const float cx = bounds.getCentreX();
    g.setColour (colour);
    g.fillEllipse (cx - 3.5f, bounds.getY() + 10.0f, 7.0f, 7.0f);
    g.setColour (selected ? textMain : textMuted);
    g.setFont (font (10.5f, true, 0.06f));
    g.drawText (trazo::effectName (effect),
                bounds.withTop (bounds.getY() + 22.0f).toNearestInt(),
                juce::Justification::centredTop, false);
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
    return getLocalBounds().toFloat().withHeight (22.0f);
}

juce::Rectangle<float> TrazoEditor::WaveformView::scrollArea() const
{
    return getLocalBounds().toFloat().removeFromBottom (12.0f);
}

juce::Rectangle<float> TrazoEditor::WaveformView::waveArea() const
{
    return getLocalBounds().toFloat().withTrimmedTop (22.0f).withTrimmedBottom (12.0f);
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
    g.setColour (panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);
    g.setColour (panelEdge);
    g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 12.0f, 1.0f);

    if (durationSeconds <= 0.0 || pyramid.empty() || pyramid[0].empty())
    {
        g.setColour (textMain);
        g.setFont (font (19.0f, true));
        g.drawText ("Arrastra tu voz aca o dale play para capturar",
                    getLocalBounds().withTrimmedBottom (24),
                    juce::Justification::centredBottom, true);
        g.setColour (textMuted);
        g.setFont (font (13.0f));
        g.drawText ("Suelta un WAV, AIFF, FLAC o MP3, o reproduce la pista "
                    "y TRAZO captura la pasada",
                    getLocalBounds().withTrimmedTop (24),
                    juce::Justification::centredTop, true);
        return;
    }

    const double view = viewSeconds();
    const float midY = area.getCentreY();
    const float halfH = area.getHeight() * 0.44f;

    // Rejilla de compases/tiempos (fina, sin glow).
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
                g.setColour (textMuted);
                g.setFont (font (10.0f, true));
                g.drawText (juce::String (beatInt / timeSigNumerator + 1),
                            (int) x + 5, 4, 40, 14,
                            juce::Justification::topLeft, false);
            }
            else if (isBeat && pxPerBeat > 52.0)
            {
                const long inBar = ((beatInt % timeSigNumerator)
                                    + timeSigNumerator) % timeSigNumerator + 1;
                g.setColour (textMuted.withAlpha (0.7f));
                g.setFont (font (9.5f, true));
                g.drawText (juce::String (beatInt / timeSigNumerator + 1)
                                + "." + juce::String (inBar),
                            (int) x + 4, 5, 40, 12,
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
        g.setColour (colour.withAlpha (isSelected ? 0.30f : 0.18f));
        g.fillRoundedRectangle (rect, 6.0f);
        g.setColour (colour.withAlpha (isSelected ? 1.0f : 0.75f));
        g.drawRoundedRectangle (rect.reduced (0.5f), 6.0f, isSelected ? 1.6f : 1.0f);
        if (rect.getWidth() > 64.0f)
        {
            g.setColour (colour.brighter (0.25f));
            g.setFont (font (10.0f, true, 0.08f));
            g.drawText (trazo::effectName (r.effect),
                        rect.reduced (7.0f, 5.0f).toNearestInt(),
                        juce::Justification::topLeft, false);
        }
    }

    // Onda: columnas solidas desde la piramide, O(ancho en pixels).
    const int columns = std::max (2, (int) (area.getWidth() / 2.0f));
    g.setColour (waveInk);
    for (int px = 0; px < columns; ++px)
    {
        const double t0 = viewStart + view * (double) px / (double) columns;
        const double t1 = viewStart + view * (double) (px + 1) / (double) columns;
        const float amp = std::max (0.012f, peakInRange (t0, t1));
        const float x = area.getX() + (float) px * 2.0f;
        const float h = amp * halfH;
        g.fillRect (x, midY - h, 1.4f, h * 2.0f);
    }

    // Scrollbar de zoom.
    auto scroll = scrollArea().reduced (10.0f, 3.0f);
    g.setColour (juce::Colour (0xff26262e));
    g.fillRoundedRectangle (scroll, 3.0f);
    const float thumbX = scroll.getX()
        + scroll.getWidth() * (float) (viewStart / durationSeconds);
    const float thumbW = std::max (28.0f,
        scroll.getWidth() * (float) (view / durationSeconds));
    g.setColour (accent.withAlpha (0.75f));
    g.fillRoundedRectangle (thumbX, scroll.getY(),
                            std::min (thumbW, scroll.getRight() - thumbX),
                            scroll.getHeight(), 3.0f);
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
    // Playhead nitido, sin respiracion ni halo.
    if (playheadSeconds >= viewStart && playheadSeconds <= viewStart + viewSeconds())
    {
        const float x = secondsToX (playheadSeconds);
        g.setColour (juce::Colours::white);
        g.fillRect (x - 0.75f, area.getY(), 1.5f, area.getHeight());
        juce::Path marker;
        marker.addTriangle ({ x - 5.0f, 3.0f }, { x + 5.0f, 3.0f }, { x, 11.0f });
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
    g.setColour (ready && isMouseOver() ? juce::Colour (0xff24242c) : panel);
    g.fillRoundedRectangle (bounds, 8.0f);
    g.setColour (ready ? accent.withAlpha (0.8f) : panelEdge);
    g.drawRoundedRectangle (bounds, 8.0f, 1.0f);
    g.setColour (ready ? textMain : textMuted);
    g.setFont (font (12.5f, true, 0.03f));
    g.drawText (title, getLocalBounds(), juce::Justification::centred, true);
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
    setSize (1180, 720);
    setResizeLimits (980, 600, 1600, 1000);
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
        knob.onValueChange = [this]
        {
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
        knobLabels[i].setColour (juce::Label::textColourId, textMuted);
        knobLabels[i].setFont (font (11.5f, true, 0.03f));
        knobLabels[i].setJustificationType (juce::Justification::centred);
        addAndMakeVisible (knobLabels[i]);
    }

    effectTitleLabel.setFont (font (15.0f, true, 0.12f));
    effectTitleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (effectTitleLabel);
    statusLabel.setColour (juce::Label::textColourId, textMuted);
    statusLabel.setFont (font (13.0f));
    statusLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (statusLabel);
    alignLabel.setColour (juce::Label::textColourId, textMuted);
    alignLabel.setFont (font (12.0f));
    alignLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (alignLabel);

    brushButton.setClickingTogglesState (true);
    eraserButton.setClickingTogglesState (true);
    brushButton.setColour (juce::TextButton::buttonOnColourId, accent);
    eraserButton.setColour (juce::TextButton::buttonOnColourId,
                            juce::Colour (0xffdc2626));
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

    presetBox.setTextWhenNothingSelected ("Preset");
    presetBox.setColour (juce::ComboBox::backgroundColourId, panel);
    presetBox.setColour (juce::ComboBox::textColourId, textMain);
    presetBox.setColour (juce::ComboBox::outlineColourId, panelEdge);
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
    dragFx.title = "Solo FX";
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
    const auto colour = colourForEffect (effect);
    for (auto& knob : knobs)
        knob.setColour (juce::Slider::rotarySliderFillColourId, colour);
    effectTitleLabel.setText (trazo::effectName (effect),
                              juce::dontSendNotification);
    effectTitleLabel.setColour (juce::Label::textColourId, textMain);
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

    if (fileDragOver)
        text = "Solta el audio y TRAZO lo carga";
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
        text = "DELTA: solo lo que TRAZO agrega";
    else if (playing && processor.isWetActive())
        text = "Efecto activo en la pista";
    else if (playing)
        text = "Fuera de la zona capturada: suena original";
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
        "Cargar voz en TRAZO",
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
                   .getChildFile ("TRAZO");
    const auto bar = juce::String (
        (int) std::floor (processor.getCaptureStartPpq()
                          / juce::jmax (1, processor.getTimeSignatureNumerator())) + 1);
    renderedFile = dir.getChildFile ("trazo-voz-compas-" + bar + ".wav");
    renderedFxFile = dir.getChildFile ("trazo-solo-fx-compas-" + bar + ".wav");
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
            .getChildFile ("trazo-voz-con-efectos.wav"),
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
    // Logo simple, sin pincelada ni glow.
    g.setColour (textMain);
    g.setFont (font (21.0f, true, 0.18f));
    g.drawText ("TRAZO", 24, 12, 140, 28, juce::Justification::topLeft, false);
    g.setColour (accent);
    g.fillRoundedRectangle (25.0f, 42.0f, 34.0f, 3.0f, 1.5f);

    // Medidores minimos IN/OUT/DELTA (solo esta franja se repinta).
    if (! meterBounds.isEmpty())
    {
        const float levels[3] = { processor.getInputLevel(),
                                  processor.getOutputLevel(),
                                  processor.getDeltaLevel() };
        const char* labels[3] = { "IN", "OUT", "DELTA" };
        const juce::Colour colours[3] = { textMuted, accent,
                                          juce::Colour (0xfff59e0b) };
        auto area = meterBounds.toFloat();
        for (int i = 0; i < 3; ++i)
        {
            auto row = area.removeFromTop (12.0f);
            g.setColour (textMuted);
            g.setFont (font (8.0f, true, 0.08f));
            g.drawText (labels[i], row.removeFromLeft (36.0f).toNearestInt(),
                        juce::Justification::centredRight, false);
            row.removeFromLeft (4.0f);
            auto track = row.reduced (0.0f, 3.5f);
            g.setColour (juce::Colour (0xff26262e));
            g.fillRoundedRectangle (track, 2.5f);
            const float level = juce::jlimit (0.0f, 1.0f,
                                              std::pow (levels[i], 0.6f));
            if (level > 0.003f)
            {
                g.setColour (colours[i]);
                g.fillRoundedRectangle (track.withWidth (track.getWidth() * level),
                                        2.5f);
            }
        }
    }

    if (fileDragOver)
    {
        g.setColour (accent.withAlpha (0.08f));
        g.fillRect (getLocalBounds());
        g.setColour (accent);
        g.drawRect (getLocalBounds().reduced (3), 2);
    }
}

void TrazoEditor::resized()
{
    auto area = getLocalBounds().reduced (20, 14);

    // Barra superior fina: logo | estado | monitor | preset | medidores
    auto top = area.removeFromTop (40);
    top.removeFromLeft (150); // logo (pintado)
    meterBounds = top.removeFromRight (150).withHeight (36);
    top.removeFromRight (10);
    presetBox.setBounds (top.removeFromRight (170).reduced (2, 5));
    top.removeFromRight (10);
    auto monitor = top.removeFromRight (300);
    const int monitorW = monitor.getWidth() / 3;
    mixButton.setBounds (monitor.removeFromLeft (monitorW).reduced (2, 4));
    deltaButton.setBounds (monitor.removeFromLeft (monitorW).reduced (2, 4));
    originalButton.setBounds (monitor.reduced (2, 4));
    top.removeFromRight (14);
    statusLabel.setBounds (top);
    area.removeFromTop (12);

    // Utilidades discretas abajo de todo.
    auto utils = area.removeFromBottom (34);
    area.removeFromBottom (8);
    {
        auto u = utils;
        loadButton.setBounds (u.removeFromLeft (124).reduced (2, 3));
        clearCaptureButton.setBounds (u.removeFromLeft (150).reduced (2, 3));
        clearRegionsButton.setBounds (u.removeFromLeft (124).reduced (2, 3));
        u.removeFromLeft (16);
        alignLabel.setBounds (u.removeFromLeft (210).reduced (2, 3));
        alignBarDown.setBounds (u.removeFromLeft (76).reduced (2, 3));
        alignBeatDown.setBounds (u.removeFromLeft (82).reduced (2, 3));
        alignBeatUp.setBounds (u.removeFromLeft (82).reduced (2, 3));
        alignBarUp.setBounds (u.removeFromLeft (76).reduced (2, 3));
        saveButton.setBounds (u.removeFromRight (124).reduced (2, 3));
        dragFx.setBounds (u.removeFromRight (104).reduced (2, 3));
        dragClip.setBounds (u.removeFromRight (140).reduced (2, 3));
    }

    // Abajo: fila de 10 efectos + knobs del activo a la derecha.
    auto bottom = area.removeFromBottom (132);
    area.removeFromBottom (8);
    {
        auto knobsArea = bottom.removeFromRight (392);
        effectTitleLabel.setBounds (knobsArea.removeFromTop (24));
        const int knobWidth = knobsArea.getWidth() / 4;
        for (std::size_t i = 0; i < knobs.size(); ++i)
        {
            auto cell = knobsArea.removeFromLeft (knobWidth);
            knobLabels[i].setBounds (cell.removeFromBottom (20));
            knobs[i].setBounds (cell.reduced (4, 0));
        }
        bottom.removeFromRight (14);
        const int pillWidth = bottom.getWidth() / (int) effectPills.size();
        for (auto& pill : effectPills)
            pill.setBounds (bottom.removeFromLeft (pillWidth)
                                  .withTrimmedTop (24).reduced (1, 4));
    }

    // Toolbar fina sobre la onda: pincel/goma | snap y zoom.
    auto toolbar = area.removeFromBottom (36);
    area.removeFromBottom (6);
    {
        auto t = toolbar;
        brushButton.setBounds (t.removeFromLeft (104).reduced (2, 4));
        eraserButton.setBounds (t.removeFromLeft (104).reduced (2, 4));
        snapButton.setBounds (t.removeFromRight (118).reduced (2, 4));
        zoomFitButton.setBounds (t.removeFromRight (58).reduced (2, 4));
        zoomInButton.setBounds (t.removeFromRight (44).reduced (2, 4));
        zoomOutButton.setBounds (t.removeFromRight (44).reduced (2, 4));
    }

    // Centro: la onda, protagonista.
    waveform.setBounds (area);
}
