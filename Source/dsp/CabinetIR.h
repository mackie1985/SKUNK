#pragma once
// Impulse responses for the built-in speaker cabinets.
//
// The overall voicing of each cabinet is the EQ-band design in Cabinet.h (the tone the
// amps were voiced against). On top of it this adds what a few EQ bands can't draw and a
// real miked speaker always has:
//   - cone break-up: many narrow peaks and dips between ~1 and 6 kHz, different for every
//     speaker type (fixed pseudo-random "fingerprints", the same on every run),
//   - the cabinet: for closed backs the reflection off the back panel (boxy low mids), for
//     open backs the out-of-phase rear wave coming back off the wall behind the amp,
//   - several speakers in one cab: the slightly later arrival of the neighbouring cones, each
//     a slightly different speaker (no two cones of the same model measure the same).
// The guitar speakers' break-up follows the fine structure of their makers' published
// response graphs (peaks and dips placed by hand, see speakerFingerprint()); the bass
// speakers keep a seeded pseudo-random one.
// The result is made minimum-phase (like a close-miked speaker), so it starts instantly and
// adds no latency, then level-matched to the EQ-band design in the 150 Hz - 5 kHz range.
#include "Cabinet.h"
#include "SpeakerLoad.h"
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <cmath>
#include <complex>
#include <random>
#include <vector>

