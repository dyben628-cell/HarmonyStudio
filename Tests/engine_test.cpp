#include "../Source/Engine/HarmonyEngine.h"
#include <cstdio>
#include <chrono>
#include <memory>
using namespace hs;
static int fails = 0;
static void check (bool ok, const char* what) { std::printf ("[%s] %s\n", ok ? "OK" : "FALLO", what); fails += ! ok; }

// Voz sintética: tren de armónicos con dos formantes
static std::vector<float> sing (double sr, double hz, double secs)
{
    std::vector<float> out ((size_t) (sr * secs));
    for (size_t i = 0; i < out.size(); ++i) {
        double y = 0;
        for (int h = 1; h * hz < 4000; ++h) {
            const double f = h * hz, a = std::exp (-std::pow ((f - 700) / 250, 2)) + 0.5 * std::exp (-std::pow ((f - 1200) / 300, 2)) + 0.3 / h;
            y += a * std::sin (6.283185307 * f * i / sr);
        }
        out[i] = (float) (0.15 * y);
    }
    return out;
}

int main()
{
    const int C = 0, maj = scaleMask (ScaleType::Major), Am = scaleMask (ScaleType::NaturalMinor);
    check (harmonyNote (60, Interval::ThirdUp, C, maj) == 64, "Do mayor: tercera de C es E (+4)");
    check (harmonyNote (62, Interval::ThirdUp, C, maj) == 65, "Do mayor: tercera de D es F (+3)");
    check (harmonyNote (71, Interval::FifthUp, C, maj) == 77, "Do mayor: quinta de B es F (+6)");
    check (harmonyNote (60, Interval::ThirdDown, C, maj) == 57, "Do mayor: tercera abajo de C es A");
    check (harmonyNote (69, Interval::ThirdUp, 9, Am) == 72, "La menor: tercera de A es C");
    check (harmonyNote (61, Interval::ThirdUp, C, maj) == 65, "Nota fuera de escala sigue al grado vecino");

    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        for (double hz : { 110.0, 261.63, 440.0 }) {
            for (int part = 1; part < 4; ++part) {
                auto e = std::make_unique<HarmonyEngine>(); e->prepare (sr);
                Settings s; s.humanPitch = s.vibrato = s.humanTime = 0; s.correction = 1;
                s.part[part].solo = true;
                auto in = sing (sr, hz, 1.5); std::vector<float> l (in.size()), r (in.size());
                for (size_t p = 0; p < in.size(); p += 512)
                    e->process (in.data() + p, l.data() + p, r.data() + p, (int) std::min<size_t> (512, in.size() - p), s);
                PitchTracker t; t.prepare (sr);
                for (size_t i = in.size() / 2; i < in.size(); ++i) t.push (l[i] + r[i]);
                const int sungNote = (int) std::lround (69 + 12 * std::log2 (hz / 440));
                const int want = harmonyNote (sungNote, s.part[part].interval, 0, maj);
                const float got = t.analyse();
                const double cents = got > 0 ? 1200 * std::log2 (got / (440 * std::pow (2, (want - 69) / 12.0))) : 9999;
                char msg[120]; std::snprintf (msg, sizeof msg, "sr %.0f, %.0f Hz, voz %d: error %.1f cents", sr, hz, part + 1, cents);
                if (want < 82) check (std::abs (cents) < 20, msg);   // el detector llega a 1000 Hz
            }
        }
    }

    auto e = std::make_unique<HarmonyEngine>(); e->prepare (48000);
    Settings s; s.choir = true; s.layers = 3;
    auto in = sing (48000, 220, 10); std::vector<float> l (in.size()), r (in.size());
    const auto t0 = std::chrono::steady_clock::now();
    for (size_t p = 0; p < in.size(); p += 256) e->process (in.data() + p, l.data() + p, r.data() + p, (int) std::min<size_t> (256, in.size() - p), s);
    const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    float peak = 0; bool finite = true;
    for (size_t i = 0; i < l.size(); ++i) { finite &= std::isfinite (l[i]) && std::isfinite (r[i]); peak = std::max ({ peak, std::abs (l[i]), std::abs (r[i]) }); }
    check (finite && peak <= 1.0f, "Coro completo: sin NaN ni clipping");
    std::printf ("CPU coro (9 capas): %.1f%% de un núcleo de este servidor; latencia %.1f ms; pico %.2f\n",
                 secs / 10 * 100, e->getLatency() / 48.0, peak);
    std::printf ("Fallos: %d\n", fails);
    return fails ? 1 : 0;
}
