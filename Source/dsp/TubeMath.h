#pragma once
// Static transfer curves shared by the amp models.
#include <cmath>

namespace amp {

inline float clampR (float x, float r) { return x > r ? r : (x < -r ? -r : x); }

// 12AX7 gain stage: grid conduction soft-limits at +1, cutoff side at -0.714.
inline float tube (float x)
{
    x = clampR (x, 6.0f);
    return x >= 0.0f ? std::tanh (x) : (std::exp (1.4f * x) - 1.0f) / 1.4f;
}

// "Cold clipper" stage (unbypassed cathode biased near cutoff, as in the 2203):
// clean side is soft, the cutoff side flattens early and hard -> strong even harmonics.
inline float coldClip (float x)
{
    x = clampR (x, 6.0f);
    return x >= 0.0f ? std::tanh (x) : 0.42f * std::tanh (x * 2.4f);
}

// Silicon diode pair: hard knee.
inline float diode (float x)
{
    x = clampR (x, 8.0f);
    const float a = std::abs (x * 1.6f);
    return x / std::pow (1.0f + a * a * a * std::sqrt (a), 1.0f / 3.5f) * 0.8f;
}

// EL34 push-pull power stage: symmetric, slightly open top.
inline float powerStage (float x)
{
    x = clampR (x, 5.0f);
    return std::tanh (x) * 0.9f + 0.1f * x / (1.0f + std::abs (x));
}

// A preamp tube stage with grid conduction. When the signal drives the grid positive, grid
// current charges the coupling capacitor in front of it, which pushes the stage's bias colder for
// a moment and lets it drift back through the grid-leak resistor. Hit the strings hard and the
// stage briefly loses gain and clips more asymmetrically, then recovers: the "bloom" and the
// touch response of a real amp. Played softly it behaves exactly like the static curve.
// The output is measured from the shifted operating point, so the shift itself makes no thump.
inline bool biasShiftEnabled = true;   // for before/after comparisons only (demo renderer)

template <float (*Curve) (float), int DepthPermille, int MaxShiftPercent>
class BiasShiftStage
{
public:
    void prepare (double fs)
    {
        kCharge = 1.0f - std::exp (-1.0f / (float) (0.0006 * fs));   // ~0.6 ms: grid current is quick
        kLeak   = 1.0f - std::exp (-1.0f / (float) (0.045 * fs));    // ~45 ms: grid-leak recovery
        reset();
    }
    void reset() { bias = 0.0f; }

    inline float process (float x) noexcept
    {
        if (! biasShiftEnabled) return Curve (x);
        const float v = x + bias;
        const float y = Curve (v) - Curve (bias);
        if (v > kOnset) bias -= kCharge * kDepth * (v - kOnset);
        bias -= kLeak * bias;
        if (bias < -kMaxShift) bias = -kMaxShift;
        return y;
    }

private:
    static constexpr float kOnset = 0.4f;      // grid starts to conduct
    static constexpr float kDepth = DepthPermille * 0.001f;        // how much of the overshoot charges the cap
    static constexpr float kMaxShift = MaxShiftPercent * 0.01f;    // furthest the bias can be pushed
    float bias = 0.0f, kCharge = 0.0f, kLeak = 0.0f;
};
// Vintage amps played at the edge of break-up get the full effect. The preamps of the high-gain
// amps are driven all the time, where a big shift would mostly cost gain, so they get less, and
// their cold-clipper stages (already biased to clip hard) less still.
using GridStage    = BiasShiftStage<tube, 250, 80>;
using HotGridStage = BiasShiftStage<tube, 80, 50>;
using ColdStage    = BiasShiftStage<coldClip, 20, 20>;

} // namespace amp