namespace amp {

struct CabDetail
{
    int   modes;            // number of break-up resonances
    float loHz, hiHz;       // where they sit
    float minDb, maxDb;     // size range (sign is random)
    float minQ, maxQ;
    float combMs, combGain; // neighbouring speakers (0 = single speaker)
    float boxMs, boxGain, boxLpHz; // back panel (closed, +) or wall (open, -) reflection
    unsigned seed;
};

inline CabDetail cabDetailFor (int cab)
{
    switch (cab)
    {
        // closed 2x12, 60 W "Vintage 30" style speakers: forward, gritty upper-mid break-up, two cones, a small tight box
        case Cab::Closed2x12:    return { 14, 1400.0f, 5500.0f, 1.5f, 4.5f, 5.0f, 11.0f, 0.11f, 0.13f, 0.8f,  0.20f, 1500.0f, 0x2b30u };
        // closed 4x12, 60 W "Vintage 30" style 12"s: jagged, aggressive break-up, tight boxy back panel
        case Cab::Closed4x12:    return { 16, 1300.0f, 6000.0f, 1.5f, 5.0f, 5.0f, 12.0f, 0.12f, 0.15f,  1.0f,  0.22f, 1500.0f, 0x4a12u };
        // closed 4x12, vintage 25 W "green" speakers: smoother, warmer break-up, same box
        case Cab::Closed4x12Vintage: return { 12, 1200.0f, 5000.0f, 1.5f, 3.5f, 4.0f, 9.0f, 0.12f, 0.15f, 1.0f, 0.20f, 1500.0f, 0x4b25u };
        // open 1x12 blackface combo, ceramic 12": scooped, glassy, a few smoother modes
        case Cab::Open1x12:      return { 10, 1500.0f, 6500.0f, 1.5f, 4.0f, 4.0f, 10.0f, 0.0f,  0.0f,   3.2f, -0.09f, 1200.0f, 0x1b12u };
        // tweed 1x12, 15 W alnico in a small open pine box: soft, early break-up, the wall reflection
        case Cab::Open1x12Tweed: return { 10, 1100.0f, 5000.0f, 2.0f, 4.5f, 4.0f, 10.0f, 0.0f,  0.0f,   2.6f, -0.10f, 1000.0f, 0x1e57u };
        // Californian 1x12 combo, 200 W hi-fi 12": few, small modes; open back
        case Cab::Combo1x12:     return {  6, 1800.0f, 7000.0f, 1.0f, 2.5f, 4.0f,  8.0f, 0.0f,  0.0f,   2.8f, -0.08f, 1200.0f, 0x1c2bu };
        // 4x12, 75 W ceramic 12"s: bright, sharp upper break-up, the usual 4x12 box
        case Cab::Closed4x12T75: return { 14, 1500.0f, 6500.0f, 1.5f, 4.5f, 5.0f, 12.0f, 0.12f, 0.15f,  1.0f,  0.22f, 1500.0f, 0x4a75u };
        // thick-birch 4x12, 60 W "Vintage 30" style: gritty upper mids, a stiffer box that rings less
        case Cab::Closed4x12Birch: return { 14, 1300.0f, 5500.0f, 1.5f, 4.5f, 5.0f, 11.0f, 0.12f, 0.15f, 1.1f, 0.14f, 1400.0f, 0x4b30u };
        // open 2x12, alnico "blue" speakers: chimey, sparkly top
        case Cab::Open2x12:      return { 12, 1400.0f, 6500.0f, 2.0f, 4.5f, 6.0f, 14.0f, 0.10f, 0.12f, 3.6f, -0.08f, 1200.0f, 0x2a1cu };
        // open 2x12 hi-fi speakers for solid-state cleans: smooth and wide
        case Cab::Open2x12Clean: return {  8, 1500.0f, 7000.0f, 1.0f, 2.5f, 4.0f,  8.0f, 0.08f, 0.10f, 3.4f, -0.07f, 1200.0f, 0x2c1eu };
        // sealed 8x10 bass cab: 10"s break up lower, eight cones, boxy
        case Cab::Bass8x10:      return { 12,  600.0f, 4000.0f, 2.0f, 4.0f, 5.0f, 10.0f, 0.20f, 0.20f,  0.9f,  0.20f,  800.0f, 0x8a10u };
        // British 4x12 bass cab: heavy 12"s, few smooth modes, a sealed box
        case Cab::Bass4x12:      return { 10,  800.0f, 4000.0f, 1.5f, 3.5f, 4.0f,  9.0f, 0.12f, 0.15f,  1.0f,  0.20f, 1100.0f, 0x4b12u };
        // ported 4x10 with a horn: 10"s break up low, the horn keeps the top smooth
        case Cab::Bass4x10Horn:  return { 10,  700.0f, 4500.0f, 1.5f, 3.5f, 4.0f,  9.0f, 0.15f, 0.18f,  0.8f,  0.18f, 1000.0f, 0x410au };
        // vintage sealed 1x15: one big cone, few low break-up modes, a small box
        case Cab::Bass1x15:      return {  8,  500.0f, 3000.0f, 1.5f, 3.5f, 3.0f,  7.0f, 0.0f,  0.0f,   1.0f,  0.20f,  900.0f, 0x1f15u };
        // ported 1x18: very few, low modes, a big box
        case Cab::Bass1x18:      return {  6,  400.0f, 2500.0f, 1.5f, 3.0f, 3.0f,  6.0f, 0.0f,  0.0f,   1.1f,  0.18f,  700.0f, 0x1f18u };
        default:                 return {  0, 1000.0f, 5000.0f, 0.0f, 0.0f, 1.0f,  1.0f, 0.0f,  0.0f,   0.0f,  0.0f,  1000.0f, 1u };
    }
}

// The break-up of each guitar speaker model: its narrow peaks and dips (centre Hz, Q, dB),
// placed after the fine structure of the published 1 W / 1 m on-axis response graphs.
// Broad shape (the overall voicing) stays with the EQ-band design: anything wider than a
// third of an octave is corrected back to it in makeCabinetIR(). Empty = pseudo-random.
struct BreakupMode { float f, q, db; };
inline std::vector<BreakupMode> speakerFingerprint (int cab)
{
    switch (cab)
    {
        case Cab::Closed2x12:
        case Cab::Closed4x12:
        case Cab::Closed4x12Birch:     // "Vintage 30" style: the notch under the big 2.5 kHz peak, jagged 3-5 kHz
            return { { 1250, 6, -3.0f }, { 1600, 7, 2.0f }, { 2100, 6, 3.0f }, { 2550, 7, 4.5f }, { 3050, 9, -3.0f },
                     { 3500, 8, -4.0f }, { 4100, 7, 3.5f }, { 4700, 8, 2.5f }, { 5300, 9, -4.0f } };
        case Cab::Closed4x12Vintage:   // 25 W "green": a woody 1-2 kHz, softer peaks, an early dip before the top
            return { { 1150, 5, 2.0f }, { 1500, 6, -2.0f }, { 1900, 5, 2.5f }, { 2300, 6, 1.5f }, { 2800, 7, -3.0f },
                     { 3400, 6, 2.0f }, { 4100, 7, -3.5f } };
        case Cab::Closed4x12T75:       // 75 W ceramic: scooped low mids, a sharp peak near 5 kHz
            return { { 900, 4, -2.5f }, { 1300, 6, -1.5f }, { 2000, 6, 2.0f }, { 2600, 7, 3.5f }, { 3200, 8, -3.0f },
                     { 4000, 9, 2.0f }, { 5000, 10, 5.0f }, { 5800, 10, -3.0f } };
        case Cab::Open1x12:            // blackface ceramic 12": glassy 3 kHz and 4.5 kHz peaks
            return { { 1400, 5, -2.0f }, { 2100, 6, 2.0f }, { 2900, 7, 3.0f }, { 3600, 8, -2.5f }, { 4400, 8, 3.0f }, { 5400, 9, -3.0f } };
        case Cab::Open1x12Tweed:       // light alnico 12": a broad, lumpy mid hump, an early top
            return { { 1100, 4, 2.5f }, { 1500, 5, -2.0f }, { 2000, 5, 3.0f }, { 2600, 6, -2.0f }, { 3200, 6, 2.0f }, { 4000, 7, -3.0f } };
        case Cab::Combo1x12:           // 200 W hi-fi 12": nearly flat, small ripples
            return { { 1900, 5, 1.5f }, { 2700, 6, -1.0f }, { 3600, 6, 1.5f }, { 4800, 7, 1.5f }, { 5800, 8, -1.5f } };
        case Cab::Open2x12:            // alnico "blue": the chime at 2.5 and 3.8 kHz, sparkle up top
            return { { 1300, 5, -1.5f }, { 1800, 6, 2.0f }, { 2500, 7, 3.5f }, { 3100, 9, -3.0f }, { 3800, 8, 4.0f },
                     { 4600, 9, -2.0f }, { 5600, 9, 2.5f } };
        case Cab::Open2x12Clean:       // hi-fi 12"s: smooth
            return { { 2000, 5, 1.0f }, { 3000, 6, 1.5f }, { 4200, 6, -1.0f }, { 5500, 7, 1.0f } };
        default:
            return {};
    }
}

inline bool cab21Enabled = true;      // before/after (demo renderer): 2.1 speaker curves, speaker-to-speaker variation, longer IRs
inline bool legacyCabinets = false;   // for before/after comparisons only (demo renderer): EQ-band cabinets
inline bool physicalCabEnabled = true; // before/after: the 1.9 single box reflection and short neighbour delay

// The cabinet as a box: inside dimensions (m), closed or open back, and the speakers' layout.
// Closed boxes ring at their standing waves (c / 2L along each dimension and its multiples),
// which the cone passes on as small peaks and dips in the low mids; stuffing damps the higher
// ones. The other speakers sit a cone spacing away from the miked one: their sound arrives
// later by the extra path to the mic, much quieter, and with almost no top (it leaves them
// sideways, and the mic hears it from the side).
struct CabGeometry
{
    bool closed;
    float w, h, d;        // inside, m
    int cols, rows;       // speaker grid (1x1 = single speaker)
    float pitchX, pitchY; // cone centre spacing, m
};

inline CabGeometry cabGeometryFor (int cab)
{
    switch (cab)
    {
        case Cab::Closed2x12:        return { true,  0.70f, 0.44f, 0.26f, 2, 1, 0.33f, 0.0f };
        case Cab::Closed4x12:
        case Cab::Closed4x12Vintage:
        case Cab::Closed4x12T75:     return { true,  0.72f, 0.70f, 0.32f, 2, 2, 0.33f, 0.32f };
        case Cab::Closed4x12Birch:   return { true,  0.76f, 0.74f, 0.36f, 2, 2, 0.34f, 0.33f };   // a bigger, deeper box
        case Cab::Open1x12:
        case Cab::Open1x12Tweed:
        case Cab::Combo1x12:         return { false, 0.0f,  0.0f,  0.0f,  1, 1, 0.0f,  0.0f };
        case Cab::Open2x12:
        case Cab::Open2x12Clean:     return { false, 0.0f,  0.0f,  0.0f,  2, 1, 0.33f, 0.0f };
        case Cab::Bass8x10:          return { true,  0.58f, 1.20f, 0.40f, 2, 4, 0.27f, 0.27f };
        case Cab::Bass4x12:          return { true,  0.72f, 0.72f, 0.36f, 2, 2, 0.33f, 0.32f };
        case Cab::Bass4x10Horn:      return { true,  0.58f, 0.60f, 0.40f, 2, 2, 0.27f, 0.27f };
        case Cab::Bass1x15:          return { true,  0.52f, 0.58f, 0.34f, 1, 1, 0.0f,  0.0f };
        case Cab::Bass1x18:          return { true,  0.60f, 0.70f, 0.45f, 1, 1, 0.0f,  0.0f };
        default:                     return { false, 0.0f,  0.0f,  0.0f,  1, 1, 0.0f,  0.0f };
    }
}

inline bool cabHasIR (int cab)
{
    if (legacyCabinets) return false;
    return cab == Cab::Closed2x12 || cab == Cab::Closed4x12 || cab == Cab::Closed4x12Vintage || cab == Cab::Open1x12 || cab == Cab::Open2x12
        || cab == Cab::Open1x12Tweed || cab == Cab::Combo1x12 || cab == Cab::Closed4x12T75 || cab == Cab::Closed4x12Birch
        || cab == Cab::Open2x12Clean || cab == Cab::Bass8x10 || cab == Cab::Bass4x12 || cab == Cab::Bass4x10Horn
        || cab == Cab::Bass1x15 || cab == Cab::Bass1x18;
}

// Length of the generated IRs: about 85 ms (4096 taps at 44.1/48 kHz), so the low resonances
// of the speaker in its box (a 1x18 rings at 45 Hz for tens of ms) die away on their own
// instead of being faded out. (1.x/2.0: about 23 ms.)
inline int cabIRLength (double fs)
{
    return juce::nextPowerOfTwo ((int) std::ceil (fs * (cab21Enabled ? 0.080 : 0.020)));
}

inline std::vector<float> makeCabinetIR (int cab, double fs)
{
    const int len = cabIRLength (fs);
    const int order = juce::roundToInt (std::log2 ((double) len)) + 2;   // 4x zero padding for the cepstrum
    const int N = 1 << order;
    juce::dsp::FFT fft (order);
    using C = std::complex<float>;
    std::vector<C> tmp ((size_t) N);
    auto run = [&] (std::vector<C>& v, bool inverse)   // separate in/out buffers
    {
        fft.perform (v.data(), tmp.data(), inverse);
        v.swap (tmp);
    };

    // 1. the EQ-band voicing's response
    std::vector<C> H ((size_t) N);
    {
        Cabinet c; c.prepare (fs); c.setType (cab);
        for (int i = 0; i < N; ++i) H[(size_t) i] = C (c.process (i == 0 ? 1.0f : 0.0f), 0.0f);
        run (H, false);
    }
    std::vector<float> baseMag ((size_t) N / 2 + 1);
    for (int k = 0; k <= N / 2; ++k) baseMag[(size_t) k] = std::max (1e-7f, std::abs (H[(size_t) k]));

    // 2. speaker break-up "fingerprint", in dB on top of it
    const CabDetail d = cabDetailFor (cab);
    std::mt19937 rng (d.seed);
    std::uniform_real_distribution<float> u (0.0f, 1.0f);
    using Mode = BreakupMode;
    std::vector<Mode> modes;
    if (cab21Enabled) modes = speakerFingerprint (cab);
    if (modes.empty())
    for (int m = 0; m < d.modes; ++m)
    {
        const float f  = d.loHz * std::pow (d.hiHz / d.loHz, (m + u (rng)) / (float) d.modes);   // spread across the band
        const float q  = d.minQ + (d.maxQ - d.minQ) * u (rng);
        const float db = (u (rng) < 0.55f ? 1.0f : -1.0f) * (d.minDb + (d.maxDb - d.minDb) * u (rng));
        modes.push_back ({ f, q, db });
    }
    auto modesDb = [] (const std::vector<Mode>& ms, float f)
    {
        float db = 0.0f;
        for (auto& m : ms)
        {
            const float x = (f / m.f - m.f / f) * m.q;
            db += m.db / (1.0f + x * x);
        }
        return db;
    };
    auto modeDb = [&] (float f)
    {
        float db = 0.0f;
        for (auto& m : modes)
        {
            const float x = (f / m.f - m.f / f) * m.q;
            db += m.db / (1.0f + x * x);
        }
        return db;
    };
    // Keep the overall balance: the fingerprint averages to 0 dB across its band (log frequency),
    // so it only adds detail, not a tilt. The band edges fade over a third of an octave.
    float mean = 0.0f;
    {
        const int steps = 200;
        for (int i = 0; i < steps; ++i)
            mean += modeDb (d.loHz * std::pow (d.hiHz / d.loHz, (i + 0.5f) / (float) steps));
        mean /= (float) steps;
    }
    auto inBand = [&] (float f)
    {
        const float e = std::log2 (f / d.loHz), t = std::log2 (d.hiHz / f), w = 1.0f / 3.0f;
        auto ramp = [w] (float x) { return x <= 0.0f ? 0.0f : x >= w ? 1.0f : 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * x / w); };
        return ramp (e) * ramp (t);
    };
    // closed box: its axial standing waves, each a small resonance with an anti-resonance just
    // above (so they add ripple, not a tilt), the first ones strongest, damped from ~1 kHz up
    const CabGeometry geo = cabGeometryFor (cab);
    const bool physical = physicalCabEnabled;
    std::vector<Mode> boxModes;
    if (physical && geo.closed)
    {
        for (float L : { geo.w, geo.h, geo.d })
            for (int n = 1; n <= 4; ++n)
            {
                const float f = 343.0f * (float) n / (2.0f * L);
                if (f > 1400.0f) break;
                const float a = 2.2f / (float) n * std::exp (-f / 900.0f);
                boxModes.push_back ({ f, 6.0f, a });
                boxModes.push_back ({ f * 1.12f, 6.0f, -0.7f * a });
            }
    }
    auto boxDb = [&] (float f)
    {
        float db = 0.0f;
        for (auto& m : boxModes) { const float x = (f / m.f - m.f / f) * m.q; db += m.db / (1.0f + x * x); }
        return db;
    };

