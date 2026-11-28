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

} // namespace amp
