#pragma once
// FACON V16 (GAUCHO PLUGINS) - motor de efectos offline, calidad de estudio.
// Es el toque final creativo sobre una voz YA mezclada: reverse reverb,
// delays creativos, detalle tipo Feid. Todo se renderiza offline (sin
// limite de CPU de tiempo real), con crossfades en los bordes de cada
// zona para cero clicks, niveles parejos y limitador suave final.
// Sin dependencias de JUCE para poder probarlo solo (Tests/dsp_test.cpp).

#include <algorithm>
#include <atomic>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

namespace trazo
{

// Marca y nombre del producto: UNICO lugar para cambiarlos.
// GAUCHO PLUGINS - FACON, elegido por Alejo. SIN acento en todas
// partes: el acento en UTF-8 se veia corrupto en Ableton porque
// juce::String(const char*) no interpreta UTF-8. Todos los strings
// visibles de la UI van en ASCII (sin acentos) por la misma razon.
// Si cambia el nombre: tocar aca + PRODUCT_NAME en CMakeLists.txt.
inline constexpr const char* kBrandName = "GAUCHO PLUGINS";
inline constexpr const char* kProductName = "FACON";
inline constexpr const char* kMadeIn = "HECHO EN ARGENTINA";

inline constexpr double kPi = 3.14159265358979323846;

// Los primeros 9 valores conservan el orden de V1/V2 para que los
// proyectos guardados carguen igual. Los nuevos van al final.
enum class Effect
{
    Throw, Reverse, Stutter, Tape, Demon, Doubler, Phone, Delay, Reverb,
    Swell, Filter, Pan, Gate, Crush, Octave, Delay2, Scratch
};

// V14: 12 efectos (entra SCRATCH, varispeed pintable). Los
// valores del enum NO cambian (compatibilidad con proyectos
// V1-V13); DEMON/GATE/FILTER/PAN/CRUSH quedan solo como valores
// legacy para poder leer estados viejos. Delay2 = 15, Scratch = 16.
inline constexpr int kNumEffects = 12;
inline constexpr int kEffectSlots = 17; // indices del enum + legacy
inline constexpr std::array<Effect, kNumEffects> kEffects {
    Effect::Swell, Effect::Throw, Effect::Delay, Effect::Delay2,
    Effect::Reverb, Effect::Reverse, Effect::Stutter, Effect::Tape, Effect::Doubler,
    Effect::Octave, Effect::Phone, Effect::Scratch
};
inline bool isKeptEffect (Effect e)
{
    for (auto k : kEffects) if (k == e) return true;
    return false;
}
inline Effect effectFromIndex (int i)
{
    return kEffects[(std::size_t) std::max (0, std::min (kNumEffects - 1, i))];
}
// Indice guardado en el proyecto (enum crudo V1-V4).
inline Effect legacyEffectFromIndex (int i)
{
    return (Effect) std::max (0, std::min (kEffectSlots - 1, i));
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
        case Effect::Delay2:  return "DELAY 2";
        case Effect::Scratch: return "SCRATCH";
    }
    return "?";
}

// Ajuste recordado de un efecto: mix + parametros normalizados 0..1.
// V8 amplia el snapshot a 7 parametros para el DELAY/THROW completo;
// el resto de efectos sigue usando los 3 primeros como siempre.
inline constexpr int kMaxEffectParams = 7;
struct EffectSettings
{
    float mix = 0.85f;
    std::array<float, kMaxEffectParams> params {
        0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f };
};

// ---- DELAY / THROW V8: tiempo, filtro, modo, ducking y ancho ----
// Layout de parametros (snapshot por zona y ajuste recordado):
//   0 division musical   1 feedback 0..90%   2 modo
//   3 low-cut            4 high-cut           5 ducking   6 ancho
inline float clampParam01 (float v)
{
    return std::max (0.0f, std::min (1.0f, v));
}
inline constexpr int kDelayDivisionCount = 12;
inline int delayDivisionIndex (float p)
{
    return std::min (kDelayDivisionCount - 1,
                     (int) (clampParam01 (p) * (float) kDelayDivisionCount));
}
inline float delayDivisionParam (int index)
{
    index = std::max (0, std::min (kDelayDivisionCount - 1, index));
    return ((float) index + 0.5f) / (float) kDelayDivisionCount;
}
inline const char* delayDivisionName (int index)
{
    static const char* names[kDelayDivisionCount] = {
        "1/32", "1/16", "1/16.", "1/8T", "1/8", "3/16",
        "1/4T", "1/4", "3/8", "1/2", "1/2.", "1 compas"
    };
    return names[std::max (0, std::min (kDelayDivisionCount - 1, index))];
}
inline double delayDivisionBeats (int index, int beatsPerBar = 4)
{
    static const double beats[kDelayDivisionCount - 1] = {
        0.125, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75,
        2.0 / 3.0, 1.0, 1.5, 2.0, 3.0
    };
    index = std::max (0, std::min (kDelayDivisionCount - 1, index));
    return index == kDelayDivisionCount - 1
               ? (double) std::max (1, beatsPerBar)
               : beats[index];
}
inline float delayFeedback (float p) { return clampParam01 (p) * 0.90f; }
// V13: feedback escalado por BPM. A 60 BPM la cola dura el doble
// en segundos y pisa la frase siguiente: recorte suave del 15%
// a 60, rampa lineal hasta 120, sin cambio de 120 para arriba.
inline float delayFeedbackScaleForBpm (double bpm)
{
    if (bpm <= 0.0 || bpm >= 120.0) return 1.0f;
    if (bpm <= 60.0) return 0.85f;
    return (float) (0.85 + 0.15 * (bpm - 60.0) / 60.0);
}
inline float delayFeedbackForBpm (float p, double bpm)
{
    return delayFeedback (p) * delayFeedbackScaleForBpm (bpm);
}
inline int delayModeIndex (float p)
{
    return p < 0.34f ? 0 : (p < 0.67f ? 1 : 2); // Mono, Estereo, Ping-pong
}
inline float delayModeParam (int index)
{
    return index <= 0 ? 0.0f : (index == 1 ? 0.5f : 1.0f);
}
inline const char* delayModeName (int index)
{
    static const char* names[3] = { "Mono", "Estereo", "Ping-pong" };
    return names[std::max (0, std::min (2, index))];
}
// Filtro logaritmico, como se escucha: low-cut 20 Hz..1 kHz y
// high-cut 1..18 kHz. El knob recorre octavas, no Hz lineales.
inline double delayLowCutHz (float p)
{
    return 20.0 * std::pow (50.0, (double) clampParam01 (p));
}
inline double delayHighCutHz (float p)
{
    return 1000.0 * std::pow (18.0, (double) clampParam01 (p));
}
inline float delayLowCutParam (double hz)
{
    return clampParam01 ((float) (std::log (std::max (20.0, std::min (1000.0, hz)) / 20.0)
                                   / std::log (50.0)));
}
inline float delayHighCutParam (double hz)
{
    return clampParam01 ((float) (std::log (std::max (1000.0, std::min (18000.0, hz)) / 1000.0)
                                   / std::log (18.0)));
}
inline bool isEchoEffect (Effect e)
{
    return e == Effect::Delay || e == Effect::Delay2
        || e == Effect::Throw;
}
// Migracion V7 -> V8: las zonas viejas guardaban division de 4
// opciones, feedback con otra escala y tono/ping-pong en p2. Se
// convierten a valores equivalentes del motor nuevo (mismo tiempo,
// mismo feedback real, filtro fijo viejo 300 Hz / 1.4-5 kHz y el
// ducking fijo que tenia cada efecto).
inline std::array<float, kMaxEffectParams> migrateLegacyEchoParams (
    Effect e, const std::array<float, 3>& old)
{
    static const int legacyDivision[4] = { 5, 4, 7, 8 }; // 3/16,1/8,1/4,3/8
    const int oldDiv = std::min (3, (int) (clampParam01 (old[0]) * 4.0f));
    const float oldFeedback = e == Effect::Throw
        ? 0.30f + 0.52f * clampParam01 (old[1])
        : 0.18f + 0.58f * clampParam01 (old[1]);
    const float oldTone = e == Effect::Throw ? clampParam01 (old[2]) : 0.55f;
    std::array<float, kMaxEffectParams> params {};
    params[0] = delayDivisionParam (legacyDivision[oldDiv]);
    params[1] = clampParam01 (oldFeedback / 0.90f);
    params[2] = delayModeParam (e == Effect::Throw || old[2] > 0.34f ? 2 : 1);
    params[3] = delayLowCutParam (300.0);
    params[4] = delayHighCutParam (1400.0 + 3600.0 * oldTone);
    params[5] = e == Effect::Throw ? 0.75f : 0.55f;
    params[6] = 0.85f;
    return params;
}

// ---- SWELL V8: largo en compases, volumen propio, curva ----
// params: 0 largo (pildoras) 1 brillo 2 gap 3 volumen 4 curva.
inline constexpr int kSwellLengthCount = 6;
inline int swellLengthIndex (float p)
{
    return std::min (kSwellLengthCount - 1,
                     (int) (clampParam01 (p) * (float) kSwellLengthCount));
}
inline float swellLengthParam (int index)
{
    index = std::max (0, std::min (kSwellLengthCount - 1, index));
    return ((float) index + 0.5f) / (float) kSwellLengthCount;
}
inline const char* swellLengthName (int index)
{
    static const char* names[kSwellLengthCount] = {
        "1/4", "1/2", "3/4", "1", "1 1/2", "2"
    };
    return names[std::max (0, std::min (kSwellLengthCount - 1, index))];
}
inline double swellLengthBars (int index)
{
    static const double bars[kSwellLengthCount] = {
        0.25, 0.5, 0.75, 1.0, 1.5, 2.0
    };
    return bars[std::max (0, std::min (kSwellLengthCount - 1, index))];
}
// V13: rango -12/+8 dB (antes +12: la cola tapaba la palabra
// que anuncia). La codificacion 0..1 cambia: los estados V12 y
// anteriores se migran con migrateSwellVolumeParamV12 al cargar.
inline double swellVolumeDb (float p)
{
    return -12.0 + 20.0 * (double) clampParam01 (p);
}
inline float swellVolumeParam (double db)
{
    return clampParam01 ((float) ((db + 12.0) / 20.0));
}
// Parametro guardado con el rango viejo -12/+12 -> rango V13,
// recortando a +8 lo que pasaba (sin crashear, mismo sonido
// hasta +8).
inline float migrateSwellVolumeParamV12 (float oldParam)
{
    const double oldDb = -12.0 + 24.0 * (double) clampParam01 (oldParam);
    return swellVolumeParam (std::min (8.0, oldDb));
}
inline int swellCurveIndex (float p)
{
    return p < 0.34f ? 0 : (p < 0.67f ? 1 : 2);
}
inline const char* swellCurveName (int index)
{
    static const char* names[3] = { "Suave", "Lineal", "Dramatica" };
    return names[std::max (0, std::min (2, index))];
}
inline bool isSwellEffect (Effect e) { return e == Effect::Swell; }
// Migracion V7 -> V8: largo viejo (1/2 tiempos, 1/2 compases en
// 4/4) a compases nuevos, y volumen -3 dB porque el default V8
// subio ~3 dB: la zona vieja suena como sonaba.
inline std::array<float, kMaxEffectParams> migrateLegacySwellParams (
    const std::array<float, 3>& old)
{
    static const int legacyLength[4] = { 0, 1, 3, 5 };
    const int oldIdx = std::min (3, (int) (clampParam01 (old[0]) * 4.0f));
    std::array<float, kMaxEffectParams> params {};
    params[0] = swellLengthParam (legacyLength[oldIdx]);
    params[1] = clampParam01 (old[1]);
    params[2] = clampParam01 (old[2]);
    params[3] = swellVolumeParam (-3.0);
    params[4] = 0.0f; // curva suave, la de siempre
    return params;
}


// ---- SCRATCH V14: varispeed pintable (mecanismo de bandeja) ----
// La posicion de lectura oscila adelante/atras sobre la zona al
// tempo del DAW y el tono sigue a la velocidad, como vinilo bajo
// la mano. Layout de parametros (snapshot por zona):
//   0 division (ciclo)  1 patron  2 recorrido/depth
//   3 empuje (push)     4 tiron (pull)  5 corte/crossfader
//   6 vinilo (crackle)
inline constexpr int kScratchDivisionCount = 8;
inline int scratchDivisionIndex (float p)
{
    return std::min (kScratchDivisionCount - 1,
                     (int) (clampParam01 (p) * (float) kScratchDivisionCount));
}
inline float scratchDivisionParam (int index)
{
    index = std::max (0, std::min (kScratchDivisionCount - 1, index));
    return ((float) index + 0.5f) / (float) kScratchDivisionCount;
}
inline const char* scratchDivisionName (int index)
{
    static const char* names[kScratchDivisionCount] = {
        "1/32", "1/16", "1/16.", "1/8", "3/16", "1/4", "1/4.", "1/2"
    };
    return names[std::max (0, std::min (kScratchDivisionCount - 1, index))];
}
inline double scratchDivisionBeats (int index)
{
    static const double beats[kScratchDivisionCount] = {
        0.125, 0.25, 0.375, 0.5, 0.75, 1.0, 1.5, 2.0
    };
    return beats[std::max (0, std::min (kScratchDivisionCount - 1, index))];
}
inline constexpr int kScratchPatternCount = 4;
inline int scratchPatternIndex (float p)
{
    return std::min (kScratchPatternCount - 1,
                     (int) (clampParam01 (p) * (float) kScratchPatternCount));
}
inline float scratchPatternParam (int index)
{
    index = std::max (0, std::min (kScratchPatternCount - 1, index));
    return ((float) index + 0.5f) / (float) kScratchPatternCount;
}
inline const char* scratchPatternName (int index)
{
    static const char* names[kScratchPatternCount] = {
        "BABY", "CHIRP", "TRANSFORMER", "SCRIBBLE"
    };
    return names[std::max (0, std::min (kScratchPatternCount - 1, index))];
}
inline bool isScratchEffect (Effect e) { return e == Effect::Scratch; }

