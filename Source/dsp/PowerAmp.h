#pragma once
// Power amp and speaker behaviour, shared by the tube amp models.
//
// PushPullStage: two output tubes driven in opposite phase by the phase inverter, their
// plate currents subtracted by the output transformer. Each tube cuts off below its bias
// point and saturates on top; with a cold (class AB) bias one tube hands over to the other
// as the signal grows, so the gain changes shape with level, and a few percent of mismatch
// between the two adds the even harmonics a real pair has. The transformer's core then
// saturates on big, low notes (its flux grows as the frequency drops): the lows compress
// and thicken when the power amp is pushed.
//
// Normalised like the static curve it replaces: small signals pass at unity gain and the
// output tops out at about 1, so every amp keeps its level and its voicing.
//
// SpeakerDrive: a real speaker pushed hard. The voice coil heats up and its resistance rises
// (the level sags over a few hundred ms: "speaker compression"), big low-frequency cone
// movement runs out of suspension (soft, slightly asymmetric clipping of the lows), and the
// cone's upper-mid break-up gets grittier. All of it scales with how hard the speaker is
// driven, so quiet playing is untouched. Vintage low-wattage speakers (alnico) go first,
// hi-fi and big cabinets last.
#include "Filters.h"
#include "Cabinet.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Fast tanh (Pade 3/2, exact enough for saturation curves; clamps outside +-3).
inline float fastTanh (float x) noexcept
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline bool pushPullEnabled = true, speakerDriveEnabled = true;   // before/after comparisons only (demo renderer)

struct PushPullSpec
{
    float bias;        // grid bias relative to cutoff at -1: around -0.2 class A, -0.5..-0.6 class AB
    float imbalance;   // mismatch between the two tubes (0.01 - 0.05)
    float otDrive;     // output transformer saturation: 0 = none, ~1 = small vintage transformer pushed
};

class PushPullStage
{
public:
    void prepare (double fs)
    {
        aFlux = std::exp (-2.0f * 3.14159265f * 30.0f / (float) fs);   // flux ~ integral of the voltage above ~30 Hz
        reset();
    }
    void reset() { flux = 0.0f; }

    void configure (const PushPullSpec& s)
    {
        spec = s;
        // Solve for the saturation level that makes the curve unity-gain at rest and topped
        // out at 1 (a few fixed-point steps), then measure its offset at rest.
        sat = 1.0f; norm = 1.0f; dc = 0.0f;
        for (int it = 0; it < 8; ++it)
        {
            const float d = 1e-3f;
            const float slope = (raw (d) - raw (-d)) / (2.0f * d);
            norm = 1.0f / slope;
            const float top = raw (8.0f) - raw (0.0f);
            sat *= 1.0f / std::max (0.05f, top * norm);
        }
        dc = raw (0.0f);
    }

    inline float process (float x) noexcept
    {
        if (! pushPullEnabled) { x = std::clamp (x, -5.0f, 5.0f); return std::tanh (x) * 0.9f + 0.1f * x / (1.0f + std::abs (x)); }
        x = std::clamp (x, -8.0f, 8.0f);
        float y = (raw (x) - dc) * norm;
        if (spec.otDrive > 0.0f)
        {   // core saturation: the part of the flux beyond the linear range is lost from the output
            flux = aFlux * flux + (1.0f - aFlux) * y;
            const float D = 2.5f * spec.otDrive;
            const float fluxSat = fastTanh (flux * D) / D;
            y -= 2.0f * (flux - fluxSat);
        }
        return y;
    }

private:
    // one tube's plate current: smooth cutoff at -1 (a hyperbola: cheap, and the same shape
    // as a softplus), soft saturation at sat
    inline float tubeI (float v) const noexcept
    {
        const float a = v + 1.0f;
        const float i = 0.5f * (a + std::sqrt (a * a + 0.04f));
        return sat * fastTanh (i / sat);
    }
    inline float raw (float x) const noexcept
    {
        return tubeI (spec.bias + x * (1.0f + spec.imbalance)) * (1.0f + 0.5f * spec.imbalance)
             - tubeI (spec.bias - x * (1.0f - spec.imbalance));
    }

    PushPullSpec spec { -0.55f, 0.02f, 0.0f };
    float sat = 1.0f, norm = 1.0f, dc = 0.0f;
    float aFlux = 0.0f, flux = 0.0f;
};

