#pragma once
// "Crystal 120" - a model voiced after the classic solid-state 2x60W stereo
// chorus combo (JC-120 style).
// Transistor preamp with a 3-band EQ and BRIGHT switch, optional fuzz-style
// DISTORTION, spring reverb, and a BBD chorus/vibrato. In CHORUS mode the
// left side carries the dry signal and the right side the modulated one, so
// the two mix in the air (or in your stereo mix) like the original's two
// speakers. VIBRATO puts the modulated signal on both sides.
#include "AmpModel.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/Modulation.h"
#include <vector>

namespace amp {

// Bucket-brigade style modulated delay line.
class ModDelay
{
public:
    void prepare (double fs, double maxSeconds)
    {
        sampleRate = fs;
        buf.assign ((size_t) (maxSeconds * fs) + 4, 0.0f);
        pos = 0;
        tone.setup (Biquad::Type::LowPass, fs, 6500, 0.0); // BBD bandwidth
        tone.reset();
        tone2.setup (Biquad::Type::LowPass, fs, 6500, 0.0);
        tone2.reset();
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; tone.reset(); tone2.reset(); }

    // Writes x once and reads two taps (two chorus voices sharing one delay line).
    inline void process2 (float x, float delayA, float delayB, float& outA, float& outB) noexcept
    {
        buf[(size_t) pos] = x;
        outA = tone.process (tap (delayA));
        outB = tone2.process (tap (delayB));
        pos = (pos + 1) % (int) buf.size();
    }

    // Writes x, returns the signal delayed by delaySeconds (fractional).
    inline float process (float x, float delaySeconds) noexcept
    {
        buf[(size_t) pos] = x;
        const float y = tap (delaySeconds);
        pos = (pos + 1) % (int) buf.size();
        return tone.process (y);
    }

private:
    // Fractional read, delaySeconds behind the newest sample. Integer index arithmetic, so
    // float rounding can never produce an index outside the buffer.
    inline float tap (float delaySeconds) const noexcept
    {
        const int n = (int) buf.size();
        float d = (float) (delaySeconds * sampleRate);
        d = std::min (std::max (d, 1.0f), (float) (n - 3));
        const int di = (int) d;                       // whole samples
        const float frac = d - (float) di;            // 0..1
        int a = pos - di;      if (a < 0) a += n;     // sample di behind
        int b = a - 1;         if (b < 0) b += n;     // one more behind
        return buf[(size_t) a] + frac * (buf[(size_t) b] - buf[(size_t) a]);
    }

    double sampleRate = 48000;
    std::vector<float> buf;
    int pos = 0;
    Biquad tone, tone2;
};

class Crystal120Model : public AmpModel
{
public:
    enum Param { Volume, Treble, Middle, Bass, Distortion, Reverb, Speed, Depth, Effect, Bright, NumParams };
    enum EffectType { Off = 0, Chorus = 1, Vibrato = 2 };

    std::string id() const override          { return "crystal120"; }
    std::string name() const override        { return "Crystal 120"; }
    std::string description() const override { return "Solid-state 2x60W stereo combo: crystal clean, stereo chorus, spring reverb"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    float outputDamping() const override { return 40.0f; }   // solid-state power amp
    int preferredCabinet() const override { return Cab::Open2x12Clean; }
    int year() const override { return 1975; }
    bool isStereo() const override { return true; }

    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;              // mono sum
    void processStereo (float* left, float* right, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    Biquad hpIn, bass, mid, treble, bright, fuzzLp, c2;
    SpringReverb spring;
    ModDelay bbd;
    Smoother vol, fuzzMix, fuzzDrive, revMix, dryG, wetA, wetB, wetAR, brightDb, bassDb, midDb, trebleDb;
    float lfoPhase = 0.0f, lfoRate = 0.6f, lfoDepth = 0.0018f;
};

} // namespace amp
