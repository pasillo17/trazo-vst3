// Prueba del motor DSP V13 sin JUCE: renderiza los 11 efectos sobre una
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
        r.params = { trazo::swellLengthParam (5), 0.55f, 0.375f,
                     trazo::swellVolumeParam (0.0), 0.0f }; // 2 compases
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
        r.params = { trazo::swellLengthParam (3), 0.55f, 0.375f,
                     trazo::swellVolumeParam (0.0), 0.0f }; // 1 compas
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

    // Los 11 juntos, como una sesion real cargada.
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
        if (trazo::kNumEffects != 11) ++failures;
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
        std::printf ("RENDER 11 zonas / 6 s: %.1f ms (len=%.2fs)\n",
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


    // ---- V8: delay desarrollado ----
    {
        auto makeEcho = [] (int division, float feedbackParam, int mode,
                            double lowHz, double highHz, float ducking,
                            float width)
        {
            trazo::Region r;
            r.effect = trazo::Effect::Delay;
            r.start = 0.5; r.end = 0.9; r.mix = 1.0f;
            r.params = { trazo::delayDivisionParam (division),
                         feedbackParam, trazo::delayModeParam (mode),
                         trazo::delayLowCutParam (lowHz),
                         trazo::delayHighCutParam (highHz),
                         ducking, width };
            return r;
        };
        // Fuente: rafaga corta en 0.5 s (ambos canales).
        auto burst = [&] (double freq, bool leftOnly)
        {
            trazo::StereoBuffer b;
            b.sampleRate = sr;
            b.ch[0].assign ((std::size_t) (sr * 8), 0.0f);
            b.ch[1].assign ((std::size_t) (sr * 8), 0.0f);
            for (std::size_t i = 0; i < (std::size_t) (sr * 0.02); ++i)
            {
                const double t = (double) i / sr;
                const double env = std::exp (-t * 180.0);
                const float v = (float) (0.8 * env
                    * std::sin (2.0 * trazo::kPi * freq * t));
                b.ch[0][(std::size_t) (sr * 0.5) + i] = v;
                if (! leftOnly)
                    b.ch[1][(std::size_t) (sr * 0.5) + i] = v;
            }
            return b;
        };
        // Cada division: la primera repeticion cae en su tiempo.
        {
            const auto srcB = burst (440.0, false);
            for (int d = 0; d < trazo::kDelayDivisionCount; ++d)
            {
                auto r = makeEcho (d, 0.25f, 1, 20.0, 18000.0, 0.0f, 0.85f);
                r.end = 0.56;
                const auto out = trazo::renderRegions (srcB, { r }, 120.0,
                                                       true);
                const double expected = 0.5
                    + trazo::delayDivisionBeats (d, 4) * 0.5; // 120 BPM
                std::size_t peakAt = 0;
                float peak = 0.0f;
                const std::size_t from = (std::size_t) ((expected - 0.04) * sr);
                const std::size_t to = std::min (out.ch[0].size(),
                    (std::size_t) ((expected + 0.04) * sr));
                for (std::size_t i = from; i < to; ++i)
                    if (std::abs (out.ch[0][i]) > peak)
                    { peak = std::abs (out.ch[0][i]); peakAt = i; }
                const double errMs = std::abs ((double) peakAt / sr
                                               - expected) * 1000.0;
                std::printf ("DELAY %-8s esperado %.0f ms pico %.1f ms "
                             "error %.1f ms\n",
                             trazo::delayDivisionName (d),
                             (expected - 0.5) * 1000.0,
                             ((double) peakAt / sr - 0.5) * 1000.0, errMs);
                if (peak < 0.02f || errMs > 25.0) ++failures;
            }
        }
        // Filtro en el loop: low-cut quita graves, high-cut oscurece.
        {
            const auto lowSrc = burst (60.0, false);
            auto open = makeEcho (7, 0.5f, 1, 20.0, 18000.0, 0.0f, 0.85f);
            auto cut = makeEcho (7, 0.5f, 1, 800.0, 18000.0, 0.0f, 0.85f);
            const auto outOpen = trazo::renderRegions (lowSrc, { open },
                                                       120.0, true);
            const auto outCut = trazo::renderRegions (lowSrc, { cut },
                                                      120.0, true);
            const double rmsOpen = rms (outOpen.ch[0],
                (std::size_t) (1.0 * sr), (std::size_t) (2.5 * sr));
            const double rmsCut = rms (outCut.ch[0],
                (std::size_t) (1.0 * sr), (std::size_t) (2.5 * sr));
            std::printf ("LOW-CUT 60Hz abierto rms=%.4f cortado=%.4f\n",
                         rmsOpen, rmsCut);
            if (! (rmsCut < rmsOpen * 0.45)) ++failures;

            const auto highSrc = burst (8000.0, false);
            auto bright = makeEcho (7, 0.5f, 1, 20.0, 18000.0, 0.0f, 0.85f);
            auto dark = makeEcho (7, 0.5f, 1, 20.0, 1000.0, 0.0f, 0.85f);
            const auto outBright = trazo::renderRegions (highSrc, { bright },
                                                         120.0, true);
            const auto outDark = trazo::renderRegions (highSrc, { dark },
                                                       120.0, true);
            const double rmsBright = rms (outBright.ch[0],
                (std::size_t) (1.0 * sr), (std::size_t) (2.5 * sr));
            const double rmsDark = rms (outDark.ch[0],
                (std::size_t) (1.0 * sr), (std::size_t) (2.5 * sr));
            std::printf ("HIGH-CUT 8kHz abierto rms=%.4f oscuro=%.4f\n",
                         rmsBright, rmsDark);
            if (! (rmsDark < rmsBright * 0.35)) ++failures;
        }
        // Feedback 90% + filtro abierto: no explota ni clippea.
        {
            auto r = makeEcho (7, 1.0f, 2, 20.0, 18000.0, 0.0f, 1.0f);
            r.start = 1.0; r.end = 2.0;
            const auto out = trazo::renderRegions (src, { r }, 120.0);
            const auto [peak, finite] = peakOf (out);
            const double late = rms (out.ch[0],
                (std::size_t) (7.0 * sr), out.ch[0].size());
            std::printf ("FEEDBACK 90%% peak=%.3f finite=%s cola=%.4f "
                         "len=%.2fs\n", peak, finite ? "si" : "NO",
                         late, out.duration());
            if (! finite || peak > 1.0f || late <= 0.0005 || late > 0.45) ++failures;
        }
        // Ping-pong: impulso en L, repeticiones alternan R, L.
        {
            const auto srcL = burst (440.0, true);
            auto r = makeEcho (7, 0.6f, 2, 20.0, 18000.0, 0.0f, 1.0f);
            r.end = 0.56;
            const auto out = trazo::renderRegions (srcL, { r }, 120.0, true);
            const double l1 = rms (out.ch[0], (std::size_t) (0.98 * sr),
                                   (std::size_t) (1.12 * sr));
            const double r1 = rms (out.ch[1], (std::size_t) (0.98 * sr),
                                   (std::size_t) (1.12 * sr));
            const double l2 = rms (out.ch[0], (std::size_t) (1.48 * sr),
                                   (std::size_t) (1.62 * sr));
            const double r2 = rms (out.ch[1], (std::size_t) (1.48 * sr),
                                   (std::size_t) (1.62 * sr));
            std::printf ("PING-PONG rep1 L=%.4f R=%.4f rep2 L=%.4f R=%.4f\n",
                         l1, r1, l2, r2);
            if (! (l1 > r1 * 1.5 && r2 > l2 * 1.5)) ++failures; // alterna L->R
        }
        // Cola larga: 1 compas con feedback alto no se corta.
        {
            auto r = makeEcho (11, 0.9f, 2, 100.0, 8000.0, 0.3f, 0.85f);
            r.start = 0.5; r.end = 1.0;
            const auto out = trazo::renderRegions (src, { r }, 120.0, true);
            std::printf ("COLA 1 compas len=%.2fs (fuente 6s)\n",
                         out.duration());
            if (out.duration() < 10.0) ++failures;
        }
        // Migracion estado viejo V7 -> V8 equivalente.
        {
            const auto delayOld = trazo::migrateLegacyEchoParams (
                trazo::Effect::Delay, { 0.1f, 0.5f, 0.8f });
            const auto throwOld = trazo::migrateLegacyEchoParams (
                trazo::Effect::Throw, { 0.9f, 0.0f, 0.5f });
            std::printf ("MIGRACION delay div=%s fb=%.0f%% modo=%s "
                         "throw div=%s fb=%.0f%% modo=%s\n",
                         trazo::delayDivisionName (
                             trazo::delayDivisionIndex (delayOld[0])),
                         trazo::delayFeedback (delayOld[1]) * 100.0f,
                         trazo::delayModeName (
                             trazo::delayModeIndex (delayOld[2])),
                         trazo::delayDivisionName (
                             trazo::delayDivisionIndex (throwOld[0])),
                         trazo::delayFeedback (throwOld[1]) * 100.0f,
                         trazo::delayModeName (
                             trazo::delayModeIndex (throwOld[2])));
            if (trazo::delayDivisionIndex (delayOld[0]) != 5) ++failures;
            if (std::abs (trazo::delayFeedback (delayOld[1]) - 0.47f) > 0.02f)
                ++failures;
            if (trazo::delayModeIndex (delayOld[2]) != 2) ++failures;
            if (trazo::delayDivisionIndex (throwOld[0]) != 8) ++failures;
            if (std::abs (trazo::delayFeedback (throwOld[1]) - 0.30f) > 0.02f)
                ++failures;
            if (std::abs (trazo::delayLowCutHz (delayOld[3]) - 300.0) > 15.0)
                ++failures;
        }
    }


    // ---- V8: swell con volumen, largo en compases y curva ----
    {
        auto makeSwell = [] (int length, double volumeDb, float mix,
                             float curve)
        {
            trazo::Region r;
            r.effect = trazo::Effect::Swell;
            r.start = 4.0; r.end = 4.8; r.mix = mix;
            r.params = { trazo::swellLengthParam (length), 0.55f, 0.375f,
                         trazo::swellVolumeParam (volumeDb), curve };
            return r;
        };
        auto swellRms = [&] (const trazo::Region& r)
        {
            const auto fx = trazo::renderRegions (src, { r }, 120.0, true);
            const std::size_t pad = (std::size_t) std::ceil (
                trazo::renderPreRollSeconds ({ r }, 120.0) * sr);
            const std::size_t attack = pad + (std::size_t) (4.0 * sr);
            const std::size_t gap = (std::size_t) (0.030 * sr);
            return rms (fx.ch[0], attack - gap - (std::size_t) (0.5 * sr),
                        attack - gap);
        };
        // Volumen +6 dB mide ~+6 dB; default V8 ~3 dB sobre el
        // equivalente V7 (volumen -3 dB).
        const double rms0 = swellRms (makeSwell (3, 0.0, 0.65f, 0.0f));
        const double rms6 = swellRms (makeSwell (3, 6.0, 0.65f, 0.0f));
        const double rmsOld = swellRms (makeSwell (3, -3.0, 0.65f, 0.0f));
        const double db6 = 20.0 * std::log10 (rms6 / rms0);
        const double dbDefault = 20.0 * std::log10 (rms0 / rmsOld);
        std::printf ("SWELL VOLUMEN +6dB mide %.1f dB, default V8 "
                     "+%.1f dB vs V7\n", db6, dbDefault);
        if (std::abs (db6 - 6.0) > 1.2) ++failures;
        if (std::abs (dbDefault - 3.0) > 1.0) ++failures;
        // Largo 2 compases a 120 BPM = 4 s, pico antes del gap.
        {
            const auto r = makeSwell (5, 0.0, 0.65f, 0.0f);
            const auto fx = trazo::renderRegions (src, { r }, 120.0, true);
            const std::size_t pad = (std::size_t) std::ceil (
                trazo::renderPreRollSeconds ({ r }, 120.0) * sr);
            const std::size_t attack = pad + (std::size_t) (4.0 * sr);
            const std::size_t gap = (std::size_t) (0.030 * sr);
            const std::size_t swellEnd = attack - gap;
            const std::size_t swellStart = swellEnd - (std::size_t) (4.0 * sr);
            const double early = rms (fx.ch[0], swellStart,
                                      swellStart + (std::size_t) (0.5 * sr));
            const double before = rms (fx.ch[0],
                swellStart > (std::size_t) (0.5 * sr)
                    ? swellStart - (std::size_t) (0.5 * sr) : 0,
                swellStart);
            std::size_t peakPos = swellStart;
            float peak = 0.0f;
            for (std::size_t i = swellStart; i < swellEnd; ++i)
                if (std::abs (fx.ch[0][i]) > peak)
                { peak = std::abs (fx.ch[0][i]); peakPos = i; }
            const double peakBeforeGapMs =
                (double) (swellEnd - peakPos) / sr * 1000.0;
            // Onset audible: primera ventana de 50 ms con energia
            // mayor al 2% del tramo final (la curva suave nace
            // casi en silencio, como debe).
            const double lateRms = rms (fx.ch[0],
                swellEnd - (std::size_t) (0.5 * sr), swellEnd);
            std::size_t onset = swellEnd;
            for (std::size_t i = swellStart; i < swellEnd;
                 i += (std::size_t) (0.05 * sr))
                if (rms (fx.ch[0], i,
                         i + (std::size_t) (0.05 * sr)) > lateRms * 0.005)
                { onset = i; break; }
            const double audibleSec = (double) (swellEnd - onset) / sr;
            std::printf ("SWELL 2 compases nominal=4.00s audible=%.2fs "
                         "rmsInicio=%.6f antes=%.6f pico %.0fms antes "
                         "del gap\n", audibleSec, early, before,
                         peakBeforeGapMs);
            // Colocado 4 s antes del ataque (energia presente desde
            // el inicio, silencio antes) y pico en el tramo final:
            // con las tomas mono-seguras V13 el pico de sample cae
            // en el ultimo ~6% y el RMS crece monotono hasta el gap
            // (criterio perceptual, no un sample suelto).
            const double prevRms = rms (fx.ch[0],
                swellEnd - (std::size_t) (1.0 * sr),
                swellEnd - (std::size_t) (0.5 * sr));
            if (early < 0.00002 || before > early
                || peakBeforeGapMs > 300.0
                || lateRms <= prevRms) ++failures;
        }
        // Volumen maximo + mix alto: sin clipping.
        {
            const auto r = makeSwell (3, 8.0, 1.0f, 1.0f); // max V13
            const auto out = trazo::renderRegions (src, { r }, 120.0);
            const auto [peak, finite] = peakOf (out);
            std::printf ("SWELL +8dB mix100 peak=%.3f finite=%s\n",
                         peak, finite ? "si" : "NO");
            if (! finite || peak > 1.0f) ++failures;
        }
        // Migracion swell viejo: 1 compas, volumen -3 dB equivalente.
        {
            const auto old = trazo::migrateLegacySwellParams (
                { 0.62f, 0.55f, 0.375f });
            std::printf ("MIGRACION swell largo=%s vol=%.0f dB curva=%s\n",
                         trazo::swellLengthName (
                             trazo::swellLengthIndex (old[0])),
                         trazo::swellVolumeDb (old[3]),
                         trazo::swellCurveName (
                             trazo::swellCurveIndex (old[4])));
            if (trazo::swellLengthIndex (old[0]) != 3) ++failures;
            if (std::abs (trazo::swellVolumeDb (old[3]) + 3.0) > 0.1)
                ++failures;
        }
    }


    // ---- V9: memoria de timeline tipo Melodyne ----
    {
        // 120 BPM, 4/4: compas = 2 s. Verso 9-16 (16-32 s) y
        // coro 33-40 (64-80 s): grabar el coro no olvida el verso.
        trazo::TimelineMemory mem;
        mem.init ((std::int64_t) (sr * 300), sr);
        mem.setOrigin (0, 0.0, 120.0);
        std::vector<float> verse ((std::size_t) (sr * 16), 0.5f);
        std::vector<float> chorus ((std::size_t) (sr * 16), -0.5f);
        mem.write ((std::int64_t) (sr * 16), verse.data(), verse.data(),
                   (int) verse.size(), 256);
        mem.endSegment (256);
        mem.write ((std::int64_t) (sr * 64), chorus.data(), chorus.data(),
                   (int) chorus.size(), 256);
        mem.endSegment (256);
        const auto label = trazo::memoryCoverageLabel (
            mem.intervals(), 0.0, 120.0, sr, 4);
        std::printf ("MEMORIA intervalos=%zu etiqueta=%s verso=%.2f "
                     "coro=%.2f hueco=%.2f\n",
                     mem.intervals().size(), label.c_str(),
                     mem.sample (0, (std::int64_t) (sr * 20)),
                     mem.sample (0, (std::int64_t) (sr * 70)),
                     mem.sample (0, (std::int64_t) (sr * 40)));
        if (mem.intervals().size() != 2) ++failures;
        if (label != "9-16 y 33-40") ++failures;
        if (std::abs (mem.sample (0, (std::int64_t) (sr * 20)) - 0.5f) > 0.01f)
            ++failures;
        if (std::abs (mem.sample (0, (std::int64_t) (sr * 70)) + 0.5f) > 0.01f)
            ++failures;
        if (mem.coveredAt ((std::int64_t) (sr * 40))) ++failures;

        // Punch-in: repasar 20-24 s con otro valor actualiza solo
        // el solape, con crossfade (sin escalon en los bordes).
        std::vector<float> punch ((std::size_t) (sr * 4), 0.9f);
        mem.write ((std::int64_t) (sr * 20), punch.data(), punch.data(),
                   (int) punch.size(), 256);
        mem.endSegment (256);
        float maxStep = 0.0f;
        for (std::int64_t i = (std::int64_t) (sr * 19.9);
             i < (std::int64_t) (sr * 24.1); ++i)
            maxStep = std::max (maxStep,
                std::abs (mem.sample (0, i + 1) - mem.sample (0, i)));
        std::printf ("PUNCH-IN centro=%.2f fuera=%.2f pasoMax=%.4f\n",
                     mem.sample (0, (std::int64_t) (sr * 22)),
                     mem.sample (0, (std::int64_t) (sr * 18)), maxStep);
        if (std::abs (mem.sample (0, (std::int64_t) (sr * 22)) - 0.9f) > 0.01f)
            ++failures;
        if (std::abs (mem.sample (0, (std::int64_t) (sr * 18)) - 0.5f) > 0.01f)
            ++failures;
        if (maxStep > 0.05f) ++failures; // crossfade: nada de click

        // Loop: repasar la misma seccion no borra ni duplica.
        const auto coveredBefore = mem.coveredSamples();
        mem.write ((std::int64_t) (sr * 64), chorus.data(), chorus.data(),
                   (int) chorus.size(), 256);
        mem.endSegment (256);
        if (mem.coveredSamples() != coveredBefore) ++failures;
        if (mem.intervals().size() != 2) ++failures;

        // Persistencia sparse: round-trip audio + cobertura.
        const auto blob = mem.encode (96u * 1024u * 1024u);
        const double mbPerMin = (double) blob.size()
            / ((double) mem.coveredSamples() / sr) * 60.0 / 1048576.0;
        trazo::TimelineMemory restored;
        const bool ok = restored.decode (blob.data(), blob.size(),
                                         (std::int64_t) (sr * 300));
        std::printf ("PERSISTENCIA blob=%zu bytes (%.1f MB/min sin "
                     "comprimir) roundtrip=%s cubierto=%lld/%lld\n",
                     blob.size(), mbPerMin, ok ? "si" : "NO",
                     (long long) restored.coveredSamples(),
                     (long long) mem.coveredSamples());
        if (! ok) ++failures;
        if (restored.coveredSamples() != mem.coveredSamples()) ++failures;
        if (std::abs (restored.sample (0, (std::int64_t) (sr * 22)) - 0.9f)
                > 0.001f)
            ++failures;
        if (restored.originPpq() != 0.0) ++failures;
        // Blob corrupto/enorme: rechazo sin crash.
        trazo::TimelineMemory bad;
        if (bad.decode (blob.data(), blob.size() / 2,
                        (std::int64_t) (sr * 300)))
            ++failures;
        if (! mem.encode (1024).empty()) ++failures; // tope respetado

        // Olvidar seccion: solo ese bloque.
        restored.forgetRange ((std::int64_t) (sr * 64),
                              (std::int64_t) (sr * 80));
        if (restored.intervals().size() != 1) ++failures;
        if (restored.coveredAt ((std::int64_t) (sr * 70))) ++failures;
        if (! restored.coveredAt ((std::int64_t) (sr * 20))) ++failures;

        // Rebase: capturar antes del origen corre todo.
        trazo::TimelineMemory early;
        early.init ((std::int64_t) (sr * 300), sr);
        early.setOrigin ((std::int64_t) (sr * 64), 128.0, 120.0);
        early.write ((std::int64_t) (sr * 64), chorus.data(),
                     chorus.data(), (int) chorus.size(), 256);
        early.endSegment (256);
        const int need = early.write ((std::int64_t) (sr * 16),
                                      verse.data(), verse.data(),
                                      (int) verse.size(), 256);
        if (need >= 0) ++failures;
        if (early.shiftRight (-(std::int64_t) need) <= 0) ++failures;
        early.write ((std::int64_t) (sr * 16), verse.data(),
                     verse.data(), (int) verse.size(), 256);
        early.endSegment (256);
        std::printf ("REBASE intervalos=%zu verso=%.2f coro=%.2f\n",
                     early.intervals().size(),
                     early.sample (0, (std::int64_t) (sr * 4)),
                     early.sample (0, (std::int64_t) (sr * 52)));
        if (early.intervals().size() != 2) ++failures;
        if (std::abs (early.sample (0, (std::int64_t) (sr * 52)) + 0.5f)
                > 0.01f)
            ++failures;
    }


    // ---- V11: DELAY 2, segunda capa independiente ----
    {
        // Rafaga en 0.5 s; DELAY 3/16 (eco a 0.875 s) y DELAY 2
        // 1/4 (eco a 1.0 s) pintados sobre la misma frase.
        trazo::StereoBuffer burstSrc;
        burstSrc.sampleRate = sr;
        burstSrc.ch[0].assign ((std::size_t) (sr * 8), 0.0f);
        burstSrc.ch[1].assign ((std::size_t) (sr * 8), 0.0f);
        for (std::size_t i = 0; i < (std::size_t) (sr * 0.02); ++i)
        {
            const double t = (double) i / sr;
            const float v = (float) (0.8 * std::exp (-t * 180.0)
                * std::sin (2.0 * trazo::kPi * 440.0 * t));
            burstSrc.ch[0][(std::size_t) (sr * 0.5) + i] = v;
            burstSrc.ch[1][(std::size_t) (sr * 0.5) + i] = v;
        }
        auto makeLayer = [] (trazo::Effect fx, int division,
                             float feedback, double lowHz, double highHz)
        {
            trazo::Region r;
            r.effect = fx; r.start = 0.5; r.end = 0.56; r.mix = 1.0f;
            r.params = { trazo::delayDivisionParam (division), feedback,
                         trazo::delayModeParam (1),
                         trazo::delayLowCutParam (lowHz),
                         trazo::delayHighCutParam (highHz), 0.0f, 0.85f };
            return r;
        };
        auto windowRms = [&] (const trazo::StereoBuffer& b, double centre)
        {
            return rms (b.ch[0], (std::size_t) ((centre - 0.03) * sr),
                        (std::size_t) ((centre + 0.03) * sr));
        };
        const auto delayOnly = trazo::renderRegions (burstSrc,
            { makeLayer (trazo::Effect::Delay, 5, 0.25f, 250.0, 5000.0) },
            120.0, true);
        const auto delay2Only = trazo::renderRegions (burstSrc,
            { makeLayer (trazo::Effect::Delay2, 7, 0.25f, 350.0, 2200.0) },
            120.0, true);
        const auto both = trazo::renderRegions (burstSrc,
            { makeLayer (trazo::Effect::Delay, 5, 0.25f, 250.0, 5000.0),
              makeLayer (trazo::Effect::Delay2, 7, 0.25f, 350.0, 2200.0) },
            120.0, true);
        std::printf ("DOBLE DELAY solo1@0.875=%.4f solo2@1.0=%.4f "
                     "ambos@0.875=%.4f ambos@1.0=%.4f\n",
                     windowRms (delayOnly, 0.875),
                     windowRms (delay2Only, 1.0),
                     windowRms (both, 0.875), windowRms (both, 1.0));
        // Cada capa cae en su tiempo y juntas suenan las dos.
        if (windowRms (delayOnly, 0.875) < 0.01) ++failures;
        if (windowRms (delay2Only, 1.0) < 0.01) ++failures;
        if (windowRms (both, 0.875) < windowRms (delayOnly, 0.875) * 0.7)
            ++failures;
        if (windowRms (both, 1.0) < windowRms (delay2Only, 1.0) * 0.7)
            ++failures;
        // Independencia: defaults distintos y preset doble capa.
        const auto d1 = trazo::defaultSettings (trazo::Effect::Delay);
        const auto d2 = trazo::defaultSettings (trazo::Effect::Delay2);
        std::printf ("DELAY defaults %s vs DELAY 2 %s\n",
                     trazo::delayDivisionName (
                         trazo::delayDivisionIndex (d1.params[0])),
                     trazo::delayDivisionName (
                         trazo::delayDivisionIndex (d2.params[0])));
        if (trazo::delayDivisionIndex (d1.params[0])
                == trazo::delayDivisionIndex (d2.params[0]))
            ++failures;
        bool doblePreset = false;
        for (const auto& preset : trazo::presets())
            if (preset.hasCompanion
                && preset.effect == trazo::Effect::Delay2
                && preset.companionEffect == trazo::Effect::Delay)
                doblePreset = true;
        if (! doblePreset) ++failures;
        // Compatibilidad: indice viejo 7 sigue siendo DELAY y el
        // nuevo 15 es DELAY 2; un estado sin DELAY 2 lo deja en
        // su default (el procesador inicializa por defaultSettings).
        if (trazo::legacyEffectFromIndex (7) != trazo::Effect::Delay)
            ++failures;
        if (trazo::legacyEffectFromIndex (15) != trazo::Effect::Delay2)
            ++failures;
        if (! trazo::isKeptEffect (trazo::Effect::Delay2)) ++failures;
        // Ambos con feedback 90%: sin clipping ni explosion.
        auto hot1 = makeLayer (trazo::Effect::Delay, 5, 1.0f, 20.0, 18000.0);
        auto hot2 = makeLayer (trazo::Effect::Delay2, 7, 1.0f, 20.0, 18000.0);
        hot1.start = 1.0; hot1.end = 2.0;
        hot2.start = 1.0; hot2.end = 2.0;
        const auto hot = trazo::renderRegions (src, { hot1, hot2 }, 120.0);
        const auto [peak, finite] = peakOf (hot);
        std::printf ("DOBLE FEEDBACK 90%% peak=%.3f finite=%s len=%.2fs\n",
                     peak, finite ? "si" : "NO", hot.duration());
        if (! finite || peak > 1.0f) ++failures;
    }


    // ---- V12: geometria/envolvente visual del SWELL ----
    {
        trazo::Region r;
        r.effect = trazo::Effect::Swell;
        r.start = 6.0; r.end = 6.8; r.mix = 0.65f;
        r.params = { trazo::swellLengthParam (3), 0.55f, 0.375f,
                     trazo::swellVolumeParam (0.0), 0.0f }; // 1 compas
        const auto v = trazo::swellVisual (r, 120.0, 4);
        std::printf ("SWELL VISUAL inicio=%.3f pico=%.3f ataque=%.3f "
                     "largo=%.3fs gap=%.0fms\n",
                     v.start, v.peak, v.attack, v.lengthSec,
                     v.gapSec * 1000.0);
        // 1 compas a 120 BPM = 2 s; gap 30 ms antes del ataque.
        if (std::abs (v.lengthSec - 2.0) > 0.001) ++failures;
        if (std::abs (v.attack - 6.0) > 0.001) ++failures;
        if (std::abs (v.peak - 5.970) > 0.002) ++failures;
        if (std::abs (v.start - 3.970) > 0.002) ++failures;
        // 2 compases a 90 BPM = 5.333 s; sin aire si ataca temprano.
        r.params[0] = trazo::swellLengthParam (5);
        r.start = 4.0;
        const auto v2 = trazo::swellVisual (r, 90.0, 4);
        if (std::abs (v2.lengthSec - 5.3333) > 0.001) ++failures;
        if (v2.start >= 0.0) ++failures; // falta aire: inicio negativo
        // Envolvente: nace en 0, pico en 1, dramatica aguanta mas
        // que la suave y la lineal es la diagonal.
        const float suaveMid = trazo::swellEnvelopeAt (0.5, 0, 2.0);
        const float linealMid = trazo::swellEnvelopeAt (0.5, 1, 2.0);
        const float dramaMid = trazo::swellEnvelopeAt (0.5, 2, 2.0);
        std::printf ("SWELL CURVA mitad suave=%.3f lineal=%.3f "
                     "dramatica=%.3f\n", suaveMid, linealMid, dramaMid);
        if (trazo::swellEnvelopeAt (0.0, 0, 2.0) != 0.0f) ++failures;
        if (std::abs (trazo::swellEnvelopeAt (1.0, 2, 2.0) - 1.0f) > 0.001f)
            ++failures;
        if (std::abs (linealMid - 0.5f) > 0.001f) ++failures;
        if (! (dramaMid < suaveMid && suaveMid < linealMid)) ++failures;
        float prev = -1.0f;
        for (int k = 0; k <= 20; ++k)
        {
            const float e = trazo::swellEnvelopeAt (k / 20.0, 0, 4.0);
            if (e < prev) ++failures; // monotona creciente
            prev = e;
        }
    }


    // ---- V13: calibracion de niveles + mono + flujo DSP ----
    {
        auto zoneDeltaDb = [&] (trazo::Effect fx, float mixOverride)
        {
            const auto st = trazo::defaultSettings (fx);
            trazo::Region r;
            r.effect = fx; r.start = 2.0; r.end = 3.0;
            r.mix = mixOverride >= 0.0f ? mixOverride : st.mix;
            r.params = st.params;
            const auto out = trazo::renderRegions (src, { r }, 120.0);
            const double dry = rms (src.ch[0], (std::size_t) (2.0 * sr),
                                    (std::size_t) (2.8 * sr));
            const double wet = rms (out.ch[0], (std::size_t) (2.0 * sr),
                                    (std::size_t) (2.8 * sr));
            return 20.0 * std::log10 (wet / dry);
        };
        // Defaults nuevos y gestos parejos (sin salto de nivel).
        const double tapeDb = zoneDeltaDb (trazo::Effect::Tape, -1.0f);
        const double stutterDb = zoneDeltaDb (trazo::Effect::Stutter, -1.0f);
        const double reverseDb = zoneDeltaDb (trazo::Effect::Reverse, -1.0f);
        std::printf ("V13 NIVELES tape=%+.2f stutter=%+.2f reverse=%+.2f dB\n",
                     tapeDb, stutterDb, reverseDb);
        if (std::abs (tapeDb) > 2.0) ++failures;
        if (std::abs (stutterDb) > 2.0) ++failures;
        if (std::abs (reverseDb) > 3.5) ++failures;
        if (std::abs (trazo::defaultSettings (trazo::Effect::Phone).mix
                      - 0.70f) > 0.001f) ++failures;
        if (std::abs (trazo::defaultSettings (trazo::Effect::Octave).mix
                      - 0.35f) > 0.001f) ++failures;
        // PHONE: el pico ya no se triplica.
        {
            const auto st = trazo::defaultSettings (trazo::Effect::Phone);
            trazo::Region r;
            r.effect = trazo::Effect::Phone; r.start = 2.0; r.end = 3.0;
            r.mix = st.mix; r.params = st.params;
            const auto out = trazo::renderRegions (src, { r }, 120.0);
            float dryPeak = 0.0f, wetPeak = 0.0f;
            for (std::size_t i = (std::size_t) (2.0 * sr);
                 i < (std::size_t) (3.0 * sr); ++i)
            {
                dryPeak = std::max (dryPeak, std::abs (src.ch[0][i]));
                wetPeak = std::max (wetPeak, std::abs (out.ch[0][i]));
            }
            std::printf ("V13 PHONE pico dry=%.3f wet=%.3f ratio=%.2f\n",
                         dryPeak, wetPeak, wetPeak / dryPeak);
            if (wetPeak > dryPeak * 1.6f) ++failures;
        }
        // OCTAVA mix maximo: wet bajo el dry, no encima.
        {
            const auto st = trazo::defaultSettings (trazo::Effect::Octave);
            trazo::Region r;
            r.effect = trazo::Effect::Octave; r.start = 2.0; r.end = 3.0;
            r.mix = 1.0f; r.params = st.params;
            const auto fx = trazo::renderRegions (src, { r }, 120.0, true);
            const double dry = rms (src.ch[0], (std::size_t) (2.0 * sr),
                                    (std::size_t) (2.8 * sr));
            const double wet = rms (fx.ch[0], (std::size_t) (2.0 * sr),
                                    (std::size_t) (2.8 * sr));
            const double db = 20.0 * std::log10 (wet / dry);
            std::printf ("V13 OCTAVA mix100 wet/dry=%+.2f dB\n", db);
            if (db > -1.0 || db < -5.5) ++failures;
        }
        // Mono: swell y reverb ya no desaparecen (perdida <= 3 dB).
        for (auto fx : { trazo::Effect::Swell, trazo::Effect::Reverb })
        {
            const auto st = trazo::defaultSettings (fx);
            trazo::Region r;
            r.effect = fx; r.start = 2.0; r.end = 3.0;
            r.mix = st.mix; r.params = st.params;
            const auto out = trazo::renderRegions (src, { r }, 120.0, true);
            const double pad = trazo::renderPreRollSeconds ({ r }, 120.0);
            const double a = fx == trazo::Effect::Swell ? pad + 0.2 : pad + 2.0;
            const double b = fx == trazo::Effect::Swell ? pad + 2.0 : pad + 3.8;
            double sumL = 0.0, sumR = 0.0, sumM = 0.0;
            const std::size_t from = (std::size_t) (a * sr);
            const std::size_t to = std::min (out.length(),
                                             (std::size_t) (b * sr));
            for (std::size_t i = from; i < to; ++i)
            {
                sumL += (double) out.ch[0][i] * out.ch[0][i];
                sumR += (double) out.ch[1][i] * out.ch[1][i];
                const double m = 0.5 * (out.ch[0][i] + out.ch[1][i]);
                sumM += m * m;
            }
            const double n = (double) std::max<std::size_t> (1, to - from);
            const double stereo = std::sqrt (0.5 * (sumL + sumR) / n);
            const double mono = std::sqrt (sumM / n);
            const double loss = 20.0 * std::log10 (mono / stereo);
            std::printf ("V13 MONO %-8s perdida=%+.2f dB\n",
                         trazo::effectName (fx), loss);
            if (loss < -3.0) ++failures;
        }
        // Feedback escalado por BPM: -15% a 60, igual desde 120.
        const float fb60 = trazo::delayFeedbackForBpm (1.0f, 60.0);
        const float fb90 = trazo::delayFeedbackForBpm (1.0f, 90.0);
        const float fb120 = trazo::delayFeedbackForBpm (1.0f, 120.0);
        const float fb160 = trazo::delayFeedbackForBpm (1.0f, 160.0);
        std::printf ("V13 FEEDBACK 60=%.3f 90=%.3f 120=%.3f 160=%.3f\n",
                     fb60, fb90, fb120, fb160);
        if (std::abs (fb60 - 0.90f * 0.85f) > 0.001f) ++failures;
        if (! (fb60 < fb90 && fb90 < fb120)) ++failures;
        if (std::abs (fb120 - 0.90f) > 0.001f) ++failures;
        if (std::abs (fb160 - 0.90f) > 0.001f) ++failures;
        // Volumen swell -12/+8 y migracion del rango viejo.
        if (std::abs (trazo::swellVolumeDb (1.0f) - 8.0) > 0.01) ++failures;
        if (std::abs (trazo::swellVolumeDb (0.0f) + 12.0) > 0.01) ++failures;
        const double migMax = trazo::swellVolumeDb (
            trazo::migrateSwellVolumeParamV12 (1.0f));   // +12 viejo
        const double migZero = trazo::swellVolumeDb (
            trazo::migrateSwellVolumeParamV12 (0.5f));   // 0 dB viejo
        const double migMin = trazo::swellVolumeDb (
            trazo::migrateSwellVolumeParamV12 (0.0f));   // -12 viejo
        std::printf ("V13 SWELL VOL migracion +12->%.1f 0->%.1f -12->%.1f dB\n",
                     migMax, migZero, migMin);
        if (std::abs (migMax - 8.0) > 0.05) ++failures;
        if (std::abs (migZero) > 0.05) ++failures;
        if (std::abs (migMin + 12.0) > 0.05) ++failures;
        // Presets nuevos de transicion.
        bool hasTape = false, hasReverse = false;
        for (const auto& preset : trazo::presets())
        {
            if (std::string (preset.name) == "Frenada de coro"
                && preset.effect == trazo::Effect::Tape) hasTape = true;
            if (std::string (preset.name) == "Entrada al reves"
                && preset.effect == trazo::Effect::Reverse) hasReverse = true;
        }
        std::printf ("V13 PRESETS tape=%s reverse=%s total=%zu\n",
                     hasTape ? "si" : "NO", hasReverse ? "si" : "NO",
                     trazo::presets().size());
        if (! hasTape || ! hasReverse) ++failures;
    }

    std::printf (failures ? "FALLAS: %d\n" : "TODOS LOS EFECTOS OK\n", failures);
    return failures ? 1 : 0;
}