    std::vector<float> logMag ((size_t) N / 2 + 1);
    for (int k = 0; k <= N / 2; ++k)
    {
        const float f = std::max (1.0f, (float) (k * fs / N));
        const float db = (d.modes > 0 ? modeDb (f) - mean * inBand (f) : 0.0f) + boxDb (f);
        logMag[(size_t) k] = std::log (baseMag[(size_t) k]) + db * (float) (std::log (10.0) / 20.0);
    }

    // minimum phase from a target log magnitude
    auto minPhase = [&] (const std::vector<float>& target)
    {
        std::vector<C> X ((size_t) N);
        for (int k = 0; k <= N / 2; ++k) X[(size_t) k] = C (target[(size_t) k], 0.0f);
        for (int k = N / 2 + 1; k < N; ++k) X[(size_t) k] = X[(size_t) (N - k)];
        run (X, true);
        for (int n = 1; n < N / 2; ++n) X[(size_t) n] *= 2.0f;
        for (int n = N / 2 + 1; n < N; ++n) X[(size_t) n] = 0.0f;
        run (X, false);
        for (auto& x : X) x = std::exp (x);
        run (X, true);
        std::vector<float> ir ((size_t) len);
        for (int n = 0; n < len; ++n) ir[(size_t) n] = X[(size_t) n].real();
        return ir;
    };

