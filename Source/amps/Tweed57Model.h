#pragma once
// "Tweed 57" - a model voiced after the late-50s narrow-panel tweed Deluxe (5E3).
// About 15W from two cathode-biased 6V6s, a 5Y3 tube rectifier and no negative feedback.
// Signal path: V1 (12AY7, one triode per channel: Instrument and Microphone) -> the two
// VOLUME pots, mixed -> single TONE control (treble bleed across the mixed signal) -> V2a
// gain stage -> V2b cathodyne phase inverter -> 6V6 pair -> 1x12.
// There is no master: the volumes drive everything, so it is clean only near the bottom of
// their travel, breaks up early and saturates into a thick, compressed overdrive. The two
// channels share V1's cathode and load each other, so turning up the unused channel ("jumping"
// by ear) fattens and darkens the sound.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"

namespace amp {

class Tweed57Model : public AmpModel
{
public:
    enum Param { MicVolume, InstVolume, Tone, NumParams };   // panel order, as on the amp

    std::string id() const override          { return "tweed57"; }
    std::string name() const override        { return "Tweed 57"; }
    std::string description() const override { return "Late-50s American tweed combo, 15W: early break-up, fat compressed overdrive, cathode-biased 6V6, no feedback"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Open1x12Tweed; }
    int year() const override { return 1957; }

    float outputDamping() const override { return 1.1f; }   // no negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    // V1 is a 12AY7 (about half a 12AX7's gain, more headroom): the same tube curve fed less,
    // on the 5E3's ~250 V rail, 100k plates, shared 820R cathode. V2a: 12AX7, 100k / 1.5k.
    GridStageOn<250, 100, 820> v1;
    GridStageOn<250, 100, 1500> v2;
    PushPullStage pa;   // two 6V6s, cathode bias
    SpeakerDrive spk;
    Biquad hpIn, c1, micDark, toneLp, toneShelf, c2, piLp, c3, otLow, otHigh;
    Compressor sag;     // 5Y3: soft and deep
    PreampSupply supply;
    float hNow = 1.0f;
    Smoother inst, mic, piDrive;
};

} // namespace amp
