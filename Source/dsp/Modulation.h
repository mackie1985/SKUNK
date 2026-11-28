#pragma once
// Spring reverb tank and amp-style tremolo. JUCE-free.
#include "Filters.h"
#include <vector>
#include <cmath>
#include <array>
#include <algorithm>

namespace amp {

// Three-spring tank model: each spring is a feedback delay loop with a chain
// of first-order allpass filters (the dispersion that gives the "boing" and
// chirpy drip), damped by a lowpass. Driven through a highpass like the real
// 12AT7 driver, recovered through a bandpass.
class SpringReverb
{
public:
    // sampleRate may be the oversampled rate; the tank itself runs near 48 kHz
    // (decimated input, interpolated output) so the dispersion is audible.
    void prepare (double sampleRate)
    {
        ratio = std::max (1, (int) std::lround (sampleRate / 48000.0));
        fs = sampleRate / ratio;
        const double lengths[3] = { 0.0331, 0.0389, 0.0437 }; // seconds
        for (int s = 0; s < 3; ++s)
        {
            auto& sp = springs[(size_t) s];
            sp.line.assign ((size_t) (lengths[s] * fs) + 1, 0.0f);
            sp.pos = 0;
            for (auto& ap : sp.ap) ap = {};
            sp.damp.setup (Biquad::Type::LowPass, fs, 4200.0 - 500.0 * s, 0.0);
            sp.damp.reset();
        }
        drive.setup (Biquad::Type::HighPass, fs, 320, 0.0);
        outHp.setup (Biquad::Type::HighPass, fs, 180, 0.0);
        outLp.setup (Biquad::Type::LowPass,  fs, 4800, 0.0);
        reset();
    }

    void reset()
    {
        for (auto& sp : springs) { std::fill (sp.line.begin(), sp.line.end(), 0.0f); for (auto& ap : sp.ap) ap = {}; sp.damp.reset(); }
        drive.reset(); outHp.reset(); outLp.reset();
        acc = 0; count = 0; prevOut = curOut = 0;
    }

    inline float process (float x) noexcept
    {
        acc += x;
        if (++count >= ratio)
        {
            prevOut = curOut;
            curOut = tick (acc / (float) ratio);
            acc = 0; count = 0;
        }
        return prevOut + (curOut - prevOut) * ((float) count / (float) ratio);
    }

private:
    inline float tick (float x) noexcept
    {
        const float in = drive.process (x);
        float sum = 0.0f;
        for (auto& sp : springs)
        {
            float y = sp.line[(size_t) sp.pos];
            for (auto& ap : sp.ap) y = ap.process (y, kDisp); // dispersion
            y = sp.damp.process (y) * kFeedback;
            sp.line[(size_t) sp.pos] = in + y;
            sp.pos = (sp.pos + 1) % (int) sp.line.size();
            sum += y;
        }
        return outLp.process (outHp.process (sum)) * 0.6f;
    }

    struct Allpass1
    {
        float x1 = 0, y1 = 0;
        inline float process (float x, float a) noexcept { const float y = -a * x + x1 + a * y1; x1 = x; y1 = y; return y; }
    };
    struct Spring
    {
        std::vector<float> line;
        int pos = 0;
        std::array<Allpass1, 24> ap {};
        Biquad damp;
    };
    static constexpr float kDisp = 0.65f, kFeedback = 0.78f;
    double fs = 48000;
    int ratio = 1, count = 0;
    float acc = 0, prevOut = 0, curOut = 0;
    std::array<Spring, 3> springs;
    Biquad drive, outHp, outLp;
};

// Bias-style tremolo: a slightly "pulsy" amplitude LFO.
class Tremolo
{
public:
    void prepare (double sampleRate) { fs = sampleRate; phase = 0; }
    void set (float speed0to10, float intensity0to10)
    {
        rateHz = 1.0f + 0.9f * speed0to10;      // about 1 .. 10 Hz
        depth = intensity0to10 / 10.0f;
    }
    inline float gain() noexcept
    {
        phase += rateHz / (float) fs;
        if (phase >= 1.0f) phase -= 1.0f;
        if (depth <= 0.0f) return 1.0f;
        const float s = 0.5f - 0.5f * std::cos (6.28318530718f * phase);
        return 1.0f - depth * 0.85f * std::pow (s, 1.4f);
    }
private:
    double fs = 48000;
    float phase = 0, rateHz = 5, depth = 0;
};

} // namespace amp
