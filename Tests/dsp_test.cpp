// Prueba del motor DSP V6 sin JUCE: renderiza los 10 efectos sobre una
// voz sintetica y verifica niveles, ausencia de clipping, valores
// validos, que cada efecto realmente cambia el audio, colas, swell
// prolijo V4 (crecimiento, pico antes del gap, HPF), delta exacto,
// export solo-FX y la goma (eraseRange).
// Compilar: g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test

#include "TrazoDSP.h"
#include <cstdio>
#include <chrono>

int main()
{
    const double sr = 44100.0;
    trazo::StereoBuffer src;
    src.sampleRate = sr;
    const std::size_t len = (std::size_t) (sr * 6);
    src.ch[0].resize (len);
    src.ch[1].resize (len);
    for (std::size_t i = 0; i < len; ++i)
    {
        const double t = (double) i / sr;
        // Frases de 0.8 s con silencio de 0.2 s, como una voz cantada.
        const double env = std::fmod (t, 1.0) < 0.8 ? 1.0 : 0.0;
        const double vib = 1.0 + 0.006 * std::sin (2.0 * trazo::kPi * 5.0 * t);
        double v = 0.0;
        for (int h = 1; h <= 8; ++h)
            v += std::sin (2.0 * trazo::kPi * 196.0 * vib * h * t) / h
                 * std::exp (-h * 0.28);
        src.ch[0][i] = (float) (v * 0.38 * env);
        src.ch[1][i] = (float) (v * 0.36 * env);
    }

    auto rms = [] (const std::vector<float>& a, std::size_t from, std::size_t to)
    {
        double sum = 0.0;
        to = std::min (to, a.size());
        if (from >= to) return 0.0;
        for (std::size_t i = from; i < to; ++i) sum += (double) a[i] * a[i];
        return std::sqrt (sum / (double) (to - from));
    };
    auto peakOf = [] (const trazo::StereoBuffer& b)
    {
        float peak = 0.0f;
        bool finite = true;
        for (const auto& c : b.ch)
            for (float v : c)
            {
                peak = std::max (peak, std::abs (v));
                finite = finite && std::isfinite (v);
            }
        return std::pair<float, bool> { peak, finite };
    };

    int failures = 0;

    // Cada efecto solo, con su ajuste por defecto, zona 2.0-3.0 s.
    for (int i = 0; i < trazo::kNumEffects; ++i)
    {
        const auto fx = trazo::effectFromIndex (i);
        const auto settings = trazo::defaultSettings (fx);
        trazo::Region r;
        r.effect = fx; r.start = 2.0; r.end = 3.0;
        r.mix = std::max (settings.mix, 0.8f);
        r.params = settings.params;
        const auto out = trazo::renderRegions (src, { r }, 120.0);
        const auto [peak, finite] = peakOf (out);

        // Diferencia contra el dry dentro de la zona (+ pre-roll).
        // El SWELL vive ANTES de la zona: ahi se mide su diferencia.
        const std::size_t pad = (std::size_t) (trazo::renderPreRollSeconds ({ r }, 120.0) * sr);
        const std::size_t diffStart = fx == trazo::Effect::Swell
            ? pad + (std::size_t) (1.2 * sr)
            : pad + (std::size_t) (2.0 * sr);
        const std::size_t dryStart = fx == trazo::Effect::Swell
            ? (std::size_t) (1.2 * sr) : (std::size_t) (2.0 * sr);
        double diffSum = 0.0;
        std::size_t diffCount = 0;
        for (std::size_t k = 0; k < (std::size_t) (0.8 * sr); ++k)
        {
            const float d = out.ch[0][diffStart + k] - src.ch[0][dryStart + k];
            diffSum += (double) d * d;
            ++diffCount;
        }
        const double diffRms = std::sqrt (diffSum / (double) diffCount);
        const double zoneRms = rms (out.ch[0], pad + (std::size_t) (2.0 * sr),
                                    pad + (std::size_t) (3.0 * sr));
        std::printf ("%-8s len=%.2fs peak=%.3f zonaRMS=%.4f diffRMS=%.4f finite=%s\n",
                     trazo::effectName (fx), out.duration(), peak, zoneRms,
                     diffRms, finite ? "si" : "NO");
        if (! finite || peak > 1.0f || zoneRms < 0.008 || diffRms < 0.004)
            ++failures;
    }

    // Colas: reverb y delay siguen sonando despues de la zona.
    for (auto fx : { trazo::Effect::Reverb, trazo::Effect::Delay, trazo::Effect::Throw })
    {
        trazo::Region r;
        r.effect = fx; r.start = 2.0; r.end = 2.6; r.mix = 0.9f;
        r.params = trazo::defaultSettings (fx).params;
        const auto out = trazo::renderRegions (src, { r }, 120.0);
        // El dry tiene silencio entre 2.8 y 3.0; ahi solo puede haber cola.
        const double tailRms = rms (out.ch[0], (std::size_t) (2.85 * sr),
                                    (std::size_t) (3.0 * sr));
        std::printf ("COLA %-8s rms=%.4f\n", trazo::effectName (fx), tailRms);
        if (tailRms < 0.002) ++failures;
    }

    // Swell: energia ANTES de la palabra (pre-roll incluido).
    {
        trazo::Region r;
        r.effect = trazo::Effect::Swell; r.start = 0.2; r.end = 1.0; r.mix = 0.9f;
        r.params = { 0.9f, 0.55f, 0.375f }; // 2 compases a 120 BPM = 4 s, gap 30 ms
        const double pre = trazo::renderPreRollSeconds ({ r }, 120.0);
        const auto out = trazo::renderRegions (src, { r }, 120.0);
        const std::size_t pad = (std::size_t) (pre * sr);
        const double swellRms = rms (out.ch[0], pad - (std::size_t) (0.4 * sr), pad);
        std::printf ("SWELL preRoll=%.2fs rmsAntes=%.4f\n", pre, swellRms);
        if (pre < 3.0 || swellRms < 0.002) ++failures;
    }

    // SWELL V4 prolijo: crece hacia el ataque, pico justo antes del
    // gap, silencio en el gap, sin graves embarrados y nivel bajo la
    // palabra seca. Voz con palabra en 2.0 s, swell de 1 compas (2 s).
    {
        trazo::Region r;
        r.effect = trazo::Effect::Swell; r.start = 2.0; r.end = 2.8;
        r.mix = 0.5f;
        r.params = { 0.62f, 0.55f, 0.375f }; // 1 compas, gap 30 ms
        const auto fx = trazo::renderRegions (src, { r }, 120.0, true);
        const std::size_t pad = (std::size_t) std::ceil (
            trazo::renderPreRollSeconds ({ r }, 120.0) * sr);
        const std::size_t attack = pad + (std::size_t) (2.0 * sr);
        const std::size_t gapLen = (std::size_t) (0.030 * sr);
        const std::size_t swellEnd = attack - gapLen;
        const std::size_t swellStart = swellEnd > (std::size_t) (2.0 * sr)
            ? swellEnd - (std::size_t) (2.0 * sr) : 0;
        const double firstQuarter = rms (fx.ch[0], swellStart,
                                         swellStart + (std::size_t) (0.5 * sr));
        const double lastQuarter = rms (fx.ch[0], swellEnd - (std::size_t) (0.5 * sr),
                                        swellEnd);
        // Pico dentro de los ultimos 60 ms antes del gap.
        std::size_t peakPos = swellStart;
        float swellPeak = 0.0f;
        for (std::size_t i = swellStart; i < swellEnd; ++i)
            if (std::abs (fx.ch[0][i]) > swellPeak)
            {
                swellPeak = std::abs (fx.ch[0][i]);
                peakPos = i;
            }
        const double peakBeforeGapMs = (double) (swellEnd - peakPos) / sr * 1000.0;
        const double gapRms = rms (fx.ch[0], swellEnd, attack);
        // Palabra seca: pico en la zona.
        float wordPeak = 0.0f;
        for (std::size_t i = (std::size_t) (2.0 * sr);
             i < (std::size_t) (2.8 * sr); ++i)
            wordPeak = std::max (wordPeak, std::abs (src.ch[0][i]));
        // HPF: energia bajo 150 Hz del swell (promedio movil largo).
        double lowSum = 0.0, totalSum = 0.0;
        const std::size_t win = (std::size_t) (sr / 150.0);
        double moving = 0.0;
        for (std::size_t i = swellStart; i < swellEnd; ++i)
        {
            moving += fx.ch[0][i];
            if (i >= swellStart + win)
                moving -= fx.ch[0][i - win];
            const double low = moving / (double) win;
            lowSum += low * low;
            totalSum += (double) fx.ch[0][i] * fx.ch[0][i];
        }
        const double lowRatio = totalSum > 0.0 ? lowSum / totalSum : 0.0;
        std::printf ("SWELL-V4 crece %.4f->%.4f pico %.0fms antes del gap "
                     "gapRMS=%.5f picoSwell=%.3f picoPalabra=%.3f graves=%.3f\n",
                     firstQuarter, lastQuarter, peakBeforeGapMs, gapRms,
                     swellPeak, wordPeak, lowRatio);
        if (lastQuarter < firstQuarter * 2.5) ++failures;      // crece claro
        if (peakBeforeGapMs > 60.0) ++failures;                 // pico al final
        if (gapRms > 0.002) ++failures;                         // gap limpio
        if (swellPeak > wordPeak * 0.62f) ++failures;           // bajo la palabra
        if (swellPeak < wordPeak * 0.12f) ++failures;           // pero audible
        if (lowRatio > 0.10) ++failures;                        // HPF efectivo
    }

    // DELTA exacto: fxOnly == render - dry alineado, sample a sample
    // (salvo el limitador, que aca no deberia actuar).
    {
        std::vector<trazo::Region> regions;
        trazo::Region a; a.effect = trazo::Effect::Swell;
        a.start = 2.0; a.end = 2.8; a.mix = 0.65f;
        a.params = trazo::defaultSettings (a.effect).params;
        trazo::Region b; b.effect = trazo::Effect::Throw;
        b.start = 3.0; b.end = 3.6; b.mix = 0.7f;
        b.params = trazo::defaultSettings (b.effect).params;
        regions = { a, b };
        const auto full = trazo::renderRegions (src, regions, 120.0, false);
        const auto delta = trazo::renderRegions (src, regions, 120.0, true);
        const std::size_t pad = (std::size_t) std::ceil (
            trazo::renderPreRollSeconds (regions, 120.0) * sr);
        double maxErr = 0.0;
        for (std::size_t i = 0; i < full.length(); ++i)
        {
            const float dry = (i >= pad && i - pad < src.length())
                                  ? src.ch[0][i - pad] : 0.0f;
            maxErr = std::max (maxErr,
                (double) std::abs (delta.ch[0][i] - (full.ch[0][i] - dry)));
        }
        std::printf ("DELTA error max=%.6f\n", maxErr);
        if (maxErr > 0.02) ++failures;
    }

    // Export solo FX: silencio donde no hay efecto ni cola.
    {
        trazo::Region r;
        r.effect = trazo::Effect::Delay; r.start = 2.0; r.end = 2.5; r.mix = 0.8f;
        r.params = trazo::defaultSettings (r.effect).params;
        const auto fxOnly = trazo::renderRegions (src, { r }, 120.0, true);
        const double beforeRms = rms (fxOnly.ch[0], 0, (std::size_t) (1.5 * sr));
        const double fxRms = rms (fxOnly.ch[0], (std::size_t) (2.0 * sr),
                                  (std::size_t) (3.5 * sr));
        std::printf ("SOLO-FX antes=%.5f fx=%.4f\n", beforeRms, fxRms);
        if (beforeRms > 0.0005 || fxRms < 0.004) ++failures;
    }

    // Goma: partir, recortar y borrar sin tocar el resto.
    {
        std::vector<trazo::Region> regions;
        trazo::Region a; a.effect = trazo::Effect::Reverb; a.start = 1.0; a.end = 3.0;
        trazo::Region b; b.effect = trazo::Effect::Delay;  b.start = 4.0; b.end = 5.0;
        regions = { a, b };
        auto cut = trazo::eraseRange (regions, 1.8, 2.2); // parte la primera
        std::printf ("GOMA partir: %zu zonas (esperado 3)\n", cut.size());
        if (cut.size() != 3) ++failures;
        auto trimmed = trazo::eraseRange (regions, 2.5, 4.5); // recorta ambas
        std::printf ("GOMA recortar: %zu zonas (esperado 2) [%.2f-%.2f][%.2f-%.2f]\n",
                     trimmed.size(),
                     trimmed.size() > 0 ? trimmed[0].start : -1,
                     trimmed.size() > 0 ? trimmed[0].end : -1,
                     trimmed.size() > 1 ? trimmed[1].start : -1,
                     trimmed.size() > 1 ? trimmed[1].end : -1);
        if (trimmed.size() != 2 || std::abs (trimmed[0].end - 2.5) > 0.001
            || std::abs (trimmed[1].start - 4.5) > 0.001)
            ++failures;
        auto gone = trazo::eraseRange (regions, 0.0, 6.0);
        if (! gone.empty()) ++failures;
    }

    // Los 10 juntos, como una sesion real cargada.
    {
        std::vector<trazo::Region> regions;
        for (int i = 0; i < trazo::kNumEffects; ++i)
        {
            trazo::Region r;
            r.effect = trazo::effectFromIndex (i);
            r.start = 0.3 + i * 0.38;
            r.end = 0.62 + i * 0.38;
            const auto s = trazo::defaultSettings (r.effect);
            r.mix = s.mix;
            r.params = s.params;
            regions.push_back (r);
        }
        const auto out = trazo::renderRegions (src, regions, 120.0);
        const auto [peak, finite] = peakOf (out);
        std::printf ("TODOS    len=%.2fs peak=%.3f finite=%s\n",
                     out.duration(), peak, finite ? "si" : "NO");
        if (! finite || peak > 1.0f) ++failures;
    }

    // Compatibilidad V5: un efecto legacy removido no rompe el render.
    {
        trazo::Region r;
        r.effect = trazo::Effect::Crush; r.start = 2.0; r.end = 3.0;
        const auto out = trazo::renderRegions (src, { r }, 120.0);
        const auto [peak, finite] = peakOf (out);
        std::printf ("LEGACY crush no-op peak=%.3f finite=%s\n", peak,
                     finite ? "si" : "NO");
        if (! finite || peak > 1.0f) ++failures;
        if (trazo::kNumEffects != 10) ++failures;
    }

    // Tiempo de render de una sesion cargada (referencia de velocidad).
    {
        std::vector<trazo::Region> regions;
        for (int i = 0; i < trazo::kNumEffects; ++i)
        {
            trazo::Region r;
            r.effect = trazo::effectFromIndex (i);
            r.start = 0.3 + i * 0.5; r.end = 0.7 + i * 0.5;
            const auto st = trazo::defaultSettings (r.effect);
            r.mix = st.mix; r.params = st.params;
            regions.push_back (r);
        }
        const auto t0 = std::chrono::steady_clock::now();
        const auto out = trazo::renderRegions (src, regions, 120.0);
        const double ms = std::chrono::duration<double, std::milli> (
            std::chrono::steady_clock::now() - t0).count();
        std::printf ("RENDER 10 zonas / 6 s: %.1f ms (len=%.2fs)\n",
                     ms, out.duration());
    }

    // Bloques de 4 compases (V6): 1-4, 5-8, 9-12, 13-16, 17-20 con
    // tonos alternados, y compas desde PPQ.
    {
        struct Case { int bar, index, first, last; bool alt; const char* label; };
        const Case cases[] = {
            { 1, 0, 1, 4, false, "1-4" },   { 4, 0, 1, 4, false, "1-4" },
            { 5, 1, 5, 8, true, "5-8" },    { 9, 2, 9, 12, false, "9-12" },
            { 12, 2, 9, 12, false, "9-12" },{ 13, 3, 13, 16, true, "13-16" },
            { 16, 3, 13, 16, true, "13-16" },{ 17, 4, 17, 20, false, "17-20" },
        };
        for (const auto& c : cases)
        {
            const auto block = trazo::barBlockForBar (c.bar);
            const auto label = trazo::barBlockLabel (c.bar);
            std::printf ("BLOQUE compas %d -> %s (idx %d, alt %s)\n",
                         c.bar, label.c_str(), block.index,
                         block.alternate ? "si" : "no");
            if (block.index != c.index || block.firstBar != c.first
                || block.lastBar != c.last || block.alternate != c.alt
                || label != c.label)
                ++failures;
        }
        // PPQ: en 4/4 el compas 9 arranca en PPQ 32 y el 13 en 48.
        if (trazo::barForPpq (0.0, 4) != 1) ++failures;
        if (trazo::barForPpq (31.9, 4) != 8) ++failures;
        if (trazo::barForPpq (32.0, 4) != 9) ++failures;
        if (trazo::barForPpq (47.99, 4) != 12) ++failures;
        if (trazo::barForPpq (48.0, 4) != 13) ++failures;
        if (trazo::barForPpq (12.0, 3) != 5) ++failures; // 3/4
    }

    std::printf (failures ? "FALLAS: %d\n" : "TODOS LOS EFECTOS OK\n", failures);
    return failures ? 1 : 0;
}
