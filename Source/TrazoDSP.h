#pragma once
// TRAZO — motor de efectos offline.
// Porteo directo del prototipo web (trazo-prototipo.html): mismo comportamiento,
// sin dependencias de JUCE para poder probarlo solo (Tests/dsp_test.cpp).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <vector>

namespace trazo
{

inline constexpr double kPi = 3.14159265358979323846;

enum class Effect { Throw, Reverse, Stutter, Tape, Demon, Doubler, Phone, Delay, Reverb };

inline const char* effectName (Effect e)
{
    switch (e)
    {
        case Effect::Throw:   return "THROW";
        case Effect::Reverse: return "REVERSE";
        case Effect::Stutter: return "STUTTER";
        case Effect::Tape:    return "TAPE";
        case Effect::Demon:   return "DEMON";
        case Effect::Doubler: return "DOUBLER";
        case Effect::Phone:   return "PHONE";
        case Effect::Delay:   return "DELAY";
        case Effect::Reverb:  return "REVERB";
    }
    return "?";
}

inline const char* effectParamName (Effect e)
{
    switch (e)
    {
        case Effect::Throw:   return "Cola del eco";
        case Effect::Reverse: return "Reverb del reverse";
        case Effect::Stutter: return "Velocidad de repeticion";
        case Effect::Tape:    return "Que tan rapido frena";
        case Effect::Demon:   return "Gravedad de la voz";
        case Effect::Doubler: return "Ancho estereo";
        case Effect::Phone:   return "Suciedad telefonica";
        case Effect::Delay:   return "Feedback";
        case Effect::Reverb:  return "Tamano del espacio";
    }
    return "Parametro";
}

// Segundos de cola que el efecto agrega despues de la zona pintada.
inline double effectTail (Effect e)
{
    switch (e)
    {
        case Effect::Throw:   return 2.6;
        case Effect::Reverse: return 1.6;
        case Effect::Doubler: return 0.05;
        case Effect::Delay:   return 2.6;
        case Effect::Reverb:  return 2.8;
        default:              return 0.0;
    }
}

struct Region
{
    Effect effect = Effect::Reverse;
    double start = 0.0;  // segundos desde el inicio de la captura
    double end   = 0.0;
    float  mix   = 0.85f; // 0..1
    float  param = 0.5f;  // 0..1, significado segun el efecto
};

struct StereoBuffer
{
    double sampleRate = 44100.0;
    std::array<std::vector<float>, 2> ch;

    std::size_t length() const { return ch[0].size(); }
    double duration() const { return sampleRate > 0 ? (double) length() / sampleRate : 0.0; }
};

namespace detail
{
    inline float interp (const std::vector<float>& a, double pos)
    {
        if (pos < 0.0 || pos >= (double) a.size() - 1.0)
            return 0.0f;
        const auto i = (std::size_t) pos;
        const float f = (float) (pos - (double) i);
        return a[i] * (1.0f - f) + a[i + 1] * f;
    }

    inline void fadeEdges (std::array<std::vector<float>, 2>& buf, double sr, double ms)
    {
        const std::size_t n = std::min ((std::size_t) (sr * ms / 1000.0), buf[0].size() / 2);
        for (auto& c : buf)
            for (std::size_t i = 0; i < n; ++i)
            {
                const float g = (float) i / (float) n;
                c[i] *= g;
                c[c.size() - 1 - i] *= g;
            }
    }

    enum class FilterType { Lowpass, Highpass, Bandpass };