    // The neighbouring speakers: the same model, but no two cones measure the same. Each
    // gets its own break-up (peaks a few percent off, bigger or smaller) and its own
    // resonance (a few percent off), fixed per cabinet. Built once, before the main IR.
    std::vector<std::vector<float>> neighbourIR;
    if (cab21Enabled && physicalCabEnabled && geo.cols * geo.rows > 1)
    {
        std::mt19937 vr (d.seed ^ 0x5eedu);
        std::normal_distribution<float> nd (0.0f, 1.0f);
        const float imp = speakerImpedanceFor (cab).resHz;
        for (int sp = 1; sp < geo.cols * geo.rows; ++sp)
        {
            std::vector<Mode> var (modes);
            for (auto& m : var) { m.f *= 1.0f + 0.035f * nd (vr); m.db *= std::max (0.4f, 1.0f + 0.25f * nd (vr)); m.q *= 1.0f + 0.1f * nd (vr); }
            const float fr = imp * (1.0f + 0.04f * nd (vr));   // this cone's resonance, vs the miked one's
            std::vector<float> t (logMag);
            for (int k = 1; k <= N / 2; ++k)
            {
                const float f = (float) (k * fs / N);
                float db = modesDb (var, f) - modesDb (modes, f);
                // the resonance moved: a small peak where it now is, a dip where the miked one's was
                auto pk = [f] (float f0, float a) { const float x = (f / f0 - f0 / f) * 3.0f; return a / (1.0f + x * x); };
                db += pk (fr, 1.5f) - pk (imp, 1.5f);
                t[(size_t) k] += db * (float) (std::log (10.0) / 20.0);
            }
            t[0] = t[1];
            neighbourIR.push_back (minPhase (t));
        }
    }