// Punto del gesto en un instante: desplazamiento de lectura
// respecto del ancla que avanza con la zona, velocidad total
// (1 = normal, 0 = parado, negativo = hacia atras; el tono la
// sigue) y gate del crossfader. Funcion pura: el DSP la usa para
// sonar, la UI para dibujar el zigzag y el punto vaiven, y los
// tests para medir direccion/cortes. Lo que se dibuja es lo que suena.
struct ScratchPoint
{
    double offsetSec = 0.0;
    double velocity = 1.0;
    float gate = 1.0f;
};
inline ScratchPoint scratchPointAt (
    double localSec, double cycleSec,
    const std::array<float, kMaxEffectParams>& params)
{
    ScratchPoint point;
    if (cycleSec <= 0.0)
        return point;
    const int pattern = scratchPatternIndex (params[1]);
    const float depth = clampParam01 (params[2]);
    const double pushStrength = 0.35 + 1.30 * clampParam01 (params[3]);
    const double pullStrength = 0.35 + 1.30 * clampParam01 (params[4]);
    const float corte = clampParam01 (params[5]);
    // Empuje mas fuerte = golpe mas corto y rapido (y al reves);
    // ambos juntos escalan cuanto audio barre el gesto.
    double pushFrac = pullStrength / (pushStrength + pullStrength);
    pushFrac = std::max (0.22, std::min (0.78, pushFrac));
    // Excursion acotada: ni con todo al maximo la velocidad pasa
    // de ~6x, donde el varispeed ya aliasa feo.
    double excursion = cycleSec * (0.20 + 1.05 * (double) depth)
                       * (0.65 + 0.35 * 0.5
                              * (pushStrength + pullStrength));
    double cycles = localSec / cycleSec;
    if (pattern == 3) // SCRIBBLE: vaiven rapido y corto
    {
        cycles *= 3.0;
        excursion *= 0.45;
    }
    const double u = cycles - std::floor (cycles);
    auto shapeAt = [&] (double phase)
    {
        if (phase < pushFrac)
            return 0.5 - 0.5 * std::cos (kPi * phase / pushFrac);
        return 0.5 + 0.5 * std::cos (
            kPi * (phase - pushFrac) / (1.0 - pushFrac));
    };
    const double shape = shapeAt (u);
    point.offsetSec = (shape - 0.5) * excursion;
    // Velocidad por derivada numerica del desplazamiento.
    const double eps = 1.0 / 4096.0;
    double uNext = u + eps;
    if (uNext >= 1.0) uNext -= 1.0;
    const double freqMult = pattern == 3 ? 3.0 : 1.0;
    point.velocity = 1.0 + (shapeAt (uNext) - shape) * excursion
                           / (eps * cycleSec / freqMult);
    // Gate del crossfader segun patron; CORTE manda el filo:
    // 0 = transiciones anchas y piso alto, 1 = corte seco.
    auto smoothGate = [] (double x, double width)
    {
        const double t = std::max (0.0, std::min (1.0, x / width));
        return (float) (t * t * (3.0 - 2.0 * t));
    };
    if (pattern == 1) // CHIRP: suena al empujar, corta al volver
    {
        const double width = 0.20 - 0.17 * (double) corte;
        const float floorGate = 0.35f * (1.0f - corte);
        float g;
        if (u < pushFrac)
            g = smoothGate (u, width);
        else
            g = 1.0f - smoothGate (u - pushFrac, width);
        point.gate = floorGate + (1.0f - floorGate) * g;
    }
    else if (pattern == 2) // TRANSFORMER: cortes ritmicos
    {
        const double cutPhase = u * 4.0 - std::floor (u * 4.0);
        const double width = 0.45 - 0.38 * (double) corte;
        const float floorGate = 0.30f * (1.0f - corte);
        float g = cutPhase < 0.55
            ? smoothGate (cutPhase, width)
            : 1.0f - smoothGate (cutPhase - 0.55, width);
        point.gate = floorGate + (1.0f - floorGate) * g;
    }
    else if (pattern == 3) // SCRIBBLE: leve dip en los giros
    {
        const double turn = std::min (
            std::abs (u - pushFrac),
            std::min (u, 1.0 - u));
        point.gate = 1.0f - corte * 0.45f
                         * (float) std::exp (-turn * turn / 0.004);
    }
    return point; // BABY: gate abierto, ida y vuelta suave
}


// ---- STUTTER V15/V20: slices al tempo, build, palindromo, azar, gate ----
// V20 pulido: el slice fuente busca la consonante cercana (no
// repite silencio si la zona cayo imprecisa), variacion humana
// determinista sutil (micro pitch/timing/nivel segun BUILD),
// gate con ataque punch y tail exponencial, filtro con barrido
// y resonancia suave, compensacion formante al pitchear, pan que
// converge y build con curva exponencial. Panel igual: 6 knobs.
// Investigacion aplicada: clasico 1/16 repetido con fades 2-5 ms y
// build de nivel; roll que acelera 1/8->1/16->1/32->1/64 con pitch
// y filtro subiendo y hueco antes del drop; Stutter Edit (gate
// width/tail, buffer position, reverse, pan, palindrome); Soundy
// (rate, repeats, build, gate, fade, filter, pitch, pan); Beat
// Repeat (grid, gate, pitch decay, filtro que adelgaza).
// Layout de parametros (snapshot por zona):
//   0 division (pildoras)  1 modo (pildoras)  2 gate/ancho
//   3 build                4 pitch (rampa)    5 filtro/brillo
//   6 pan ping-pong
inline constexpr int kStutterDivisionCount = 7;
inline int stutterDivisionIndex (float p)
{
    return std::min (kStutterDivisionCount - 1,
                     (int) (clampParam01 (p) * (float) kStutterDivisionCount));
}
inline float stutterDivisionParam (int index)
{
    index = std::max (0, std::min (kStutterDivisionCount - 1, index));
    return ((float) index + 0.5f) / (float) kStutterDivisionCount;
}
inline const char* stutterDivisionName (int index)
{
    static const char* names[kStutterDivisionCount] = {
        "1/4", "1/8", "1/8.", "1/16", "1/16.", "1/32", "1/64"
    };
    return names[std::max (0, std::min (kStutterDivisionCount - 1, index))];
}
inline double stutterDivisionBeats (int index)
{
    static const double beats[kStutterDivisionCount] = {
        1.0, 0.5, 0.75, 0.25, 0.375, 0.125, 0.0625
    };
    return beats[std::max (0, std::min (kStutterDivisionCount - 1, index))];
}
// V16 suma ANTES (pre-stutter): pintas sobre la silaba y las
// repeticiones suenan ANTES de su ataque, como el swell crece
// antes de la frase; la silaba aterriza entera e intacta.
inline constexpr int kStutterModeCount = 7;
inline constexpr int kStutterModeBefore = 5;
inline constexpr int kStutterModeBeforeRev = 6;
inline int stutterModeIndex (float p)
{
    return std::min (kStutterModeCount - 1,
                     (int) (clampParam01 (p) * (float) kStutterModeCount));
}
inline float stutterModeParam (int index)
{
    index = std::max (0, std::min (kStutterModeCount - 1, index));
    return ((float) index + 0.5f) / (float) kStutterModeCount;
}
inline const char* stutterModeName (int index)
{
    static const char* names[kStutterModeCount] = {
        "CLASICO", "BUILD", "PALINDROMO", "AZAR", "GATE", "ANTES",
        "ANTES REV"
    };
    return names[std::max (0, std::min (kStutterModeCount - 1, index))];
}
inline bool isStutterEffect (Effect e) { return e == Effect::Stutter; }
// Gate: fraccion audible del slice (width+tail musicales).
inline double stutterGateWidth (float p)
{
    return 0.20 + 0.80 * (double) clampParam01 (p);
}
inline float stutterGateParam (double width)
{
    return clampParam01 ((float) ((width - 0.20) / 0.80));
}
// Pitch: rampa total en semitonos a lo largo de la zona.
inline double stutterPitchSemitones (float p)
{
    return ((double) clampParam01 (p) - 0.5) * 24.0; // -12..+12
}
inline float stutterPitchParam (double semitones)
{
    return clampParam01 ((float) (0.5 + semitones / 24.0));
}
// ANTES (V16): el knob Filtro pasa a ser LARGO (repeticiones
// previas 2..8) porque el barrido de filtro ya lo hace el build;
// asi no se recarga el panel ni se roba el pan ping-pong.
inline int stutterBeforeRepeats (float p)
{
    return 2 + (int) std::lround (clampParam01 (p) * 6.0f);
}
inline float stutterBeforeParam (int repeats)
{
    repeats = std::max (2, std::min (8, repeats));
    return (float) (repeats - 2) / 6.0f;
}
// Silencio breve entre la ultima repeticion y el ataque: la
// consonante aterriza limpia, como el gap del swell.
inline constexpr double kStutterBeforeGapSec = 0.015;
inline bool isStutterBeforeMode (
    const std::array<float, kMaxEffectParams>& params)
{
    return stutterModeIndex (params[1]) >= kStutterModeBefore;
}
// Migracion V15 -> V16 del parametro de modo: habia 5 modos y el
// valor guardado es el centro de su casilla; con 6 modos hay que
// remapear para que PALINDROMO/AZAR/GATE sigan siendo los mismos.
inline float migrateStutterModeParamV15 (float p)
{
    const int oldIndex = std::min (4,
        (int) (clampParam01 (p) * 5.0f));
    return stutterModeParam (oldIndex);
}
// Semilla determinista por zona: AZAR suena igual en cada render
// y en cada apertura del proyecto (misma zona = mismo gesto).
inline std::uint32_t stutterSeedForZone (double start, double end)
{
    std::uint32_t h = 2166136261u;
    auto mix = [&h] (std::uint32_t v)
    {
        for (int i = 0; i < 4; ++i)
        {
            h ^= (v >> (8 * i)) & 0xffu;
            h *= 16777619u;
        }
    };
    mix ((std::uint32_t) std::llround (start * 1000.0));
    mix ((std::uint32_t) std::llround (end * 1000.0));
    return h == 0 ? 0x9e3779b9u : h;
}

// Variacion humana determinista por repeticion (V20): misma zona
// = mismo gesto en cada render, pero ninguna repeticion es un
// clon exacto. Hash entero estable, salida -1..1.
inline double stutterHumanUnit (std::uint32_t seed, int index,
                                int salt)
{
    std::uint32_t h = seed ^ (std::uint32_t) (index * 2654435761u)
                    ^ (std::uint32_t) (salt * 40503u + 0x9e3779b9u);
    h ^= h >> 16; h *= 2246822519u;
    h ^= h >> 13; h *= 3266489917u;
    h ^= h >> 16;
    return (double) (h >> 8) / 8388608.0 - 1.0;
}
// Curva de nivel del build: exponencial, aguanta y desemboca.
// build=0 -> plano; build=1 -> nace ~-7 dB y llega full al final.
inline float stutterBuildGain (float build, double progress)
{
    const double p = std::max (0.0, std::min (1.0, progress));
    const double levelDb = -7.0 * (double) build
                           * std::pow (1.0 - p, 1.6);
    return (float) std::pow (10.0, levelDb / 20.0);
}