    // Biquad RBJ, devuelve una copia procesada.
    inline std::vector<float> biquad (const std::vector<float>& input, double sr,
                                      FilterType type, double freq, double q)
    {
        const double w = 2.0 * kPi * freq / sr;
        const double alpha = std::sin (w) / (2.0 * q);
        const double cw = std::cos (w);
        double b0, b1, b2;
        const double a0 = 1.0 + alpha, a1 = -2.0 * cw, a2 = 1.0 - alpha;
        if (type == FilterType::Lowpass)       { b0 = (1 - cw) / 2; b1 = 1 - cw;       b2 = (1 - cw) / 2; }
        else if (type == FilterType::Highpass) { b0 = (1 + cw) / 2; b1 = -(1 + cw);    b2 = (1 + cw) / 2; }
        else                                   { b0 = alpha;        b1 = 0;            b2 = -alpha; }

        std::vector<float> out (input.size());
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;
        for (std::size_t i = 0; i < input.size(); ++i)
        {
            const double x = input[i];
            const double y = (b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2) / a0;
            out[i] = (float) y;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
        }
        return out;
    }

    // Reverb tipo Freeverb (combs + allpass). Devuelve solo el wet, con cola.
    inline std::array<std::vector<float>, 2> reverbWet (
        const std::array<std::vector<float>, 2>& seg, double sr, double room, double tailSec)
    {
        const double scale = sr / 44100.0;
        const int combBase[8] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 };
        const int apBase[4]   = { 556, 441, 341, 225 };
        const float feedback = (float) (0.70 + 0.28 * room);
        const float damp = 0.35f;
        const std::size_t outLen = seg[0].size() + (std::size_t) (sr * tailSec);

        std::array<std::vector<float>, 2> result;
        for (int ci = 0; ci < 2; ++ci)
        {
            struct Comb { std::vector<float> buf; std::size_t idx = 0; float store = 0; };
            struct Allpass { std::vector<float> buf; std::size_t idx = 0; };
            std::vector<Comb> combs;
            std::vector<Allpass> aps;
            for (int t : combBase) combs.push_back ({ std::vector<float> ((std::size_t) (t * scale) + (std::size_t) (ci * 23), 0.0f), 0, 0.0f });
            for (int t : apBase)   aps.push_back   ({ std::vector<float> ((std::size_t) (t * scale) + (std::size_t) (ci * 11), 0.0f), 0 });

            auto& out = result[(std::size_t) ci];
            out.assign (outLen, 0.0f);
            const auto& input = seg[(std::size_t) ci];

            for (std::size_t i = 0; i < outLen; ++i)
            {
                const float x = (i < input.size() ? input[i] : 0.0f) * 0.22f;
                float sum = 0.0f;
                for (auto& c : combs)
                {
                    const float y = c.buf[c.idx];
                    c.store = y * (1.0f - damp) + c.store * damp;
                    c.buf[c.idx] = x + c.store * feedback;
                    c.idx = (c.idx + 1) % c.buf.size();
                    sum += y;
                }
                float v = sum;
                for (auto& a : aps)
                {
                    const float bufOut = a.buf[a.idx];
                    const float y = -v + bufOut;
                    a.buf[a.idx] = v + bufOut * 0.5f;
                    a.idx = (a.idx + 1) % a.buf.size();
                    v = y;
                }
                out[i] = v * 0.32f;
            }
        }
        return result;
    }

    // Eco con feedback y filtro en el loop. Wet sin dry, con cola.
    inline std::array<std::vector<float>, 2> echoWet (
        const std::array<std::vector<float>, 2>& seg, double sr,
        std::size_t delaySamples, float feedback, double tailSec, bool darken)
    {
        const std::size_t outLen = seg[0].size() + (std::size_t) (sr * tailSec);
        std::array<std::vector<float>, 2> result;
        for (int ci = 0; ci < 2; ++ci)
        {
            const auto& input = seg[(std::size_t) ci];
            auto& out = result[(std::size_t) ci];
            out.assign (outLen, 0.0f);
            std::vector<float> line (std::max<std::size_t> (1, delaySamples), 0.0f);
            std::size_t idx = 0;
            float lp = 0.0f;
            const float coef = darken ? 0.35f : 0.12f;
            for (std::size_t i = 0; i < outLen; ++i)
            {
                const float x = i < input.size() ? input[i] : 0.0f;
                const float delayed = line[idx];
                lp += coef * (delayed - lp);
                line[idx] = x + lp * feedback;
                idx = (idx + 1) % line.size();
                out[i] = delayed;
            }
        }
        return result;
    }

