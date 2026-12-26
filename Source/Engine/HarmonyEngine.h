#pragma once
#include "PitchTracker.h"
#include "Scale.h"
#include <cstdint>
#include <cstdlib>
#include <algorithm>
namespace hs {

struct PartSettings {
    bool on = true, mute = false, solo = false;
    Interval interval = Interval::Unison;
    float gainDb = 0, pan = 0, formant = 0;   // formant en semitonos, pan -1..1
};

struct Settings {
    PartSettings part[4];
    int key = 0; ScaleType scale = ScaleType::Major; int customMask = 0xFFF;
    bool autoKey = false, choir = false;
    int layers = 2;                            // capas por armonía en modo coro (1..3)
    float correction = 0.6f, humanPitch = 0.5f, humanTime = 0.5f, vibrato = 0.4f,
          width = 1.0f, consonants = 0.5f, intensity = 1.0f, dryWet = 1.0f, outputDb = 0;
    Settings() {
        part[1].interval = Interval::ThirdUp;  part[1].gainDb = -1; part[1].pan = -0.35f; part[1].formant = -0.9f;
        part[2].interval = Interval::FifthUp;  part[2].gainDb = -1; part[2].pan =  0.35f; part[2].formant =  0.9f;
        part[3].interval = Interval::OctaveUp; part[3].gainDb = -2; part[3].pan = -0.6f;  part[3].formant =  1.5f;
    }
};

// Armonizador TD-PSOLA. process() no reserva memoria ni accede a disco.
class HarmonyEngine
{
public:
    static constexpr int kSize = 1 << 16, kMask = kSize - 1, kMarks = 512, kLayers = 3;

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        maxPeriod = (int) (sr / 80.0) + 1;
        latency = (int) (maxPeriod * 3.6);
        in.assign (kSize, 0.f);
        for (auto& p : layer) for (auto& l : p) { l.acc.assign (kSize, 0.f); l.wsum.assign (kSize, 0.f); }
        tracker.prepare (sr);
        reset();
    }
    void reset()
    {
        std::fill (in.begin(), in.end(), 0.f);
        uint32_t seed = 12345;
        for (int p = 0; p < 3; ++p) for (int k = 0; k < kLayers; ++k) {
            auto& l = layer[p][k];
            std::fill (l.acc.begin(), l.acc.end(), 0.f); std::fill (l.wsum.begin(), l.wsum.end(), 0.f);
            l.nextSynth = latency; l.ratio = 1; l.rng = (seed += 7919);
            l.cents = l.centsTarget = 0; l.delay = l.delayTarget = 0; l.amp = l.ampTarget = 1;
            l.vibPhase = 1.7 * p + 2.3 * k; l.vibRate = 4.7 + 0.55 * p + 0.3 * k;
        }
        for (auto& m : marks) m = {};
        nMarks = 0; time = 0; hop = 0; f0 = 0; sung = 0; note = -1; noteStart = 0;
        keys.reset();
    }
    int getLatency() const      { return latency; }
    float getF0() const         { return f0; }
    int getNote() const         { return note; }
    int getDetectedKey() const  { return keys.key; }
    bool isDetectedMinor() const{ return keys.minor; }
    float level[4] {};          // pico por voz, para los medidores

