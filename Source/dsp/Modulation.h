#pragma once
// Spring reverb tank and amp-style tremolo. JUCE-free.
#include "Filters.h"
#include <vector>
#include <cmath>
#include <array>
#include <algorithm>

namespace amp {

inline bool physicalSpringEnabled = true;   // before/after comparisons only (demo renderer): the 2.0 allpass-loop tank

// Long-decay three-spring tank (the "4AB3C1B" kind in 60s American combos), driven by a 12AT7
// and recovered by a 12AX7.
//
// A spring is a waveguide that disperses: below its transition frequency (~4 kHz) the higher
// a component, the slower it travels, so every echo arrives as a chirp (the "drip" and the
// "boing"). Following Valimaki, Parker and Abel's parametric spring model, each spring is:
//   - a cascade of 100 "stretched" first-order allpasses, (a + z^-K) / (1 + a z^-K), whose
//     group delay sweeps across 0 .. fs / 2K: the chirp. K puts the top of the sweep at the
//     transition frequency; a lowpass above it removes the stretched filter's mirror images.
//   - delay lines that place the first arrival at the spring's transit time Td and the echoes
//     every 2 Td after it (the wave runs to the far end and back), each echo dispersed again,
//   - a loop gain set by the decay time, slightly darker every round, and a slow random wobble
//     of the loop length (the springs sway), so the tail never rings metallically.
// The driver tube rounds off big transients going in (the splash when you dig in).
//
// The 2.0 tank (physicalSpringEnabled = false): a 24-allpass feedback loop per spring.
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
        // the physical tank
        const double td[3]  = { 0.0331, 0.0389, 0.0437 };   // transit time of each spring
        const double fc[3]  = { 4300.0, 3900.0, 4100.0 };   // transition frequency
        const float  ac[3]  = { 0.60f, 0.64f, 0.58f };      // chirp steepness
        const double kT60 = 2.6;                            // seconds
        for (int s = 0; s < 3; ++s)
        {
            auto& w = wave[(size_t) s];
            w.K = std::max (1, (int) std::lround (fs / (2.0 * fc[s])));
            w.a = ac[s];
            w.chain.assign ((size_t) (kStages * w.K), 0.0f);
            w.idx = 0;
            const double tauDc = (double) kStages * w.K * (1.0 - w.a) / (1.0 + w.a);   // the chain's delay for the lows
            w.pre  = std::max (1.0, td[s] * fs - tauDc);
            w.loop = std::max (w.pre + 4.0, 2.0 * td[s] * fs - tauDc);
            w.buf.assign ((size_t) w.loop + 64, 0.0f);
            w.wp = 0;
            w.g = (float) std::pow (10.0, -3.0 * 2.0 * td[s] / kT60);
            const double fEff = fs / (2.0 * w.K);
            // 6th-order Butterworth (Q 0.518, 0.707, 1.932; this Biquad takes them in dB)
            w.lp1.setup (Biquad::Type::LowPass, fs, fEff * 0.9, -5.71);
            w.lp2.setup (Biquad::Type::LowPass, fs, fEff * 0.9, -3.01);
            w.lp3.setup (Biquad::Type::LowPass, fs, fEff * 0.9, 5.72);
            w.dampA = (float) std::exp (-2.0 * 3.14159265358979 * 6500.0 / fs);   // a little darker every round
            w.rng = 0x9e3779b9u * (unsigned) (s + 1);
            w.wobAmp = 0.8f + 0.3f * (float) s;              // samples
        }
        wobA = (float) std::exp (-2.0 * 3.14159265358979 * 1.5 / fs);
        drive.setup (Biquad::Type::HighPass, fs, 320, 0.0);
        outHp.setup (Biquad::Type::HighPass, fs, 180, 0.0);
        outLp.setup (Biquad::Type::LowPass,  fs, 4800, 0.0);
        reset();
    }

    void reset()
    {
        for (auto& sp : springs) { std::fill (sp.line.begin(), sp.line.end(), 0.0f); for (auto& ap : sp.ap) ap = {}; sp.damp.reset(); }
        for (auto& w : wave)
        {
            std::fill (w.chain.begin(), w.chain.end(), 0.0f);
            std::fill (w.buf.begin(), w.buf.end(), 0.0f);
            w.lp1.reset(); w.lp2.reset(); w.lp3.reset(); w.damp = 0.0f; w.wob = 0.0f; w.wobT = 0.0f;
        }
        drive.reset(); outHp.reset(); outLp.reset();
        acc = 0; count = 0; prevOut = curOut = 0;
    }

    inline float process (float x) noexcept
    {
        acc += x;
        if (++count >= ratio)
        {
            prevOut = curOut;
            curOut = physicalSpringEnabled ? tickWave (acc / (float) ratio) : tick (acc / (float) ratio);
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

    struct Wave;
    static inline float readFrac (const Wave& w, float d) noexcept
    {
        const int n = (int) w.buf.size();
        const int di = (int) d; const float fr = d - (float) di;
        int i0 = w.wp - di;     if (i0 < 0) i0 += n;
        int i1 = i0 - 1;        if (i1 < 0) i1 += n;
        return w.buf[(size_t) i0] + (w.buf[(size_t) i1] - w.buf[(size_t) i0]) * fr;
    }

    inline float tickWave (float x) noexcept
    {
        float in = drive.process (x);
        in = in / (1.0f + std::abs (in) * 0.3f);                 // the 12AT7 driver rounds off big hits
        float sum = 0.0f;
        for (auto& w : wave)
        {
            // slow sway of the loop length
            w.rng = w.rng * 1664525u + 1013904223u;
            const float r = (float) (w.rng >> 8) * (1.0f / 16777216.0f) - 0.5f;
            w.wobT = wobA * w.wobT + (1.0f - wobA) * r;
            w.wob  = wobA * w.wob  + (1.0f - wobA) * w.wobT;
            const float fb = readFrac (w, (float) w.loop + w.wob * 40.0f * w.wobAmp);
            float z = in + w.g * fb;
            // 100 stretched allpasses: v[n] = z - a v[n-K];  y = a v[n] + v[n-K]
            const float a = w.a;
            float* c = w.chain.data();
            const int K = w.K, slot = w.idx;
            for (int st = 0; st < kStages; ++st)
            {
                float& old = c[st * K + slot];
                const float v = z - a * old;
                z = a * v + old;
                old = v;
            }
            w.idx = slot + 1 >= K ? 0 : slot + 1;
            z = w.lp3.process (w.lp2.process (w.lp1.process (z)));
            w.damp = w.dampA * w.damp + (1.0f - w.dampA) * z;
            z = 0.75f * z + 0.25f * w.damp;
            w.buf[(size_t) w.wp] = z;
            sum += readFrac (w, (float) w.pre);
            if (++w.wp >= (int) w.buf.size()) w.wp = 0;
        }
        return outLp.process (outHp.process (sum)) * kWaveOut;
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
    struct Wave
    {
        int K = 6, idx = 0, wp = 0;
        float a = 0.6f, g = 0.8f, damp = 0.0f, dampA = 0.0f;
        double pre = 1000, loop = 2000;
        std::vector<float> chain, buf;
        Biquad lp1, lp2, lp3;
        unsigned rng = 1;
        float wob = 0.0f, wobT = 0.0f, wobAmp = 1.0f;
    };
    static constexpr int kStages = 100;
    static constexpr float kDisp = 0.65f, kFeedback = 0.78f;
    static constexpr float kWaveOut = 0.65f;    // level-matched to the 2.0 tank inside the amps (average of the four)
    double fs = 48000;
    int ratio = 1, count = 0;
    float acc = 0, prevOut = 0, curOut = 0;
    float wobA = 0.0f;
    std::array<Spring, 3> springs;
    std::array<Wave, 3> wave;
    Biquad drive, outHp, outLp;
};

inline bool opticalTremEnabled = true;   // before/after comparisons only (demo renderer): the 2.0 plain LFO

// Blackface "vibrato" (really a tremolo): a 12AX7 phase-shift oscillator drives a neon bulb
// that sits face to face with a CdS photocell (the "roach"); the cell shunts the signal to
// ground through a resistor, so the brighter the bulb, the quieter the amp.
//   - the neon only strikes above a voltage and goes out a bit below it (hysteresis): the
//     bulb is dark for part of every cycle, and at low INTENSITY the wobble barely starts,
//   - the cell's conductance follows the light to a power (~0.8), fast when lit (a few ms)
//     and slow to recover in the dark (tens of ms): the pulse drops quickly and swells
//     back, and at high SPEED it can't recover all the way, so the throb gets shallower,
//   - the cell against the series resistor is a divider: the deepest point is a sudden
//     dip, not a smooth sine.
// The 2.0 version (opticalTremEnabled = false): a raised-cosine amplitude LFO.
class Tremolo
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate; phase = 0;
        const double ctl = fs / kSub;                                   // the control rate
        aOn  = (float) std::exp (-1.0 / (0.005 * ctl));                // cell lights up in ~5 ms
        aOff = (float) std::exp (-1.0 / (0.080 * ctl));                // and swells back over ~80 ms
        reset();
    }
    void reset() { g = 0.0f; lg = std::log (1.0e-3f); lit = false; sub = 0; gNow = gPrev = 1.0f; }
    void set (float speed0to10, float intensity0to10)
    {
        rateHz = 1.0f + 0.9f * speed0to10;      // about 1 .. 10 Hz
        depth = intensity0to10 / 10.0f;
    }
    inline float gain() noexcept
    {
        phase += rateHz / (float) fs;
        if (phase >= 1.0f) phase -= 1.0f;
        if (! opticalTremEnabled)
        {
            if (depth <= 0.0f) return 1.0f;
            const float s = 0.5f - 0.5f * std::cos (6.28318530718f * phase);
            return 1.0f - depth * 0.85f * std::pow (s, 1.4f);
        }
        if (sub == 0)
        {   // control rate: oscillator -> driver -> neon -> cell
            gPrev = gNow;
            const float osc = std::sin (6.28318530718f * phase);
            const float v = 0.8f + 1.0f * depth * osc;                  // the driver's plate, in units of the strike voltage
            if (! lit && v > 1.0f) lit = true;                          // strikes
            else if (lit && v < 0.85f) lit = false;                     // goes out lower down
            const float light = lit ? v - 0.85f : 0.0f;
            // the cell's conductance against the series resistor (bulb current and the cell's
            // response together rise steeply with the drive); it moves in the log domain: a
            // cell's resistance swings over decades, fast down, slow back up
            const float target = light > 0.0f ? 17.0f * light * light : 0.0f;
            const float lt = std::log (target + 1.0e-3f);
            lg = lt > lg ? aOn * lg + (1.0f - aOn) * lt : aOff * lg + (1.0f - aOff) * lt;   // lights up fast, recovers slowly
            g = std::max (0.0f, std::exp (lg) - 1.0e-3f);
            gNow = 1.0f / (1.0f + g);                                  // the divider
        }
        const float t = (float) sub / (float) kSub;
        if (++sub >= kSub) sub = 0;
        return depth > 0.0f || g > 1.0e-4f ? gPrev + (gNow - gPrev) * t : 1.0f;
    }
private:
    static constexpr int kSub = 16;
    double fs = 48000;
    float phase = 0, rateHz = 5, depth = 0;
    float g = 0.0f, lg = -6.9f, aOn = 0.0f, aOff = 0.0f, gNow = 1.0f, gPrev = 1.0f;
    bool lit = false;
    int sub = 0;
};

} // namespace amp