// Un slice del gesto. Funcion pura compartida: el DSP suena esto,
// la UI dibuja los ticks de corte y el punto que salta, y los
// tests cuentan repeticiones. Lo dibujado es lo que suena.
struct StutterSlice
{
    double startSec = 0.0;    // desde el inicio de la zona
    double durationSec = 0.0; // largo del paso en la grilla
    double sourceSec = 0.0;   // desde donde lee, rel. a la zona
    float gain = 1.0f;        // build de nivel (0 = hueco de gate)
    double pitchSemitones = 0.0;
    float pan = 0.0f;         // -1 izq .. +1 der (ping-pong)
    bool reversed = false;
    double timingOffsetSec = 0.0; // microtiming/swing determinista
    float filterSweep = 0.0f;     // 0..1 barrido ligado al build
};
inline std::vector<StutterSlice> stutterSchedule (
    double zoneSec, double bpm,
    const std::array<float, kMaxEffectParams>& params,
    std::uint32_t seed)
{
    std::vector<StutterSlice> out;
    if (zoneSec <= 0.01)
        return out;
    const double beat = bpm > 0.0 ? 60.0 / bpm : 0.5;
    const int mode = stutterModeIndex (params[1]);
    const float build = clampParam01 (params[3]);
    const double pitchTotal = stutterPitchSemitones (params[4]);
    const float panAmount = clampParam01 (params[6]);
    const double baseDur = std::max (0.008,
        stutterDivisionBeats (stutterDivisionIndex (params[0])) * beat);
    if (mode >= kStutterModeBefore)
    {
        // ANTES: repeticiones del arranque de la silaba colocadas
        // hacia atras desde el ataque (startSec negativo = antes
        // de la zona). El gesto termina gap antes del ataque y la
        // silaba original suena dry completa: t-t-t-tonight.
        // BUILD acelera las divisiones acercandose al ataque y
        // sube nivel/pitch/filtro; el pan converge al centro.
        const int repeats = stutterBeforeRepeats (params[5]);
        // V20: la aceleracion se acota a las repeticiones que hay.
        // Con x2 y build al maximo antes saltaba 632->79 ms (1/4 a
        // 95 BPM): gesto roto. Ahora el ultimo paso nunca baja de
        // un cuarto del primero y las etapas crecen con el largo.
        const int maxStages = std::max (1,
            std::min (3, repeats - 1));
        const int stages = build > 0.02f
            ? 1 + (int) std::lround (build * (float) maxStages)
            : 1;
        double total = 0.0;
        for (int i = 0; i < repeats; ++i)
        {
            const double progress = repeats > 1
                ? (double) i / (double) (repeats - 1) : 1.0;
            const int stage = std::min (stages - 1,
                (int) (progress * (double) stages));
            StutterSlice slice;
            slice.durationSec = baseDur / (double) (1 << stage);
            slice.sourceSec = 0.0; // arranque de la silaba destino
            // ANTES REV: cada repeticion suena al reves y el
            // gesto igual desemboca en la silaba intacta.
            slice.reversed = mode == kStutterModeBeforeRev;
            slice.gain = stutterBuildGain (build, progress);
            // Acento musical + micro variacion: la ultima
            // repeticion desemboca full y al centro.
            const double human = 0.30 + 0.70 * (double) build;
            if (i < repeats - 1)
                slice.gain *= (float) std::pow (10.0,
                    (0.8 * stutterHumanUnit (seed, i, 1) * human)
                    / 20.0);
            slice.pitchSemitones = pitchTotal
                * std::pow (progress, 1.15)
                + 0.18 * stutterHumanUnit (seed, i, 2) * human
                  * (i < repeats - 1 ? 1.0 : 0.0);
            slice.pan = (i % 2 == 0 ? -1.0f : 1.0f)
                        * std::min (0.85f, panAmount)
                        * (float) (1.0 - 0.88 * progress);
            slice.filterSweep = (float) (build * progress);
            slice.timingOffsetSec = i < repeats - 1
                ? ((i % 2 == 1)
                       ? std::min (0.006,
                             slice.durationSec * 0.045) * human
                       : 0.0)
                  + 0.002 * stutterHumanUnit (seed, i, 3) * human
                : 0.0;
            slice.startSec = total; // provisorio, se corre abajo
            total += slice.durationSec;
            out.push_back (slice);
        }
        const double shift = -kStutterBeforeGapSec - total;
        for (auto& slice : out)
            slice.startSec += shift;
        return out;
    }
    // BUILD: hueco de silencio antes del drop (hasta un slice base).
    double audibleEnd = zoneSec;
    if (mode == 1 && build > 0.02f)
        audibleEnd = zoneSec - std::min (baseDur, zoneSec * 0.14)
                                * (double) build;
    // Slices fuente disponibles en la zona (para palindromo/azar).
    const int sourceCount = std::max (1,
        (int) std::floor (zoneSec / baseDur));
    std::uint32_t rng = seed == 0 ? 0x9e3779b9u : seed;
    auto nextRandom = [&rng]
    {
        rng = rng * 1664525u + 1013904223u;
        return rng >> 9;
    };
    // Patron GATE: huecos ritmicos sobre la frase (sin repetir).
    static const float gatePattern[8] = {
        1.0f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f
    };
    double t = 0.0;
    int index = 0;
    int prevSource = -1;
    while (t < audibleEnd - 0.004 && index < 4096)
    {
        const double progress = std::max (0.0, std::min (1.0,
            t / std::max (0.01, audibleEnd)));
        // BUILD acelera por etapas musicales: cada etapa parte la
        // division a la mitad (1/8->1/16->1/32->1/64 buzz).
        double dur = baseDur;
        if (mode == 1 && build > 0.02f)
        {
            // Etapas segun material: una zona corta no puede
            // acelerar 8x sin volverse buzz de inmediato.
            const int maxStages = zoneSec / baseDur >= 6.0 ? 3
                                : zoneSec / baseDur >= 3.0 ? 2 : 1;
            const int stages = 1 + (int) std::lround (
                build * (float) maxStages);
            const int stage = std::min (stages - 1,
                (int) (progress * (double) stages));
            dur = baseDur / (double) (1 << stage);
        }
        dur = std::min (dur, audibleEnd - t);
        if (dur < 0.004)
            break;
        StutterSlice slice;
        slice.startSec = t;
        slice.durationSec = dur;
        // Build de nivel exponencial + acento determinista:
        // pasos pares con peso, impares apenas atras y mas
        // suaves (swing), micro pitch en centesimas. BUILD manda
        // cuanto se humaniza; con build bajo casi no se mueve.
        const double human = 0.25 + 0.75 * (double) build;
        slice.gain = stutterBuildGain (build, progress);
        if (mode != 4) // GATE conserva su patron de huecos
            slice.gain *= (float) std::pow (10.0,
                ((index % 2 == 0 ? 0.35 : -0.55)
                 + 0.75 * stutterHumanUnit (seed, index, 1))
                * human / 20.0);
        slice.pitchSemitones = pitchTotal
            * std::pow (progress, 1.25)
            + 0.16 * stutterHumanUnit (seed, index, 2) * human;
        // Pan que abre y vuelve: ancho en el medio del gesto,
        // centro al desembocar. Extremo acotado, mono-seguro.
        const double panShape = 0.55 + 0.45
            * std::sin (kPi * std::max (0.0,
                        std::min (1.0, progress)));
        slice.pan = (index % 2 == 0 ? -1.0f : 1.0f)
                    * std::min (0.85f, panAmount)
                    * (float) panShape;
        slice.filterSweep = (float) (build * progress);
        slice.timingOffsetSec = mode == 4 ? 0.0
            : ((index % 2 == 1)
                   ? std::min (0.006, dur * 0.045) * human : 0.0)
              + 0.0018 * stutterHumanUnit (seed, index, 3) * human;
        switch (mode)
        {
            case 0: // CLASICO: repite el slice inicial
            case 1: // BUILD: idem, acelerando
                slice.sourceSec = 0.0;
                break;
            case 2: // PALINDROMO: ventana de slices ida y vuelta,
                    // reversa al volver (como Stutter Edit)
            {
                const int window = std::max (2, std::min (8,
                    sourceCount / 2));
                const int period = std::max (1, 2 * window - 2);
                int pos = index % period;
                if (pos >= window)
                {
                    pos = period - pos;
                    slice.reversed = true;
                }
                slice.sourceSec = pos * baseDur;
                break;
            }
            case 3: // AZAR determinista, sin repetir el anterior
            {
                int pos = sourceCount <= 1 ? 0
                    : (int) (nextRandom() % (std::uint32_t) sourceCount);
                if (sourceCount > 1 && pos == prevSource)
                    pos = (pos + 1) % sourceCount;
                prevSource = pos;
                slice.sourceSec = pos * baseDur;
                slice.reversed = (nextRandom() & 3u) == 0u; // 25%
                break;
            }
            default: // GATE: la frase misma, cortada en ritmo
                slice.sourceSec = t;
                slice.gain *= gatePattern[index % 8];
                break;
        }
        out.push_back (slice);
        t += dur;
        ++index;
    }
    return out;
}

// Migracion V14 -> V15: rate de 4 opciones, gate como apertura
// (duty = 1 - 0,75*p) y build. Suena parecido: clasico, mismo
// tiempo, mismo ancho audible, mismo build, sin pitch/pan nuevos.
inline std::array<float, kMaxEffectParams> migrateLegacyStutterParams (
    const std::array<float, 3>& old)
{
    static const int legacyDivision[4] = { 1, 3, 5, 6 }; // 1/8,1/16,1/32,1/64
    const int oldRate = std::min (3,
        (int) (clampParam01 (old[0]) * 4.0f));
    std::array<float, kMaxEffectParams> params {};
    params[0] = stutterDivisionParam (legacyDivision[oldRate]);
    params[1] = stutterModeParam (0); // CLASICO
    params[2] = stutterGateParam (1.0 - 0.75 * clampParam01 (old[1]));
    params[3] = clampParam01 (old[2]); // build
    params[4] = stutterPitchParam (0.0);
    params[5] = 0.5f; // filtro neutro
    params[6] = 0.0f; // sin pan: como sonaba
    return params;
}

inline EffectSettings defaultSettings (Effect e)
{
    // Defaults musicales: al pintar sin tocar knobs ya suena a disco,
    // no exagerado. El detalle creativo marca transiciones, no tapa.
    EffectSettings s;
    switch (e)
    {
        case Effect::Swell:   s = { 0.65f, { swellLengthParam (3), 0.55f, 0.375f,
                                            swellVolumeParam (0.0), 0.0f } }; break; // 1 compas, gap 30 ms, +3 dB vs V7
        case Effect::Reverse: s = { 0.75f, { 0.55f, 0.55f, 0.15f } }; break;
        case Effect::Throw:   s = { 0.70f, { delayDivisionParam (5), 0.62f, 1.0f,
                                            delayLowCutParam (300.0), delayHighCutParam (3200.0),
                                            0.75f, 0.85f } }; break; // 3/16 calido
        case Effect::Delay:   s = { 0.55f, { delayDivisionParam (5), 0.47f, 1.0f,
                                            delayLowCutParam (250.0), delayHighCutParam (5000.0),
                                            0.55f, 0.85f } }; break; // 3/16 ping-pong
        case Effect::Delay2:  s = { 0.48f, { delayDivisionParam (7), 0.55f, 1.0f,
                                            delayLowCutParam (350.0), delayHighCutParam (2200.0),
                                            0.70f, 0.95f } }; break; // 1/4 ping-pong oscuro, otra capa
        case Effect::Stutter: s = { 0.88f, { stutterDivisionParam (3),
                                            stutterModeParam (0),
                                            0.72f, 0.50f,
                                            stutterPitchParam (0.0),
                                            0.56f, 0.32f } }; break; // CLASICO 1/16 V20
        case Effect::Tape:    s = { 0.90f, { 0.50f, 0.30f, 0.35f } }; break;
        case Effect::Doubler: s = { 0.45f, { 0.50f, 0.45f, 0.55f } }; break;
        case Effect::Phone:   s = { 0.70f, { 0.50f, 0.45f, 0.50f } }; break;
        case Effect::Reverb:  s = { 0.45f, { 0.55f, 0.55f, 0.30f } }; break;
        case Effect::Octave:  s = { 0.35f, { 0.15f, 0.50f, 0.50f } }; break; // abajo: peso
        case Effect::Scratch: s = { 0.85f, { scratchDivisionParam (3),
                                            scratchPatternParam (0),
                                            0.45f, 0.50f, 0.50f, 0.55f,
                                            0.12f } }; break; // BABY 1/8
        default: break; // legacy removidos en V5
    }
    return s;
}

inline const char* effectParamName (Effect e, int index)
{
    static const char* names[kEffectSlots][kMaxEffectParams] = {
        { "Tiempo",    "Feedback",   "Modo", "Low-cut", "High-cut", "Ducking", "Ancho" }, // Throw
        { "Largo",     "Tono",       "Tremolo"    }, // Reverse
        { "Tiempo",    "Modo",       "Gate", "Build", "Pitch", "Filtro", "Pan" }, // Stutter
        { "Frenada",   "Wow",        "Saturacion" }, // Tape
        { "Semitonos", "Formante",   "Saturacion" }, // Demon
        { "Ancho",     "Detune",     "Modulacion" }, // Doubler
        { "Suciedad",  "Resonancia", "Ancho banda"}, // Phone
        { "Tiempo",    "Feedback",   "Modo", "Low-cut", "High-cut", "Ducking", "Ancho" }, // Delay
        { "Tamano",    "Tono",       "Predelay"   }, // Reverb
        { "Largo",     "Brillo",     "Gap", "Volumen", "Curva" }, // Swell
        { "Corte",     "Resonancia", "Modo"       }, // Filter
        { "Velocidad", "Ancho",      "Forma"      }, // Pan
        { "Rate",      "Apertura",   "Patron"     }, // Gate
        { "Bits",      "Downsample", "Tono"       }, // Crush
        { "Octava",    "Tono",       "Ancho"      }, // Octave
        { "Tiempo",    "Feedback",   "Modo", "Low-cut", "High-cut", "Ducking", "Ancho" }, // Delay2
        { "Tiempo",    "Patron",     "Recorrido", "Empuje", "Tiron", "Corte", "Vinilo" } // Scratch
    };
    return names[(int) e][std::max (0, std::min (kMaxEffectParams - 1, index))];
}

// Presets FACON: punto de partida musical por efecto. Aplicar uno
// ajusta el efecto seleccionado (y la zona seleccionada si la hay).
struct Preset
{
    const char* name;
    Effect effect;
    EffectSettings settings;
    // Preset de doble capa (V11): ajuste acompanante opcional que
    // se aplica al otro delay al mismo tiempo.
    bool hasCompanion = false;
    Effect companionEffect = Effect::Delay;
    EffectSettings companionSettings {};
};

inline const std::vector<Preset>& presets()
{
    static const std::vector<Preset> list = {
        { "Entrada de cristal", Effect::Swell,   { 0.65f, { swellLengthParam (3), 0.62f, 0.375f, swellVolumeParam (1.0), 0.0f } } },
        { "Entrada profunda",   Effect::Swell,   { 0.75f, { swellLengthParam (5), 0.38f, 0.50f, swellVolumeParam (2.0), 1.0f } } },
        { "Respiro corto",      Effect::Swell,   { 0.55f, { swellLengthParam (0), 0.55f, 0.25f, swellVolumeParam (0.0), 0.5f } } },
        { "Throw de coro",      Effect::Throw,   { 0.75f, { delayDivisionParam (5), 0.62f, 1.0f, delayLowCutParam (300.0), delayHighCutParam (3800.0), 0.78f, 0.85f } } },
        { "Eco que florece",    Effect::Delay,   { 0.58f, { delayDivisionParam (8), 0.58f, 1.0f, delayLowCutParam (220.0), delayHighCutParam (6500.0), 0.72f, 0.90f } } },
        { "Eco de pulperia",    Effect::Delay,   { 0.50f, { delayDivisionParam (7), 0.52f, 0.5f, delayLowCutParam (320.0), delayHighCutParam (2400.0), 0.68f, 0.55f } } },
        { "Doble eco criollo",  Effect::Delay2,  { 0.48f, { delayDivisionParam (7), 0.55f, 1.0f, delayLowCutParam (350.0), delayHighCutParam (2200.0), 0.70f, 0.95f } },
          true, Effect::Delay, { 0.55f, { delayDivisionParam (5), 0.47f, 1.0f, delayLowCutParam (250.0), delayHighCutParam (5000.0), 0.55f, 0.85f } } },
        { "Rebote criollo",     Effect::Delay,   { 0.56f, { delayDivisionParam (4), 0.45f, 1.0f, delayLowCutParam (180.0), delayHighCutParam (11000.0), 0.45f, 1.0f } } },
        { "Reverb que florece", Effect::Reverb,  { 0.50f, { 0.62f, 0.50f, 0.55f } } },
        { "Sombra",             Effect::Octave,  { 0.62f, { 0.15f, 0.38f, 0.30f } } },
        { "Peso",               Effect::Octave,  { 0.50f, { 0.15f, 0.42f, 0.35f } } },
        { "Brillo",             Effect::Octave,  { 0.38f, { 0.50f, 0.65f, 0.70f } } },
        { "Telefono roto",      Effect::Phone,   { 0.92f, { 0.72f, 0.65f, 0.30f } } },
        { "Stutter de coro",   Effect::Stutter, { 0.88f, { stutterDivisionParam (3), stutterModeParam (0), 0.74f, 0.52f, stutterPitchParam (0.0), 0.58f, 0.32f } } },
        { "Consonante al frente", Effect::Stutter, { 0.90f, { stutterDivisionParam (3), stutterModeParam (0), 0.78f, 0.55f, stutterPitchParam (0.0), 0.58f, 0.28f } } },
        { "Roll al drop",      Effect::Stutter, { 0.92f, { stutterDivisionParam (1), stutterModeParam (1), 0.82f, 0.90f, stutterPitchParam (4.0), 0.70f, 0.38f } } },
        { "Roll de pulperia",  Effect::Stutter, { 0.88f, { stutterDivisionParam (1), stutterModeParam (1), 0.80f, 0.82f, stutterPitchParam (3.0), 0.68f, 0.42f } } },
        { "Tartamudo criollo", Effect::Stutter, { 0.86f, { stutterDivisionParam (3), stutterModeParam (2), 0.66f, 0.42f, stutterPitchParam (2.0), 0.54f, 0.48f } } },
        // ANTES de fabrica: 1/16, x4, build/fade-in ~55%, pan
        // ping-pong moderado 0.37, gate suave 0.70.
        { "Antes de la silaba", Effect::Stutter, { 0.88f, { stutterDivisionParam (3), stutterModeParam (kStutterModeBefore), 0.70f, 0.55f, stutterPitchParam (2.0), stutterBeforeParam (4), 0.37f } } },
        { "Antes al reves", Effect::Stutter, { 0.85f, { stutterDivisionParam (3), stutterModeParam (kStutterModeBeforeRev), 0.70f, 0.55f, stutterPitchParam (0.0), stutterBeforeParam (4), 0.37f } } },
        { "Antes con filo", Effect::Stutter, { 0.90f, { stutterDivisionParam (3), stutterModeParam (kStutterModeBefore), 0.76f, 0.70f, stutterPitchParam (1.0), stutterBeforeParam (6), 0.34f } } },
        { "Doble de coro",      Effect::Doubler, { 0.55f, { 0.62f, 0.40f, 0.65f } } },
        { "Frenada de coro",    Effect::Tape,    { 0.90f, { 0.65f, 0.35f, 0.45f } } },
        { "Entrada al reves",   Effect::Reverse, { 0.80f, { 0.65f, 0.60f, 0.10f } } },
        { "Scratch de coro",    Effect::Scratch, { 0.85f, { scratchDivisionParam (3), scratchPatternParam (1), 0.50f, 0.58f, 0.45f, 0.70f, 0.15f } } },
        { "Frenada scratch",    Effect::Scratch, { 0.90f, { scratchDivisionParam (5), scratchPatternParam (0), 0.70f, 0.40f, 0.65f, 0.35f, 0.25f } } },
    };
    return list;
}