    // Pitch shift que conserva la duracion: resamplea mas lento (baja el tono)
    // y recomprime con WSOLA buscando el empalme que mejor correlaciona.
    inline std::array<std::vector<float>, 2> pitchShift (
        const std::array<std::vector<float>, 2>& seg, double ratio)
    {
        if (ratio >= 0.99)
            return seg;

        const int grain = 1024, synHop = 256, overlap = grain - synHop, tol = 256;
        std::vector<float> win ((std::size_t) grain);
        for (int i = 0; i < grain; ++i)
            win[(std::size_t) i] = 0.5f - 0.5f * std::cos (2.0f * (float) kPi * (float) i / (float) (grain - 1));

        std::array<std::vector<float>, 2> result;
        for (int ci = 0; ci < 2; ++ci)
        {
            const auto& input = seg[(std::size_t) ci];
            const std::size_t slowLen = (std::size_t) ((double) input.size() / ratio);
            std::vector<float> slow (slowLen);
            for (std::size_t i = 0; i < slowLen; ++i)
                slow[i] = interp (input, (double) i * ratio);

            std::vector<float> out (input.size(), 0.0f), norm (input.size(), 0.0f);
            double anaPos = 0.0;
            long prevAnaPos = -1;

            for (std::size_t synPos = 0; synPos < input.size(); synPos += (std::size_t) synHop)
            {
                long pos = std::lround (anaPos);
                if (prevAnaPos >= 0)
                {
                    const long natStart = prevAnaPos + synHop;
                    double best = -1e30;
                    long bestOff = 0;
                    for (long off = -tol; off <= tol; off += 4)
                    {
                        const long cand = pos + off;
                        if (cand < 0 || cand + overlap >= (long) slowLen
                            || natStart + overlap >= (long) slowLen)
                            continue;
                        double dot = 0.0;
                        for (int i = 0; i < overlap; i += 2)
                            dot += (double) slow[(std::size_t) (cand + i)] * slow[(std::size_t) (natStart + i)];
                        if (dot > best) { best = dot; bestOff = off; }
                    }
                    pos += bestOff;
                }
                pos = std::max (0L, std::min (pos, std::max (0L, (long) slowLen - grain)));
                for (int i = 0; i < grain; ++i)
                {
                    const std::size_t o = synPos + (std::size_t) i;
                    if (o >= input.size()) break;
                    out[o]  += slow[(std::size_t) pos + (std::size_t) i] * win[(std::size_t) i];
                    norm[o] += win[(std::size_t) i];
                }
                prevAnaPos = pos;
                anaPos += synHop / ratio;
            }
            for (std::size_t i = 0; i < out.size(); ++i)
                if (norm[i] > 0.001f) out[i] /= norm[i];
            result[(std::size_t) ci] = std::move (out);
        }
        return result;
    }

