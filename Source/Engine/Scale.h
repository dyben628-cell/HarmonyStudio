#pragma once
#include <cmath>
#include <array>
#include <initializer_list>
namespace hs {

enum class ScaleType { Major, NaturalMinor, HarmonicMinor, MelodicMinor, MajorPent, MinorPent, Blues, Chromatic, Custom };
enum class Interval  { Unison, ThirdUp, ThirdDown, FifthUp, FifthDown, SixthUp, SixthDown, OctaveUp, OctaveDown };

inline int scaleMask (ScaleType t, int customMask = 0xFFF)
{
    auto m = [] (std::initializer_list<int> n) { int r = 0; for (int x : n) r |= 1 << x; return r; };
    switch (t) {
        case ScaleType::Major:         return m ({0,2,4,5,7,9,11});
        case ScaleType::NaturalMinor:  return m ({0,2,3,5,7,8,10});
        case ScaleType::HarmonicMinor: return m ({0,2,3,5,7,8,11});
        case ScaleType::MelodicMinor:  return m ({0,2,3,5,7,9,11});
        case ScaleType::MajorPent:     return m ({0,2,4,7,9});
        case ScaleType::MinorPent:     return m ({0,3,5,7,10});
        case ScaleType::Blues:         return m ({0,3,5,6,7,10});
        case ScaleType::Chromatic:     return 0xFFF;
        case ScaleType::Custom:        return (customMask & 0xFFF) ? customMask : 0xFFF;
    }
    return 0xFFF;
}

// Devuelve la nota MIDI de la armonía para una nota cantada, respetando la escala.
inline int harmonyNote (int note, Interval iv, int key, int mask)
{
    static const int steps[] = { 0, 2,-2, 4,-4, 5,-5, 7,-7 };       // grados (escalas de 7 notas)
    static const int semis[] = { 0, 4,-4, 7,-7, 9,-9, 12,-12 };     // referencia en semitonos
    const int i = (int) iv;
    if (i == 0) return note;
    if (i >= 7) return note + semis[i];

    std::array<int,12> deg {}; int n = 0;
    for (int p = 0; p < 12; ++p) if (mask & (1 << p)) deg[(size_t) n++] = p;
    auto inScale = [&] (int x) { return (mask >> (((x - key) % 12 + 12) % 12)) & 1; };

    if (n != 7) {   // pentatónica, blues, cromática: intervalo nominal ajustado a la escala
        const int t = note + semis[i];
        for (int d = 0; d < 7; ++d) { if (inScale (t - d)) return t - d; if (inScale (t + d)) return t + d; }
        return t;
    }
    int base = note, offset = 0;    // nota fuera de escala: se armoniza el grado vecino
    if (! inScale (note)) { offset = inScale (note - 1) ? 1 : -1; base = note - offset; }
    const int rel = base - key;
    const int oct = (int) std::floor (rel / 12.0);
    int d = 0; while (d < 6 && deg[(size_t) d] != rel - 12 * oct) ++d;
    const int nd = d + steps[i];
    const int no = (int) std::floor (nd / 7.0);
    return key + 12 * (oct + no) + deg[(size_t) (nd - 7 * no)] + offset;
}

// Detección de tonalidad (perfiles de Krumhansl). Necesita varias notas para ser fiable.
struct KeyDetector
{
    std::array<double,12> chroma {};
    int key = 0; bool minor = false;

    void reset() { chroma.fill (0); key = 0; minor = false; }
    void add (float midi)
    {
        for (auto& c : chroma) c *= 0.999;
        chroma[(size_t) ((((int) std::lround (midi)) % 12 + 12) % 12)] += 1.0;
        static const double maj[] = {6.35,2.23,3.48,2.33,4.38,4.09,2.52,5.19,2.39,3.66,2.29,2.88};
        static const double mnr[] = {6.33,2.68,3.52,5.38,2.60,3.53,2.54,4.75,3.98,2.69,3.34,3.17};
        double mean = 0; for (double c : chroma) mean += c / 12;
        auto score = [&] (int k, const double* p) {
            double pm = 0; for (int j = 0; j < 12; ++j) pm += p[j] / 12;
            double num = 0, a = 0, b = 0;
            for (int j = 0; j < 12; ++j) {
                const double x = chroma[(size_t) ((j + k) % 12)] - mean, y = p[j] - pm;
                num += x * y; a += x * x; b += y * y;
            }
            return num / std::sqrt (a * b + 1e-12);
        };
        double best = score (key, minor ? mnr : maj) + 0.03;   // histéresis
        for (int k = 0; k < 12; ++k) {
            if (score (k, maj) > best) { best = score (k, maj); key = k; minor = false; }
            if (score (k, mnr) > best) { best = score (k, mnr); key = k; minor = true; }
        }
    }
};
}
