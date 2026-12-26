#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
namespace hs {

// YIN sobre señal diezmada: barato en CPU. Rango 80-1000 Hz.
class PitchTracker
{
public:
    void prepare (double sampleRate)
    {
        dec = std::max (1, (int) std::lround (sampleRate / 12000.0));
        fs = sampleRate / dec;
        maxLag = (int) (fs / 80.0) + 2; minLag = (int) (fs / 1000.0);
        win = maxLag * 2;
        buf.assign ((size_t) (win + maxLag), 0.f); lin = buf; d.assign ((size_t) maxLag + 1, 0.f);
        pos = count = 0; acc = 0; lp1 = lp2 = 0;
        coef = (float) (1.0 - std::exp (-2.0 * 3.14159265 * 1500.0 / sampleRate));
    }
    void push (float x)
    {
        lp1 += coef * (x - lp1); lp2 += coef * (lp1 - lp2);
        acc += lp2;
        if (++count == dec) { buf[(size_t) pos] = acc / dec; pos = (pos + 1) % (int) buf.size(); acc = 0; count = 0; }
    }
    // Frecuencia en Hz, o 0 si no hay voz periódica.
    float analyse()
    {
        const int n = (int) buf.size();
        float energy = 0;
        for (int i = 0; i < n; ++i) { lin[(size_t) i] = buf[(size_t) ((pos + i) % n)]; energy += lin[(size_t) i] * lin[(size_t) i]; }
        if (energy / n < 1.0e-6f) return 0;
        float sum = 0; d[0] = 1;
        for (int t = 1; t <= maxLag; ++t) {
            float s = 0;
            for (int i = 0; i < win; ++i) { const float e = lin[(size_t) i] - lin[(size_t) (i + t)]; s += e * e; }
            sum += s; d[(size_t) t] = sum > 0 ? s * t / sum : 1;
        }
        for (int t = std::max (2, minLag); t < maxLag; ++t) {
            if (d[(size_t) t] < 0.15f) {
                while (t + 1 < maxLag && d[(size_t) t + 1] < d[(size_t) t]) ++t;
                const float a = d[(size_t) t - 1], b = d[(size_t) t], c = d[(size_t) t + 1];
                const float den = a - 2 * b + c;
                const float frac = std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.f;
                return (float) (fs / (t + frac));
            }
        }
        return 0;
    }
private:
    std::vector<float> buf, lin, d;
    double fs = 12000; float acc = 0, lp1 = 0, lp2 = 0, coef = 0.5f;
    int dec = 4, maxLag = 0, minLag = 0, win = 0, pos = 0, count = 0;
};
}