struct SpeakerSpec
{
    float thermal;     // voice-coil heating: how much the level sags when driven hard
    float excursion;   // low-frequency cone excursion limit (clipping drive of the lows)
    float breakup;     // upper-mid cone break-up grit (amount of added harmonics)
};

inline SpeakerSpec speakerSpecFor (int cab)
{
    switch (cab)
    {
        case Cab::Open1x12:      return { 1.0f, 0.8f, 1.5f };   // ceramic 12" in a combo
        case Cab::Open2x12:      return { 1.6f, 1.1f, 2.5f };   // low-wattage alnicos: the first to give
        case Cab::Open2x12Clean: return { 0.3f, 0.5f, 1.0f };   // hi-fi 12"s with lots of headroom
        case Cab::Bass8x10:      return { 0.4f, 0.7f, 1.0f };   // eight 10"s share the work
        case Cab::Bass4x12:      return { 0.5f, 0.6f, 1.4f };   // heavy-duty 12"s
        case Cab::Bass4x10Horn:  return { 0.4f, 0.8f, 0.8f };
        case Cab::Bass1x15:      return { 0.7f, 0.9f, 1.2f };   // one 15" does all the work
        case Cab::Bass1x18:      return { 0.6f, 0.6f, 0.8f };   // long-throw 18": lots of excursion   // 10"s in a ported box, the horn takes the top
        case Cab::Closed2x12:    return { 0.7f, 0.6f, 1.8f };   // two 60 W 12"s: tight, gritty upper mids, a little more work each than in a 4x12
        case Cab::Closed4x12Vintage: return { 1.0f, 0.7f, 2.0f };   // 25 W "green" 12"s: compress and break up early
        case Cab::Closed4x12:
        default:                 return { 0.5f, 0.5f, 1.6f };   // four 12"s in a sealed box (also for loaded IRs)
    }
}

class SpeakerDrive
{
public:
    void prepare (double fs)
    {
        sampleRate = fs;
        aAtt = std::exp (-1.0f / (float) (0.030 * fs));   // coil heats in tens of ms
        aRel = std::exp (-1.0f / (float) (0.400 * fs));   // and cools over a few hundred
        auto onePole = [fs] (double hz) { return (float) std::exp (-2.0 * 3.14159265358979 * hz / fs); };
        aLow = onePole (150.0); aMidLp = onePole (4000.0); aMidHp = onePole (1000.0);
        cab = -2;
        reset();
    }
    void reset() { env = 0.0f; low = 0.0f; midLp = 0.0f; midHpLp = 0.0f; }

    // Line Out (no speaker) turns it off.
    void setCabinet (int c)
    {
        if (c == cab) return;
        cab = c;
        active = c != Cab::LineOut;
        spec = speakerSpecFor (c);
    }

    inline float process (float x) noexcept
    {
        if (! active || ! speakerDriveEnabled) return x;
        // voice-coil heating
        const float p = x * x;
        env = p > env ? aAtt * env + (1.0f - aAtt) * p : aRel * env + (1.0f - aRel) * p;
        const float over = env - 0.12f;                              // only when the power amp is really pushing it
        const float g = over > 0.0f ? 1.0f / std::sqrt (1.0f + spec.thermal * over) : 1.0f;
        // cone excursion: the lows run out of suspension (slightly more one way than the other)
        low = aLow * low + (1.0f - aLow) * x;
        const float E = spec.excursion;
        const float loSat = (fastTanh (low * E + 0.1f) - kTanh01) / E;
        // break-up: the upper mids pick up grit (added harmonics, the band keeps its level)
        midLp = aMidLp * midLp + (1.0f - aMidLp) * x;
        midHpLp = aMidHp * midHpLp + (1.0f - aMidHp) * midLp;
        const float mid = midLp - midHpLp;
        const float grit = 0.12f * spec.breakup * mid * mid * mid / (1.0f + mid * mid);
        return (x + (loSat - low) + grit) * g;
    }

private:
    double sampleRate = 48000;
    int cab = -2;
    bool active = true;
    SpeakerSpec spec { 0.5f, 1.0f, 1.6f };
    float env = 0.0f, aAtt = 0.0f, aRel = 0.0f;
    float aLow = 0.0f, aMidLp = 0.0f, aMidHp = 0.0f, low = 0.0f, midLp = 0.0f, midHpLp = 0.0f;
    static constexpr float kTanh01 = 0.0996679946f;   // tanh (0.1)
};

} // namespace amp
