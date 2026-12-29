#pragma once
// TRAZO V4 — motor de efectos offline, calidad de estudio.
// Es el toque final creativo sobre una voz YA mezclada: reverse reverb,
// delays creativos, detalle tipo Feid. Todo se renderiza offline (sin
// limite de CPU de tiempo real), con crossfades en los bordes de cada
// zona para cero clicks, niveles parejos y limitador suave final.
// Sin dependencias de JUCE para poder probarlo solo (Tests/dsp_test.cpp).

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

namespace trazo
{

inline constexpr double kPi = 3.14159265358979323846;

// Los primeros 9 valores conservan el orden de V1/V2 para que los
// proyectos guardados carguen igual. Los nuevos van al final.
enum class Effect
{
    Throw, Reverse, Stutter, Tape, Demon, Doubler, Phone, Delay, Reverb,
    Swell, Filter, Pan, Gate, Crush, Octave
};

inline constexpr int kNumEffects = 15;

inline Effect effectFromIndex (int i)
{
    return (Effect) std::max (0, std::min (kNumEffects - 1, i));
}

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
        case Effect::Swell:   return "SWELL";
        case Effect::Filter:  return "FILTER";
        case Effect::Pan:     return "PAN";
        case Effect::Gate:    return "GATE";
        case Effect::Crush:   return "CRUSH";
        case Effect::Octave:  return "OCTAVA";
    }
    return "?";
}

// Ajuste recordado de un efecto: mix + 3 parametros (0..1).
struct EffectSettings
{
    float mix = 0.85f;
    std::array<float, 3> params { 0.5f, 0.5f, 0.5f };
};

inline EffectSettings defaultSettings (Effect e)
{
    // Defaults musicales: al pintar sin tocar knobs ya suena a disco,
    // no exagerado. El detalle creativo marca transiciones, no tapa.
    EffectSettings s;
    switch (e)
    {
        case Effect::Swell:   s = { 0.65f, { 0.62f, 0.55f, 0.375f } }; break; // 1 compas, gap 30 ms
        case Effect::Reverse: s = { 0.75f, { 0.55f, 0.55f, 0.15f } }; break;
        case Effect::Throw:   s = { 0.70f, { 0.10f, 0.50f, 0.50f } }; break;
        case Effect::Delay:   s = { 0.45f, { 0.10f, 0.42f, 0.70f } }; break;
        case Effect::Stutter: s = { 0.85f, { 0.50f, 0.35f, 0.40f } }; break;
        case Effect::Gate:    s = { 0.85f, { 0.50f, 0.55f, 0.10f } }; break;
        case Effect::Filter:  s = { 0.90f, { 0.35f, 0.45f, 0.15f } }; break;
        case Effect::Tape:    s = { 0.90f, { 0.50f, 0.30f, 0.35f } }; break;
        case Effect::Demon:   s = { 0.80f, { 0.58f, 0.40f, 0.35f } }; break;
        case Effect::Doubler: s = { 0.45f, { 0.50f, 0.45f, 0.55f } }; break;
        case Effect::Phone:   s = { 0.85f, { 0.50f, 0.45f, 0.50f } }; break;
        case Effect::Pan:     s = { 0.80f, { 0.40f, 0.75f, 0.20f } }; break;
        case Effect::Crush:   s = { 0.55f, { 0.55f, 0.40f, 0.55f } }; break;
        case Effect::Reverb:  s = { 0.45f, { 0.55f, 0.55f, 0.30f } }; break;
        case Effect::Octave:  s = { 0.45f, { 0.15f, 0.50f, 0.50f } }; break; // abajo: peso
    }
    return s;
}

inline const char* effectParamName (Effect e, int index)
{
    static const char* names[kNumEffects][3] = {
        { "Division",  "Feedback",   "Tono"       }, // Throw
        { "Largo",     "Tono",       "Tremolo"    }, // Reverse
        { "Rate",      "Gate",       "Build"      }, // Stutter
        { "Frenada",   "Wow",        "Saturacion" }, // Tape
        { "Semitonos", "Formante",   "Saturacion" }, // Demon
        { "Ancho",     "Detune",     "Modulacion" }, // Doubler
        { "Suciedad",  "Resonancia", "Ancho banda"}, // Phone
        { "Division",  "Feedback",   "Ping-pong"  }, // Delay
        { "Tamano",    "Tono",       "Predelay"   }, // Reverb
        { "Largo",     "Tono",       "Gap"        }, // Swell
        { "Corte",     "Resonancia", "Modo"       }, // Filter
        { "Velocidad", "Ancho",      "Forma"      }, // Pan
        { "Rate",      "Apertura",   "Patron"     }, // Gate
        { "Bits",      "Downsample", "Tono"       }, // Crush
        { "Octava",    "Tono",       "Ancho"      }  // Octave
    };
    return names[(int) e][std::max (0, std::min (2, index))];
}

// Presets TRAZO: punto de partida musical por efecto. Aplicar uno
// ajusta el efecto seleccionado (y la zona seleccionada si la hay).
struct Preset
{
    const char* name;
    Effect effect;
    EffectSettings settings;
};

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
        { "Entrada de cristal", Effect::Swell,   { 0.65f, { 0.62f, 0.62f, 0.375f } } },
        { "Entrada profunda",   Effect::Swell,   { 0.75f, { 0.90f, 0.38f, 0.50f } } },
        { "Respiro corto",      Effect::Swell,   { 0.55f, { 0.12f, 0.55f, 0.25f } } },
        { "Throw de coro",      Effect::Throw,   { 0.75f, { 0.10f, 0.55f, 0.45f } } },
        { "Eco que florece",    Effect::Delay,   { 0.50f, { 0.62f, 0.55f, 0.85f } } },
        { "Reverb que florece", Effect::Reverb,  { 0.50f, { 0.62f, 0.50f, 0.55f } } },
        { "Sombra",             Effect::Demon,   { 0.70f, { 0.42f, 0.55f, 0.30f } } },
        { "Peso",               Effect::Octave,  { 0.50f, { 0.15f, 0.42f, 0.35f } } },
        { "Brillo",             Effect::Octave,  { 0.38f, { 0.50f, 0.65f, 0.70f } } },
        { "Telefono roto",      Effect::Phone,   { 0.92f, { 0.72f, 0.65f, 0.30f } } },
        { "Stutter de transicion", Effect::Stutter, { 0.88f, { 0.62f, 0.30f, 0.65f } } },
        { "Doble de coro",      Effect::Doubler, { 0.55f, { 0.62f, 0.40f, 0.65f } } },
    };
    return list;
}

namespace detail
{
    inline float clamp01 (float v) { return std::max (0.0f, std::min (1.0f, v)); }

    // Divisiones de delay/throw en fracciones de negra (beat).
    inline double divisionBeats (float p)
    {
        const double divs[4] = { 0.75, 0.5, 1.0, 1.5 }; // corchea c/punto, corchea, negra, negra c/punto
        return divs[std::min (3, (int) (clamp01 (p) * 4.0f))];
    }
    // Rates de stutter/gate/pan en fracciones de negra.
    inline double rateBeats (float p)
    {
        const double rates[4] = { 0.5, 0.25, 0.125, 0.0625 }; // 1/8, 1/16, 1/32, 1/64
        return rates[std::min (3, (int) (clamp01 (p) * 4.0f))];
    }
    // Largo del swell en negras: 1 tiempo, 2 tiempos, 1 y 2 compases.
    inline double swellBeats (float p)
    {
        return p < 0.25f ? 1.0 : (p < 0.50f ? 2.0 : (p < 0.75f ? 4.0 : 8.0));
    }
    // Gap del swell: silencio entre el pico y el ataque (0..80 ms).
    inline double swellGapSeconds (float p) { return clamp01 (p) * 0.080; }
} // namespace detail