// Ayuda de una linea por efecto (la muestra el editor abajo, estilo
// ayuda contextual: que hace lo que tenes seleccionado).
inline const char* effectHelp (Effect e)
{
    switch (e)
    {
        case Effect::Swell:   return "SWELL: pinta sobre la palabra; crece antes en compases, con volumen y curva propios, y desemboca en el ataque.";
        case Effect::Throw:   return "THROW: pinta el final de la frase; elegi tiempo y filtro, el eco sale disparado y se agacha bajo la voz.";
        case Effect::Delay:   return "DELAY: tiempo musical, filtro en el loop y ducking; cada repeticion se oscurece como cinta.";
        case Effect::Delay2:  return "DELAY 2: segunda capa de eco independiente; pinta otro tiempo y filtro sobre la misma frase y suenan los dos.";
        case Effect::Reverb:  return "REVERB: cola plate a hall filtrada, para abrir una palabra o un final.";
        case Effect::Reverse: return "REVERSE: la frase dada vuelta con reverb y tremolo al tempo, gesto de transicion.";
        case Effect::Stutter: return "STUTTER: slices al tempo que se repiten, aceleran o cortan la frase; modo ANTES tartamudea antes de la silaba y desemboca en ella.";
        case Effect::Tape:    return "TAPE: frenada de cinta con wow y saturacion, para cerrar una seccion.";
        case Effect::Doubler: return "DOUBLER: doble voz modulada que abre el estereo sin desafinar.";
        case Effect::Octave:  return "OCTAVA: capa paralela abajo para peso o arriba para aire; la voz seca queda intacta.";
        case Effect::Phone:   return "PHONE: telefono roto con saturacion, para intros, puentes y ad-libs.";
        case Effect::Scratch: return "SCRATCH: pinta la palabra y la bandeja la mueve adelante y atras al tempo; el tono sigue a la mano.";
        default:              return "";
    }
}

// ---- Bloques de 4 compases (V6) ----
// La cancion se lee en secciones: compases 1-4, 5-8, 9-12, 13-16...
// Funcion pura (testeable sin JUCE): dado el numero de compas del DAW
// (1-based), devuelve a que bloque pertenece, su rango y si alterna.
struct BarBlock
{
    int index = 0;      // 0 = compases 1-4, 1 = 5-8, 2 = 9-12, ...
    int firstBar = 1;
    int lastBar = 4;
    bool alternate = false; // tono B del fondo
};

inline BarBlock barBlockForBar (int bar)
{
    // Division con piso tambien para compases <= 0 (pickup / pre-roll):
    // el bloque sigue alineado a la grilla 1-4, 5-8, ...
    const int shifted = bar - 1;
    const int index = shifted >= 0 ? shifted / 4
                                   : - ((-shifted + 3) / 4);
    BarBlock block;
    block.index = index;
    block.firstBar = index * 4 + 1;
    block.lastBar = block.firstBar + 3;
    block.alternate = ((index % 2) + 2) % 2 == 1;
    return block;
}

inline std::string barBlockLabel (int bar)
{
    const auto block = barBlockForBar (bar);
    return std::to_string (block.firstBar) + "-"
         + std::to_string (block.lastBar);
}

// Compas (1-based) que contiene una posicion PPQ del proyecto.
inline int barForPpq (double ppq, int timeSigNumerator)
{
    const int numerator = std::max (1, timeSigNumerator);
    return (int) std::floor (ppq / (double) numerator) + 1;
}

// "5.1" / "0.4" / "-22.3": division con piso, correcta tambien
// antes del compas 1 (count-in / pre-roll). V21: el formato viejo
// con fmod daba "-23.-3".
inline std::string formatBarBeat (double ppq, int timeSigNumerator)
{
    const int numerator = std::max (1, timeSigNumerator);
    const double barStart = std::floor (ppq / (double) numerator)
                            * (double) numerator;
    const int bar = (int) (barStart / (double) numerator) + 1;
    const int beat = (int) std::floor (ppq - barStart) + 1;
    return std::to_string (bar) + "." + std::to_string (beat);
}

// Densidad de la regla segun px por compas: etiquetas cada
// 1/2/4/8/16 compases, nunca solapadas (V21).
inline int rulerLabelStepBars (double pxPerBar)
{
    if (pxPerBar >= 64.0) return 1;
    if (pxPerBar >= 34.0) return 2;
    if (pxPerBar >= 18.0) return 4;
    if (pxPerBar >= 9.0)  return 8;
    return 16;
}

// Paso de la grilla en negras segun zoom: subdivisiones solo de
// cerca, tiempo de lejos apenas, compas/bloque en vista amplia.
// Pocas lineas: la onda es la protagonista (V21).
inline double gridStepBeats (double pxPerBeat, int timeSigNumerator)
{
    const int numerator = std::max (1, timeSigNumerator);
    const double pxPerBar = pxPerBeat * (double) numerator;
    if (pxPerBeat > 110.0) return 0.25;
    if (pxPerBeat > 44.0)  return 1.0;
    if (pxPerBar > 28.0)   return (double) numerator;
    if (pxPerBar > 14.0)   return (double) numerator * 2.0;
    return (double) numerator * 4.0;
}

// Rango de contenido para Fit: cobertura + zonas con margen,
// sin el vacio del lienzo (headroom de rebase / huecos extremos).
inline std::pair<double, double> contentFitRange (
    const std::vector<std::pair<double, double>>& coverage,
    const std::vector<std::pair<double, double>>& zones,
    double durationSec, double marginSec)
{
    double lo = durationSec, hi = 0.0;
    for (const auto& iv : coverage)
        if (iv.second > iv.first)
        { lo = std::min (lo, iv.first); hi = std::max (hi, iv.second); }
    for (const auto& z : zones)
        if (z.second > z.first)
        { lo = std::min (lo, z.first); hi = std::max (hi, z.second); }
    if (hi <= lo || durationSec <= 0.0)
        return { 0.0, std::max (0.0, durationSec) };
    lo = std::max (0.0, lo - std::max (0.0, marginSec));
    hi = std::min (durationSec, hi + std::max (0.0, marginSec));
    if (hi - lo < 0.25) // gesto minimo: dar aire alrededor
    {
        const double mid = 0.5 * (lo + hi);
        lo = std::max (0.0, mid - 0.125);
        hi = std::min (durationSec, lo + 0.25);
        lo = std::max (0.0, hi - 0.25);
    }
    return { lo, hi };
}

namespace detail
{
    inline float clamp01 (float v) { return std::max (0.0f, std::min (1.0f, v)); }