    inline void applyRegion (StereoBuffer& out, const StereoBuffer& src,
                             const Region& region, double bpm)
    {
        const double sr = src.sampleRate;
        const std::size_t s = (std::size_t) std::max (0.0, std::floor (region.start * sr));
        const std::size_t e = std::min (src.length(), (std::size_t) std::floor (region.end * sr));
        if (e <= s || e - s < 64)
            return;

        std::array<std::vector<float>, 2> seg;
        for (int c = 0; c < 2; ++c)
            seg[(std::size_t) c].assign (src.ch[(std::size_t) c].begin() + (long) s,
                                         src.ch[(std::size_t) c].begin() + (long) e);

        const float mix = region.mix;
        const float p = region.param;
        const double beat = 60.0 / bpm;

        auto replace = [&] (const std::array<std::vector<float>, 2>& wet)
        {
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = 0; i < seg[(std::size_t) c].size(); ++i)
                    out.ch[(std::size_t) c][s + i] =
                        seg[(std::size_t) c][i] * (1.0f - mix) + wet[(std::size_t) c][i] * mix;
        };
        auto addTail = [&] (const std::array<std::vector<float>, 2>& wet, float gain)
        {
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = 0; i < wet[(std::size_t) c].size() && s + i < out.length(); ++i)
                    out.ch[(std::size_t) c][s + i] += wet[(std::size_t) c][i] * gain;
        };

        switch (region.effect)
        {
            case Effect::Reverse:
            {
                auto rev = seg;
                for (auto& c : rev) std::reverse (c.begin(), c.end());
                fadeEdges (rev, sr, 25.0);
                const auto wet = reverbWet (rev, sr, 0.35 + 0.6 * p, 1.6);
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < wet[(std::size_t) c].size() && s + i < out.length(); ++i)
                    {
                        if (i < seg[(std::size_t) c].size())
                            out.ch[(std::size_t) c][s + i] =
                                seg[(std::size_t) c][i] * (1.0f - mix) + wet[(std::size_t) c][i] * mix;
                        else
                            out.ch[(std::size_t) c][s + i] += wet[(std::size_t) c][i] * mix;
                    }
                break;
            }
            case Effect::Stutter:
            {
                const int divisions[] = { 2, 3, 4, 6, 8, 12, 16, 24 };
                const int div = divisions[std::min (7, (int) (p * 8))];
                const std::size_t sliceLen = std::max<std::size_t> (256, (std::size_t) (sr * beat / div));
                std::array<std::vector<float>, 2> wet;
                for (int c = 0; c < 2; ++c)
                {
                    auto& w = wet[(std::size_t) c];
                    const auto& in = seg[(std::size_t) c];
                    w.resize (in.size());
                    for (std::size_t i = 0; i < in.size(); ++i)
                        w[i] = in[i % sliceLen];
                    const std::size_t f = (std::size_t) (sr * 0.004);
                    for (std::size_t r = sliceLen; r < in.size(); r += sliceLen)
                        for (std::size_t i = 0; i < f && r + i < in.size(); ++i)
                            w[r + i] *= (float) i / (float) f;
                }
                fadeEdges (wet, sr, 5.0);
                replace (wet);
                break;
            }
            case Effect::Tape:
            {
                std::array<std::vector<float>, 2> wet;
                for (int c = 0; c < 2; ++c)
                {
                    const auto& in = seg[(std::size_t) c];
                    auto& w = wet[(std::size_t) c];
                    w.resize (in.size());
                    double pos = 0.0;
                    const double curve = 1.2 + 2.2 * p;
                    for (std::size_t i = 0; i < in.size(); ++i)
                    {
                        const double t = (double) i / (double) in.size();
                        const double rate = std::exp (std::log (0.02) * std::pow (t, curve));
                        w[i] = interp (in, pos);
                        pos += rate;
                    }
                }
                fadeEdges (wet, sr, 15.0);
                replace (wet);
                break;
            }
            case Effect::Demon:
            {
                const double semis = 5.0 + 7.0 * p;
                auto wet = pitchShift (seg, std::pow (2.0, -semis / 12.0));
                for (int c = 0; c < 2; ++c)
                {
                    wet[(std::size_t) c] = biquad (wet[(std::size_t) c], sr, FilterType::Lowpass, 3200.0, 0.7);
                    for (auto& v : wet[(std::size_t) c])
                        v = std::tanh (v * 1.6f) * 0.85f;
                }
                replace (wet);
                break;
            }
            case Effect::Doubler:
            {
                std::array<std::vector<float>, 2> wet;
                for (int c = 0; c < 2; ++c)
                {
                    wet[(std::size_t) c].resize (seg[(std::size_t) c].size());
                    const double base = (c == 0 ? 0.011 : 0.017) * (0.6 + 0.9 * p);
                    for (std::size_t i = 0; i < seg[(std::size_t) c].size(); ++i)
                    {
                        const double mod = 0.0035 * std::sin (2.0 * kPi * 0.55 * ((double) i / sr)
                                                              + (c ? 2.1 : 0.0));
                        const double d = std::max (0.001, base + mod) * sr;
                        wet[(std::size_t) c][i] = interp (src.ch[(std::size_t) (1 - c)], (double) s + (double) i - d);
                    }
                }
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < seg[(std::size_t) c].size(); ++i)
                        out.ch[(std::size_t) c][s + i] =
                            seg[(std::size_t) c][i] + wet[(std::size_t) c][i] * 0.65f * mix;
                break;
            }
            case Effect::Phone:
            {
                std::array<std::vector<float>, 2> wet;
                for (int c = 0; c < 2; ++c)
                {
                    auto v = biquad (seg[(std::size_t) c], sr, FilterType::Highpass, 420.0 + 500.0 * p, 0.8);
                    v = biquad (v, sr, FilterType::Lowpass, 3400.0 - 900.0 * p, 0.8);
                    v = biquad (v, sr, FilterType::Bandpass, 1200.0, 0.6);
                    for (auto& x : v)
                        x = std::tanh (x * (1.5f + 3.0f * p)) * 1.25f;
                    wet[(std::size_t) c] = std::move (v);
                }
                replace (wet);
                break;
            }
            case Effect::Delay:
            {
                const auto dSamples = (std::size_t) (sr * beat * 0.75); // corchea con punto
                addTail (echoWet (seg, sr, dSamples, 0.25f + 0.45f * p, 2.6, false), 0.75f * mix);
                break;
            }
            case Effect::Throw:
            {
                const auto dSamples = (std::size_t) (sr * beat * 0.75);
                // El dry se agacha un poco para que el eco "salga" de la frase.
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < seg[(std::size_t) c].size(); ++i)
                        out.ch[(std::size_t) c][s + i] = seg[(std::size_t) c][i] * (1.0f - 0.35f * mix);
                addTail (echoWet (seg, sr, dSamples, 0.45f + 0.4f * p, 2.6, true), 0.9f * mix);
                break;
            }
            case Effect::Reverb:
            {
                addTail (reverbWet (seg, sr, p, 2.8), 0.85f * mix);
                break;
            }
        }
    }
} // namespace detail