// Valor legible de un parametro para la UI (ej. "1/16", "-7 st", "6 bits").
inline std::string effectParamDisplay (Effect e, int index, float value)
{
    const float p = detail::clamp01 (value);
    char buf[32];
    auto pct = [&] { std::snprintf (buf, sizeof (buf), "%d%%", (int) std::lround (p * 100.0f)); return std::string (buf); };

    if ((e == Effect::Throw || e == Effect::Delay) && index == 0)
    {
        const char* names[4] = { "3/16", "1/8", "1/4", "3/8" };
        return names[std::min (3, (int) (p * 4.0f))];
    }
    if ((e == Effect::Stutter || e == Effect::Gate || e == Effect::Pan) && index == 0)
    {
        const char* names[4] = { "1/8", "1/16", "1/32", "1/64" };
        return names[std::min (3, (int) (p * 4.0f))];
    }
    if (e == Effect::Swell && index == 0)
        return p < 0.25f ? "1 tiempo" : (p < 0.50f ? "2 tiempos"
               : (p < 0.75f ? "1 compas" : "2 compases"));
    if (e == Effect::Swell && index == 2)
    {
        std::snprintf (buf, sizeof (buf), "%d ms", (int) std::lround (p * 80.0f));
        return buf;
    }
    if (e == Effect::Octave && index == 0)
        return p < 0.34f ? "-12 st" : (p < 0.67f ? "+12 st" : "Ambas");
    if (e == Effect::Demon && index == 0)
    {
        std::snprintf (buf, sizeof (buf), "-%d st", (int) std::lround (p * 12.0f));
        return buf;
    }
    if (e == Effect::Crush && index == 0)
    {
        std::snprintf (buf, sizeof (buf), "%d bits", (int) std::lround (16.0f - p * 14.0f));
        return buf;
    }
    if (e == Effect::Crush && index == 1)
    {
        std::snprintf (buf, sizeof (buf), "x%d", (int) std::lround (1.0f + p * p * 31.0f));
        return buf;
    }
    if (e == Effect::Filter && index == 2)
        return p < 0.34f ? "LP cierra" : (p < 0.67f ? "BP barre" : "HP abre");
    if (e == Effect::Gate && index == 2)
        return p < 0.34f ? "Recto" : (p < 0.67f ? "Contratiempo" : "3-3-2");
    if (e == Effect::Pan && index == 2)
        return p < 0.34f ? "Suave" : (p < 0.67f ? "Triangulo" : "Cuadrada");
    return pct();
}

// Segundos de cola despues de la zona (segun parametros, con margen).
inline double effectTail (Effect e, const std::array<float, 3>& params)
{
    switch (e)
    {
        case Effect::Throw:   return 3.4;
        case Effect::Delay:   return 3.4;
        case Effect::Reverse: return 1.2 + 1.6 * params[0];
        case Effect::Reverb:  return 1.4 + 3.2 * params[0];
        case Effect::Swell:   return 0.15;
        case Effect::Doubler: return 0.06;
        default:              return 0.0;
    }
}

struct Region
{
    Effect effect = Effect::Swell;
    double start = 0.0;  // segundos desde el inicio de la captura
    double end   = 0.0;
    float  mix   = 0.85f;
    std::array<float, 3> params { 0.5f, 0.5f, 0.5f }; // snapshot al pintar
};

struct StereoBuffer
{
    double sampleRate = 44100.0;
    std::array<std::vector<float>, 2> ch;

    std::size_t length() const { return ch[0].size(); }
    double duration() const { return sampleRate > 0 ? (double) length() / sampleRate : 0.0; }
};

// Goma: despinta el rango [start,end] recortando y partiendo zonas.
// Una zona atravesada por el medio queda en dos; las tocadas en un
// borde se acortan; las cubiertas desaparecen. El resto no se toca.
inline std::vector<Region> eraseRange (const std::vector<Region>& regions,
                                       double start, double end)
{
    if (end <= start)
        return regions;
    std::vector<Region> out;
    for (const auto& r : regions)
    {
        if (r.end <= start || r.start >= end)
        {
            out.push_back (r);
            continue;
        }
        if (r.start < start)
        {
            Region left = r;
            left.end = start;
            if (left.end - left.start > 0.01)
                out.push_back (left);
        }
        if (r.end > end)
        {
            Region right = r;
            right.start = end;
            if (right.end - right.start > 0.01)
                out.push_back (right);
        }
    }
    return out;
}

// Segundos de audio que el render necesita ANTES del inicio de la
// captura (el swell crece antes de la palabra pintada).
inline double renderPreRollSeconds (const std::vector<Region>& regions, double bpm)
{
    const double beat = bpm > 0.0 ? 60.0 / bpm : 0.5;
    double need = 0.0;
    for (const auto& r : regions)
        if (r.effect == Effect::Swell)
            need = std::max (need, detail::swellBeats (r.params[0]) * beat
                                   + detail::swellGapSeconds (r.params[2]) - r.start);
    return std::max (0.0, need);
}

namespace detail
{
    inline float lerp (float a, float b, float t) { return a + (b - a) * t; }

    // Interpolacion cubica Catmull-Rom: resampleos y delays modulados
    // sin el aliasing ni la aspereza de la lineal.
    inline float cubic (const std::vector<float>& a, double pos)
    {
        if (pos < 0.0 || pos >= (double) a.size())
            return 0.0f;
        const long i = (long) pos;
        const float f = (float) (pos - (double) i);
        auto at = [&] (long k) -> float
        {
            return (k < 0 || k >= (long) a.size()) ? 0.0f : a[(std::size_t) k];
        };
        const float x0 = at (i - 1), x1 = at (i), x2 = at (i + 1), x3 = at (i + 2);
        return x1 + 0.5f * f * (x2 - x0
               + f * (2.0f * x0 - 5.0f * x1 + 4.0f * x2 - x3
               + f * (3.0f * (x1 - x2) + x3 - x0)));
    }

    inline float softClip (float x, float drive)
    {
        return std::tanh (x * drive) / std::tanh (drive);
    }

    // Ganancia de crossfade coseno alzado: 0 en los bordes, 1 adentro.
    inline float edgeGain (std::size_t i, std::size_t len, std::size_t fade)
    {
        if (fade == 0 || len == 0)
            return 1.0f;
        float g = 1.0f;
        if (i < fade)
            g = std::min (g, 0.5f - 0.5f * std::cos ((float) kPi * (float) i / (float) fade));
        if (i + fade >= len)
            g = std::min (g, 0.5f - 0.5f * std::cos ((float) kPi * (float) (len - 1 - i) / (float) fade));
        return g;
    }

    enum class FilterType { Lowpass, Highpass, Bandpass, Peaking };

    struct Biquad
    {
        double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        double x1 = 0, x2 = 0, y1 = 0, y2 = 0;

        void set (FilterType type, double sr, double freq, double q, double gainDb = 0.0)
        {
            freq = std::max (20.0, std::min (sr * 0.45, freq));
            const double w = 2.0 * kPi * freq / sr;
            const double alpha = std::sin (w) / (2.0 * std::max (0.1, q));
            const double cw = std::cos (w);
            double bb0, bb1, bb2;
            const double a0 = 1.0 + alpha;
            if (type == FilterType::Lowpass)       { bb0 = (1 - cw) / 2; bb1 = 1 - cw;    bb2 = (1 - cw) / 2; }
            else if (type == FilterType::Highpass) { bb0 = (1 + cw) / 2; bb1 = -(1 + cw); bb2 = (1 + cw) / 2; }
            else if (type == FilterType::Bandpass) { bb0 = alpha;        bb1 = 0;         bb2 = -alpha; }
            else
            {
                const double A = std::pow (10.0, gainDb / 40.0);
                bb0 = 1 + alpha * A; bb1 = -2 * cw; bb2 = 1 - alpha * A;
                b0 = bb0 / (1 + alpha / A);
                b1 = bb1 / (1 + alpha / A);
                b2 = bb2 / (1 + alpha / A);
                a1 = -2 * cw / (1 + alpha / A);
                a2 = (1 - alpha / A) / (1 + alpha / A);
                return;
            }
            b0 = bb0 / a0; b1 = bb1 / a0; b2 = bb2 / a0;
            a1 = -2 * cw / a0; a2 = (1 - alpha) / a0;
        }