    void process (const float* input, float* left, float* right, int num, const Settings& s)
    {
        const bool anySolo = s.part[0].solo || s.part[1].solo || s.part[2].solo || s.part[3].solo;
        float gl[4], gr[4];
        for (int p = 0; p < 4; ++p) {
            const auto& q = s.part[p];
            const bool active = q.on && ! q.mute && (! anySolo || q.solo);
            const float g = active ? std::pow (10.f, q.gainDb / 20.f) * (p ? s.intensity : 1.f) : 0.f;
            const float pan = std::clamp (q.pan * s.width, -1.f, 1.f);
            const float a = (pan + 1.f) * 0.785398f;
            gl[p] = g * std::cos (a) * 1.41421f; gr[p] = g * std::sin (a) * 1.41421f;
            level[p] = 0;
        }
        const float outGain = std::pow (10.f, s.outputDb / 20.f);
        const int nl = s.choir ? std::clamp (s.layers, 1, (int) kLayers) : 1;

        for (int i = 0; i < num; ++i) {
            const float x = input[i];
            in[(size_t) (time & kMask)] = x;
            tracker.push (x);
            if (++hop >= 256) { hop = 0; updatePitch (s); }
            placeMarks();

            const int64_t outTime = time - latency;
            const float dry = outTime >= 0 ? in[(size_t) (outTime & kMask)] : 0.f;
            float l = dry * gl[0], r = dry * gr[0];
            level[0] = std::max (level[0], std::abs (dry * std::max (gl[0], gr[0])));

            for (int p = 0; p < 3; ++p) {
                const auto& q = s.part[p + 1];
                const bool audible = gl[p + 1] + gr[p + 1] > 0;
                for (int k = 0; k < nl; ++k) {
                    auto& v = layer[p][k];
                    const size_t ix = (size_t) (time & kMask);
                    if (audible) while (v.nextSynth <= time + maxPeriod) addGrain (v, q, s);
                    else v.nextSynth = time + maxPeriod;          // voz apagada: sin trabajo
                    const float y = v.acc[ix] / std::max (1.f, v.wsum[ix]) * v.amp / std::sqrt ((float) nl);
                    v.acc[ix] = 0; v.wsum[ix] = 0;
                    const float spread = nl > 1 ? (k - (nl - 1) * 0.5f) * 0.25f * s.width : 0.f;
                    l += y * gl[p + 1] * (1.f - spread); r += y * gr[p + 1] * (1.f + spread);
                    level[p + 1] = std::max (level[p + 1], std::abs (y * std::max (gl[p + 1], gr[p + 1])));
                }
            }
            left[i]  = protect ((dry + s.dryWet * (l - dry)) * outGain);
            right[i] = protect ((dry + s.dryWet * (r - dry)) * outGain);
            ++time;
        }
    }

private:
    struct Mark  { int64_t pos = 0; int period = 0; bool voiced = false; };
    struct Layer {
        std::vector<float> acc, wsum;
        int64_t nextSynth = 0; uint32_t rng = 1;
        float ratio = 1, cents = 0, centsTarget = 0, delay = 0, delayTarget = 0, amp = 1, ampTarget = 1;
        double vibPhase = 0, vibRate = 5;
        float random() { rng = rng * 1664525u + 1013904223u; return (rng >> 8) / 8388608.f - 1.f; }
    };

    static float protect (float x)     // transparente bajo -1 dBFS, rodilla suave arriba
    {
        const float a = std::abs (x), t = 0.89f;
        return a <= t ? x : std::copysign (t + (1 - t) * std::tanh ((a - t) / (1 - t)), x);
    }

    void updatePitch (const Settings& s)
    {
        f0 = tracker.analyse();
        if (f0 <= 0) { note = -1; return; }
        sung = 69.f + 12.f * std::log2 (f0 / 440.f);
        keys.add (sung);
        if (note < 0 || std::abs (sung - note) > 0.65f) {
            note = (int) std::lround (sung); noteStart = time;
            for (auto& p : layer) for (auto& v : p) {           // nueva nota: nueva "interpretación"
                v.delayTarget = (float) (std::abs (v.random()) * 0.022 * sr);
                v.ampTarget = 1.f + 0.12f * v.random();
            }
        }
    }

    // Marcas de periodo: siguiente = anterior + T, alineada por correlación.
    void placeMarks()
    {
        const int T = f0 > 0 ? std::min (maxPeriod, (int) std::lround (sr / f0)) : (int) (sr * 0.008);
        const Mark last = nMarks ? marks[(size_t) ((nMarks - 1) % kMarks)] : Mark {};
        const int64_t target = last.pos + (last.period ? last.period : T);
        const int reach = T / 5;
        if (time < target + reach + T / 2) return;
        int64_t best = target;
        if (f0 > 0 && last.voiced && last.pos > T) {
            float bestScore = -1e30f;
            for (int o = -reach; o <= reach; o += 2) {
                float c = 0, e = 1e-9f;
                for (int j = -T / 2; j < T / 2; j += 4) {
                    const float a = in[(size_t) ((target + o + j) & kMask)];
                    c += a * in[(size_t) ((last.pos + j) & kMask)]; e += a * a;
                }
                if (c / std::sqrt (e) > bestScore) { bestScore = c / std::sqrt (e); best = target + o; }
            }
        }
        marks[(size_t) (nMarks % kMarks)] = { best, T, f0 > 0 };
        ++nMarks;
    }