// Renderiza todas las zonas sobre una copia del audio capturado.
// El resultado puede ser mas largo que la captura por las colas de los efectos.
inline StereoBuffer renderRegions (const StereoBuffer& src,
                                   std::vector<Region> regions, double bpm)
{
    std::size_t extra = 0;
    for (const auto& r : regions)
    {
        const auto need = (std::size_t) std::ceil ((r.end + effectTail (r.effect)) * src.sampleRate);
        if (need > src.length() + extra)
            extra = need - src.length();
    }

    StereoBuffer out;
    out.sampleRate = src.sampleRate;
    for (int c = 0; c < 2; ++c)
    {
        out.ch[(std::size_t) c].assign (src.length() + extra, 0.0f);
        std::copy (src.ch[(std::size_t) c].begin(), src.ch[(std::size_t) c].end(),
                   out.ch[(std::size_t) c].begin());
    }

    std::sort (regions.begin(), regions.end(),
               [] (const Region& a, const Region& b) { return a.start < b.start; });
    for (const auto& r : regions)
        detail::applyRegion (out, src, r, bpm);

    // Limitador suave para que nada clipee al sumar colas.
    for (auto& c : out.ch)
        for (auto& v : c)
            if (std::abs (v) > 0.98f)
                v = std::copysign (0.98f + 0.02f * std::tanh ((std::abs (v) - 0.98f) * 8.0f), v);

    return out;
}

} // namespace trazo