        float process (float x)
        {
            const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
            x2 = x1; x1 = x; y2 = y1; y1 = y;
            return (float) y;
        }
    };

    inline std::vector<float> filtered (const std::vector<float>& input, double sr,
                                        FilterType type, double freq, double q)
    {
        Biquad b;
        b.set (type, sr, freq, q);
        std::vector<float> out (input.size());
        for (std::size_t i = 0; i < input.size(); ++i)
            out[i] = b.process (input[i]);
        return out;
    }

    struct OnePole
    {
        float state = 0.0f;
        float coef = 0.2f; // 1 = abierto
        void setFreq (double sr, double freq)
        {
            coef = (float) (1.0 - std::exp (-2.0 * kPi * freq / sr));
        }
        float process (float x)
        {
            state += coef * (x - state);
            return state;
        }
    };

    // ------------------------------------------------ reverb FDN premium
    // Red de 8 lineas con matriz de Hadamard (difusion total sin
    // resonancias metalicas), damping dependiente de la frecuencia,
    // modulacion lenta en cada linea (sin chorus audible, mata el
    // ringing), difusores allpass a la entrada y salida estereo ancha.
    inline std::array<std::vector<float>, 2> fdnReverb (
        const std::array<std::vector<float>, 2>& seg, double sr,
        float size, float tone, double predelaySec, double tailSec)
    {
        constexpr int N = 8;
        const double baseMs[N] = { 29.7, 31.9, 37.1, 41.3, 43.7, 47.3, 53.9, 59.3 };
        const double scale = 0.55 + 1.35 * size;              // plate -> hall
        const double rt60 = 0.7 + 3.6 * size * size + 0.8 * size;
        const std::size_t outLen = seg[0].size() + (std::size_t) (sr * tailSec);

        struct Line
        {
            std::vector<float> buf;
            std::size_t write = 0;
            double delay = 0.0;      // samples
            float feedback = 0.7f;
            OnePole damp;
            double lfoPhase = 0.0, lfoRate = 0.2;
        };
        std::vector<Line> lines ((std::size_t) N);
        for (int i = 0; i < N; ++i)
        {
            auto& l = lines[(std::size_t) i];
            l.delay = baseMs[i] * 0.001 * scale * sr;
            l.buf.assign ((std::size_t) (l.delay + sr * 0.01) + 8, 0.0f);
            const double g = std::pow (10.0, -3.0 * (l.delay / sr) / rt60);
            l.feedback = (float) std::max (0.30, std::min (0.94, g));
            // Tono: damping mas cerrado = cola mas oscura y cara.
            l.damp.setFreq (sr, 1800.0 + 9000.0 * tone);
            l.lfoPhase = i * 1.37;
            l.lfoRate = 0.11 + 0.035 * i;
        }

        // Difusores de entrada (allpass encadenados por canal).
        struct Allpass
        {
            std::vector<float> buf;
            std::size_t idx = 0;
            float process (float x)
            {
                const float delayed = buf[idx];
                const float y = -0.55f * x + delayed;
                buf[idx] = x + 0.55f * delayed;
                idx = (idx + 1) % buf.size();
                return y;
            }
        };
        const double apMs[3] = { 4.7, 9.3, 15.1 };
        std::array<std::vector<Allpass>, 2> diffusers;
        for (int c = 0; c < 2; ++c)
            for (double ms : apMs)
            {
                Allpass ap;
                ap.buf.assign ((std::size_t) (ms * 0.001 * sr * (0.7 + scale * 0.4)) + 4, 0.0f);
                diffusers[(std::size_t) c].push_back (std::move (ap));
            }

        const std::size_t preLen = (std::size_t) (sr * predelaySec);
        std::vector<float> preL (std::max<std::size_t> (1, preLen), 0.0f);
        std::vector<float> preR (std::max<std::size_t> (1, preLen), 0.0f);
        std::size_t preIdx = 0;

        // Entrada: HP suave para que la cola no embarre los graves.
        Biquad hpL, hpR;
        hpL.set (FilterType::Highpass, sr, 140.0, 0.7);
        hpR.set (FilterType::Highpass, sr, 140.0, 0.7);

        std::array<std::vector<float>, 2> result;
        result[0].assign (outLen, 0.0f);
        result[1].assign (outLen, 0.0f);

        const float inGain = 0.32f;
        const float outGain = 0.55f;
        Biquad outHpL, outHpR;
        outHpL.set (FilterType::Highpass, sr, 110.0, 0.7);
        outHpR.set (FilterType::Highpass, sr, 110.0, 0.7);
        OnePole outLpL, outLpR;
        outLpL.setFreq (sr, 5200.0 + 8200.0 * tone);
        outLpR.setFreq (sr, 5200.0 + 8200.0 * tone);

        for (std::size_t i = 0; i < outLen; ++i)
        {
            float inL = i < seg[0].size() ? hpL.process (seg[0][i]) : 0.0f;
            float inR = i < seg[1].size() ? hpR.process (seg[1][i]) : 0.0f;
            for (auto& ap : diffusers[0]) inL = ap.process (inL);
            for (auto& ap : diffusers[1]) inR = ap.process (inR);

            const float dryPreL = preL[preIdx], dryPreR = preR[preIdx];
            preL[preIdx] = inL;
            preR[preIdx] = inR;
            preIdx = (preIdx + 1) % preL.size();
            const float feedL = preLen > 0 ? dryPreL : inL;
            const float feedR = preLen > 0 ? dryPreR : inR;

            // Leer lineas (con modulacion) y mezclar con Hadamard.
            float v[N];
            for (int k = 0; k < N; ++k)
            {
                auto& l = lines[(std::size_t) k];
                const double mod = std::sin (l.lfoPhase
                                             + 2.0 * kPi * l.lfoRate * (double) i / sr)
                                   * 0.00035 * sr;
                const double readPos = (double) l.write - l.delay + mod;
                const long base = (long) std::floor (readPos);
                const float frac = (float) (readPos - (double) base);
                auto at = [&] (long p) -> float
                {
                    const long m = (long) l.buf.size();
                    return l.buf[(std::size_t) ((p % m + m) % m)];
                };
                const float x0 = at (base - 1), x1 = at (base),
                            x2 = at (base + 1), x3 = at (base + 2);
                v[k] = x1 + 0.5f * frac * (x2 - x0
                       + frac * (2.0f * x0 - 5.0f * x1 + 4.0f * x2 - x3
                       + frac * (3.0f * (x1 - x2) + x3 - x0)));
            }
            float outL = 0.0f, outR = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                outL += v[k] * ((k % 2 == 0) ? 1.0f : -0.72f);
                outR += v[k] * ((k % 2 == 0) ? -0.72f : 1.0f);
            }
            // FWHT (Hadamard rapido) normalizado.
            for (int step = 1; step < N; step <<= 1)
                for (int k = 0; k < N; k += step << 1)
                    for (int j = 0; j < step; ++j)
                    {
                        const float a = v[k + j], b = v[k + j + step];
                        v[k + j] = a + b;
                        v[k + j + step] = a - b;
                    }
            const float norm = 1.0f / std::sqrt ((float) N);
            for (int k = 0; k < N; ++k)
            {
                auto& l = lines[(std::size_t) k];
                const float feed = (k % 2 == 0 ? feedL : feedR) * inGain;
                l.buf[l.write] = feed + l.damp.process (v[k] * norm) * l.feedback;
                l.write = (l.write + 1) % l.buf.size();
            }
            result[0][i] = outLpL.process (outHpL.process (outL)) * outGain * 0.42f;
            result[1][i] = outLpR.process (outHpR.process (outR)) * outGain * 0.42f;
        }
        return result;
    }

    // ------------------------------------------ eco creativo ping-pong
    // Delay estereo con cross-feedback (ping-pong), filtro y saturacion
    // suave en el loop, y ducking: el eco se agacha solo cuando la voz
    // suena, para no taparla nunca. Devuelve solo el wet con cola.
    inline std::array<std::vector<float>, 2> echoWet (
        const std::array<std::vector<float>, 2>& seg,
        const StereoBuffer& src, std::size_t srcStart,
        double sr, std::size_t delaySamples, float feedback, float tone,
        float pingpong, double tailSec, float duckAmount)
    {
        const std::size_t outLen = seg[0].size() + (std::size_t) (sr * tailSec);
        std::array<std::vector<float>, 2> result;
        result[0].assign (outLen, 0.0f);
        result[1].assign (outLen, 0.0f);

        const std::size_t lineLen = std::max<std::size_t> (1, delaySamples);
        std::array<std::vector<float>, 2> lines;
        lines[0].assign (lineLen, 0.0f);
        lines[1].assign (lineLen, 0.0f);
        std::size_t idx = 0;
        OnePole lp[2];
        Biquad hp[2];
        for (int c = 0; c < 2; ++c)
        {
            lp[c].setFreq (sr, 1400.0 + 3600.0 * tone); // techo 5 kHz
            hp[c].set (FilterType::Highpass, sr, 300.0, 0.7);
        }

        // Envolvente del dry para el ducking (ataque rapido, release musical).
        float env = 0.0f;
        const float attack = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
        const float release = (float) (1.0 - std::exp (-1.0 / (0.19 * sr)));

        for (std::size_t i = 0; i < outLen; ++i)
        {
            const float dryNow = (srcStart + i < src.length())
                ? std::max (std::abs (src.ch[0][srcStart + i]),
                            std::abs (src.ch[1][srcStart + i]))
                : 0.0f;
            env += (dryNow > env ? attack : release) * (dryNow - env);
            const float duck = 1.0f - duckAmount
                               * std::min (1.0f, env * 2.4f);

            float delayed[2] = { lines[0][idx], lines[1][idx] };
            for (int c = 0; c < 2; ++c)
            {
                const float in = i < seg[(std::size_t) c].size()
                                     ? seg[(std::size_t) c][i] : 0.0f;
                const float cross = delayed[1 - c];
                float fb = lerp (delayed[c], cross, pingpong);
                fb = hp[c].process (lp[c].process (fb));
                fb = softClip (fb, 1.35f);
                lines[(std::size_t) c][idx] = in + fb * feedback;
                result[(std::size_t) c][i] = delayed[c] * duck;
            }
            idx = (idx + 1) % lineLen;
        }
        return result;
    }

    // Pitch shift que conserva la duracion, estereo-linkeado (la misma
    // posicion de analisis para L y R: la imagen no se desarma) con
    // WSOLA y grano grande para voces.
    inline std::array<std::vector<float>, 2> pitchShift (
        const std::array<std::vector<float>, 2>& seg, double ratio)
    {
        if ((ratio > 0.995 && ratio < 1.005) || ratio <= 0.05 || ratio > 4.0)
            return seg;

        const int grain = 2048, synHop = 512, overlap = grain - synHop, tol = 512;
        std::vector<float> win ((std::size_t) grain);
        for (int i = 0; i < grain; ++i)
            win[(std::size_t) i] = 0.5f - 0.5f * std::cos (2.0f * (float) kPi * (float) i / (float) (grain - 1));

        const std::size_t inLen = seg[0].size();
        const std::size_t slowLen = (std::size_t) ((double) inLen / ratio);
        std::array<std::vector<float>, 2> slow;
        for (int c = 0; c < 2; ++c)
        {
            slow[(std::size_t) c].resize (slowLen);
            for (std::size_t i = 0; i < slowLen; ++i)
                slow[(std::size_t) c][i] = cubic (seg[(std::size_t) c], (double) i * ratio);
        }

        std::array<std::vector<float>, 2> result;
        std::vector<float> norm (inLen, 0.0f);
        for (int c = 0; c < 2; ++c)
            result[(std::size_t) c].assign (inLen, 0.0f);

        double anaPos = 0.0;
        long prevAnaPos = -1;
        for (std::size_t synPos = 0; synPos < inLen; synPos += (std::size_t) synHop)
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
                        dot += (double) slow[0][(std::size_t) (cand + i)]
                               * slow[0][(std::size_t) (natStart + i)];
                    if (dot > best) { best = dot; bestOff = off; }
                }
                pos += bestOff;
            }
            pos = std::max (0L, std::min (pos, std::max (0L, (long) slowLen - grain)));
            for (int i = 0; i < grain; ++i)
            {
                const std::size_t o = synPos + (std::size_t) i;
                if (o >= inLen) break;
                for (int c = 0; c < 2; ++c)
                    result[(std::size_t) c][o] += slow[(std::size_t) c][(std::size_t) pos + (std::size_t) i]
                                                  * win[(std::size_t) i];
                norm[o] += win[(std::size_t) i];
            }
            prevAnaPos = pos;
            anaPos += synHop / ratio;
        }
        for (int c = 0; c < 2; ++c)
            for (std::size_t i = 0; i < inLen; ++i)
                if (norm[i] > 0.001f)
                    result[(std::size_t) c][i] /= norm[i];
        return result;
    }

    inline float peakOf (const std::array<std::vector<float>, 2>& buf)
    {
        float peak = 0.0f;
        for (const auto& c : buf)
            for (float v : c)
                peak = std::max (peak, std::abs (v));
        return peak;
    }

    inline void applyRegion (StereoBuffer& out, const StereoBuffer& src,
                             const Region& region, double bpm, std::size_t pad)
    {
        const double sr = src.sampleRate;
        const std::size_t s = (std::size_t) std::max (0.0, std::floor (region.start * sr));
        const std::size_t e = std::min (src.length(), (std::size_t) std::floor (region.end * sr));
        if (e <= s || e - s < 64)
            return;
        const std::size_t outS = s + pad;

        std::array<std::vector<float>, 2> seg;
        for (int c = 0; c < 2; ++c)
            seg[(std::size_t) c].assign (src.ch[(std::size_t) c].begin() + (long) s,
                                         src.ch[(std::size_t) c].begin() + (long) e);

        const float mix = clamp01 (region.mix);
        const float p0 = clamp01 (region.params[0]);
        const float p1 = clamp01 (region.params[1]);
        const float p2 = clamp01 (region.params[2]);
        const double beat = bpm > 0.0 ? 60.0 / bpm : 0.5;
        const std::size_t segLen = seg[0].size();
        const std::size_t fade = (std::size_t) (sr * 0.010); // 10 ms anti-click

        // Reemplazo con crossfade en los bordes: cero clicks siempre.
        auto replace = [&] (const std::array<std::vector<float>, 2>& wet)
        {
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = 0; i < segLen; ++i)
                {
                    const float g = mix * edgeGain (i, segLen, fade);
                    out.ch[(std::size_t) c][outS + i] =
                        seg[(std::size_t) c][i] * (1.0f - g)
                        + wet[(std::size_t) c][i] * g;
                }
        };
        // Suma aditiva (colas): fade-in corto, la cola decae sola.
        auto addWet = [&] (const std::array<std::vector<float>, 2>& wet, float gain)
        {
            const std::size_t inFade = (std::size_t) (sr * 0.004);
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = 0; i < wet[(std::size_t) c].size()
                     && outS + i < out.length(); ++i)
                {
                    const float g = gain * (i < inFade
                        ? 0.5f - 0.5f * std::cos ((float) kPi * (float) i / (float) inFade)
                        : 1.0f);
                    out.ch[(std::size_t) c][outS + i] += wet[(std::size_t) c][i] * g;
                }
        };

        switch (region.effect)
        {
            case Effect::Swell:
            {
                // SWELL V4 prolijo (reverse reverb de estudio):
                // fuente = SOLO la primera palabra/silaba de la zona,
                // de-essed, invertida -> reverb plate/hall 100% wet con
                // decay ~2x el largo audible -> re-invertida. El pico
                // termina "gap" ms ANTES del ataque (consonante limpia),
                // HPF 250 Hz, low-pass que abre al crecer, nivel por
                // debajo de la palabra seca y ducking si hay voz sonando.
                const double swellSec = swellBeats (p0) * beat;
                const std::size_t swellLen = std::max<std::size_t> (
                    256, (std::size_t) (sr * swellSec));
                const std::size_t gapLen = (std::size_t) (sr * swellGapSeconds (p2));

                // --- Fuente: primera palabra (max 0.6 s, corta al caer
                // la energia; salta el silencio inicial).
                const std::size_t frameLen = std::max<std::size_t> (64, (std::size_t) (sr * 0.010));
                const std::size_t maxWord = std::min (segLen, (std::size_t) (sr * 0.60));
                auto frameRms = [&] (std::size_t from)
                {
                    double sum = 0.0;
                    const std::size_t to = std::min (segLen, from + frameLen);
                    for (std::size_t i = from; i < to; ++i)
                    {
                        const double m = 0.5 * (seg[0][i] + seg[1][i]);
                        sum += m * m;
                    }
                    return std::sqrt (sum / (double) std::max<std::size_t> (1, to - from));
                };
                double peakFrameRms = 0.0;
                for (std::size_t f = 0; f < maxWord; f += frameLen)
                    peakFrameRms = std::max (peakFrameRms, frameRms (f));
                std::size_t wordStart = 0;
                while (wordStart + frameLen < maxWord
                       && frameRms (wordStart) < 0.10 * peakFrameRms)
                    wordStart += frameLen;
                std::size_t wordEnd = std::min (maxWord, wordStart + (std::size_t) (sr * 0.12));
                int quietFrames = 0;
                for (std::size_t f = wordEnd; f < maxWord; f += frameLen)
                {
                    wordEnd = std::min (maxWord, f + frameLen);
                    quietFrames = frameRms (f) < 0.22 * peakFrameRms
                                      ? quietFrames + 1 : 0;
                    if (quietFrames >= 3)
                        break;
                }
                const std::size_t wordLen = std::max<std::size_t> (256, wordEnd - wordStart);
                std::array<std::vector<float>, 2> word;
                float wordPeak = 0.0f;
                double wordRmsSum = 0.0;
                for (int c = 0; c < 2; ++c)
                {
                    word[(std::size_t) c].assign (
                        seg[(std::size_t) c].begin() + (long) wordStart,
                        seg[(std::size_t) c].begin() + (long) (wordStart + wordLen));
                    // De-ess de la fuente + HPF: la sibilancia invertida
                    // suena a ruido; la palabra limpia suena a cristal.
                    Biquad deess1, deess2, hp;
                    deess1.set (FilterType::Peaking, sr, 6800.0, 0.9, -7.0);
                    deess2.set (FilterType::Peaking, sr, 9500.0, 1.1, -4.0);
                    hp.set (FilterType::Highpass, sr, 250.0, 0.7);
                    const std::size_t tailFade = std::min<std::size_t> (
                        (std::size_t) (sr * 0.030), wordLen / 3);
                    for (std::size_t i = 0; i < wordLen; ++i)
                    {
                        float v = hp.process (deess2.process (
                            deess1.process (word[(std::size_t) c][i])));
                        if (tailFade > 0 && i + tailFade >= wordLen)
                            v *= 0.5f + 0.5f * std::cos ((float) kPi
                                  * (float) (i + tailFade - wordLen) / (float) tailFade);
                        word[(std::size_t) c][i] = v;
                        wordPeak = std::max (wordPeak, std::abs (v));
                        wordRmsSum += (double) v * v;
                    }
                }
                wordPeak = std::max (0.05f, wordPeak);
                const double wordRms = std::sqrt (wordRmsSum / (2.0 * (double) wordLen));

                // --- Invertir, reverberar denso, re-invertir.
                auto rev = word;
                for (auto& c : rev) std::reverse (c.begin(), c.end());
                const float fdnSize = 0.62f + 0.34f * (float) std::min (1.0, swellSec / 4.0);
                auto wetRev = fdnReverb (rev, sr, fdnSize, 0.35f + 0.55f * p1,
                                         0.0, swellSec + 0.35);
                // SOLO la cola de reverb (desde que la reverb ya se
                // construyo sobre el ataque invertido), invertida: crece
                // y el pico queda AL FINAL, justo antes del gap. Incluir
                // la palabra invertida seca dejaba el pico una palabra
                // antes del ataque y despues decaia: eso sonaba mal.
                const std::size_t tailStart = (std::size_t) (wordLen * 0.75);
                std::array<std::vector<float>, 2> tail;
                for (int c = 0; c < 2; ++c)
                {
                    tail[(std::size_t) c].assign (
                        wetRev[(std::size_t) c].begin() + (long) tailStart,
                        wetRev[(std::size_t) c].end());
                    std::reverse (tail[(std::size_t) c].begin(),
                                  tail[(std::size_t) c].end());
                }
                wetRev = std::move (tail);
                const std::size_t wetLen = wetRev[0].size();
                const std::size_t take = std::min (swellLen, wetLen);
                const std::size_t wetFrom = wetLen - take;

                // --- Nivel: pico ~8 dB bajo la palabra a MIX 50%
                // (V3 normalizaba AL pico de la voz: tosco). Tambien
                // tope por RMS para que no tape aunque la palabra sea
                // muy dinamica.
                float swellPeak = 0.0f;
                double swellRmsSum = 0.0;
                const std::size_t lastQuarter = wetLen - std::max<std::size_t> (1, take / 4);
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = wetFrom; i < wetLen; ++i)
                    {
                        swellPeak = std::max (swellPeak, std::abs (wetRev[(std::size_t) c][i]));
                        if (i >= lastQuarter)
                            swellRmsSum += (double) wetRev[(std::size_t) c][i]
                                           * wetRev[(std::size_t) c][i];
                    }
                const double swellEndRms = std::sqrt (
                    swellRmsSum / (2.0 * (double) std::max<std::size_t> (1, take / 4)));
                float normGain = 1.0f;
                if (swellPeak > 0.0001f)
                    normGain = std::min (normGain,
                        wordPeak * 0.80f * mix / swellPeak);
                if (swellEndRms > 0.0001 && wordRms > 0.0001)
                    normGain = std::min (normGain, (float) (
                        wordRms * 2.0 * (double) mix / swellEndRms));
                normGain = std::min (normGain, 4.0f);

                // --- Ubicar: termina gapLen antes del ataque.
                const long endPos = (long) outS - (long) gapLen;
                const long startPos = endPos - (long) take;
                const double lpStart = 1100.0 + 2800.0 * p1;  // oscuro al nacer
                const double lpEnd   = 4600.0 + 6400.0 * p1;  // brilla al crecer
                OnePole lp[2];
                Biquad hpOut[2];
                for (int c = 0; c < 2; ++c)
                    hpOut[c].set (FilterType::Highpass, sr, 250.0, 0.7);
                const std::size_t fadeIn = std::max<std::size_t> (1, (std::size_t) (sr * 0.015));
                const std::size_t fadeOut = std::max<std::size_t> (1, (std::size_t) (sr * 0.005));
                float duckEnv = 0.0f;
                const float duckAttack = (float) (1.0 - std::exp (-1.0 / (0.005 * sr)));
                const float duckRelease = (float) (1.0 - std::exp (-1.0 / (0.16 * sr)));
                for (std::size_t i = 0; i < take; ++i)
                {
                    const double t = (double) i / (double) take;
                    // Crecimiento exponencial suave, sin bombeo.
                    float env = (float) ((std::exp (2.3 * t) - 1.0)
                                         / (std::exp (2.3) - 1.0));
                    if (i < fadeIn)
                        env *= 0.5f - 0.5f * std::cos ((float) kPi * (float) i / (float) fadeIn);
                    if (i + fadeOut >= take)
                        env *= 0.5f + 0.5f * std::cos ((float) kPi
                               * (float) (i + fadeOut - take) / (float) fadeOut);
                    if ((i & 31) == 0)
                    {
                        const double freq = std::exp (lerp ((float) std::log (lpStart),
                                                            (float) std::log (lpEnd),
                                                            (float) std::pow (t, 1.3)));
                        lp[0].setFreq (sr, freq);
                        lp[1].setFreq (sr, freq);
                    }
                    // Ducking: si la voz seca suena en el pre-roll, el
                    // swell se agacha unos dB y florece en el hueco.
                    const long srcPos = (long) s - (long) gapLen
                                        - (long) take + (long) i;
                    const float dryNow = (srcPos >= 0 && srcPos < (long) src.length())
                        ? std::max (std::abs (src.ch[0][(std::size_t) srcPos]),
                                    std::abs (src.ch[1][(std::size_t) srcPos]))
                        : 0.0f;
                    duckEnv += (dryNow > duckEnv ? duckAttack : duckRelease)
                               * (dryNow - duckEnv);
                    const float duck = 1.0f - 0.38f * std::min (1.0f, duckEnv * 2.2f);

                    float v[2];
                    for (int c = 0; c < 2; ++c)
                        v[c] = lp[c].process (hpOut[c].process (
                            wetRev[(std::size_t) c][wetFrom + i]));
                    // Ancho controlado, mono-compatible (side al 80%).
                    const float mid = 0.5f * (v[0] + v[1]);
                    const float side = 0.4f * (v[0] - v[1]);
                    v[0] = mid + side;
                    v[1] = mid - side;
                    const long pos = startPos + (long) i;
                    if (pos < 0 || pos >= (long) out.length())
                        continue;
                    for (int c = 0; c < 2; ++c)
                        out.ch[(std::size_t) c][(std::size_t) pos] +=
                            softClip (v[c] * normGain * env * duck, 1.12f);
                }
                break;
            }
            case Effect::Reverse:
            {
                auto rev = seg;
                for (auto& c : rev) std::reverse (c.begin(), c.end());
                // Fades suaves en la frase invertida (sin clicks de empalme).
                for (auto& c : rev)
                    for (std::size_t i = 0; i < c.size(); ++i)
                        c[i] *= edgeGain (i, c.size(), (std::size_t) (sr * 0.02));
                const double tail = effectTail (region.effect, region.params);
                auto wet = fdnReverb (rev, sr, 0.35f + 0.55f * p0, p1, 0.01, tail);
                // Sumar tambien la frase invertida seca, bajita, para el gesto.
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < segLen; ++i)
                        wet[(std::size_t) c][i] += rev[(std::size_t) c][i] * 0.55f;
                // Tremolo sincronizado al tempo (profundidad p2).
                if (p2 > 0.02f)
                {
                    const double rate = 1.0 / (beat * 0.5); // corcheas
                    for (int c = 0; c < 2; ++c)
                        for (std::size_t i = 0; i < wet[(std::size_t) c].size(); ++i)
                        {
                            const float lfo = 0.5f + 0.5f * std::sin (
                                2.0f * (float) kPi * (float) rate * (float) i / (float) sr
                                + (c ? (float) kPi : 0.0f));
                            wet[(std::size_t) c][i] *= 1.0f - p2 * 0.75f * lfo;
                        }
                }
                // Dentro de la zona reemplaza (con crossfade), fuera suma cola.
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < wet[(std::size_t) c].size()
                         && outS + i < out.length(); ++i)
                    {
                        if (i < segLen)
                        {
                            const float g = mix * edgeGain (i, segLen, fade);
                            out.ch[(std::size_t) c][outS + i] =
                                seg[(std::size_t) c][i] * (1.0f - g)
                                + wet[(std::size_t) c][i] * g;
                        }
                        else
                        {
                            out.ch[(std::size_t) c][outS + i] += wet[(std::size_t) c][i] * mix;
                        }
                    }
                break;
            }
            case Effect::Stutter:
            {
                const std::size_t sliceLen = std::max<std::size_t> (
                    128, (std::size_t) (sr * beat * rateBeats (p0)));
                std::array<std::vector<float>, 2> wet;
                const std::size_t micro = std::max<std::size_t> (16, (std::size_t) (sr * 0.003));
                for (int c = 0; c < 2; ++c)
                {
                    auto& w = wet[(std::size_t) c];
                    const auto& in = seg[(std::size_t) c];
                    w.assign (segLen, 0.0f);
                    OnePole buildFilter;
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const std::size_t inSlice = i % sliceLen;
                        float v = in[inSlice];
                        // Gate: cada repeticion se apaga segun la apertura.
                        const double sliceT = (double) inSlice / (double) sliceLen;
                        const double duty = 1.0 - 0.75 * p1;
                        if (sliceT > duty)
                        {
                            const double gt = (sliceT - duty) / std::max (0.01, 1.0 - duty);
                            v *= (float) (0.5 + 0.5 * std::cos (kPi * std::min (1.0, gt)));
                        }
                        // Micro-fade anti-click en cada empalme.
                        if (inSlice < micro)
                            v *= 0.5f - 0.5f * std::cos ((float) kPi * (float) inSlice / (float) micro);
                        if (inSlice + micro >= sliceLen)
                            v *= 0.5f - 0.5f * std::cos ((float) kPi
                                   * (float) (sliceLen - 1 - inSlice) / (float) micro);
                        // Build: crece en volumen y se abre el filtro.
                        const double progress = (double) i / (double) segLen;
                        v *= (float) (1.0 - 0.55 * p2 + 0.55 * p2 * progress);
                        if (p2 > 0.02f && (i & 63) == 0)
                            buildFilter.setFreq (sr, 900.0 + 11000.0 * std::pow (progress, 1.5) * p2
                                                      + 11000.0 * (1.0f - p2));
                        if (p2 > 0.02f)
                            v = buildFilter.process (v) * 1.15f;
                        w[i] = v;
                    }
                }
                replace (wet);
                break;
            }
            case Effect::Gate:
            {
                const double stepSec = beat * rateBeats (p0);
                std::array<std::vector<float>, 2> wet = seg;
                const double duty = 0.15 + 0.8 * p1;
                auto stepOn = [&] (long step) -> bool
                {
                    if (p2 < 0.34f) return true;                    // recto
                    if (p2 < 0.67f) return (step % 2) == 1;         // contratiempo
                    const long pat = ((step % 8) + 8) % 8;          // 3-3-2
                    return pat == 0 || pat == 3 || pat == 6;
                };
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const double t = (double) i / sr;
                        const long step = (long) std::floor (t / stepSec);
                        const double phase = t / stepSec - (double) step;
                        float g = 0.0f;
                        if (stepOn (step) && phase < duty)
                        {
                            const double edge = std::min (phase, duty - phase) * stepSec;
                            const double smooth = 0.004; // 4 ms
                            g = edge >= smooth ? 1.0f
                                : (float) (0.5 - 0.5 * std::cos (kPi * edge / smooth));
                        }
                        wet[(std::size_t) c][i] = seg[(std::size_t) c][i] * g;
                    }
                replace (wet);
                break;
            }
            case Effect::Filter:
            {
                std::array<std::vector<float>, 2> wet;
                const double target = 120.0 * std::pow (2.0, p0 * 6.5); // 120 Hz .. 10.8 kHz
                const double q = 0.7 + 7.0 * p1 * p1;
                for (int c = 0; c < 2; ++c)
                {
                    auto& w = wet[(std::size_t) c];
                    w.assign (segLen, 0.0f);
                    Biquad stage1, stage2;
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        if ((i & 31) == 0)
                        {
                            const double t = (double) i / (double) segLen;
                            const double sweep = std::pow (t, 1.35);
                            double freq;
                            FilterType type;
                            if (p2 < 0.34f)      { type = FilterType::Lowpass;
                                                   freq = std::exp (lerp ((float) std::log (17500.0),
                                                                          (float) std::log (target), (float) sweep)); }
                            else if (p2 < 0.67f) { type = FilterType::Bandpass;
                                                   freq = std::exp (lerp ((float) std::log (300.0),
                                                                          (float) std::log (target * 2.2), (float) sweep)); }
                            else                 { type = FilterType::Highpass;
                                                   freq = std::exp (lerp ((float) std::log (target),
                                                                          (float) std::log (30.0), (float) sweep)); }
                            stage1.set (type, sr, freq, q);
                            stage2.set (type, sr, freq, q * 0.8);
                        }
                        float v = stage2.process (stage1.process (seg[(std::size_t) c][i]));
                        w[i] = v * (1.0f / (1.0f + 0.35f * p1)); // compensar resonancia
                    }
                }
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
                    w.assign (segLen, 0.0f);
                    OnePole dark;
                    double pos = 0.0;
                    const double curve = 1.1 + 2.6 * p0;
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const double t = (double) i / (double) segLen;
                        double rate = std::exp (std::log (0.015) * std::pow (t, curve));
                        // Wow (0.55 Hz) + flutter (6.3 Hz): cinta viva.
                        const double wow = 1.0 + p1 * 0.012 * std::sin (2.0 * kPi * 0.55 * i / sr)
                                               + p1 * 0.004 * std::sin (2.0 * kPi * 6.3 * i / sr + 1.7);
                        rate *= wow;
                        float v = cubic (in, pos);
                        // Al frenar, la cinta oscurece y satura.
                        if ((i & 31) == 0)
                            dark.setFreq (sr, 700.0 + 13000.0 * std::min (1.0, rate));
                        v = dark.process (v);
                        v = softClip (v, 1.0f + 2.2f * p2) * (0.72f + 0.15f * p2);
                        w[i] = v;
                        pos += rate;
                    }
                }
                replace (wet);
                break;
            }
            case Effect::Demon:
            {
                const double semis = p0 * 12.0;
                auto wet = pitchShift (seg, std::pow (2.0, -semis / 12.0));
                for (int c = 0; c < 2; ++c)
                {
                    // Formante-ish: resonancias vocales corridas hacia
                    // abajo menos que el tono (voz grande, no ardilla inversa).
                    const double formantScale = 1.0 - 0.45 * p1;
                    Biquad peak1, peak2, lp;
                    peak1.set (FilterType::Peaking, sr, 520.0 * formantScale, 1.1, 3.5 * p1);
                    peak2.set (FilterType::Peaking, sr, 1450.0 * formantScale, 1.3, 2.5 * p1);
                    lp.set (FilterType::Lowpass, sr, 5200.0 - 2600.0 * p1, 0.7);
                    for (auto& v : wet[(std::size_t) c])
                    {
                        v = lp.process (peak2.process (peak1.process (v)));
                        v = softClip (v, 1.0f + 1.8f * p2) * (0.82f + 0.12f * p2);
                    }
                }
                replace (wet);
                break;
            }
            case Effect::Doubler:
            {
                // Dos voces moduladas opuestas (detune real por pendiente
                // de delay), Haas segun ancho. La voz original queda y
                // las copias abren el estereo sin efecto coro barato.
                std::array<std::vector<float>, 2> wet;
                const double baseMs = 7.0 + 16.0 * p0;
                const double depthMs = 0.4 + 3.4 * p1;      // detune
                const double haasMs = 9.0 * p2;
                for (int c = 0; c < 2; ++c)
                {
                    wet[(std::size_t) c].assign (segLen, 0.0f);
                    OnePole tone;
                    tone.setFreq (sr, 9500.0);
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const double phase = (c == 0 ? 0.0 : kPi);
                        const double mod = depthMs * std::sin (2.0 * kPi * 0.42 * i / sr + phase)
                                         + depthMs * 0.35 * std::sin (2.0 * kPi * 0.97 * i / sr + phase * 1.7);
                        const double delayMs = std::max (1.0, baseMs + mod
                                                         + (c == 1 ? haasMs : 0.0));
                        const double readPos = (double) s + (double) i - delayMs * 0.001 * sr;
                        wet[(std::size_t) c][i] = tone.process (
                            cubic (src.ch[(std::size_t) (1 - c)], readPos));
                    }
                }
                addWet (wet, 0.62f * mix);
                break;
            }
            case Effect::Phone:
            {
                std::array<std::vector<float>, 2> wet;
                const double bw = 0.45 + 1.5 * p2; // ancho banda
                for (int c = 0; c < 2; ++c)
                {
                    Biquad hp, lp, bp1, bp2;
                    hp.set (FilterType::Highpass, sr, 380.0 / bw + 260.0 * p0, 0.8);
                    lp.set (FilterType::Lowpass, sr, (2600.0 + 2600.0 * bw) - 900.0 * p0, 0.8);
                    bp1.set (FilterType::Peaking, sr, 1150.0, 0.9 + 2.6 * p1, 4.0 + 7.0 * p1);
                    bp2.set (FilterType::Peaking, sr, 2400.0, 1.4 + 2.0 * p1, 2.0 + 4.0 * p1);
                    auto& w = wet[(std::size_t) c];
                    w.assign (segLen, 0.0f);
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        float v = seg[(std::size_t) c][i];
                        v = bp2.process (bp1.process (lp.process (hp.process (v))));
                        // Saturacion paralela: cuerpo sin perder palabra.
                        w[i] = (0.72f * softClip (v, 1.4f + 3.2f * p0)
                                + 0.28f * v) * 1.05f;
                    }
                }
                replace (wet);
                break;
            }
            case Effect::Pan:
            {
                const double rate = 1.0 / (beat * rateBeats (p0));
                std::array<std::vector<float>, 2> wet;
                wet[0].assign (segLen, 0.0f);
                wet[1].assign (segLen, 0.0f);
                for (std::size_t i = 0; i < segLen; ++i)
                {
                    const double phase = 2.0 * kPi * rate * (double) i / sr;
                    double shape = std::sin (phase);
                    if (p2 >= 0.34f && p2 < 0.67f)
                        shape = 2.0 / kPi * std::asin (std::sin (phase)); // triangulo
                    else if (p2 >= 0.67f)
                        shape = std::tanh (2.6 * std::sin (phase));       // cuadrada suave
                    const double pan = shape * p1; // -1..1
                    // Ley de paneo de igual potencia.
                    const double angle = (pan + 1.0) * kPi / 4.0;
                    const float gL = (float) (std::cos (angle) * 1.4142);
                    const float gR = (float) (std::sin (angle) * 1.4142);
                    const float mono = 0.5f * (seg[0][i] + seg[1][i]);
                    wet[0][i] = mono * gL;
                    wet[1][i] = mono * gR;
                }
                replace (wet);
                break;
            }
            case Effect::Crush:
            {
                std::array<std::vector<float>, 2> wet;
                const double bits = 16.0 - p0 * 14.0;
                const double levels = std::pow (2.0, bits);
                const int hold = std::max (1, (int) std::lround (1.0 + p1 * p1 * 31.0));
                for (int c = 0; c < 2; ++c)
                {
                    auto& w = wet[(std::size_t) c];
                    w.assign (segLen, 0.0f);
                    OnePole antiAlias, tone;
                    antiAlias.setFreq (sr, std::min (16000.0, sr / (2.2 * hold)));
                    tone.setFreq (sr, 1800.0 + 11000.0 * p2);
                    float held = 0.0f;
                    unsigned rng = 22222u + (unsigned) c * 7919u;
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const float filteredIn = antiAlias.process (seg[(std::size_t) c][i]);
                        if ((long) i % hold == 0)
                        {
                            // Dither triangular minusculo: cuantizacion musical.
                            rng = rng * 1664525u + 1013904223u;
                            const float dither = ((float) (rng >> 9) / 8388608.0f - 1.0f)
                                                 / (float) levels;
                            held = std::round ((filteredIn + dither) * (float) levels)
                                   / (float) levels;
                        }
                        // Paralelo: un poco de seco mantiene la diccion.
                        w[i] = (0.78f * tone.process (held)
                                + 0.22f * filteredIn) * 1.08f;
                    }
                }
                replace (wet);
                break;
            }
            case Effect::Delay:
            {
                const auto dSamples = (std::size_t) (sr * beat * divisionBeats (p0));
                auto wet = echoWet (seg, src, s, sr, dSamples,
                                    0.18f + 0.58f * p1, 0.55f, p2,
                                    effectTail (region.effect, region.params), 0.55f);
                addWet (wet, 0.85f * mix);
                break;
            }
            case Effect::Throw:
            {
                const auto dSamples = (std::size_t) (sr * beat * divisionBeats (p0));
                // El dry se agacha con curva suave para que la frase
                // "salga" hacia el eco, sin hueco feo.
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const float g = edgeGain (i, segLen, (std::size_t) (sr * 0.03));
                        out.ch[(std::size_t) c][outS + i] =
                            seg[(std::size_t) c][i] * (1.0f - 0.42f * mix * g);
                    }
                auto wet = echoWet (seg, src, s, sr, dSamples,
                                    0.30f + 0.52f * p1, p2, 0.65f,
                                    effectTail (region.effect, region.params), 0.75f);
                addWet (wet, 1.0f * mix);
                break;
            }
            case Effect::Reverb:
            {
                const double predelay = 0.005 + 0.115 * p2 * p2;
                auto wet = fdnReverb (seg, sr, p0, p1, predelay,
                                      effectTail (region.effect, region.params));
                addWet (wet, 0.95f * mix);
                break;
            }
            case Effect::Octave:
            {
                // Capa de octava paralela: abajo = peso, arriba = aire.
                // La voz seca queda intacta; la capa suma por debajo.
                auto makeLayer = [&] (double ratio, bool down)
                {
                    auto layer = pitchShift (seg, ratio);
                    for (int c = 0; c < 2; ++c)
                    {
                        Biquad hp, lp, deess;
                        hp.set (FilterType::Highpass, sr, down ? 55.0 : 320.0, 0.7);
                        lp.set (FilterType::Lowpass, sr,
                                down ? 1600.0 + 2600.0 * p1 : 6500.0 + 6500.0 * p1, 0.7);
                        deess.set (FilterType::Peaking, sr, 6800.0, 0.9, down ? 0.0 : -6.0);
                        for (std::size_t i = 0; i < segLen; ++i)
                        {
                            float v = lp.process (hp.process (
                                deess.process (layer[(std::size_t) c][i])));
                            if (down)
                                v = softClip (v, 1.5f) * 0.9f; // peso con armonicos
                            layer[(std::size_t) c][i] =
                                v * edgeGain (i, segLen, fade);
                        }
                    }
                    // Ancho (p2): side de la capa, mono-compatible.
                    const float sideGain = 0.35f + 0.85f * p2;
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const float mid = 0.5f * (layer[0][i] + layer[1][i]);
                        const float side = 0.5f * (layer[0][i] - layer[1][i]) * sideGain;
                        layer[0][i] = mid + side;
                        layer[1][i] = mid - side;
                    }
                    return layer;
                };
                if (p0 < 0.34f)
                {
                    addWet (makeLayer (0.5, true), 0.85f * mix);
                }
                else if (p0 < 0.67f)
                {
                    addWet (makeLayer (2.0, false), 0.55f * mix);
                }
                else
                {
                    addWet (makeLayer (0.5, true), 0.70f * mix);
                    addWet (makeLayer (2.0, false), 0.42f * mix);
                }
                break;
            }
        }
    }
} // namespace detail

