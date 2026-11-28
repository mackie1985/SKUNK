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
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; tone.reset(); }

    // Writes x, returns the signal delayed by delaySeconds (fractional).
    inline float process (float x, float delaySeconds) noexcept
    {
        const int n = (int) buf.size();
        buf[(size_t) pos] = x;
        float d = (float) (delaySeconds * sampleRate);
        d = std::min (std::max (d, 1.0f), (float) (n - 3));
        float rp = (float) pos - d;
        while (rp < 0) rp += (float) n;
        const int i0 = (int) rp;
        const float f = rp - (float) i0;
        const float y = buf[(size_t) i0] + f * (buf[(size_t) ((i0 + 1) % n)] - buf[(size_t) i0]);
        pos = (pos + 1) % n;
        return tone.process (y);
    }

private:
    double sampleRate = 48000;
    std::vector<float> buf;
    int pos = 0;
    Biquad tone;
};

class Crystal120Model : public AmpModel
{
public:
    enum Param { Volume, Treble, Middle, Bass, Distortion, Reverb, Speed, Depth, Bright, Effect, NumParams };
    enum EffectType { Off = 0, Chorus = 1, Vibrato = 2 };

    std::string id() const override          { return "crystal120"; }
    std::string name() const override        { return "Crystal 120"; }
    std::string description() const override { return "Solid-state 2x60W stereo combo: crystal clean, stereo chorus, spring reverb"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Open2x12Clean; }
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
    Smoother vol, fuzzMix, fuzzDrive, revMix, dryL, wetR, wetL, brightDb, bassDb, midDb, trebleDb;
    float lfoPhase = 0.0f, lfoRate = 0.6f, lfoDepth = 0.0018f;
};

} // namespace amp