    void addGrain (Layer& v, const PartSettings& q, const Settings& s)
    {
        const int64_t centre = v.nextSynth;
        v.delay += 0.04f * (v.delayTarget - v.delay);
        const int64_t wanted = centre - latency - (int64_t) (v.delay * s.humanTime);

        Mark m { std::max<int64_t> (0, wanted), (int) (sr * 0.008), false };
        int64_t bestDist = INT64_MAX;
        for (int64_t j = nMarks - 1; j >= 0 && j >= nMarks - kMarks; --j) {
            const auto& c = marks[(size_t) (j % kMarks)];
            const int64_t dist = std::llabs (c.pos - wanted);
            if (dist < bestDist) { bestDist = dist; m = c; } else if (c.pos < wanted) break;
        }

        const int T = std::max (16, m.period);
        float ratio = 1.f, gain = 1.f;
        const double dt = T / sr;
        if (std::abs (v.centsTarget - v.cents) < 1.f) v.centsTarget = v.random() * 14.f;
        v.cents += (float) std::min (1.0, dt * 3.0) * (v.centsTarget - v.cents);
        v.amp   += (float) std::min (1.0, dt * 8.0) * (v.ampTarget - v.amp);
        v.vibPhase += 6.283185 * v.vibRate * dt;

        if (m.voiced && note >= 0) {
            const int key = s.autoKey ? keys.key : s.key;
            const auto type = s.autoKey ? (keys.minor ? ScaleType::NaturalMinor : ScaleType::Major) : s.scale;
            const int target = harmonyNote (note, q.interval, key, scaleMask (type, s.customMask));
            const float expr = (sung - note) * (1.f - s.correction);   // vibrato y glissando originales
            const float onset = (float) std::clamp ((time - noteStart) / sr * 2.0 - 0.5, 0.0, 1.0);
            const float vib = 18.f * s.vibrato * onset * (float) std::sin (v.vibPhase);
            const float semis = target + expr - sung + (v.cents * s.humanPitch + vib) / 100.f;
            ratio = std::pow (2.f, semis / 12.f);
        } else {
            gain = s.consonants;                                       // consonantes y aire
        }
        v.ratio += 0.5f * (ratio - v.ratio);

        const float alpha = m.voiced ? std::pow (2.f, q.formant / 12.f) : 1.f;
        for (int j = -T; j < T; ++j) {
            const int64_t o = centre + j;
            if (o < time) continue;
            const double src = (double) m.pos + j * (double) alpha;
            const int64_t a = (int64_t) std::floor (src);
            float x = 0;
            if (a >= 0 && a + 1 <= time) {
                const float fr = (float) (src - a);
                x = in[(size_t) (a & kMask)] * (1 - fr) + in[(size_t) ((a + 1) & kMask)] * fr;
            }
            const float w = 0.5f + 0.5f * std::cos (3.14159265f * j / T);
            v.acc[(size_t) (o & kMask)] += x * w * gain;
            v.wsum[(size_t) (o & kMask)] += w;
        }
        v.nextSynth += std::max (8, (int) std::lround (T / v.ratio));
    }

    PitchTracker tracker; KeyDetector keys;
    std::vector<float> in;
    Layer layer[3][kLayers];
    Mark marks[kMarks];
    int64_t nMarks = 0, time = 0, noteStart = 0;
    double sr = 48000;
    int maxPeriod = 0, latency = 0, hop = 0, note = -1;
    float f0 = 0, sung = 0;
};
}
