// Prueba del motor DSP sin JUCE: renderiza cada efecto sobre una voz sintetica
// y verifica niveles, ausencia de clipping y valores validos.
// Compilar: g++ -std=c++17 -O2 -I../Source dsp_test.cpp -o dsp_test && ./dsp_test

#include "TrazoDSP.h"
#include <cstdio>

int main()
{
    const double sr = 44100.0;
    trazo::StereoBuffer src;
    src.sampleRate = sr;
    const std::size_t len = (std::size_t) (sr * 4);
    src.ch[0].resize (len);
    src.ch[1].resize (len);
    for (std::size_t i = 0; i < len; ++i)
    {
        const double t = (double) i / sr;
        const double env = std::fmod (t, 1.0) < 0.8 ? 1.0 : 0.0;
        double v = 0.0;
        for (int h = 1; h <= 6; ++h)
            v += std::sin (2.0 * trazo::kPi * 220.0 * h * t) / h * std::exp (-h * 0.3);
        src.ch[0][i] = (float) (v * 0.4 * env);
        src.ch[1][i] = src.ch[0][i];
    }

    auto rms = [] (const std::vector<float>& a, std::size_t from, std::size_t to)
    {
        double sum = 0.0;
        to = std::min (to, a.size());
        for (std::size_t i = from; i < to; ++i) sum += (double) a[i] * a[i];
        return to > from ? std::sqrt (sum / (double) (to - from)) : 0.0;
    };

    const trazo::Effect effects[] = {
        trazo::Effect::Throw, trazo::Effect::Reverse, trazo::Effect::Stutter,
        trazo::Effect::Tape, trazo::Effect::Demon, trazo::Effect::Doubler,
        trazo::Effect::Phone, trazo::Effect::Delay, trazo::Effect::Reverb
    };

    int failures = 0;
    for (auto fx : effects)
    {
        trazo::Region r;
        r.effect = fx; r.start = 1.0; r.end = 2.0; r.mix = 0.9f; r.param = 0.6f;
        const auto out = trazo::renderRegions (src, { r }, 120.0);

        float peak = 0.0f;
        bool finite = true;
        for (const auto& c : out.ch)
            for (float v : c)
            {
                peak = std::max (peak, std::abs (v));
                finite = finite && std::isfinite (v);
            }
        const double zoneRms = rms (out.ch[0], (std::size_t) sr, (std::size_t) (sr * 2));
        std::printf ("%-8s len=%.2fs peak=%.3f zonaRMS=%.4f finite=%s\n",
                     trazo::effectName (fx), out.duration(), peak, zoneRms,
                     finite ? "si" : "NO");
        if (! finite || peak > 1.0f || zoneRms < 0.01)
            ++failures;
    }

    // Los 9 juntos, como una sesion real.
    std::vector<trazo::Region> regions;
    for (int i = 0; i < 9; ++i)
    {
        trazo::Region r;
        r.effect = effects[i];
        r.start = 0.2 + i * 0.4;
        r.end = 0.55 + i * 0.4;
        r.mix = 0.85f; r.param = 0.5f;
        regions.push_back (r);
    }
    const auto out = trazo::renderRegions (src, regions, 120.0);
    float peak = 0.0f;
    for (float v : out.ch[0]) peak = std::max (peak, std::abs (v));
    std::printf ("TODOS    len=%.2fs peak=%.3f\n", out.duration(), peak);
    if (peak > 1.0f) ++failures;

    std::printf (failures ? "FALLAS: %d\n" : "TODOS LOS EFECTOS OK\n", failures);
    return failures ? 1 : 0;
}