    // Divisiones V8 de delay/throw (ver delayDivisionBeats arriba).
    inline double divisionBeats (float p, int beatsPerBar = 4)
    {
        return delayDivisionBeats (delayDivisionIndex (p), beatsPerBar);
    }
    // Rates de stutter/gate/pan en fracciones de negra.
    inline double rateBeats (float p)
    {
        const double rates[4] = { 0.5, 0.25, 0.125, 0.0625 }; // 1/8, 1/16, 1/32, 1/64
        return rates[std::min (3, (int) (clamp01 (p) * 4.0f))];
    }
    // Largo del swell en negras segun compases elegidos.
    inline double swellBeats (float p, int beatsPerBar = 4)
    {
        return swellLengthBars (swellLengthIndex (p))
               * (double) std::max (1, beatsPerBar);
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

    if (isEchoEffect (e))
    {
        if (index == 0)
            return delayDivisionName (delayDivisionIndex (p));
        if (index == 1)
        {
            std::snprintf (buf, sizeof (buf), "%d%%",
                           (int) std::lround (delayFeedback (p) * 100.0f));
            return buf;
        }
        if (index == 2)
            return delayModeName (delayModeIndex (p));
        if (index == 3)
        {
            std::snprintf (buf, sizeof (buf), "%d Hz",
                           (int) std::lround (delayLowCutHz (p)));
            return buf;
        }
        if (index == 4)
        {
            const double hz = delayHighCutHz (p);
            if (hz >= 10000.0)
                std::snprintf (buf, sizeof (buf), "%.0f kHz", hz / 1000.0);
            else
                std::snprintf (buf, sizeof (buf), "%.1f kHz", hz / 1000.0);
            return buf;
        }
    }
    if (e == Effect::Stutter && index == 0)
        return stutterDivisionName (stutterDivisionIndex (p));
    if (e == Effect::Stutter && index == 1)
        return stutterModeName (stutterModeIndex (p));
    if (e == Effect::Stutter && index == 4)
    {
        const double st = stutterPitchSemitones (p);
        std::snprintf (buf, sizeof (buf), "%s%.0f st",
                       st > 0.4 ? "+" : "", st);
        return buf;
    }
    if (e == Effect::Swell && index == 0)
        return std::string (swellLengthName (swellLengthIndex (p)))
               + " compas";
    if (e == Effect::Swell && index == 2)
    {
        std::snprintf (buf, sizeof (buf), "%d ms", (int) std::lround (p * 80.0f));
        return buf;
    }
    if (e == Effect::Swell && index == 3)
    {
        const double db = swellVolumeDb (p);
        std::snprintf (buf, sizeof (buf), "%s%.0f dB",
                       db > 0.4 ? "+" : "", db);
        return buf;
    }
    if (e == Effect::Swell && index == 4)
        return swellCurveName (swellCurveIndex (p));
    if (e == Effect::Scratch && index == 0)
        return scratchDivisionName (scratchDivisionIndex (p));
    if (e == Effect::Scratch && index == 1)
        return scratchPatternName (scratchPatternIndex (p));
    if (e == Effect::Octave && index == 0)
        return p < 0.34f ? "-12 st" : (p < 0.67f ? "+12 st" : "Ambas");
    return pct();
}

// Segundos de cola despues de la zona (segun parametros, con margen).
inline double effectTail (Effect e,
                          const std::array<float, kMaxEffectParams>& params,
                          double bpm = 120.0, int beatsPerBar = 4)
{
    switch (e)
    {
        case Effect::Throw:
        case Effect::Delay:
        case Effect::Delay2:
        {
            // Cola segun tiempo + feedback: repeticiones hasta caer
            // bajo -54 dB (tope practico 24), para que un delay de
            // 1 compas con feedback alto no se corte en el export.
            const double beat = bpm > 0.0 ? 60.0 / bpm : 0.5;
            const double delaySec = delayDivisionBeats (
                delayDivisionIndex (params[0]), beatsPerBar) * beat;
            const double fb = delayFeedbackForBpm (params[1], bpm);
            const int repeats = fb <= 0.01 ? 1
                : std::min (24, std::max (2,
                    (int) std::ceil (std::log (0.002) / std::log (fb))));
            return std::min (20.0, delaySec * repeats + 0.25);
        }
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
    std::array<float, kMaxEffectParams> params {
        0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f }; // snapshot al pintar
};

// Geometria visual del SWELL (V12): la misma cuenta que el audio.
// Ataque = inicio de la zona pintada; pico = ataque - gap; inicio
// de la cola = pico - largo en compases al BPM. La UI dibuja esto,
// no una aproximacion decorativa.
struct SwellVisual
{
    double start = 0.0;   // nace la cola (puede ser < 0: falta aire)
    double peak = 0.0;    // pico, justo antes del gap
    double attack = 0.0;  // ataque de la palabra/frase
    double lengthSec = 0.0;
    double gapSec = 0.0;
};
inline SwellVisual swellVisual (const Region& r, double bpm,
                                int beatsPerBar = 4)
{
    const double beat = bpm > 0.0 ? 60.0 / bpm : 0.5;
    SwellVisual v;
    v.attack = r.start;
    v.gapSec = detail::swellGapSeconds (r.params[2]);
    v.lengthSec = detail::swellBeats (r.params[0], beatsPerBar) * beat;
    v.peak = v.attack - v.gapSec;
    v.start = v.peak - v.lengthSec;
    return v;
}
// Geometria visual del STUTTER ANTES (V16): misma cuenta que el
// audio (stutterSchedule). Ataque = inicio de la zona pintada; el
// gesto previo nace en start (puede ser < 0: falta aire) y termina
// gap antes del ataque, donde la silaba aterriza intacta.
struct StutterBeforeVisual
{
    double start = 0.0;   // nace el tartamudeo previo
    double end = 0.0;     // termina la ultima repeticion
    double attack = 0.0;  // ataque de la silaba destino
    double lengthSec = 0.0;
    double gapSec = kStutterBeforeGapSec;
    int repeats = 0;
};
inline StutterBeforeVisual stutterBeforeVisual (const Region& r,
                                                double bpm)
{
    StutterBeforeVisual v;
    v.attack = r.start;
    v.end = r.start - kStutterBeforeGapSec;
    const auto schedule = stutterSchedule (
        std::max (0.01, r.end - r.start), bpm, r.params,
        stutterSeedForZone (r.start, r.end));
    v.repeats = (int) schedule.size();
    v.start = schedule.empty() ? v.end
                               : r.start + schedule.front().startSec;
    v.lengthSec = std::max (0.0, v.end - v.start);
    return v;
}
// Envolvente de crecimiento del swell en t (0 nace, 1 pico): la
// misma curva que aplica el DSP (suave/lineal/dramatica), para que
// la curva dibujada sea la que suena.
inline float swellEnvelopeAt (double t, int curve, double swellSec)
{
    t = std::max (0.0, std::min (1.0, t));
    if (curve == 1)
        return (float) t;
    if (curve == 2)
        return (float) ((std::exp (4.2 * t) - 1.0)
                        / (std::exp (4.2) - 1.0));
    const double softExp = 2.3 * std::min (
        1.0, 2.0 / std::max (0.25, swellSec));
    return (float) ((std::exp (softExp * t) - 1.0)
                    / (std::exp (softExp) - 1.0));
}

struct StereoBuffer
{
    double sampleRate = 44100.0;
    std::array<std::vector<float>, 2> ch;

    std::size_t length() const { return ch[0].size(); }
    double duration() const { return sampleRate > 0 ? (double) length() / sampleRate : 0.0; }
};



// Deteccion de ataque para el slice fuente del STUTTER (V20).
// Busca la consonante cercana al punto pintado con flujo de
// energia + contenido agudo en tramas de 5 ms (HFC/flux simple,
// sin FFT: offline y barato). Si el punto pintado ya es el
// ataque, devuelve ~0; si cayo en silencio o vocal suave y hay
// una consonante fuerte cerca, el slice nace ahi. La salida no
// se mueve: solo cambia de donde lee. Ventana acotada para no
// robar la palabra siguiente.
inline double stutterOnsetOffsetSec (const StereoBuffer& src,
                                     double paintedSec,
                                     double searchBackSec,
                                     double searchFwdSec)
{
    const double sr = src.sampleRate;
    if (sr <= 0.0 || src.length() < 256)
        return 0.0;
    const double hop = 0.005;
    const int back = (int) std::lround (searchBackSec / hop);
    const int fwd = (int) std::lround (searchFwdSec / hop);
    auto frameStats = [&] (double t, double& energy, double& hf)
    {
        energy = 0.0; hf = 0.0;
        const long start = (long) std::llround (t * sr);
        const long len = std::max<long> (16, (long) (hop * sr));
        double prev = 0.0;
        bool first = true;
        for (long i = 0; i < len; ++i)
        {
            const long pos = start + i;
            double v = 0.0;
            if (pos >= 0 && pos < (long) src.length())
                v = 0.5 * ((double) src.ch[0][(std::size_t) pos]
                           + (double) src.ch[1][(std::size_t) pos]);
            energy += v * v;
            if (! first)
            {
                const double d = v - prev;
                hf += d * d;
            }
            prev = v; first = false;
        }
        energy = std::sqrt (energy / (double) len);
        hf = std::sqrt (hf / (double) len);
    };
    // Puntaje de ataque: cuanto suben energia y agudos respecto
    // de la trama anterior, en escala logaritmica (una consonante
    // tras silencio puntua altisimo; una vocal sostenida, poco).
    auto onsetScore = [&] (double t)
    {
        double e0, h0, e1, h1;
        frameStats (t - hop, e0, h0);
        frameStats (t, e1, h1);
        const double rise = std::log1p (e1 * 40.0)
                            - std::log1p (e0 * 40.0);
        const double hfRise = std::log1p (h1 * 90.0)
                              - std::log1p (h0 * 90.0);
        return rise * 1.4 + hfRise + e1 * 1.2 + h1 * 0.8;
    };
    const double baseScore = onsetScore (paintedSec);
    double bestScore = baseScore;
    double bestOffset = 0.0;
    for (int k = -back; k <= fwd; ++k)
    {
        if (k == 0) continue;
        const double offset = k * hop;
        // Penalidad por distancia: cerca manda, lejos tiene que
        // ganar por mucho para mover el slice.
        const double score = onsetScore (paintedSec + offset)
                             - std::abs (offset) * 2.2;
        if (score > bestScore)
        {
            bestScore = score;
            bestOffset = offset;
        }
    }
    // Solo se mueve si la mejora es clara; si no, lo pintado manda.
    if (bestOffset == 0.0 || bestScore < baseScore + 0.45)
        return 0.0;
    // Un pelin antes del ataque para no comer la consonante.
    bestOffset -= 0.002;
    if (std::abs (bestOffset) < 0.006)
        return 0.0;
    return bestOffset;
}

namespace detail { inline float cubic (const std::vector<float>&, double); }

// ---- MEMORIA DE TIMELINE V9 (tipo Melodyne) ----
// Lienzo indexado por posicion de la cancion: cada tramo que suena
// con la captura armada queda guardado en su compas exacto y nada
// se olvida al grabar otra seccion. Punch-in: repasar un tramo
// actualiza solo ese tramo, con crossfade corto en los bordes.
// El mapa de cobertura dice que hay grabado y que falta. Sin JUCE:
// el procesador lo usa tal cual y los tests lo prueban solo.
struct MemoryInterval
{
    std::int64_t start = 0; // samples relativos al origen del lienzo
    std::int64_t end = 0;
};

class TimelineMemory
{
public:
    void init (std::int64_t capacitySamples, double sampleRate)
    {
        capacity_ = std::max<std::int64_t> (0, capacitySamples);
        sampleRate_ = sampleRate > 0.0 ? sampleRate : 44100.0;
        for (auto& c : canvas_.ch)
            c.assign ((std::size_t) capacity_, 0.0f);
        canvas_.sampleRate = sampleRate_;
        coverage_.assign ((std::size_t) capacity_, 0);
        extent_ = 0;
        covered_ = 0;
        originSample_ = -1;
        hasOrigin_ = false;
        originPpq_ = 0.0;
        bpm_ = 0.0;
        segmentActive_ = false;
    }

    bool ready() const { return capacity_ > 0; }
    std::int64_t capacity() const { return capacity_; }
    double sampleRate() const { return sampleRate_; }
    std::int64_t extent() const { return extent_; }
    std::int64_t coveredSamples() const { return covered_; }
    bool hasAudio() const { return covered_ > 0; }
    std::int64_t originSample() const { return originSample_; }
    // V21: el origen puede ser negativo legitimo (pre-roll antes
    // del compas 1); hasOrigin_ separa eso de "sin origen". Antes
    // origin<0 se leia como vacio y el origen se reseteaba solo,
    // desalineando audio, zonas y regla (compases -23 inventados).
    bool hasOrigin() const { return hasOrigin_; }
    double originPpq() const { return originPpq_; }
    double bpm() const { return bpm_; }
    void setOrigin (std::int64_t sample, double ppq, double bpm)
    {
        originSample_ = sample;
        hasOrigin_ = true;
        if (std::isfinite (ppq)) originPpq_ = ppq;
        if (bpm > 0.0) bpm_ = bpm;
    }
    void setOriginPpq (double ppq) { originPpq_ = ppq; }
    void setBpm (double bpm) { if (bpm > 0.0) bpm_ = bpm; }

    void clear()
    {
        for (auto& c : canvas_.ch)
            std::fill (c.begin(), c.end(), 0.0f);
        std::fill (coverage_.begin(), coverage_.end(), (std::uint8_t) 0);
        extent_ = 0;
        covered_ = 0;
        originSample_ = -1;
        hasOrigin_ = false;
        segmentActive_ = false;
    }

    float sample (int channel, std::int64_t pos) const
    {
        if (pos < 0 || pos >= capacity_)
            return 0.0f;
        return canvas_.ch[(std::size_t) std::max (0, std::min (1, channel))]
                         [(std::size_t) pos];
    }
    bool coveredAt (std::int64_t pos) const
    {
        return pos >= 0 && pos < capacity_
               && coverage_[(std::size_t) pos] != 0;
    }

    // Escribe un bloque del DAW en su posicion de cancion. Devuelve
    // samples escritos; si la posicion cae antes del origen devuelve
    // el negativo de lo que falta correr el lienzo (rebase), y si
    // cae despues de la capacidad escribe lo que entra (o 0).
    // Solo hilo de audio (o carga con la captura pausada): sin allocs.
    int write (std::int64_t songPos, const float* left, const float* right,
               int numSamples, int fadeSamples)
    {
        if (! ready() || numSamples <= 0)
            return 0;
        if (! hasOrigin_)
        {
            originSample_ = songPos;
            hasOrigin_ = true;
        }
        const std::int64_t rel = songPos - originSample_;
        if (rel < 0)
            return (int) rel; // falta rebase hacia atras
        if (rel >= capacity_)
            return 0;         // memoria llena hacia adelante
        const int toWrite = (int) std::min<std::int64_t> (
            numSamples, capacity_ - rel);
        // Segmento nuevo (arranque, salto o loop): crossfade de
        // entrada si pisa audio ya grabado, para no clickear.
        const bool newSegment = ! segmentActive_
                                || rel != segmentExpected_;
        if (newSegment)
        {
            endSegment (fadeSamples);
            segmentActive_ = true;
            segmentStart_ = rel;
            segmentFadeLeft_ = coveredAt (rel)
                ? std::max (0, fadeSamples) : 0;
            segmentFadeTotal_ = std::max (1, segmentFadeLeft_);
        }
        const float* src[2] = { left, right != nullptr ? right : left };
        for (int i = 0; i < toWrite; ++i)
        {
            const std::int64_t pos = rel + i;
            float w = 1.0f;
            if (segmentFadeLeft_ > 0)
            {
                const float t = 1.0f - (float) segmentFadeLeft_
                                           / (float) segmentFadeTotal_;
                w = 0.5f - 0.5f * std::cos (3.14159265f * t);
                --segmentFadeLeft_;
            }
            for (int c = 0; c < 2; ++c)
            {
                float& dst = canvas_.ch[(std::size_t) c][(std::size_t) pos];
                dst = dst * (1.0f - w) + src[c][i] * w;
            }
            if (coverage_[(std::size_t) pos] == 0)
            {
                coverage_[(std::size_t) pos] = 1;
                ++covered_;
            }
        }
        extent_ = std::max (extent_, rel + toWrite);
        segmentExpected_ = rel + toWrite;
        segmentEnd_ = rel + toWrite;
        return toWrite;
    }

    // Cierra el segmento: si despues sigue audio viejo, el ultimo
    // tramo nuevo se funde hacia el valor siguiente para que el
    // empalme punch-out no haga un escalon audible.
    void endSegment (int fadeSamples)
    {
        if (! segmentActive_)
            return;
        segmentActive_ = false;
        const int fade = (int) std::min<std::int64_t> (
            std::max (0, fadeSamples),
            std::max<std::int64_t> (0, segmentEnd_ - segmentStart_));
        if (fade <= 0 || ! coveredAt (segmentEnd_))
            return;
        for (int c = 0; c < 2; ++c)
        {
            auto& ch = canvas_.ch[(std::size_t) c];
            const float next = ch[(std::size_t) segmentEnd_];
            for (int i = 0; i < fade; ++i)
            {
                const std::int64_t pos = segmentEnd_ - fade + i;
                const float t = (float) (i + 1) / (float) fade;
                const float w = 0.5f - 0.5f * std::cos (3.14159265f * t);
                ch[(std::size_t) pos] =
                    ch[(std::size_t) pos] * (1.0f - w) + next * w;
            }
        }
    }
    bool segmentActive() const { return segmentActive_; }

    // Corre el lienzo a la derecha para capturar antes del origen.
    // Devuelve los samples corridos (0 si no entra). Hilo de fondo.
    std::int64_t shiftRight (std::int64_t amount)
    {
        if (amount <= 0 || extent_ + amount > capacity_)
            return 0;
        endSegment (0);
        for (auto& c : canvas_.ch)
        {
            std::move_backward (c.begin(), c.begin() + (long) extent_,
                                c.begin() + (long) (extent_ + amount));
            std::fill (c.begin(), c.begin() + (long) amount, 0.0f);
        }
        std::move_backward (coverage_.begin(),
                            coverage_.begin() + (long) extent_,
                            coverage_.begin() + (long) (extent_ + amount));
        std::fill (coverage_.begin(), coverage_.begin() + (long) amount,
                   (std::uint8_t) 0);
        extent_ += amount;
        if (hasOrigin_)
            originSample_ -= amount; // puede quedar negativo: ok
        return amount;
    }

    // Recorta vacio al principio del lienzo (headroom de rebase
    // viejo): corre audio/cobertura a la izquierda y adelanta el
    // origen la misma cantidad, asi cada tramo sigue en su compas
    // real. Devuelve samples recortados. Hilo de fondo.
    std::int64_t trimLeading (std::int64_t amount)
    {
        amount = std::max<std::int64_t> (0,
                     std::min (amount, extent_));
        if (amount <= 0)
            return 0;
        endSegment (0);
        for (auto& c : canvas_.ch)
        {
            std::move (c.begin() + (long) amount,
                       c.begin() + (long) extent_, c.begin());
            std::fill (c.begin() + (long) (extent_ - amount),
                       c.begin() + (long) extent_, 0.0f);
        }
        std::move (coverage_.begin() + (long) amount,
                   coverage_.begin() + (long) extent_,
                   coverage_.begin());
        std::fill (coverage_.begin() + (long) (extent_ - amount),
                   coverage_.begin() + (long) extent_,
                   (std::uint8_t) 0);
        extent_ -= amount;
        if (hasOrigin_)
        {
            originSample_ += amount;
            if (bpm_ > 0.0 && sampleRate_ > 0.0)
                originPpq_ += (double) amount / sampleRate_
                              * bpm_ / 60.0;
        }
        return amount;
    }

    // Olvida un rango (samples relativos): audio y cobertura fuera.
    void forgetRange (std::int64_t start, std::int64_t end)
    {
        endSegment (0);
        start = std::max<std::int64_t> (0, start);
        end = std::min (capacity_, end);
        for (std::int64_t i = start; i < end; ++i)
        {
            if (coverage_[(std::size_t) i] != 0)
                --covered_;
            coverage_[(std::size_t) i] = 0;
            canvas_.ch[0][(std::size_t) i] = 0.0f;
            canvas_.ch[1][(std::size_t) i] = 0.0f;
        }
        while (extent_ > 0 && ! coveredAt (extent_ - 1))
            --extent_;
    }

    std::vector<MemoryInterval> intervals() const
    {
        std::vector<MemoryInterval> out;
        std::int64_t i = 0;
        while (i < extent_)
        {
            if (coverage_[(std::size_t) i] == 0) { ++i; continue; }
            const std::int64_t start = i;
            while (i < extent_ && coverage_[(std::size_t) i] != 0)
                ++i;
            out.push_back ({ start, i });
        }
        return out;
    }

    // Copia recortada al extent (huecos en silencio) para render.
    StereoBuffer snapshot() const
    {
        StereoBuffer out;
        out.sampleRate = sampleRate_;
        for (int c = 0; c < 2; ++c)
            out.ch[(std::size_t) c].assign (
                canvas_.ch[(std::size_t) c].begin(),
                canvas_.ch[(std::size_t) c].begin() + (long) extent_);
        return out;
    }
    void copyRange (std::int64_t start, int count, StereoBuffer& out) const
    {
        out.sampleRate = sampleRate_;
        const std::int64_t n = std::max<std::int64_t> (
            0, std::min<std::int64_t> (count, extent_ - start));
        for (int c = 0; c < 2; ++c)
        {
            out.ch[(std::size_t) c].assign ((std::size_t) n, 0.0f);
            if (n > 0 && start >= 0)
                std::copy (canvas_.ch[(std::size_t) c].begin() + (long) start,
                           canvas_.ch[(std::size_t) c].begin()
                               + (long) (start + n),
                           out.ch[(std::size_t) c].begin());
        }
    }

    // Cambio de sample rate conservando la memoria (cubico).
    void resample (double newRate, std::int64_t newCapacity)
    {
        if (newRate <= 0.0 || std::abs (newRate - sampleRate_) < 0.5)
        {
            if (newCapacity > capacity_)
            {
                for (auto& c : canvas_.ch)
                    c.resize ((std::size_t) newCapacity, 0.0f);
                coverage_.resize ((std::size_t) newCapacity, 0);
                capacity_ = newCapacity;
            }
            return;
        }
        const double ratio = newRate / sampleRate_;
        TimelineMemory next;
        next.init (newCapacity, newRate);
        const std::int64_t newExtent = std::min (
            newCapacity, (std::int64_t) std::llround (extent_ * ratio));
        for (std::int64_t i = 0; i < newExtent; ++i)
        {
            const double pos = (double) i / ratio;
            for (int c = 0; c < 2; ++c)
                next.canvas_.ch[(std::size_t) c][(std::size_t) i] =
                    detail::cubic (canvas_.ch[(std::size_t) c], pos);
            const std::int64_t srcPos = (std::int64_t) std::llround (pos);
            if (coveredAt (srcPos))
            {
                next.coverage_[(std::size_t) i] = 1;
                ++next.covered_;
            }
        }
        next.extent_ = newExtent;
        next.originSample_ = hasOrigin_
            ? (std::int64_t) std::llround (originSample_ * ratio) : -1;
        next.hasOrigin_ = hasOrigin_;
        next.originPpq_ = originPpq_;
        next.bpm_ = bpm_;
        *this = std::move (next);
    }

    // ---- Persistencia sparse: solo tramos capturados, 16-bit ----
    // Blob binario propio (el procesador lo comprime con GZIP y lo
    // guarda en base64 dentro del estado). Huecos cortos (<0.25 s)
    // se fusionan para no fragmentar. Tope de bytes: si se excede
    // devuelve vacio y el llamador avisa sin perder las zonas.
    std::vector<std::uint8_t> encode (std::size_t maxBytes) const
    {
        std::vector<std::uint8_t> out;
        auto put32 = [&] (std::uint32_t v)
        {
            for (int i = 0; i < 4; ++i)
                out.push_back ((std::uint8_t) (v >> (8 * i)));
        };
        auto put64 = [&] (std::int64_t v)
        {
            const auto u = (std::uint64_t) v;
            for (int i = 0; i < 8; ++i)
                out.push_back ((std::uint8_t) (u >> (8 * i)));
        };
        auto putDouble = [&] (double d)
        {
            std::uint64_t u = 0;
            std::memcpy (&u, &d, 8);
            put64 ((std::int64_t) u);
        };
        out.insert (out.end(), { 'F', 'C', 'N', 'M' });
        put32 (1); // version del blob
        putDouble (sampleRate_);
        put64 (originSample_);
        putDouble (originPpq_);
        putDouble (bpm_);
        // Tramos fusionando huecos cortos.
        const std::int64_t mergeGap = (std::int64_t) (sampleRate_ * 0.25);
        auto runs = intervals();
        std::vector<MemoryInterval> merged;
        for (const auto& r : runs)
        {
            if (! merged.empty() && r.start - merged.back().end <= mergeGap)
                merged.back().end = r.end;
            else
                merged.push_back (r);
        }
        put32 ((std::uint32_t) merged.size());
        for (const auto& r : merged)
        {
            put64 (r.start);
            put64 (r.end - r.start);
            for (std::int64_t i = r.start; i < r.end; ++i)
                for (int c = 0; c < 2; ++c)
                {
                    const float v = std::max (-1.0f, std::min (1.0f,
                        canvas_.ch[(std::size_t) c][(std::size_t) i]));
                    const auto q = (std::int16_t) std::lround (v * 32767.0f);
                    out.push_back ((std::uint8_t) ((std::uint16_t) q & 0xff));
                    out.push_back ((std::uint8_t) ((std::uint16_t) q >> 8));
                }
            if (out.size() > maxBytes)
                return {};
        }
        return out;
    }

    bool decode (const std::uint8_t* data, std::size_t size,
                 std::int64_t capacitySamples)
    {
        if (data == nullptr || size < 44
            || std::memcmp (data, "FCNM", 4) != 0)
            return false;
        std::size_t pos = 4;
        auto get32 = [&]() -> std::uint32_t
        {
            std::uint32_t v = 0;
            for (int i = 0; i < 4 && pos < size; ++i)
                v |= (std::uint32_t) data[pos++] << (8 * i);
            return v;
        };
        auto get64 = [&]() -> std::int64_t
        {
            std::uint64_t v = 0;
            for (int i = 0; i < 8 && pos < size; ++i)
                v |= (std::uint64_t) data[pos++] << (8 * i);
            return (std::int64_t) v;
        };
        auto getDouble = [&]() -> double
        {
            const std::int64_t bits = get64();
            double d = 0.0;
            std::memcpy (&d, &bits, 8);
            return d;
        };
        if (get32() != 1)
            return false;
        const double sr = getDouble();
        const std::int64_t origin = get64();
        const double ppq = getDouble();
        const double bpm = getDouble();
        if (sr < 8000.0 || sr > 384000.0 || ! std::isfinite (ppq))
            return false;
        const std::uint32_t chunks = get32();
        if (chunks > 4096)
            return false;
        init (capacitySamples, sr);
        originSample_ = origin;
        hasOrigin_ = chunks > 0; // origen negativo guardado = valido
        originPpq_ = ppq;
        bpm_ = bpm;
        for (std::uint32_t k = 0; k < chunks; ++k)
        {
            if (pos + 16 > size)
                return false;
            const std::int64_t start = get64();
            const std::int64_t count = get64();
            if (start < 0 || count < 0 || start + count > capacity_
                || pos + (std::size_t) count * 4 > size)
                return false;
            for (std::int64_t i = 0; i < count; ++i)
                for (int c = 0; c < 2; ++c)
                {
                    const auto q = (std::int16_t) (
                        (std::uint16_t) data[pos]
                        | ((std::uint16_t) data[pos + 1] << 8));
                    pos += 2;
                    canvas_.ch[(std::size_t) c][(std::size_t) (start + i)] =
                        (float) q / 32767.0f;
                }
            for (std::int64_t i = start; i < start + count; ++i)
                if (coverage_[(std::size_t) i] == 0)
                {
                    coverage_[(std::size_t) i] = 1;
                    ++covered_;
                }
            extent_ = std::max (extent_, start + count);
        }
        return true;
    }

private:
    StereoBuffer canvas_;
    std::vector<std::uint8_t> coverage_;
    std::int64_t capacity_ = 0;
    std::int64_t extent_ = 0;
    std::int64_t covered_ = 0;
    std::int64_t originSample_ = -1;
    bool hasOrigin_ = false;
    double originPpq_ = 0.0;
    double bpm_ = 0.0;
    double sampleRate_ = 44100.0;
    bool segmentActive_ = false;
    std::int64_t segmentStart_ = 0;
    std::int64_t segmentEnd_ = 0;
    std::int64_t segmentExpected_ = -1;
    int segmentFadeLeft_ = 0;
    int segmentFadeTotal_ = 1;
};

// Etiqueta de cobertura en compases: "9-16 y 33-48". Fusiona
// intervalos que se tocan en la grilla de compases.
inline std::string memoryCoverageLabel (
    const std::vector<MemoryInterval>& intervals, double originPpq,
    double bpm, double sampleRate, int timeSigNumerator)
{
    if (intervals.empty() || bpm <= 0.0 || sampleRate <= 0.0)
        return {};
    const int numerator = std::max (1, timeSigNumerator);
    const double beatSec = 60.0 / bpm;
    std::vector<std::pair<int, int>> bars;
    for (const auto& iv : intervals)
    {
        const double startPpq = originPpq
            + (double) iv.start / sampleRate / beatSec;
        const double endPpq = originPpq
            + (double) iv.end / sampleRate / beatSec;
        const int first = barForPpq (startPpq, numerator);
        const int last = barForPpq (std::max (startPpq, endPpq - 0.001),
                                    numerator);
        if (! bars.empty() && first <= bars.back().second + 1)
            bars.back().second = std::max (bars.back().second, last);
        else
            bars.push_back ({ first, last });
    }
    std::string out;
    for (std::size_t i = 0; i < bars.size(); ++i)
    {
        if (i > 0)
            out += (i + 1 == bars.size() ? " y " : ", ");
        out += std::to_string (bars[i].first);
        if (bars[i].second > bars[i].first)
            out += "-" + std::to_string (bars[i].second);
    }
    return out;
}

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
inline double renderPreRollSeconds (const std::vector<Region>& regions,
                                    double bpm, int beatsPerBar = 4)
{
    const double beat = bpm > 0.0 ? 60.0 / bpm : 0.5;
    double need = 0.0;
    for (const auto& r : regions)
    {
        if (r.effect == Effect::Swell)
            need = std::max (need, detail::swellBeats (r.params[0], beatsPerBar) * beat
                                   + detail::swellGapSeconds (r.params[2]) - r.start);
        else if (r.effect == Effect::Stutter
                 && isStutterBeforeMode (r.params))
        {
            // El tartamudeo previo tambien nace antes de la zona:
            // el render (y el export/delta) incluye su pre-roll.
            const auto v = stutterBeforeVisual (r, bpm);
            need = std::max (need, -v.start);
        }
    }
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
            // V13 mono-seguro: tomas correlacionadas (1 / 0.28 en
            // vez de 1 / -0.72). Antes la cola se cancelaba en
            // mono (-12 a -14 dB: en el parlante del celular el
            // swell/reverb desaparecia); ahora la perdida mono
            // queda bajo 3 dB y el estereo sigue ancho.
            float outL = 0.0f, outR = 0.0f;
            for (int k = 0; k < N; ++k)
            {
                outL += v[k] * ((k % 2 == 0) ? 1.0f : 0.28f);
                outR += v[k] * ((k % 2 == 0) ? 0.28f : 1.0f);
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
            // 0.50 (antes 0.42) compensa el nivel estereo de las
            // tomas nuevas: misma presencia, sin cancelacion mono.
            result[0][i] = outLpL.process (outHpL.process (outL)) * outGain * 0.50f;
            result[1][i] = outLpR.process (outHpR.process (outR)) * outGain * 0.50f;
        }
        return result;
    }

    // ------------------------------------------ eco creativo V8
    // Delay/throw con tiempo musical exacto (lectura cubica con
    // fraccion de sample), filtro biquad DENTRO del loop: la salida
    // de la linea pasa por low-cut + high-cut antes de sonar y de
    // volver, asi cada repeticion se filtra mas que la anterior,
    // como un delay analogico/tape. Saturacion suave y soft-clip en
    // el loop: feedback al 90% no autooscila descontrolado.
    // Modos: Mono (suma a un eco central), Estereo (cada canal su
    // loop) y Ping-pong (cross-feedback, rebota L-R). Ducking por
    // envolvente de la voz seca y ancho por mid/side a la salida.
    struct EchoOptions
    {
        double delaySamples = 0.0;
        float feedback = 0.4f;   // 0..0.90
        double lowCutHz = 250.0;
        double highCutHz = 5000.0;
        int mode = 2;            // 0 mono, 1 estereo, 2 ping-pong
        float ducking = 0.55f;   // 0..1
        float width = 0.85f;     // 0..1
        double tailSec = 3.4;
    };

    inline std::array<std::vector<float>, 2> echoWet (
        const std::array<std::vector<float>, 2>& seg,
        const StereoBuffer& src, std::size_t srcStart,
        double sr, const EchoOptions& opt)
    {
        const std::size_t outLen = seg[0].size()
                                   + (std::size_t) (sr * opt.tailSec);
        std::array<std::vector<float>, 2> result;
        result[0].assign (outLen, 0.0f);
        result[1].assign (outLen, 0.0f);

        const double delaySamples = std::max (1.0, opt.delaySamples);
        const std::size_t lineLen = (std::size_t) std::ceil (delaySamples)
                                    + 8192;
        std::array<std::vector<float>, 2> lines;
        lines[0].assign (lineLen, 0.0f);
        lines[1].assign (lineLen, 0.0f);
        std::size_t write = 0;

        // Filtro del loop: HP + LP biquad con resonancia suave. Los
        // coeficientes son fijos por render (offline): sin zipper.
        Biquad hp[2], lp[2];
        for (int c = 0; c < 2; ++c)
        {
            hp[c].set (FilterType::Highpass, sr, opt.lowCutHz, 0.707);
            lp[c].set (FilterType::Lowpass, sr, opt.highCutHz, 0.9);
        }
        const float feedback = std::max (0.0f, std::min (0.90f, opt.feedback));
        const float duckAmount = clamp01 (opt.ducking);

        auto readLine = [&] (int c, double readPos) -> float
        {
            const auto& buf = lines[(std::size_t) c];
            const long base = (long) std::floor (readPos);
            const float frac = (float) (readPos - (double) base);
            auto at = [&] (long k) -> float
            {
                const long m = (long) buf.size();
                return buf[(std::size_t) ((k % m + m) % m)];
            };
            const float x0 = at (base - 1), x1 = at (base),
                        x2 = at (base + 1), x3 = at (base + 2);
            return x1 + 0.5f * frac * (x2 - x0
                   + frac * (2.0f * x0 - 5.0f * x1 + 4.0f * x2 - x3
                   + frac * (3.0f * (x1 - x2) + x3 - x0)));
        };

        // Envolvente del dry para el ducking (ataque rapido, release musical).
        float env = 0.0f;
        const float attack = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));
        const float release = (float) (1.0 - std::exp (-1.0 / (0.19 * sr)));
        const float sideGain = 0.15f + 0.85f * clamp01 (opt.width);

