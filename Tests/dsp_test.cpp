// Prueba del motor DSP V16 sin JUCE: renderiza los 12 efectos sobre una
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

    // Los 12 juntos, como una sesion real cargada.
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
        if (trazo::kNumEffects != 12) ++failures;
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
        std::printf ("RENDER 12 zonas / 6 s: %.1f ms (len=%.2fs)\n",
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


    // ---- V14: SCRATCH varispeed pintable ----
    {
        const double cycle = trazo::scratchDivisionBeats (3) * 0.5; // 1/8 a 120
        auto paramsFor = [] (int pattern, float depth, float push,
                             float pull, float corte, float vinilo)
        {
            std::array<float, trazo::kMaxEffectParams> pr {};
            pr[0] = trazo::scratchDivisionParam (3);
            pr[1] = trazo::scratchPatternParam (pattern);
            pr[2] = depth; pr[3] = push; pr[4] = pull;
            pr[5] = corte; pr[6] = vinilo;
            return pr;
        };
        // Direccion: BABY empuja (velocidad > 1) y vuelve
        // (velocidad negativa) dentro del mismo ciclo.
        const auto baby = paramsFor (0, 0.45f, 0.5f, 0.5f, 0.55f, 0.0f);
        double velMax = -1e9, velMin = 1e9;
        for (int k = 0; k < 200; ++k)
        {
            const auto pt = trazo::scratchPointAt (
                cycle * k / 200.0, cycle, baby);
            velMax = std::max (velMax, pt.velocity);
            velMin = std::min (velMin, pt.velocity);
            if (std::abs (pt.gate - 1.0f) > 0.001f) ++failures;
        }
        std::printf ("V14 SCRATCH baby velMax=%.2f velMin=%.2f\n",
                     velMax, velMin);
        if (velMax < 1.8 || velMin > -0.3) ++failures;
        // Asimetria push/pull: empuje fuerte acorta el golpe.
        const auto pushy = paramsFor (0, 0.45f, 1.0f, 0.0f, 0.55f, 0.0f);
        const auto pully = paramsFor (0, 0.45f, 0.0f, 1.0f, 0.55f, 0.0f);
        double pushVel = -1e9, pullVel = 1e9;
        for (int k = 0; k < 400; ++k)
        {
            pushVel = std::max (pushVel, trazo::scratchPointAt (
                cycle * k / 400.0, cycle, pushy).velocity);
            pullVel = std::min (pullVel, trazo::scratchPointAt (
                cycle * k / 400.0, cycle, pully).velocity);
        }
        std::printf ("V14 SCRATCH asimetria pushVel=%.2f pullVel=%.2f\n",
                     pushVel, pullVel);
        if (pushVel < velMax + 0.3 || pullVel > velMin - 0.3) ++failures;
        // CHIRP corta al volver; TRANSFORMER corta ritmico.
        const auto chirp = paramsFor (1, 0.5f, 0.5f, 0.5f, 1.0f, 0.0f);
        const float chirpPush = trazo::scratchPointAt (
            cycle * 0.25, cycle, chirp).gate;
        const float chirpPull = trazo::scratchPointAt (
            cycle * 0.85, cycle, chirp).gate;
        const auto transf = paramsFor (2, 0.5f, 0.5f, 0.5f, 1.0f, 0.0f);
        float transfMin = 1.0f, transfMax = 0.0f;
        int scribbleSignChanges = 0;
        double prevVel = 0.0;
        const auto scribble = paramsFor (3, 0.5f, 0.5f, 0.5f, 0.5f, 0.0f);
        for (int k = 0; k < 400; ++k)
        {
            const float g = trazo::scratchPointAt (
                cycle * k / 400.0, cycle, transf).gate;
            transfMin = std::min (transfMin, g);
            transfMax = std::max (transfMax, g);
            const double v = trazo::scratchPointAt (
                cycle * k / 400.0, cycle, scribble).velocity - 1.0;
            if (k > 0 && ((v > 0.0) != (prevVel > 0.0)))
                ++scribbleSignChanges;
            prevVel = v;
        }
        std::printf ("V14 SCRATCH chirp push=%.2f pull=%.2f "
                     "transformer min=%.2f max=%.2f scribble giros=%d\n",
                     chirpPush, chirpPull, transfMin, transfMax,
                     scribbleSignChanges);
        if (chirpPush < 0.9f || chirpPull > 0.1f) ++failures;
        if (transfMin > 0.1f || transfMax < 0.9f) ++failures;
        if (scribbleSignChanges < 5) ++failures; // 3 vaivenes = 6 giros
        // Render: nivel parejo, sin clicks, mono-seguro, sin clip
        // ni con depth/mix/vinilo al maximo.
        for (int pattern = 0; pattern < 4; ++pattern)
        {
            trazo::Region r;
            r.effect = trazo::Effect::Scratch;
            r.start = 2.0; r.end = 3.0; r.mix = 1.0f;
            r.params = paramsFor (pattern, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
            const auto out = trazo::renderRegions (src, { r }, 120.0);
            const auto [peak, finite] = peakOf (out);
            double maxStep = 0.0;
            // Hasta 2.75: a 2.8 la voz sintetica corta la frase
            // de golpe y ese escalon es de la fuente, no un click.
            for (std::size_t i = (std::size_t) (2.05 * sr) + 1;
                 i < (std::size_t) (2.75 * sr); ++i)
                maxStep = std::max (maxStep, (double) std::abs (
                    out.ch[0][i] - out.ch[0][i - 1]));
            const double dry = rms (src.ch[0], (std::size_t) (2.0 * sr),
                                    (std::size_t) (2.8 * sr));
            const double wet = rms (out.ch[0], (std::size_t) (2.0 * sr),
                                    (std::size_t) (2.8 * sr));
            const double db = 20.0 * std::log10 (wet / dry);
            // Mono: perdida contra el estereo del gesto.
            double sumL = 0.0, sumR = 0.0, sumM = 0.0;
            for (std::size_t i = (std::size_t) (2.0 * sr);
                 i < (std::size_t) (2.8 * sr); ++i)
            {
                sumL += (double) out.ch[0][i] * out.ch[0][i];
                sumR += (double) out.ch[1][i] * out.ch[1][i];
                const double m = 0.5 * (out.ch[0][i] + out.ch[1][i]);
                sumM += m * m;
            }
            const double monoLoss = 10.0 * std::log10 (
                sumM / (0.5 * (sumL + sumR)));
            std::printf ("V14 SCRATCH %-11s peak=%.3f pasoMax=%.4f "
                         "nivel=%+.2f dB mono=%+.2f dB\n",
                         trazo::scratchPatternName (pattern), peak,
                         maxStep, db, monoLoss);
            if (! finite || peak > 1.0f) ++failures;
            if (maxStep > 0.30) ++failures; // paso del varispeed, sin escalon de click
            if (std::abs (db) > 3.0) ++failures;
            if (monoLoss < -3.0) ++failures;
        }
        // Compatibilidad: indice nuevo al final, presets propios.
        if (trazo::legacyEffectFromIndex (16) != trazo::Effect::Scratch)
            ++failures;
        if (trazo::legacyEffectFromIndex (15) != trazo::Effect::Delay2)
            ++failures;
        if (! trazo::isKeptEffect (trazo::Effect::Scratch)) ++failures;
        bool hasCoro = false, hasFrenada = false;
        for (const auto& preset : trazo::presets())
        {
            if (std::string (preset.name) == "Scratch de coro"
                && preset.effect == trazo::Effect::Scratch) hasCoro = true;
            if (std::string (preset.name) == "Frenada scratch"
                && preset.effect == trazo::Effect::Scratch) hasFrenada = true;
        }
        std::printf ("V14 PRESETS coro=%s frenada=%s total=%zu\n",
                     hasCoro ? "si" : "NO", hasFrenada ? "si" : "NO",
                     trazo::presets().size());
        if (! hasCoro || ! hasFrenada) ++failures;
    }


    // ---- V15: STUTTER desarrollado ----
    {
        auto stutterParams = [] (int division, int mode, float gate,
                                 float build, float pitch, float filtro,
                                 float pan)
        {
            std::array<float, trazo::kMaxEffectParams> pr {};
            pr[0] = trazo::stutterDivisionParam (division);
            pr[1] = trazo::stutterModeParam (mode);
            pr[2] = gate; pr[3] = build;
            pr[4] = trazo::stutterPitchParam (pitch);
            pr[5] = filtro; pr[6] = pan;
            return pr;
        };
        // Repeticiones contadas por division (zona 2 s, 120 BPM).
        const auto clasico16 = trazo::stutterSchedule (
            2.0, 120.0, stutterParams (3, 0, 0.65f, 0.0f, 0.0f, 0.5f, 0.0f),
            12345u);
        const auto clasico8 = trazo::stutterSchedule (
            2.0, 120.0, stutterParams (1, 0, 0.65f, 0.0f, 0.0f, 0.5f, 0.0f),
            12345u);
        std::printf ("V15 STUTTER clasico 1/16=%zu slices 1/8=%zu slices\n",
                     clasico16.size(), clasico8.size());
        if (clasico16.size() != 16 || clasico8.size() != 8) ++failures;
        for (const auto& sl : clasico16)
            if (std::abs (sl.sourceSec) > 1e-9) ++failures;
        // BUILD acelera: intervalos decrecen por etapas, nivel
        // sube y queda hueco antes del final (drop).
        const auto buildSched = trazo::stutterSchedule (
            2.0, 120.0, stutterParams (1, 1, 0.85f, 1.0f, 4.0f, 0.72f, 0.35f),
            12345u);
        const double firstDur = buildSched.front().durationSec;
        const double lastDur = buildSched.back().durationSec;
        const double buildEnd = buildSched.back().startSec + lastDur;
        std::printf ("V15 BUILD slices=%zu dur %.3f->%.3f s gain %.2f->%.2f "
                     "huecoFinal=%.3f s\n",
                     buildSched.size(), firstDur, lastDur,
                     buildSched.front().gain, buildSched.back().gain,
                     2.0 - buildEnd);
        if (lastDur > firstDur / 4.0) ++failures;
        if (buildSched.back().gain < buildSched.front().gain * 1.5f)
            ++failures;
        if (2.0 - buildEnd < 0.05) ++failures; // hueco antes del drop
        bool nonIncreasing = true;
        for (std::size_t i = 1; i < buildSched.size(); ++i)
            if (buildSched[i].durationSec
                > buildSched[i - 1].durationSec + 1e-9)
                nonIncreasing = false;
        if (! nonIncreasing) ++failures;
        // PALINDROMO: ida 0..7 y vuelta con reversa.
        const auto pal = trazo::stutterSchedule (
            1.0, 120.0, stutterParams (3, 2, 0.65f, 0.0f, 0.0f, 0.5f, 0.0f),
            999u);
        std::printf ("V15 PALINDROMO slices=%zu fuente[4]=%.3f rev=%s\n",
                     pal.size(),
                     pal.size() > 4 ? pal[4].sourceSec : -1.0,
                     pal.size() > 4 && pal[4].reversed ? "si" : "NO");
        if (pal.size() < 8) ++failures;
        else
        {
            // Ventana de 4: 0,1,2,3,2,1,0,1 (reversa al volver).
            if (std::abs (pal[3].sourceSec - 0.375) > 1e-9) ++failures;
            if (std::abs (pal[4].sourceSec - 0.250) > 1e-9) ++failures;
            if (! pal[4].reversed) ++failures;
            if (std::abs (pal[6].sourceSec - 0.0) > 1e-9) ++failures;
        }
        // AZAR determinista: misma semilla, mismo gesto y render.
        const auto azarA = trazo::stutterSchedule (
            2.0, 120.0, stutterParams (3, 3, 0.65f, 0.4f, 0.0f, 0.5f, 0.3f),
            trazo::stutterSeedForZone (2.0, 4.0));
        const auto azarB = trazo::stutterSchedule (
            2.0, 120.0, stutterParams (3, 3, 0.65f, 0.4f, 0.0f, 0.5f, 0.3f),
            trazo::stutterSeedForZone (2.0, 4.0));
        bool azarSame = azarA.size() == azarB.size();
        int azarReversed = 0;
        for (std::size_t i = 0; i < azarA.size() && i < azarB.size(); ++i)
        {
            azarSame = azarSame
                && azarA[i].sourceSec == azarB[i].sourceSec
                && azarA[i].reversed == azarB[i].reversed;
            if (azarA[i].reversed) ++azarReversed;
            if (i > 0 && azarA[i].sourceSec == azarA[i - 1].sourceSec)
                ++failures; // nunca el mismo slice dos veces
        }
        std::printf ("V15 AZAR slices=%zu determinista=%s reversas=%d\n",
                     azarA.size(), azarSame ? "si" : "NO", azarReversed);
        if (! azarSame) ++failures;
        // GATE: huecos ritmicos, fuente = la frase misma.
        const auto gateSched = trazo::stutterSchedule (
            2.0, 120.0, stutterParams (3, 4, 0.8f, 0.0f, 0.0f, 0.5f, 0.0f),
            7u);
        int gateHoles = 0;
        for (const auto& sl : gateSched)
        {
            if (sl.gain <= 0.001f) ++gateHoles;
            if (std::abs (sl.sourceSec - sl.startSec) > 1e-9) ++failures;
        }
        std::printf ("V15 GATE slices=%zu huecos=%d\n",
                     gateSched.size(), gateHoles);
        if (gateHoles < 3) ++failures;
        // Gate width recorta energia (render).
        auto renderStutter = [&] (const std::array<float,
                                   trazo::kMaxEffectParams>& pr,
                                  float mix)
        {
            trazo::Region r;
            r.effect = trazo::Effect::Stutter;
            r.start = 2.0; r.end = 3.0; r.mix = mix; r.params = pr;
            return trazo::renderRegions (src, { r }, 120.0);
        };
        const auto gateNarrow = renderStutter (
            stutterParams (3, 0, 0.0f, 0.0f, 0.0f, 0.5f, 0.0f), 1.0f);
        const auto gateWide = renderStutter (
            stutterParams (3, 0, 1.0f, 0.0f, 0.0f, 0.5f, 0.0f), 1.0f);
        const double narrowRms = rms (gateNarrow.ch[0],
            (std::size_t) (2.0 * sr), (std::size_t) (2.8 * sr));
        const double wideRms = rms (gateWide.ch[0],
            (std::size_t) (2.0 * sr), (std::size_t) (2.8 * sr));
        std::printf ("V15 GATE WIDTH rms angosto=%.4f ancho=%.4f\n",
                     narrowRms, wideRms);
        if (narrowRms > wideRms * 0.85) ++failures;
        // Pitch ramp: seno 220 Hz, +12 st al final = cruces x~2.
        {
            trazo::StereoBuffer sine;
            sine.sampleRate = sr;
            sine.ch[0].resize (len);
            sine.ch[1].resize (len);
            for (std::size_t i = 0; i < len; ++i)
            {
                const float v = 0.4f * (float) std::sin (
                    2.0 * trazo::kPi * 220.0 * (double) i / sr);
                sine.ch[0][i] = v;
                sine.ch[1][i] = v;
            }
            trazo::Region r;
            r.effect = trazo::Effect::Stutter;
            r.start = 2.0; r.end = 4.0; r.mix = 1.0f;
            r.params = stutterParams (1, 0, 1.0f, 0.0f, 12.0f, 0.5f, 0.0f);
            const auto out = trazo::renderRegions (sine, { r }, 120.0);
            auto crossings = [&] (double a, double b)
            {
                int count = 0;
                for (std::size_t i = (std::size_t) (a * sr) + 1;
                     i < (std::size_t) (b * sr); ++i)
                    if ((out.ch[0][i - 1] < 0.0f) != (out.ch[0][i] < 0.0f))
                        ++count;
                return count;
            };
            const int early = crossings (2.05, 2.45);
            const int late = crossings (3.55, 3.95);
            std::printf ("V15 PITCH cruces inicio=%d final=%d ratio=%.2f\n",
                         early, late,
                         early > 0 ? (double) late / early : 0.0);
            if (early <= 0 || late < early * 14 / 10) ++failures;
        }
        // Extremos: 5 modos con todo al maximo, sin clip/clicks,
        // mono-seguro con pan pleno.
        const char* modeNames[5] = { "CLASICO", "BUILD", "PALINDROMO",
                                     "AZAR", "GATE" };
        for (int mode = 0; mode < 5; ++mode)
        {
            const auto out = renderStutter (
                stutterParams (6, mode, 1.0f, 1.0f, 12.0f, 1.0f, 1.0f),
                1.0f);
            const auto [peak, finite] = peakOf (out);
            double maxStep = 0.0;
            for (std::size_t i = (std::size_t) (2.02 * sr) + 1;
                 i < (std::size_t) (2.75 * sr); ++i)
                maxStep = std::max (maxStep, (double) std::abs (
                    out.ch[0][i] - out.ch[0][i - 1]));
            double sumL = 0.0, sumR = 0.0, sumM = 0.0;
            for (std::size_t i = (std::size_t) (2.0 * sr);
                 i < (std::size_t) (2.8 * sr); ++i)
            {
                sumL += (double) out.ch[0][i] * out.ch[0][i];
                sumR += (double) out.ch[1][i] * out.ch[1][i];
                const double m = 0.5 * (out.ch[0][i] + out.ch[1][i]);
                sumM += m * m;
            }
            const double monoLoss = 10.0 * std::log10 (
                sumM / std::max (1e-12, 0.5 * (sumL + sumR)));
            std::printf ("V15 STUTTER %-10s peak=%.3f pasoMax=%.4f "
                         "mono=%+.2f dB\n",
                         modeNames[mode], peak, maxStep, monoLoss);
            if (! finite || peak > 1.0f) ++failures;
            if (maxStep > 0.35) ++failures;
            if (monoLoss < -3.0) ++failures;
        }
        // Migracion V14: rate/gate/build viejos -> equivalentes.
        const auto migrated = trazo::migrateLegacyStutterParams (
            { 0.375f, 0.35f, 0.40f });
        std::printf ("V15 MIGRACION div=%s modo=%s gate=%.2f build=%.2f "
                     "pitch=%.0f st pan=%.2f\n",
                     trazo::stutterDivisionName (
                         trazo::stutterDivisionIndex (migrated[0])),
                     trazo::stutterModeName (
                         trazo::stutterModeIndex (migrated[1])),
                     trazo::stutterGateWidth (migrated[2]),
                     migrated[3],
                     trazo::stutterPitchSemitones (migrated[4]),
                     migrated[6]);
        if (trazo::stutterDivisionIndex (migrated[0]) != 3) ++failures;
        if (trazo::stutterModeIndex (migrated[1]) != 0) ++failures;
        if (std::abs (trazo::stutterGateWidth (migrated[2]) - 0.7375)
            > 0.01) ++failures;
        if (std::abs (migrated[3] - 0.40f) > 0.001f) ++failures;
        if (std::abs (trazo::stutterPitchSemitones (migrated[4])) > 0.01)
            ++failures;
        if (migrated[6] != 0.0f) ++failures;
        // Presets nuevos.
        bool hasCoro = false, hasRoll = false, hasTartamudo = false;
        for (const auto& preset : trazo::presets())
        {
            if (preset.effect != trazo::Effect::Stutter) continue;
            if (std::string (preset.name) == "Stutter de coro") hasCoro = true;
            if (std::string (preset.name) == "Roll al drop") hasRoll = true;
            if (std::string (preset.name) == "Tartamudo criollo")
                hasTartamudo = true;
        }
        std::printf ("V15 PRESETS coro=%s roll=%s tartamudo=%s total=%zu\n",
                     hasCoro ? "si" : "NO", hasRoll ? "si" : "NO",
                     hasTartamudo ? "si" : "NO", trazo::presets().size());
        if (! hasCoro || ! hasRoll || ! hasTartamudo) ++failures;
    }

    // ---- V16: STUTTER ANTES (pre-stutter) ----
    {
        auto beforeParams = [] (int division, float gate, float build,
                                float pitch, int repeats, float pan)
        {
            std::array<float, trazo::kMaxEffectParams> pr {};
            pr[0] = trazo::stutterDivisionParam (division);
            pr[1] = trazo::stutterModeParam (trazo::kStutterModeBefore);
            pr[2] = gate; pr[3] = build;
            pr[4] = trazo::stutterPitchParam (pitch);
            pr[5] = trazo::stutterBeforeParam (repeats);
            pr[6] = pan;
            return pr;
        };
        // Schedule: x4 a 1/16, 120 BPM, build alto: todo ANTES del
        // ataque (startSec negativo), ultima repeticion termina
        // gap antes, nivel y pitch crecen, duraciones no crecen.
        const auto sched = trazo::stutterSchedule (
            0.5, 120.0, beforeParams (3, 0.70f, 0.80f, 2.0f, 4, 0.30f),
            4242u);
        const double lastEnd = sched.empty() ? 0.0
            : sched.back().startSec + sched.back().durationSec;
        std::printf ("V16 ANTES slices=%zu inicio=%.3f fin=%.3f "
                     "gain %.2f->%.2f dur %.3f->%.3f\n",
                     sched.size(),
                     sched.empty() ? 0.0 : sched.front().startSec,
                     lastEnd,
                     sched.empty() ? 0.0f : sched.front().gain,
                     sched.empty() ? 0.0f : sched.back().gain,
                     sched.empty() ? 0.0 : sched.front().durationSec,
                     sched.empty() ? 0.0 : sched.back().durationSec);
        if (sched.size() != 4) ++failures;
        for (const auto& sl : sched)
        {
            if (sl.startSec + sl.durationSec
                > -trazo::kStutterBeforeGapSec + 1e-9) ++failures;
            if (std::abs (sl.sourceSec) > 1e-9) ++failures;
        }
        if (std::abs (lastEnd + trazo::kStutterBeforeGapSec) > 1e-9)
            ++failures;
        if (sched.size() == 4)
        {
            if (sched.back().gain < sched.front().gain * 1.3f)
                ++failures; // nivel crece hacia la silaba
            if (sched.back().durationSec
                > sched.front().durationSec + 1e-9)
                ++failures; // acelera, nunca frena
            if (sched.back().pitchSemitones
                <= sched.front().pitchSemitones)
                ++failures;
        }
        // Conteo segun largo/division: x8 a 1/8 sin build = 8
        // slices de 0.25 s = 2.0 s de gesto + gap.
        const auto sched8 = trazo::stutterSchedule (
            0.5, 120.0, beforeParams (1, 0.70f, 0.0f, 0.0f, 8, 0.0f),
            4242u);
        const double span8 = sched8.empty() ? 0.0
            : -sched8.front().startSec;
        std::printf ("V16 ANTES x8 slices=%zu gesto=%.3f s\n",
                     sched8.size(), span8);
        if (sched8.size() != 8) ++failures;
        if (std::abs (span8 - (2.0 + trazo::kStutterBeforeGapSec))
            > 1e-9) ++failures;
        // Render: silaba en 3.0 s (frase con silencio previo en
        // 2.8-3.0): el gesto suena antes, la silaba dry intacta
        // sample a sample desde el ataque, gap en silencio.
        trazo::Region r;
        r.effect = trazo::Effect::Stutter;
        r.start = 3.0; r.end = 3.5; r.mix = 0.88f;
        r.params = beforeParams (3, 0.70f, 0.80f, 2.0f, 4, 0.30f);
        const auto out = trazo::renderRegions (src, { r }, 120.0);
        const std::size_t pad = (std::size_t) std::ceil (
            trazo::renderPreRollSeconds ({ r }, 120.0) * sr);
        double maxDryDiff = 0.0;
        for (std::size_t i = (std::size_t) (3.0 * sr);
             i < (std::size_t) (3.5 * sr); ++i)
            for (int c = 0; c < 2; ++c)
                maxDryDiff = std::max (maxDryDiff, (double) std::abs (
                    out.ch[(std::size_t) c][pad + i]
                    - src.ch[(std::size_t) c][i]));
        // Gesto medido sobre el delta (solo FX): la frase previa
        // seca no contamina la medicion de nivel/gap.
        const auto outFx = trazo::renderRegions (src, { r }, 120.0, true);
        const double preRms = rms (outFx.ch[0],
            pad + (std::size_t) (2.55 * sr),
            pad + (std::size_t) (2.97 * sr));
        const double gapRms = rms (outFx.ch[0],
            pad + (std::size_t) ((3.0 - trazo::kStutterBeforeGapSec) * sr),
            pad + (std::size_t) (3.0 * sr));
        // Nivel crece: primera repeticion mas baja que la ultima.
        const auto geo = trazo::stutterBeforeVisual (r, 120.0);
        // Pico por repeticion (el RMS de ventana se diluye cuando
        // los slices aceleran y se acortan).
        auto peakWindow = [&] (double a, double b)
        {
            float peak = 0.0f;
            for (std::size_t i = pad + (std::size_t) (a * sr);
                 i < pad + (std::size_t) (b * sr)
                 && i < outFx.ch[0].size(); ++i)
                peak = std::max (peak, std::abs (outFx.ch[0][i]));
            return (double) peak;
        };
        const double firstRms = peakWindow (geo.start, geo.start + 0.12);
        const double lastRms = peakWindow (geo.end - 0.05, geo.end);
        std::printf ("V16 ANTES render preRMS=%.4f gapRMS=%.5f "
                     "dryDiffMax=%.6f nivel %.4f->%.4f geo x%d "
                     "%.3f..%.3f\n",
                     preRms, gapRms, maxDryDiff, firstRms, lastRms,
                     geo.repeats, geo.start, geo.end);
        if (preRms < 0.01) ++failures;      // suena antes
        if (maxDryDiff > 1e-6) ++failures;  // silaba intacta
        if (gapRms > preRms * 0.35) ++failures; // gap limpio
        if (lastRms < firstRms * 1.15) ++failures; // crece al ataque
        if (geo.repeats != 4) ++failures;
        if (std::abs (geo.end - (3.0 - trazo::kStutterBeforeGapSec))
            > 1e-9) ++failures;
        // Pre-roll/export: zona pegada al inicio de la captura, el
        // render crece hacia atras y el delta incluye el gesto.
        trazo::Region early = r;
        early.start = 0.10; early.end = 0.60;
        const double preRoll = trazo::renderPreRollSeconds (
            { early }, 120.0);
        const auto earlyOut = trazo::renderRegions (
            src, { early }, 120.0, true);
        const double fxPreRms = rms (earlyOut.ch[0], 0,
            (std::size_t) (preRoll * sr));
        std::printf ("V16 ANTES preroll=%.3f s fxPreRMS=%.4f "
                     "len=%.2f s\n",
                     preRoll, fxPreRms, earlyOut.duration());
        if (preRoll < 0.10) ++failures; // gesto 0.265 - zona en 0.10
        if (fxPreRms < 0.005) ++failures;
        // Extremos: x8, 1/64, todo al maximo: sin clip, sin
        // clicks, mono-seguro con pan pleno.
        trazo::Region extreme = r;
        extreme.mix = 1.0f;
        extreme.params = beforeParams (6, 1.0f, 1.0f, 12.0f, 8, 1.0f);
        const auto exOut = trazo::renderRegions (src, { extreme }, 120.0);
        const auto [exPeak, exFinite] = peakOf (exOut);
        const std::size_t exPad = (std::size_t) std::ceil (
            trazo::renderPreRollSeconds ({ extreme }, 120.0) * sr);
        double exStep = 0.0, sumL = 0.0, sumR = 0.0, sumM = 0.0;
        for (std::size_t i = exPad + (std::size_t) (2.50 * sr) + 1;
             i < exPad + (std::size_t) (2.99 * sr); ++i)
        {
            exStep = std::max (exStep, (double) std::abs (
                exOut.ch[0][i] - exOut.ch[0][i - 1]));
            sumL += (double) exOut.ch[0][i] * exOut.ch[0][i];
            sumR += (double) exOut.ch[1][i] * exOut.ch[1][i];
            const double m = 0.5 * (exOut.ch[0][i] + exOut.ch[1][i]);
            sumM += m * m;
        }
        const double exMono = 10.0 * std::log10 (
            sumM / std::max (1e-12, 0.5 * (sumL + sumR)));
        std::printf ("V16 ANTES extremos peak=%.3f pasoMax=%.4f "
                     "mono=%+.2f dB\n", exPeak, exStep, exMono);
        if (! exFinite || exPeak > 1.0f) ++failures;
        if (exStep > 0.35) ++failures;
        if (exMono < -3.0) ++failures;
        // ANTES REV: mismas repeticiones previas, todas al
        // reves, ninguna pisando la silaba.
        {
            auto revParams = beforeParams (3, 0.70f, 0.55f, 0.0f, 4, 0.37f);
            revParams[1] = trazo::stutterModeParam (
                trazo::kStutterModeBeforeRev);
            const auto rev = trazo::stutterSchedule (0.5, 120.0,
                                                     revParams, 4242u);
            int reversedCount = 0;
            for (const auto& sl : rev)
            {
                if (sl.reversed) ++reversedCount;
                if (sl.startSec + sl.durationSec
                    > -trazo::kStutterBeforeGapSec + 1e-9)
                    ++failures;
            }
            std::printf ("V16 ANTES REV slices=%zu reversas=%d "
                         "pan %.2f->%.2f\n", rev.size(),
                         reversedCount,
                         rev.empty() ? 0.0f : rev.front().pan,
                         rev.empty() ? 0.0f : rev.back().pan);
            if (rev.size() != 4 || reversedCount != 4) ++failures;
            if (! trazo::isStutterBeforeMode (revParams)) ++failures;
        }
        // Migracion de modo V15 (5 modos) -> V16 (7 modos): cada
        // modo viejo sigue siendo el mismo.
        for (int mode = 0; mode < 5; ++mode)
        {
            const float oldParam = ((float) mode + 0.5f) / 5.0f;
            if (trazo::stutterModeIndex (
                    trazo::migrateStutterModeParamV15 (oldParam))
                != mode)
                ++failures;
        }
        std::printf ("V16 MIGRACION modos V15->V16 ok, ANTES=%s\n",
                     trazo::stutterModeName (trazo::kStutterModeBefore));
        // Preset nuevo.
        bool hasAntes = false, hasAntesRev = false;
        for (const auto& preset : trazo::presets())
        {
            if (preset.effect == trazo::Effect::Stutter
                && std::string (preset.name) == "Antes de la silaba"
                && trazo::isStutterBeforeMode (preset.settings.params)
                && trazo::stutterBeforeRepeats (
                       preset.settings.params[5]) == 4
                && preset.settings.params[3] > 0.45f
                && preset.settings.params[3] < 0.65f
                && preset.settings.params[6] > 0.30f
                && preset.settings.params[6] < 0.45f)
                hasAntes = true;
            if (preset.effect == trazo::Effect::Stutter
                && std::string (preset.name) == "Antes al reves"
                && trazo::stutterModeIndex (preset.settings.params[1])
                       == trazo::kStutterModeBeforeRev)
                hasAntesRev = true;
        }
        std::printf ("V16 PRESET antes=%s rev=%s total=%zu\n",
                     hasAntes ? "si" : "NO",
                     hasAntesRev ? "si" : "NO",
                     trazo::presets().size());
        if (! hasAntes || ! hasAntesRev) ++failures;
        if (trazo::presets().size() != 26) ++failures; // V20: +3 presets stutter
    }

    // ---- V19 anti-click de exportacion ----
    // Voz continua NO nula en los bordes (captura que arranca y
    // termina a mitad de onda): el caso que chasqueaba al exportar.
    // Antes: primer sample 0.683, ultimo 0.689 y escalon interno de
    // 0.689-0.851 donde terminaba la captura y seguia la cola.
    {
        const double esr = 48000.0;
        trazo::StereoBuffer esrc;
        esrc.sampleRate = esr;
        const std::size_t elen = (std::size_t) (esr * 4.0);
        for (int c = 0; c < 2; ++c)
        {
            esrc.ch[(std::size_t) c].resize (elen);
            for (std::size_t i = 0; i < elen; ++i)
            {
                const double tt = (double) i / esr;
                esrc.ch[(std::size_t) c][i] = (float) (
                    0.45 * std::cos (2.0 * trazo::kPi * 220.0 * tt)
                    + 0.20 * std::cos (2.0 * trazo::kPi * 440.0 * tt + 0.7)
                    + 0.08 * std::cos (2.0 * trazo::kPi * 1320.0 * tt));
            }
        }
        auto checkExport = [&] (trazo::StereoBuffer out,
                                std::vector<std::size_t> boundaries,
                                const char* name)
        {
            trazo::applyExportAntiClick (out, boundaries);
            const float first = std::max (std::abs (out.ch[0].front()),
                                          std::abs (out.ch[1].front()));
            const float last = std::max (std::abs (out.ch[0].back()),
                                         std::abs (out.ch[1].back()));
            float borderStep = 0.0f;
            for (const std::size_t b : boundaries)
                if (b > 0 && b < out.length())
                    for (int c = 0; c < 2; ++c)
                        borderStep = std::max (borderStep, std::abs (
                            out.ch[(std::size_t) c][b]
                            - out.ch[(std::size_t) c][b - 1]));
            double dc = 0.0;
            for (const auto& c : out.ch)
                for (float v : c) dc += v;
            dc /= (double) (2 * out.length());
            if (first >= 0.001f || last >= 0.001f
                || borderStep >= 0.02f || std::abs (dc) >= 0.002)
            {
                std::printf ("V19 EXPORT %s first=%.5f last=%.5f "
                             "borde=%.5f dc=%.6f\n",
                             name, first, last, borderStep, dc);
                ++failures;
            }
            return out;
        };
        float worstBorder = 0.0f;
        for (int i = 0; i < trazo::kNumEffects; ++i)
        {
            const auto fx = trazo::effectFromIndex (i);
            for (int pos = 0; pos < 2; ++pos) // zona medio / al final
            {
                trazo::Region r;
                r.effect = fx;
                r.start = pos ? 3.0 : 1.0;
                r.end = pos ? 4.0 : 2.0;
                const auto d = trazo::defaultSettings (fx);
                r.mix = d.mix;
                r.params = d.params;
                const std::size_t pad = (std::size_t) std::ceil (
                    trazo::renderPreRollSeconds ({ r }, 120.0) * esr);
                const std::vector<std::size_t> boundaries {
                    pad, pad + elen };
                checkExport (trazo::renderRegions (esrc, { r }, 120.0, false),
                             boundaries, trazo::effectName (fx));
                checkExport (trazo::renderRegions (esrc, { r }, 120.0, true),
                             boundaries, trazo::effectName (fx));
            }
        }
        // Combo con hueco de memoria: bordes de seccion internos.
        {
            auto hsrc = esrc;
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = (std::size_t) (1.5 * esr);
                     i < (std::size_t) (2.5 * esr); ++i)
                    hsrc.ch[(std::size_t) c][i] = 0.0f;
            std::vector<trazo::Region> regs;
            for (auto fx : { trazo::Effect::Swell, trazo::Effect::Delay,
                             trazo::Effect::Reverb, trazo::Effect::Stutter })
            {
                trazo::Region r;
                r.effect = fx; r.start = 3.0; r.end = 4.0;
                const auto d = trazo::defaultSettings (fx);
                r.mix = d.mix; r.params = d.params;
                regs.push_back (r);
            }
            const std::size_t pad = (std::size_t) std::ceil (
                trazo::renderPreRollSeconds (regs, 120.0) * esr);
            const std::vector<std::size_t> boundaries {
                pad, pad + (std::size_t) (1.5 * esr),
                pad + (std::size_t) (2.5 * esr), pad + elen };
            const auto combo = checkExport (
                trazo::renderRegions (hsrc, regs, 120.0, false),
                boundaries, "combo+hueco");
            checkExport (trazo::renderRegions (hsrc, regs, 120.0, true),
                         boundaries, "combo+hueco fx");
            // Cola no cortada: ultimos 10 ms ya en silencio practico.
            const double tailRms = rms (combo.ch[0],
                combo.length() - (std::size_t) (0.010 * esr),
                combo.length());
            if (tailRms > 0.005) ++failures;
            std::printf ("V19 EXPORT combo cola10ms=%.6f\n", tailRms);
        }
        // Bordes de zona que cortaban (render interno, sin export):
        // DOUBLER terminaba el wet de golpe (escalon 0.168) y
        // REVERSE apagaba el wet y la cola entraba de golpe (0.117).
        for (auto fx : { trazo::Effect::Doubler, trazo::Effect::Reverse })
        {
            trazo::Region r;
            r.effect = fx; r.start = 1.0; r.end = 2.0;
            const auto d = trazo::defaultSettings (fx);
            r.mix = d.mix; r.params = d.params;
            const auto out = trazo::renderRegions (esrc, { r }, 120.0, true);
            const std::size_t at = (std::size_t) (2.0 * esr);
            float step = 0.0f;
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = at - 2; i < at + 3; ++i)
                    step = std::max (step, std::abs (
                        out.ch[(std::size_t) c][i]
                        - out.ch[(std::size_t) c][i - 1]));
            worstBorder = std::max (worstBorder, step);
            std::printf ("V19 ZONA %s escalon en borde=%.4f\n",
                         trazo::effectName (fx), step);
            if (step > 0.06f) ++failures;
        }
        std::printf ("V19 EXPORT anti-click ok (12 efectos x2 x2, "
                     "combo+hueco)\n");
    }


    // ---- V20: STUTTER pulido (consonante, humano, extremos) ----
    {
        // Voz sintetica: consonante en 1.18, zona pintada en 1.00
        // (silencio). V19 repetia silencio; V20 busca el ataque.
        trazo::StereoBuffer vox;
        vox.sampleRate = sr;
        vox.ch[0].assign (len, 0.0f);
        vox.ch[1].assign (len, 0.0f);
        std::uint32_t noiseState = 12345u;
        float lpNoise = 0.0f;
        auto syllable = [&] (double t0, double f0)
        {
            const std::size_t s0 = (std::size_t) (t0 * sr);
            for (std::size_t i = 0; i < (std::size_t) (0.45 * sr)
                 && s0 + i < len; ++i)
            {
                const double t = (double) i / sr;
                float v = 0.0f;
                if (t < 0.035)
                {
                    noiseState = noiseState * 1664525u + 1013904223u;
                    const float white = (float) ((noiseState >> 9)
                                                 & 0xffff) / 32768.0f
                                        - 1.0f;
                    lpNoise += 0.35f * (white - lpNoise);
                    v = lpNoise * 0.9f
                        * (float) std::exp (-t * 55.0);
                }
                const double env = std::min (1.0, t / 0.012)
                                   * std::exp (-t * 2.2);
                for (int h = 1; h <= 12; ++h)
                {
                    const double f = f0 * h;
                    const double form =
                        std::exp (-std::pow ((f - 730.0) / 260.0, 2.0))
                        + 0.7 * std::exp (-std::pow ((f - 1090.0) / 320.0, 2.0));
                    v += (float) (env * 0.16 * form / h
                                  * std::sin (2.0 * trazo::kPi * f * t
                                              + h * 0.3));
                }
                vox.ch[0][s0 + i] += v;
                vox.ch[1][s0 + i] += v * 0.96f;
            }
        };
        syllable (1.18, 196.0);
        syllable (2.50, 220.0);
        auto v20Params = [] (int div, int mode, float gate,
                             float build, float pitch, float filt,
                             float pan)
        {
            std::array<float, trazo::kMaxEffectParams> pr {};
            pr[0] = trazo::stutterDivisionParam (div);
            pr[1] = trazo::stutterModeParam (mode);
            pr[2] = gate; pr[3] = build;
            pr[4] = trazo::stutterPitchParam (pitch);
            pr[5] = filt; pr[6] = pan;
            return pr;
        };
        const double onset = trazo::stutterOnsetOffsetSec (
            vox, 1.00, 0.045, 0.190);
        const double onsetPrecise = trazo::stutterOnsetOffsetSec (
            vox, 1.18, 0.045, 0.190);
        std::printf ("V20 ONSET imprecisa=%+.3f s precisa=%+.3f s\n",
                     onset, onsetPrecise);
        if (onset < 0.12 || onset > 0.22) ++failures;
        if (std::abs (onsetPrecise) > 0.03) ++failures;
        auto renderVox = [&] (double start, double end,
                              const std::array<float,
                                  trazo::kMaxEffectParams>& pr)
        {
            trazo::Region r;
            r.effect = trazo::Effect::Stutter;
            r.start = start; r.end = end; r.mix = 1.0f;
            r.params = pr;
            return trazo::renderRegions (vox, { r }, 120.0);
        };
        const auto imprecise = renderVox (
            1.0, 2.0, v20Params (3, 0, 0.72f, 0.5f, 0.0f, 0.56f, 0.32f));
        const double impreciseRms = rms (imprecise.ch[0],
            (std::size_t) (1.0 * sr), (std::size_t) (1.5 * sr));
        std::printf ("V20 ZONA IMPRECISA rms=%.4f (V19: 0.0000)\n",
                     impreciseRms);
        if (impreciseRms < 0.015) ++failures;
        // Variacion determinista acotada: mismo schedule dos veces,
        // micro pitch/timing/nivel dentro de rangos musicales.
        const auto schedA = trazo::stutterSchedule (
            2.0, 120.0, v20Params (3, 0, 0.72f, 0.8f, 0.0f, 0.56f, 0.4f),
            777u);
        const auto schedB = trazo::stutterSchedule (
            2.0, 120.0, v20Params (3, 0, 0.72f, 0.8f, 0.0f, 0.56f, 0.4f),
            777u);
        double maxMicroPitch = 0.0, maxTiming = 0.0;
        bool sameSched = schedA.size() == schedB.size();
        for (std::size_t i = 0; i < schedA.size() && i < schedB.size(); ++i)
        {
            sameSched = sameSched
                && schedA[i].gain == schedB[i].gain
                && schedA[i].pitchSemitones == schedB[i].pitchSemitones
                && schedA[i].timingOffsetSec == schedB[i].timingOffsetSec;
            maxMicroPitch = std::max (maxMicroPitch,
                std::abs (schedA[i].pitchSemitones));
            maxTiming = std::max (maxTiming,
                std::abs (schedA[i].timingOffsetSec));
        }
        std::printf ("V20 HUMANO determinista=%s microPitch=%.2f st "
                     "microTiming=%.1f ms\n",
                     sameSched ? "si" : "NO", maxMicroPitch,
                     maxTiming * 1000.0);
        if (! sameSched || maxMicroPitch > 0.25 || maxTiming > 0.010)
            ++failures;
        // Extremo de la captura real: ANTES x2, 1/4 a 95 BPM,
        // gate 3%, build 100%, pan 78%. No debe saltar 632->79 ms.
        {
            std::array<float, trazo::kMaxEffectParams> pr {};
            pr[0] = trazo::stutterDivisionParam (0);
            pr[1] = trazo::stutterModeParam (trazo::kStutterModeBefore);
            pr[2] = 0.03f; pr[3] = 1.0f;
            pr[4] = trazo::stutterPitchParam (0.0);
            pr[5] = trazo::stutterBeforeParam (2);
            pr[6] = 0.78f;
            const auto extreme = trazo::stutterSchedule (
                0.8, 95.0, pr, 4242u);
            std::printf ("V20 EXTREMO ANTES x2 dur %.0f->%.0f ms "
                         "gain %.2f->%.2f pan %.2f->%.2f\n",
                         extreme.front().durationSec * 1000.0,
                         extreme.back().durationSec * 1000.0,
                         extreme.front().gain, extreme.back().gain,
                         extreme.front().pan, extreme.back().pan);
            if (extreme.back().durationSec
                < extreme.front().durationSec / 4.0) ++failures;
            if (std::abs (extreme.back().pan) > 0.15f) ++failures;
            trazo::Region r;
            r.effect = trazo::Effect::Stutter;
            r.start = 2.50; r.end = 3.30; r.mix = 1.0f; r.params = pr;
            const auto out = trazo::renderRegions (vox, { r }, 95.0);
            const auto [peak, finite] = peakOf (out);
            double sumL = 0.0, sumR = 0.0, sumM = 0.0;
            for (std::size_t i = (std::size_t) (1.6 * sr);
                 i < (std::size_t) (2.50 * sr); ++i)
            {
                sumL += (double) out.ch[0][i] * out.ch[0][i];
                sumR += (double) out.ch[1][i] * out.ch[1][i];
                const double m = 0.5 * (out.ch[0][i] + out.ch[1][i]);
                sumM += m * m;
            }
            const double monoLoss = 10.0 * std::log10 (
                sumM / std::max (1e-12, 0.5 * (sumL + sumR)));
            double syllDiff = 0.0;
            for (std::size_t i = (std::size_t) (2.50 * sr);
                 i < (std::size_t) (2.95 * sr); ++i)
                syllDiff = std::max (syllDiff, (double) std::abs (
                    out.ch[0][i] - vox.ch[0][i]));
            std::printf ("V20 EXTREMO render peak=%.3f mono=%+.2f dB "
                         "silabaDiff=%.5f\n", peak, monoLoss, syllDiff);
            if (! finite || peak > 1.0f || monoLoss < -3.0
                || syllDiff > 0.001) ++failures;
        }
        // Presets V20.
        int stutterPresets = 0;
        bool hasFilo = false, hasConsonante = false, hasPulperia = false;
        for (const auto& preset : trazo::presets())
        {
            if (preset.effect != trazo::Effect::Stutter) continue;
            ++stutterPresets;
            if (std::string (preset.name) == "Antes con filo") hasFilo = true;
            if (std::string (preset.name) == "Consonante al frente") hasConsonante = true;
            if (std::string (preset.name) == "Roll de pulperia") hasPulperia = true;
        }
        std::printf ("V20 PRESETS stutter=%d filo=%s consonante=%s "
                     "pulperia=%s total=%zu\n",
                     stutterPresets, hasFilo ? "si" : "NO",
                     hasConsonante ? "si" : "NO",
                     hasPulperia ? "si" : "NO", trazo::presets().size());
        if (! hasFilo || ! hasConsonante || ! hasPulperia) ++failures;
    }


    // ---- V21: origen negativo, rebase sin vacio, Fit, regla ----
    {
        // Formato compas.tiempo con piso: nada de "-23.-3".
        const auto f1 = trazo::formatBarBeat (16.0, 4);
        const auto f2 = trazo::formatBarBeat (-0.1, 4);
        const auto f3 = trazo::formatBarBeat (-90.0, 4);
        const auto f4 = trazo::formatBarBeat (0.0, 4);
        std::printf ("V21 FORMATO %s %s %s %s\n",
                     f1.c_str(), f2.c_str(), f3.c_str(), f4.c_str());
        if (f1 != "5.1" || f2 != "0.4" || f3 != "-22.3" || f4 != "1.1")
            ++failures;
        // Regla adaptativa: vista amplia etiqueta cada 4/8.
        if (trazo::rulerLabelStepBars (80.0) != 1) ++failures;
        if (trazo::rulerLabelStepBars (40.0) != 2) ++failures;
        if (trazo::rulerLabelStepBars (20.0) != 4) ++failures;
        if (trazo::rulerLabelStepBars (10.0) != 8) ++failures;
        if (trazo::rulerLabelStepBars (4.0) != 16) ++failures;
        // Grilla escasa: subdivisiones solo de cerca.
        if (trazo::gridStepBeats (200.0, 4) != 0.25) ++failures;
        if (trazo::gridStepBeats (60.0, 4) != 1.0) ++failures;
        if (trazo::gridStepBeats (10.0, 4) != 4.0) ++failures;
        if (trazo::gridStepBeats (5.0, 4) != 8.0) ++failures;
        if (trazo::gridStepBeats (2.0, 4) != 16.0) ++failures;
        // Fit al contenido: lienzo 78 s con contenido 40-50 s.
        const auto fit = trazo::contentFitRange (
            { { 40.0, 50.0 } }, { { 44.0, 45.0 } }, 78.0, 1.26);
        std::printf ("V21 FIT %.2f-%.2f de 78 s\n", fit.first, fit.second);
        if (fit.first > 39.0 || fit.second < 51.0
            || fit.second - fit.first > 14.0) ++failures;
        const auto fitEmpty = trazo::contentFitRange ({}, {}, 10.0, 1.0);
        if (fitEmpty.first != 0.0 || fitEmpty.second != 10.0) ++failures;

        // Origen negativo legitimo: escribir antes del compas 1
        // no resetea el origen ni desalinea lo ya grabado.
        trazo::TimelineMemory neg;
        neg.init ((std::int64_t) (sr * 60), sr);
        neg.setOrigin (-(std::int64_t) (sr * 2), -4.0, 120.0);
        std::vector<float> a ((std::size_t) (sr * 2), 0.5f);
        std::vector<float> b ((std::size_t) (sr * 2), -0.5f);
        neg.write (-(std::int64_t) (sr * 2), a.data(), a.data(),
                   (int) a.size(), 64);
        neg.endSegment (64);
        neg.write (0, b.data(), b.data(), (int) b.size(), 64);
        neg.endSegment (64);
        std::printf ("V21 ORIGEN NEG origin=%lld ppq=%.1f a=%.2f b=%.2f\n",
                     (long long) neg.originSample(), neg.originPpq(),
                     neg.sample (0, (std::int64_t) (sr * 1)),
                     neg.sample (0, (std::int64_t) (sr * 3)));
        if (! neg.hasOrigin()) ++failures;
        if (neg.originSample() != -(std::int64_t) (sr * 2)) ++failures;
        if (std::abs (neg.sample (0, (std::int64_t) (sr * 1)) - 0.5f) > 0.01f)
            ++failures;
        if (std::abs (neg.sample (0, (std::int64_t) (sr * 3)) + 0.5f) > 0.01f)
            ++failures;
        // Persistencia con origen negativo: round-trip conserva.
        const auto negBlob = neg.encode (96u * 1024u * 1024u);
        trazo::TimelineMemory negRestored;
        if (! negRestored.decode (negBlob.data(), negBlob.size(),
                                  (std::int64_t) (sr * 60)))
            ++failures;
        if (! negRestored.hasOrigin()
            || negRestored.originSample() != neg.originSample()
            || negRestored.originPpq() != -4.0) ++failures;

        // Headroom viejo: 30 s vacios + contenido. trimLeading
        // recorta el vacio y cada tramo sigue en su compas.
        trazo::TimelineMemory old;
        old.init ((std::int64_t) (sr * 300), sr);
        old.setOrigin (-(std::int64_t) (sr * 30), -60.0, 120.0);
        std::vector<float> phrase ((std::size_t) (sr * 4), 0.7f);
        old.write ((std::int64_t) (sr * 10), phrase.data(),
                   phrase.data(), (int) phrase.size(), 64);
        old.endSegment (64);
        const auto firstStart = old.intervals().front().start;
        const auto trimmed = old.trimLeading (firstStart);
        const auto label = trazo::memoryCoverageLabel (
            old.intervals(), old.originPpq(), 120.0, sr, 4);
        std::printf ("V21 TRIM recortado=%.1f s extent=%.1f s "
                     "origenPpq=%.1f etiqueta=%s muestra=%.2f\n",
                     trimmed / sr, old.extent() / sr,
                     old.originPpq(), label.c_str(),
                     old.sample (0, (std::int64_t) (sr * 2)));
        if (trimmed != firstStart) ++failures;
        if (old.extent() != (std::int64_t) (sr * 4)) ++failures;
        if (std::abs (old.originPpq() - 20.0) > 0.01) ++failures;
        if (label != "6-7") ++failures; // ppq 20 = compas 6
        if (std::abs (old.sample (0, (std::int64_t) (sr * 2)) - 0.7f) > 0.01f)
            ++failures;
    }

    std::printf (failures ? "FALLAS: %d\n" : "TODOS LOS EFECTOS OK\n", failures);
    return failures ? 1 : 0;
}