    // 3.-4. one pass: minimum phase from the target magnitude, then the delayed copies
    auto build = [&] (const std::vector<float>& target)
    {
        std::vector<C> X ((size_t) N);
        for (int k = 0; k <= N / 2; ++k) X[(size_t) k] = C (target[(size_t) k], 0.0f);
        for (int k = N / 2 + 1; k < N; ++k) X[(size_t) k] = X[(size_t) (N - k)];
        run (X, true);                                            // cepstrum (JUCE's inverse is scaled by 1/N)
        for (int n = 1; n < N / 2; ++n) X[(size_t) n] *= 2.0f;
        for (int n = N / 2 + 1; n < N; ++n) X[(size_t) n] = 0.0f;
        run (X, false);
        for (auto& x : X) x = std::exp (x);
        run (X, true);

        std::vector<float> ir ((size_t) len);
        for (int n = 0; n < len; ++n) ir[(size_t) n] = X[(size_t) n].real();

        // neighbouring speakers and the cabinet reflection
        auto addDelayedFrom = [&] (const std::vector<float>& src, float ms, float gain, float lpHz)
        {
            if (gain == 0.0f || ms <= 0.0f) return;
            const double del = ms * 0.001 * fs;
            const int di = (int) del; const float fr = (float) (del - di);
            const float a = lpHz > 0.0f ? std::exp (-2.0f * juce::MathConstants<float>::pi * lpHz / (float) fs) : 0.0f;
            float lp = 0.0f;
            for (int n = 0; n < len; ++n)
            {
                lp = (1.0f - a) * src[(size_t) n] + a * lp;
                const int j = n + di;
                if (j < len)     ir[(size_t) j]     += gain * lp * (1.0f - fr);
                if (j + 1 < len) ir[(size_t) j + 1] += gain * lp * fr;
            }
        };
        auto addDelayed = [&] (float ms, float gain, float lpHz)
        {
            if (gain == 0.0f || ms <= 0.0f) return;
            const double del = ms * 0.001 * fs;
            const int di = (int) del; const float fr = (float) (del - di);
            const float a = lpHz > 0.0f ? std::exp (-2.0f * juce::MathConstants<float>::pi * lpHz / (float) fs) : 0.0f;
            std::vector<float> src (ir);
            float lp = 0.0f;
            for (int n = 0; n < len; ++n)
            {
                lp = (1.0f - a) * src[(size_t) n] + a * lp;       // reflection loses its top end
                const int j = n + di;
                if (j < len)     ir[(size_t) j]     += gain * lp * (1.0f - fr);
                if (j + 1 < len) ir[(size_t) j + 1] += gain * lp * fr;
            }
        };
        if (physical)
        {
            // the other speakers, from the miked cone at (0, 0) with the mic 3 cm in front:
            // later by the extra path, about -16 dB at one cone spacing (1/r and the cardioid's
            // side), and lowpassed: they radiate sideways towards the mic
            const float mic = 0.03f;
            int sp = 0;
            for (int cx = 0; cx < geo.cols; ++cx)
                for (int cy = 0; cy < geo.rows; ++cy)
                {
                    if (cx == 0 && cy == 0) continue;
                    const float dx = cx * geo.pitchX, dy = cy * geo.pitchY;
                    const float r = std::sqrt (dx * dx + dy * dy + mic * mic);
                    const float ms = (r - mic) / 343.0f * 1000.0f;
                    const float gain = 0.16f * (0.33f / r);
                    ++sp;
                    if (sp - 1 < (int) neighbourIR.size()) addDelayedFrom (neighbourIR[(size_t) (sp - 1)], ms, gain, 1100.0f);
                    else                                   addDelayed (ms, gain, 1100.0f);   // 2.0: copies of the miked one
                }
            // open backs keep the wall reflection; a closed box is now in its standing waves
            if (! geo.closed) addDelayed (d.boxMs, d.boxGain, d.boxLpHz);
        }
        else
        {
            addDelayed (d.combMs, d.combGain, 0.0f);
            addDelayed (d.boxMs, d.boxGain, d.boxLpHz);
        }

        // fade the tail so it ends cleanly
        const int fade = len / 4;
        for (int n = 0; n < fade; ++n)
            ir[(size_t) (len - fade + n)] *= 0.5f * (1.0f + std::cos (juce::MathConstants<float>::pi * (float) n / (float) fade));
        return ir;
    };
    auto powerSpectrum = [&] (const std::vector<float>& ir)
    {
        std::vector<C> Y ((size_t) N);
        for (int n = 0; n < N; ++n) Y[(size_t) n] = C (n < len ? ir[(size_t) n] : 0.0f, 0.0f);
        run (Y, false);
        std::vector<double> p ((size_t) N / 2 + 1);
        for (int k = 0; k <= N / 2; ++k) p[(size_t) k] = std::norm (Y[(size_t) k]);
        return p;
    };
    // Third-octave smoothing (prefix sums over the linear bins).
    auto smooth = [&] (const std::vector<double>& p)
    {
        std::vector<double> cum (p.size() + 1, 0.0);
        for (size_t k = 0; k < p.size(); ++k) cum[k + 1] = cum[k] + p[k];
        std::vector<double> out (p.size());
        const double r = std::pow (2.0, 1.0 / 6.0);
        for (size_t k = 0; k < p.size(); ++k)
        {
            const size_t lo = std::max<size_t> (1, (size_t) std::floor ((double) k / r));
            const size_t hi = std::min (p.size() - 1, std::max (lo, (size_t) std::ceil ((double) k * r)));
            out[k] = (cum[hi + 1] - cum[lo]) / (double) (hi - lo + 1);
        }
        return out;
    };