// Renderiza todas las zonas sobre una copia del audio capturado.
// El resultado incluye el pre-roll que necesite el swell antes de la
// primera zona (ver renderPreRollSeconds) y las colas despues.
// fxOnly=true devuelve solo la contribucion de los efectos (wet only):
// es la diferencia exacta contra el dry, ideal para una pista de FX.
inline StereoBuffer renderRegions (const StereoBuffer& src,
                                   std::vector<Region> regions, double bpm,
                                   bool fxOnly = false)
{
    const std::size_t pad = (std::size_t) std::ceil (
        renderPreRollSeconds (regions, bpm) * src.sampleRate);
    std::size_t extra = 0;
    for (const auto& r : regions)
    {
        const auto need = (std::size_t) std::ceil (
            (r.end + effectTail (r.effect, r.params)) * src.sampleRate);
        if (need > src.length() + extra)
            extra = need - src.length();
    }

    StereoBuffer out;
    out.sampleRate = src.sampleRate;
    for (int c = 0; c < 2; ++c)
    {
        out.ch[(std::size_t) c].assign (pad + src.length() + extra, 0.0f);
        std::copy (src.ch[(std::size_t) c].begin(), src.ch[(std::size_t) c].end(),
                   out.ch[(std::size_t) c].begin() + (long) pad);
    }

    std::sort (regions.begin(), regions.end(),
               [] (const Region& a, const Region& b) { return a.start < b.start; });
    for (const auto& r : regions)
        detail::applyRegion (out, src, r, bpm, pad);

    // Limitador suave de techo: nada clipea al sumar colas, y por
    // debajo de 0.95 no toca nada (la voz mezclada queda intacta).
    // Va ANTES de restar el dry para que el delta sea exacto.
    for (auto& c : out.ch)
        for (auto& v : c)
            if (std::abs (v) > 0.95f)
                v = std::copysign (0.95f + 0.045f * std::tanh ((std::abs (v) - 0.95f) * 6.0f), v);

    if (fxOnly)
    {
        for (int c = 0; c < 2; ++c)
            for (std::size_t i = 0; i < out.length(); ++i)
            {
                const float dry = (i >= pad && i - pad < src.length())
                                      ? src.ch[(std::size_t) c][i - pad] : 0.0f;
                out.ch[(std::size_t) c][i] -= dry;
            }
    }

    return out;
}

} // namespace trazo