        for (std::size_t i = 0; i < outLen; ++i)
        {
            const float dryNow = (srcStart + i < src.length())
                ? std::max (std::abs (src.ch[0][srcStart + i]),
                            std::abs (src.ch[1][srcStart + i]))
                : 0.0f;
            env += (dryNow > env ? attack : release) * (dryNow - env);
            const float duck = 1.0f - duckAmount
                               * std::min (1.0f, env * 2.4f);

            const double readPos = (double) write - delaySamples;
            float delayed[2], filtered[2];
            for (int c = 0; c < 2; ++c)
            {
                delayed[c] = readLine (c, readPos);
                filtered[c] = lp[c].process (hp[c].process (delayed[c]));
            }
            if (opt.mode == 0)
            {
                // Mono: un solo eco central (promedio de canales).
                const float mono = 0.5f * (filtered[0] + filtered[1]);
                filtered[0] = filtered[1] = mono;
            }

            float in[2];
            for (int c = 0; c < 2; ++c)
                in[c] = i < seg[(std::size_t) c].size()
                            ? seg[(std::size_t) c][i] : 0.0f;
            if (opt.mode == 0)
                in[0] = in[1] = 0.5f * (in[0] + in[1]);

            for (int c = 0; c < 2; ++c)
            {
                // Ping-pong: lo que vuelve a cada linea es el eco
                // filtrado del OTRO canal (rebota L-R-L-R).
                const float fbSource = opt.mode == 2 ? filtered[1 - c]
                                                     : filtered[c];
                // Perdida leve del loop: aun con feedback 90% y
                // filtro abierto las repeticiones decaen, nunca
                // autooscilan contra el limitador.
                // tanh pelado (ganancia <= 1): el softClip
                // normalizado amplifica senal chica y en un loop
                // eso autooscila.
                const float fb = std::tanh (fbSource * 1.15f);
                lines[(std::size_t) c][write] =
                    std::tanh (in[c] * 0.88f + fb * feedback * 0.93f);
            }

            // Salida con ancho mid/side y ducking.
            const float mid = 0.5f * (filtered[0] + filtered[1]);
            const float side = 0.5f * (filtered[0] - filtered[1]) * sideGain;
            result[0][i] = (mid + side) * duck;
            result[1][i] = (mid - side) * duck;
            write = (write + 1) % lineLen;
        }
        return result;
    }

    inline EchoOptions echoOptionsFromParams (
        const std::array<float, kMaxEffectParams>& params,
        double sr, double beat, int beatsPerBar, double tailSec,
        double bpm = 120.0)
    {
        EchoOptions opt;
        opt.delaySamples = sr * beat
            * delayDivisionBeats (delayDivisionIndex (params[0]), beatsPerBar);
        opt.feedback = delayFeedbackForBpm (params[1], bpm);
        opt.mode = delayModeIndex (params[2]);
        opt.lowCutHz = delayLowCutHz (params[3]);
        opt.highCutHz = delayHighCutHz (params[4]);
        opt.ducking = clamp01 (params[5]);
        opt.width = clamp01 (params[6]);
        opt.tailSec = tailSec;
        return opt;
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
                             const Region& region, double bpm, std::size_t pad,
                             int beatsPerBar = 4)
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
        // Suma aditiva (colas): fade-in corto y fade-out coseno de
        // 10 ms al final del wet. V19: sin fade-out, un wet que
        // termina con la zona (DOUBLER) cortaba de golpe: escalon
        // medido de 0.168 entre samples = chasquido al exportar y
        // tambien en la reproduccion interna. En colas que ya
        // decayeron (delay/reverb) el fade cae sobre silencio.
        auto addWet = [&] (const std::array<std::vector<float>, 2>& wet, float gain)
        {
            const std::size_t inFade = (std::size_t) (sr * 0.004);
            const std::size_t outFade = (std::size_t) (sr * 0.010);
            for (int c = 0; c < 2; ++c)
                for (std::size_t i = 0; i < wet[(std::size_t) c].size()
                     && outS + i < out.length(); ++i)
                {
                    const std::size_t wetLen = wet[(std::size_t) c].size();
                    float g = gain * (i < inFade
                        ? 0.5f - 0.5f * std::cos ((float) kPi * (float) i / (float) inFade)
                        : 1.0f);
                    if (outFade > 0 && i + outFade >= wetLen)
                        g *= 0.5f - 0.5f * std::cos ((float) kPi
                            * (float) (wetLen - 1 - i) / (float) outFade);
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
                const double swellSec = swellBeats (p0, beatsPerBar) * beat;
                const float volumeGain = (float) std::pow (
                    10.0, swellVolumeDb (region.params[3]) / 20.0);
                const int curve = swellCurveIndex (region.params[4]);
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

                // --- Nivel: default V8 ~5 dB bajo la palabra (V7
                // quedaba ~8 dB abajo y a veces no se escuchaba);
                // VOLUMEN suma/resta -12/+8 dB sobre eso (V13). Tope
                // por RMS para que no tape aunque la palabra sea
                // muy dinamica; el softClip final evita clipping.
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
                normGain = std::min (normGain, 4.0f)
                           * 1.4125f /* +3 dB default V8 */ * volumeGain;

                // --- Ubicar: termina gapLen antes del ataque.
                const long endPos = (long) outS - (long) gapLen;
                const long startPos = endPos - (long) take;
                const double lpStart = 900.0 + 2600.0 * p1;   // oscuro al nacer
                const double lpEnd   = 3800.0 + 9200.0 * p1;  // BRILLO al crecer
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
                    // CURVA de crecimiento: suave (la de siempre),
                    // lineal, o dramatica (aguanta y explota al final).
                    // En largos largos la suave se abre antes: si no,
                    // un swell de 2 compases recien se oye en el ultimo.
                    const double softExp = 2.3 * std::min (
                        1.0, 2.0 / std::max (0.25, swellSec));
                    float env = curve == 1 ? (float) t
                        : curve == 2
                            ? (float) ((std::exp (4.2 * t) - 1.0)
                                       / (std::exp (4.2) - 1.0))
                            : (float) ((std::exp (softExp * t) - 1.0)
                                       / (std::exp (softExp) - 1.0));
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
                    // Ancho controlado, mono-compatible (V13: side
                    // al 68%, la cola ya no se cancela en mono).
                    const float mid = 0.5f * (v[0] + v[1]);
                    const float side = 0.34f * (v[0] - v[1]);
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
                // V13: makeup +2,5 dB. El gesto restaba ~3 dB y se
                // notaba como error de mezcla, no como efecto.
                for (auto& c : wet)
                    for (auto& v : c)
                        v *= 1.3335f;
                // Dentro de la zona reemplaza, fuera suma cola.
                // V19: el wet NO se apaga al final de la zona (antes
                // edgeGain lo llevaba a 0 en el ultimo sample y la
                // cola entraba de golpe afuera: escalon medido de
                // 0.117 = chasquido). Ahora el wet entra con fade-in
                // de 10 ms y sigue continuo hacia la cola; lo que
                // cruza suave en el borde es el dry, que vuelve de
                // (1-mix) a 1 con el crossfade de siempre.
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < wet[(std::size_t) c].size()
                         && outS + i < out.length(); ++i)
                    {
                        const float wetGain = mix * (i < fade
                            ? 0.5f - 0.5f * std::cos ((float) kPi
                                  * (float) i / (float) fade)
                            : 1.0f);
                        if (i < segLen)
                        {
                            const float dryGain = 1.0f
                                - mix * edgeGain (i, segLen, fade);
                            out.ch[(std::size_t) c][outS + i] =
                                seg[(std::size_t) c][i] * dryGain
                                + wet[(std::size_t) c][i] * wetGain;
                        }
                        else
                        {
                            out.ch[(std::size_t) c][outS + i] +=
                                wet[(std::size_t) c][i] * wetGain;
                        }
                    }
                break;
            }
            case Effect::Stutter:
            {
                // STUTTER V15: slices alineados a la grilla desde el
                // inicio de la zona (stutterSchedule, la misma cuenta
                // que dibuja la UI). Fades coseno 2-5 ms adaptativos
                // por slice, gate width/tail, build de nivel, pitch
                // varispeed con anti-alias, filtro que adelgaza y
                // pan ping-pong mono-seguro.
                const double zoneSec = (double) segLen / sr;
                const auto schedule = stutterSchedule (
                    zoneSec, bpm, region.params,
                    stutterSeedForZone (region.start, region.end));
                const double gateWidth = stutterGateWidth (region.params[2]);
                // ANTES: params[5] es LARGO, el filtro queda neutro
                // y el barrido lo aporta el build hacia el ataque.
                const bool before = isStutterBeforeMode (region.params)
                                    && ! schedule.empty();
                const float filtro = before
                    ? 0.5f : clamp01 (region.params[5]);
                const double wetOriginSec = before
                    ? schedule.front().startSec : 0.0;
                const std::size_t wetLen = before
                    ? (std::size_t) std::ceil (
                          (-kStutterBeforeGapSec - wetOriginSec) * sr)
                    : segLen;
                std::array<std::vector<float>, 2> wet;
                for (auto& c : wet)
                    c.assign (wetLen, 0.0f);
                // V20: slice fuente en la consonante cercana.
                // CLASICO/BUILD/ANTES buscan desde el inicio
                // pintado; PALINDROMO/AZAR ajustan cada fuente de
                // grilla a su ataque; GATE lee la frase tal cual.
                const int stutterMode = stutterModeIndex (
                    region.params[1]);
                const double mainOnset = stutterMode == 4 ? 0.0
                    : stutterOnsetOffsetSec (src, region.start,
                                             0.045, 0.190);
                std::array<double, 64> onsetCache;
                onsetCache.fill (1e9);
                auto onsetForSource = [&] (double sourceSec)
                {
                    if (stutterMode <= 1 || before)
                        return mainOnset;
                    if (stutterMode == 4)
                        return 0.0;
                    const int key = (int) std::llround (
                        sourceSec * 200.0);
                    const int slot = ((key % 64) + 64) % 64;
                    if (onsetCache[(std::size_t) slot] > 1e8)
                        onsetCache[(std::size_t) slot] =
                            stutterOnsetOffsetSec (
                                src, region.start + sourceSec,
                                0.045, 0.045);
                    return onsetCache[(std::size_t) slot];
                };
                // Filtro por canal, estado continuo entre slices.
                Biquad hp[2], lp[2], formant[2];
                OnePole antiAlias[2];
                double wetSum = 0.0, drySum = 0.0;
                std::size_t audibleSamples = 0;
                for (std::size_t sliceIndex = 0;
                     sliceIndex < schedule.size(); ++sliceIndex)
                {
                    const auto& slice = schedule[sliceIndex];
                    const long sliceStartRaw = std::llround (
                        (slice.startSec + slice.timingOffsetSec
                         - wetOriginSec) * sr);
                    const std::size_t sliceStart = (std::size_t)
                        std::max<long> (0, sliceStartRaw);
                    const std::size_t sliceLen = std::min<std::size_t> (
                        (std::size_t) std::llround (slice.durationSec * sr),
                        wetLen > sliceStart ? wetLen - sliceStart : 0);
                    if (sliceLen == 0 || slice.gain <= 0.001f)
                        continue;
                    const double ratio = std::pow (2.0,
                        slice.pitchSemitones / 12.0);
                    // Filtro: neutro al centro; izquierda oscurece
                    // (LP baja), derecha adelgaza (HP sube). El
                    // build suma barrido: HP sube y LP abre al final.
                    // Filtro musical V20: barrido por repeticion
                    // ligado al build, resonancia suave que crece
                    // con el gesto y extremo tipo telefono.
                    const double sweep = slice.filterSweep;
                    double lpHz = filtro < 0.5f
                        ? std::exp (std::log (750.0)
                            + (std::log (18000.0) - std::log (750.0))
                                  * (filtro * 2.0))
                        : 18000.0;
                    lpHz *= 1.0 + 0.35 * sweep;
                    const double hpHz = (filtro > 0.5f
                        ? std::exp (std::log (20.0)
                            + (std::log (1250.0) - std::log (20.0))
                                  * ((filtro - 0.5f) * 2.0))
                        : 20.0)
                        + sweep * 520.0;
                    // Compensacion formante: al subir pitch con
                    // varispeed los formantes suben y suena
                    // caricatura; un peaking inverso suave en la
                    // zona vocal lo devuelve a persona. Al bajar,
                    // apenas abre. No es formant shift real: es
                    // el compromiso barato y musical.
                    const double formantDb = std::max (-5.0,
                        std::min (3.5, -slice.pitchSemitones * 0.42));
                    for (int c = 0; c < 2; ++c)
                    {
                        hp[c].set (FilterType::Highpass, sr,
                                   std::min (3200.0, hpHz),
                                   0.707 + 0.85 * sweep);
                        lp[c].set (FilterType::Lowpass, sr,
                                   std::min (18500.0, lpHz),
                                   0.707 + 0.45 * sweep);
                        formant[c].set (FilterType::Peaking, sr,
                                        820.0, 1.05, formantDb);
                        antiAlias[c].setFreq (sr, std::min (18000.0,
                            14000.0 / std::max (1.0, ratio)));
                    }
                    // Pan ping-pong mono-seguro: se atenua un lado y
                    // se normaliza la suma, el mono no cancela.
                    const float atten = 0.45f * std::abs (slice.pan);
                    float panGain[2] = { 1.0f, 1.0f };
                    if (slice.pan > 0.0f) panGain[0] -= atten;
                    else if (slice.pan < 0.0f) panGain[1] -= atten;
                    const float monoNorm = 2.0f
                        / std::max (0.5f, panGain[0] + panGain[1]);
                    panGain[0] *= monoNorm;
                    panGain[1] *= monoNorm;
                    const std::size_t audible = std::max<std::size_t> (16,
                        (std::size_t) (sliceLen * gateWidth));
                    // Gate punch V20: ataque corto que no come la
                    // consonante (1,5-3 ms) y tail exponencial
                    // largo. Gate casi cerrado = chop legible con
                    // cuerpo, no un click ni un pedazo de vocal.
                    const std::size_t attackLen = std::max<std::size_t> (8,
                        std::min<std::size_t> (
                            (std::size_t) (sr * (slice.durationSec < 0.05
                                                     ? 0.0015 : 0.003)),
                            audible / 4));
                    const std::size_t releaseLen =
                        std::max<std::size_t> (attackLen,
                            std::min<std::size_t> (
                                (std::size_t) (audible * 0.42),
                                (std::size_t) (sr * 0.045)));
                    const double srcBase = (double) s
                        + (slice.sourceSec
                           + onsetForSource (slice.sourceSec)) * sr;
                    for (std::size_t i = 0; i < audible && i < sliceLen; ++i)
                    {
                        // Tail del gate: el ultimo tramo audible se
                        // apaga con coseno, no corta seco.
                        float env = 1.0f;
                        if (i < attackLen)
                            env *= 0.5f - 0.5f * std::cos ((float) kPi
                                       * (float) i / (float) attackLen);
                        if (i + releaseLen >= audible)
                        {
                            const double tail = (double) (
                                audible - 1 - i)
                                / (double) releaseLen;
                            env *= (float) std::pow (
                                0.5 - 0.5 * std::cos (kPi * tail),
                                1.35);
                        }
                        const double readPos = slice.reversed
                            ? srcBase + slice.durationSec * sr
                                  - (double) i * ratio
                            : srcBase + (double) i * ratio;
                        for (int c = 0; c < 2; ++c)
                        {
                            float v = cubic (
                                src.ch[(std::size_t) c], readPos);
                            v = antiAlias[c].process (v);
                            v = formant[c].process (
                                lp[c].process (hp[c].process (v)));
                            v *= env * slice.gain * panGain[c];
                            // Suma: el microtiming puede solapar
                            // tails; sobrescribir cortaba.
                            if (sliceStart + i < wetLen)
                                wet[(std::size_t) c][sliceStart + i] += v;
                        }
                    }
                    audibleSamples += std::min (audible, sliceLen);
                }
                for (std::size_t i = 0; i < wetLen; ++i)
                    for (int c = 0; c < 2; ++c)
                    {
                        const float v = wet[(std::size_t) c][i];
                        wetSum += (double) v * v;
                    }
                if (before)
                {
                    // Referencia seca: el slice fuente repetido, para
                    // que el gesto previo quede al nivel de la silaba.
                    const std::size_t srcLen = std::min (segLen,
                        (std::size_t) std::llround (
                            schedule.front().durationSec * sr)
                        + (std::size_t) (sr * 0.05));
                    for (std::size_t i = 0; i < srcLen; ++i)
                        for (int c = 0; c < 2; ++c)
                        {
                            const float dry = seg[(std::size_t) c][i];
                            drySum += (double) dry * dry;
                        }
                    drySum *= (double) wetLen
                              / (double) std::max<std::size_t> (1, srcLen);
                }
                else
                {
                    for (std::size_t i = 0; i < segLen; ++i)
                        for (int c = 0; c < 2; ++c)
                        {
                            const float dry = seg[(std::size_t) c][i];
                            drySum += (double) dry * dry;
                        }
                }
                // Nivel parejo: compensacion RMS acotada sobre lo
                // audible (los huecos de gate siguen siendo huecos),
                // con el makeup historico incluido en el rango.
                if (wetSum > 1e-9 && drySum > 1e-9
                    && audibleSamples > 0)
                {
                    const double audibleRatio = std::max (0.15,
                        std::min (1.0, (double) audibleSamples
                                           / (double) wetLen));
                    // V20: compensacion mas suave. Antes el RMS
                    // aplastaba la dinamica del build y subia
                    // hasta +6,4 dB; ahora tope +4,3 dB y el
                    // acento entre repeticiones sobrevive.
                    const float gain = std::max (0.82f, std::min (1.65f,
                        (float) (1.06 * std::sqrt (drySum
                                           * std::pow (audibleRatio, 0.35)
                                           / wetSum))));
                    for (auto& c : wet)
                        for (auto& v : c)
                            v *= gain;
                }
                if (! before)
                {
                    replace (wet);
                }
                else
                {
                    // ANTES suma sobre lo que haya antes (silencio o
                    // frase anterior) y NO toca la silaba: el gesto
                    // termina gap antes del ataque. Ducking suave si
                    // pisa voz previa, como el swell.
                    const long startPos = (long) outS
                        + (long) std::llround (wetOriginSec * sr);
                    float duckEnv = 0.0f;
                    const float duckAttack = (float) (
                        1.0 - std::exp (-1.0 / (0.005 * sr)));
                    const float duckRelease = (float) (
                        1.0 - std::exp (-1.0 / (0.16 * sr)));
                    for (std::size_t i = 0; i < wetLen; ++i)
                    {
                        const long pos = startPos + (long) i;
                        const long srcPos = pos - (long) pad;
                        const float dryNow = (srcPos >= 0
                            && srcPos < (long) src.length())
                            ? std::max (
                                  std::abs (src.ch[0][(std::size_t) srcPos]),
                                  std::abs (src.ch[1][(std::size_t) srcPos]))
                            : 0.0f;
                        duckEnv += (dryNow > duckEnv
                                        ? duckAttack : duckRelease)
                                   * (dryNow - duckEnv);
                        const float duck = 1.0f - 0.38f
                            * std::min (1.0f, duckEnv * 2.2f);
                        if (pos < 0 || pos >= (long) out.length())
                            continue;
                        for (int c = 0; c < 2; ++c)
                            out.ch[(std::size_t) c][(std::size_t) pos] +=
                                wet[(std::size_t) c][i] * mix * duck;
                    }
                }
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
                        // V13: compensacion -2,5 dB (sumaba +2,6).
                        w[i] = v * 0.7499f;
                        pos += rate;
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
                        // V13: makeup -5,5 dB (auditoria: -6 de
                        // partida; la medicion con voz de formantes
                        // pidio medio dB de vuelta). De fabrica
                        // subia la frase +6,3 dB y triplicaba el
                        // pico; ahora pintar PHONE deja el nivel
                        // de la frase practicamente igual.
                        w[i] = (0.72f * softClip (v, 1.4f + 3.2f * p0)
                                + 0.28f * v) * 1.05f * 0.5310f;
                    }
                }
                replace (wet);
                break;
            }
            case Effect::Delay:
            case Effect::Delay2:
            {
                const double tail = effectTail (region.effect, region.params,
                                                bpm, beatsPerBar);
                auto wet = echoWet (seg, src, s, sr,
                    echoOptionsFromParams (region.params, sr, beat,
                                           beatsPerBar, tail, bpm));
                addWet (wet, 0.85f * mix);
                break;
            }
            case Effect::Throw:
            {
                // El dry se agacha con curva suave para que la frase
                // "salga" hacia el eco, sin hueco feo.
                for (int c = 0; c < 2; ++c)
                    for (std::size_t i = 0; i < segLen; ++i)
                    {
                        const float g = edgeGain (i, segLen, (std::size_t) (sr * 0.03));
                        out.ch[(std::size_t) c][outS + i] =
                            seg[(std::size_t) c][i] * (1.0f - 0.42f * mix * g);
                    }
                const double tail = effectTail (region.effect, region.params,
                                                bpm, beatsPerBar);
                auto wet = echoWet (seg, src, s, sr,
                    echoOptionsFromParams (region.params, sr, beat,
                                           beatsPerBar, tail, bpm));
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
                // V13: ganancias de capa x0,65 y mix default 0,35:
                // con mix al maximo el wet queda ~2 dB bajo el dry
                // (antes lo superaba y el recorrido util se
                // comprimia en la primera mitad del knob).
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
                    addWet (makeLayer (0.5, true), 0.55f * mix);
                }
                else if (p0 < 0.67f)
                {
                    addWet (makeLayer (2.0, false), 0.36f * mix);
                }
                else
                {
                    addWet (makeLayer (0.5, true), 0.46f * mix);
                    addWet (makeLayer (2.0, false), 0.27f * mix);
                }
                break;
            }

            case Effect::Scratch:
            {
                // SCRATCH V14: varispeed real sobre la zona. El ancla
                // avanza con la frase y la lectura oscila alrededor
                // (scratchPointAt): el tono sigue a la velocidad
                // como vinilo bajo la mano. Interpolacion cubica,
                // forma coseno (derivada continua en los giros) y
                // gate suavizado segun CORTE: cero clicks. Misma
                // posicion en ambos canales: mono-seguro.
                const double cycleSec = scratchDivisionBeats (
                    scratchDivisionIndex (region.params[0])) * beat;
                const float vinilo = clamp01 (region.params[6]);
                std::array<std::vector<float>, 2> wet;
                for (auto& c : wet)
                    c.assign (segLen, 0.0f);
                // Crackle deterministico sin samples: impulsos
                // pseudo-aleatorios con decaimiento + hiss filtrado,
                // identico en ambos canales (mono-seguro).
                std::uint32_t rng = 0x9e3779b9u;
                float crackleEnv = 0.0f;
                float crackleSign = 1.0f;
                OnePole hissFilter;
                hissFilter.setFreq (sr, 5200.0);
                // Anti-alias del varispeed: al acelerar, el tono
                // sube y los armonicos se pliegan; el filtro baja
                // con la velocidad, como la aguja en el surco.
                OnePole antiAlias[2];
                double wetSum = 0.0, drySum = 0.0;
                for (std::size_t i = 0; i < segLen; ++i)
                {
                    const double localSec = (double) i / sr;
                    const auto point = scratchPointAt (
                        localSec, cycleSec, region.params);
                    const double readPos = (double) s + (double) i
                                           + point.offsetSec * sr;
                    rng = rng * 1664525u + 1013904223u;
                    const float noise = (float) ((rng >> 9) & 0x7fffff)
                                            / 4194304.0f - 1.0f;
                    if (noise > 0.9992f)
                    {
                        crackleEnv = 0.5f + 0.5f * std::abs (noise);
                        crackleSign = noise > 0.0f ? 1.0f : -1.0f;
                    }
                    crackleEnv *= 0.82f;
                    const float vinyl = vinilo * vinilo
                        * (crackleEnv * crackleSign * 0.10f
                           + hissFilter.process (noise) * 0.012f);
                    if ((i & 15) == 0)
                    {
                        const double freq = std::min (18000.0,
                            14000.0 / std::max (1.0,
                                                std::abs (point.velocity)));
                        antiAlias[0].setFreq (sr, freq);
                        antiAlias[1].setFreq (sr, freq);
                    }
                    for (int c = 0; c < 2; ++c)
                    {
                        const float v = antiAlias[c].process (cubic (
                            src.ch[(std::size_t) c], readPos))
                            * point.gate + vinyl;
                        wet[(std::size_t) c][i] = v;
                        wetSum += (double) v * v;
                        const float dry = seg[(std::size_t) c][i];
                        drySum += (double) dry * dry;
                    }
                }
                // Compensacion de nivel: el gesto no salta de
                // volumen contra la frase seca (tope para que los
                // cortes del chirp/transformer sigan siendo cortes).
                if (wetSum > 1e-9 && drySum > 1e-9)
                {
                    const float gain = std::max (0.75f, std::min (1.30f,
                        (float) std::sqrt (drySum / wetSum)));
                    for (auto& c : wet)
                        for (auto& v : c)
                            v *= gain;
                }
                replace (wet);
                break;
            }
            default:
                break; // efectos legacy removidos en V5: no-op seguro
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
                                   bool fxOnly = false,
                                   const std::atomic<bool>* cancel = nullptr,
                                   int beatsPerBar = 4)
{
    const std::size_t pad = (std::size_t) std::ceil (
        renderPreRollSeconds (regions, bpm, beatsPerBar) * src.sampleRate);
    std::size_t extra = 0;
    for (const auto& r : regions)
    {
        const auto need = (std::size_t) std::ceil (
            (r.end + effectTail (r.effect, r.params, bpm, beatsPerBar)) * src.sampleRate);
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
    {
        if (cancel != nullptr && cancel->load (std::memory_order_relaxed))
            return out; // cancelado: el llamador descarta el resultado
        if (isKeptEffect (r.effect))
            detail::applyRegion (out, src, r, bpm, pad, beatsPerBar);
    }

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

// Anti-click de EXPORTACION (V19). El render interno suena continuo
// en el DAW porque fuera del rango capturado sigue la voz original
// y el procesador cruza con rampas de ganancia; pero el WAV
// arrastrado/guardado es un archivo solo y exponia tres cortes:
//   1. primer sample no nulo si la captura arranca a mitad de onda
//      (medido 0.683 con voz continua: salto desde silencio);
//   2. ultimo sample no nulo si la captura termina sonando
//      (medido 0.689) o la cola queda cortada;
//   3. corte seco de la voz DENTRO del archivo donde termina la
//      captura y sigue solo la cola (medido escalon de 0.689 a
//      0.851 entre samples), y simetrico donde empieza tras el
//      pre-roll del swell (0.683) o en los bordes de huecos de la
//      memoria de secciones.
// Arreglo, solo sobre la copia exportada (clip y solo-FX con la
// misma envolvente, para que sigan sumando): fade-in coseno de
// 4 ms, fade-out coseno de 8 ms y, en cada borde de captura
// indicado en dryBoundaries (posiciones en samples del archivo),
// un micro-crossfade coseno de 8 ms centrado en el borde SOLO si
// el escalon medido ahi supera 0.015: si la voz ya estaba en
// silencio en ese borde, no se toca nada. No mueve timing ni
// agrega latencia: todo ocurre dentro del rango ya exportado.
// Devuelve cuantos bordes necesitaron crossfade.
inline int applyExportAntiClick (StereoBuffer& buf,
                                 const std::vector<std::size_t>& dryBoundaries)
{
    const std::size_t len = buf.length();
    if (len == 0 || buf.sampleRate <= 0.0)
        return 0;
    const double sr = buf.sampleRate;
    const std::size_t fadeIn = std::min (len,
        std::max<std::size_t> (1, (std::size_t) (sr * 0.004)));
    const std::size_t fadeOut = std::min (len,
        std::max<std::size_t> (1, (std::size_t) (sr * 0.008)));
    const std::size_t halfDip = std::max<std::size_t> (1,
        (std::size_t) (sr * 0.004)); // dip total 8 ms centrado

    // Bordes que realmente cortan: escalon entre el sample anterior
    // y el del borde, en cualquier canal.
    std::vector<std::size_t> dips;
    for (const std::size_t b : dryBoundaries)
    {
        if (b == 0 || b >= len)
            continue;
        float step = 0.0f;
        for (int c = 0; c < 2; ++c)
            step = std::max (step, std::abs (buf.ch[(std::size_t) c][b]
                                             - buf.ch[(std::size_t) c][b - 1]));
        if (step > 0.015f)
            dips.push_back (b);
    }

    for (std::size_t i = 0; i < len; ++i)
    {
        float g = 1.0f;
        if (i < fadeIn)
            g = std::min (g, 0.5f - 0.5f * std::cos ((float) kPi
                * (float) i / (float) fadeIn));
        if (i + fadeOut >= len)
            g = std::min (g, 0.5f - 0.5f * std::cos ((float) kPi
                * (float) (len - 1 - i) / (float) fadeOut));
        for (const std::size_t b : dips)
        {
            const std::size_t dist = i >= b ? i - b : b - i;
            if (dist < halfDip)
                g = std::min (g, 0.5f - 0.5f * std::cos ((float) kPi
                    * (float) dist / (float) halfDip));
        }
        if (g < 1.0f)
            for (int c = 0; c < 2; ++c)
                buf.ch[(std::size_t) c][i] *= g;
    }
    return (int) dips.size();
}

} // namespace trazo