    // The detail must not change the voicing's overall balance (a darker or boomier cab would
    // just sound muffled): correct any deviation broader than a third of an octave, keep what is
    // narrower (the break-up, the reflections' ripples). A few passes, as the reflections are
    // added after the minimum-phase step.
    std::vector<double> basePow ((size_t) N / 2 + 1);
    for (int k = 0; k <= N / 2; ++k) basePow[(size_t) k] = (double) baseMag[(size_t) k] * baseMag[(size_t) k];
    const auto baseSmooth = smooth (basePow);
    std::vector<float> target (logMag);
    std::vector<float> ir = build (target);
    for (int pass = 0; pass < 3; ++pass)
    {
        const auto now = smooth (powerSpectrum (ir));
        for (int k = 1; k <= N / 2; ++k)
            if (now[(size_t) k] > 0.0 && baseSmooth[(size_t) k] > 0.0)
                target[(size_t) k] += 0.5f * (float) std::log (baseSmooth[(size_t) k] / now[(size_t) k]);
        target[0] = target[1];
        ir = build (target);
    }

    // 5. level-match to the EQ-band voicing (power average, 150 Hz - 5 kHz, equal weight per octave)
    const auto Yp = powerSpectrum (ir);
    double pNew = 0.0, pOld = 0.0;
    for (int k = 1; k <= N / 2; ++k)
    {
        const double f = k * fs / N;
        if (f < 150.0 || f > 5000.0) continue;
        pNew += Yp[(size_t) k] / f;                               // 1/f: equal weight per octave
        pOld += basePow[(size_t) k] / f;
    }
    const float g = pNew > 0.0 ? (float) std::sqrt (pOld / pNew) : 1.0f;
    for (auto& s : ir) s *= g;
    return ir;
}

} // namespace amp
