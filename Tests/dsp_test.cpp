// Prueba del motor DSP V3 sin JUCE: renderiza los 14 efectos sobre una
// voz sintetica y verifica niveles, ausencia de clipping, valores
// validos, que cada efecto realmente cambia el audio, colas, pre-roll
// del swell, export solo-FX y la goma (eraseRange).
// Compilar: g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test

#include "TrazoDSP.h"
#include <cstdio>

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
        r.params = { 0.9f, 0.55f, 0.6f }; // 1 compas a 120 BPM = 2 s
        const double pre = trazo::renderPreRollSeconds ({ r }, 120.0);
        const auto out = trazo::renderRegions (src, { r }, 120.0);
        const std::size_t pad = (std::size_t) (pre * sr);
        const double swellRms = rms (out.ch[0], pad - (std::size_t) (0.4 * sr), pad);
        std::printf ("SWELL preRoll=%.2fs rmsAntes=%.4f\n", pre, swellRms);
        if (pre < 1.5 || swellRms < 0.004) ++failures;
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

    // Los 14 juntos, como una sesion real cargada.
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

    std::printf (failures ? "FALLAS: %d\n" : "TODOS LOS EFECTOS OK\n", failures);
    return failures ? 1 : 0;
}
