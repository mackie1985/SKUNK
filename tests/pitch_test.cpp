// Tuner accuracy test: plucked-string-like tones at standard and drop
// tunings, detuned by known amounts.
#include "../Source/dsp/PitchDetector.h"
#include <cstdio>
#include <cmath>
#include <vector>

// Plucked-string-like tone with an exactly known fundamental: 12 partials,
// bright attack, upper partials decaying faster, slight string inharmonicity.
static std::vector<float> pluck (double hz, double fs, int n, unsigned seed)
{
    std::vector<float> out ((size_t) n, 0.0f);
    const double B = 0.00008; // inharmonicity coefficient
    for (int k = 1; k <= 12; ++k)
    {
        seed = seed * 1664525u + 1013904223u;
        const double phase = (seed >> 8) / 16777216.0 * 6.283185307;
        const double fk = k * hz * std::sqrt (1.0 + B * k * k);
        if (fk > fs * 0.45) break;
        const double amp = 0.3 / k, decay = 1.5 + 0.8 * k;
        for (int i = 0; i < n; ++i)
            out[(size_t) i] += (float) (amp * std::exp (-decay * i / fs) * std::sin (6.283185307 * fk * i / fs + phase));
    }
    return out;
}

int main()
{
    const double fsIn = 48000.0, fs = 24000.0; // tuner runs at ~24 kHz (2x decimation)
    const double strings[] = { 73.42 /*D2 drop*/, 82.41, 110.0, 146.83, 196.0, 246.94, 329.63, 659.26 };
    const double detunes[] = { -23.0, -7.0, 0.0, 4.0, 15.0 };
    amp::PitchDetector det;
    double worst = 0; int fails = 0, total = 0;
    for (double s : strings)
        for (double c : detunes)
        {
            const double hz = s * std::pow (2.0, c / 1200.0);
            auto x48 = pluck (hz, fsIn, 48000, 1234u + (unsigned) (hz * 10));
            std::vector<float> x;
            for (size_t i = 300 * 2; i + 1 < x48.size(); i += 2) x.push_back (0.5f * (x48[i] + x48[i + 1]));
            const auto r = det.detect (x.data(), 4096, fs);
            ++total;
            std::string name; int oct; float cents;
            if (r.hz <= 0) { std::printf ("%8.2f Hz: no pitch!\n", hz); ++fails; continue; }
            const double err = 1200.0 * std::log2 (r.hz / hz);
            amp::PitchDetector::noteFor (r.hz, 440.0f, name, oct, cents);
            worst = std::max (worst, std::abs (err));
            if (std::abs (err) > 1.0) ++fails;
            std::printf ("%8.2f Hz (%+5.1fc): got %8.2f Hz  %-2s%d %+6.1f cents  err %+5.2f c\n", hz, c, r.hz, name.c_str(), oct, cents, err);
        }
    // silence must give no pitch
    std::vector<float> quiet (4096, 0.0f);
    if (det.detect (quiet.data(), 4096, fs).hz != 0.0f) { std::puts ("silence detected as pitch!"); ++fails; }
    std::printf ("\n%d/%d within 1 cent, worst error %.2f cents\n", total - fails, total, worst);
    return fails == 0 ? 0 : 1;
}
