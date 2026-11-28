#pragma once
// Monophonic pitch detection for the tuner (YIN, de Cheveigne & Kawahara 2002).
// JUCE-free. Runs on the UI thread on a short window of decimated input.
#include <cmath>
#include <vector>
#include <algorithm>
#include <string>

namespace amp {

struct PitchResult
{
    float hz = 0.0f;       // 0 = no pitch
    float clarity = 0.0f;  // 0..1, 1 = perfectly periodic
};

class PitchDetector
{
public:
    // x: n samples at rate fs. Detects 30 Hz .. 1.2 kHz.
    // Two passes: a coarse YIN estimate, then a refined one on a low-passed
    // copy that keeps mainly the fundamental. Guitar strings are slightly
    // inharmonic (upper partials run sharp), which otherwise biases the
    // reading sharp by several cents.
    PitchResult detect (const float* x, int n, double fs)
    {
        const auto coarse = yin (x, n, fs);
        if (coarse.hz <= 0.0f) return coarse;

        filtered.assign (x, x + n);
        const double fc = std::min (coarse.hz * 1.5, fs * 0.45);
        for (int pass = 0; pass < 2; ++pass) lowpass (filtered, fc, fs); // 4th order
        // Skip the filter's start-up transient (about 4 cycles at the cutoff).
        const int skip = std::min ((int) (4.0 * fs / fc), n / 3);
        auto fine = yin (filtered.data() + skip, n - skip, fs, coarse.hz / 1.12f, coarse.hz * 1.12f);
        if (fine.hz <= 0.0f) return coarse;
        fine.clarity = coarse.clarity;
        return fine;
    }

private:
    static void lowpass (std::vector<float>& v, double fc, double fs)
    {
        const double w0 = 2.0 * 3.14159265358979 * fc / fs, cw = std::cos (w0), al = std::sin (w0) / (2.0 * 0.7071);
        const double a0 = 1 + al, b0 = (1 - cw) / 2 / a0, b1 = (1 - cw) / a0, b2 = b0, a1 = -2 * cw / a0, a2 = (1 - al) / a0;
        double z1 = 0, z2 = 0;
        for (auto& s : v)
        {
            const double y = b0 * s + z1;
            z1 = b1 * s - a1 * y + z2;
            z2 = b2 * s - a2 * y;
            s = (float) y;
        }
    }

    PitchResult yin (const float* x, int n, double fs, float loHz = 30.0f, float hiHz = 1200.0f)
    {
        PitchResult r;
        const int maxTau = std::min (n / 2, (int) (fs / loHz) + 2);
        const int minTau = std::max (2, (int) (fs / hiHz));
        const int W = n - maxTau;
        if (W < 64 || maxTau <= minTau) return r;

        // Level check: no pitch for silence / noise floor.
        double energy = 0;
        for (int i = 0; i < W; ++i) energy += (double) x[i] * x[i];
        if (std::sqrt (energy / W) < 0.002) return r; // about -54 dBFS

        d.assign ((size_t) maxTau + 1, 0.0f);
        for (int tau = 1; tau <= maxTau; ++tau)
        {
            double s = 0;
            for (int i = 0; i < W; ++i) { const double v = x[i] - x[i + tau]; s += v * v; }
            d[(size_t) tau] = (float) s;
        }
        // Cumulative mean normalised difference.
        d[0] = 1.0f;
        double run = 0;
        for (int tau = 1; tau <= maxTau; ++tau)
        {
            run += d[(size_t) tau];
            d[(size_t) tau] = run > 0 ? (float) (d[(size_t) tau] * tau / run) : 1.0f;
        }

        int best = -1;
        for (int tau = minTau; tau <= maxTau; ++tau)
        {
            if (d[(size_t) tau] < 0.15f)
            {
                while (tau + 1 <= maxTau && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
                best = tau;
                break;
            }
        }
        if (best < 0) return r;

        // Parabolic interpolation for sub-sample accuracy.
        float t = (float) best;
        if (best > 1 && best < maxTau)
        {
            const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
            const float den = a - 2 * b + c;
            if (std::abs (den) > 1e-12f) t += 0.5f * (a - c) / den;
        }
        r.hz = (float) (fs / t);
        r.clarity = std::clamp (1.0f - d[(size_t) best], 0.0f, 1.0f);
        return r;
    }

public:
    // Note name and cents offset from equal temperament with the given A4.
    static void noteFor (float hz, float a4, std::string& name, int& octave, float& cents)
    {
        static const char* names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        const double midi = 69.0 + 12.0 * std::log2 (hz / a4);
        const int nearest = (int) std::lround (midi);
        cents = (float) ((midi - nearest) * 100.0);
        name = names[((nearest % 12) + 12) % 12];
        octave = nearest / 12 - 1;
    }

private:
    std::vector<float> d, filtered;
};

} // namespace amp
