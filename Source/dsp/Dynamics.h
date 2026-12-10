#pragma once
// Compressor modelled on the Web Audio DynamicsCompressorNode static curve
// (hard threshold, knee *above* threshold, automatic make-up gain of
// (1/fullRangeGain)^0.6), plus a fast noise gate.
#include <cmath>
#include <algorithm>

namespace amp {

class Compressor
{
public:
    void prepare (double fs) { sampleRate = fs; updateCoefs(); reset(); }
    void reset() { envDb = 0.0f; }

    void set (float thresholdDb, float kneeDb, float ratio, float attackSec, float releaseSec)
    {
        T = thresholdDb; K = std::max (0.0f, kneeDb); R = std::max (1.0f, ratio);
        atk = attackSec; rel = releaseSec;
        updateCoefs();
        makeupDb = -0.6f * (curve (0.0f) - 0.0f);
    }

    inline float process (float x) noexcept
    {
        const float lev = std::abs (x);
        const float inDb = lev > 1.0e-6f ? 20.0f * std::log10 (lev) : -120.0f;
        const float grTarget = curve (inDb) - inDb;            // <= 0
        const float c = grTarget < envDb ? aCoef : rCoef;
        envDb = grTarget + (envDb - grTarget) * c;
        return x * dbToLin (envDb + makeupDb);
    }

    // Current gain reduction in dB (<= 0), e.g. to let a sagging supply reach other stages.
    float gainReductionDb() const noexcept { return envDb; }

    // Stereo-linked: one gain computed from the louder channel, applied to both.
    inline void processLinked (float& l, float& r) noexcept
    {
        const float lev = std::max (std::abs (l), std::abs (r));
        const float inDb = lev > 1.0e-6f ? 20.0f * std::log10 (lev) : -120.0f;
        const float grTarget = curve (inDb) - inDb;
        const float c = grTarget < envDb ? aCoef : rCoef;
        envDb = grTarget + (envDb - grTarget) * c;
        const float g = dbToLin (envDb + makeupDb);
        l *= g; r *= g;
    }

private:
    static float dbToLin (float d) { return std::pow (10.0f, d * 0.05f); }

    float curve (float x) const
    {
        if (x <= T) return x;
        if (K > 0.0f && x < T + K)
        {
            const float d = x - T;
            return x + (1.0f / R - 1.0f) * d * d / (2.0f * K);
        }
        const float yk = T + K + (1.0f / R - 1.0f) * K * 0.5f;
        return yk + (x - (T + K)) / R;
    }

    void updateCoefs()
    {
        aCoef = (float) std::exp (-1.0 / (std::max (1.0e-4f, atk) * sampleRate));
        rCoef = (float) std::exp (-1.0 / (std::max (1.0e-3f, rel) * sampleRate));
    }

    double sampleRate = 48000;
    float T = -24, K = 30, R = 12, atk = 0.003f, rel = 0.25f;
    float aCoef = 0, rCoef = 0, envDb = 0, makeupDb = 0;
};

class NoiseGate
{
public:
    void prepare (double fs)
    {
        sampleRate = fs;
        openCoef  = (float) std::exp (-1.0 / (0.0015 * fs));
        closeCoef = (float) std::exp (-1.0 / (0.060 * fs));
        envRel    = (float) std::exp (-1.0 / (0.005 * fs));
        holdSamples = (int) (0.05 * fs);
        reset();
    }
    void reset() { env = 0.0f; gain = 1.0f; hold = 0; }
    void setThresholdDb (float db) { enabled = db > -89.5f; thr = std::pow (10.0f, db / 20.0f); }
    bool isEnabled() const { return enabled; }
    float getGain() const  { return gain; }   // 1 = open, 0 = fully closed

    inline float process (float x) noexcept
    {
        if (! enabled) { gain = 1.0f; return x; }
        const float a = std::abs (x);
        env = a > env ? a : env * envRel;
        float target;
        if (env > thr) { hold = holdSamples; target = 1.0f; }
        else if (hold > 0) { --hold; target = 1.0f; }
        else target = 0.0f;
        const float c = target > gain ? openCoef : closeCoef;
        gain = target + (gain - target) * c;
        return x * gain;
    }

private:
    double sampleRate = 48000;
    bool enabled = false;
    float thr = 0.0f, env = 0.0f, gain = 1.0f, openCoef = 0, closeCoef = 0, envRel = 0;
    int hold = 0, holdSamples = 2400;
};

} // namespace amp
