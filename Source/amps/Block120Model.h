#pragma once
// "Block 120" - a model voiced after the early-90s 5150: a 120W, two-channel American high-gain
// head built for tight, aggressive rhythm and fluid leads. Five cascaded 12AX7 stages on the
// LEAD channel (two cold-clipped), a TMB stack after the preamp, separate PRE GAIN and POST GAIN
// per channel, RESONANCE and PRESENCE in the power amp, four 6L6s.
// RHYTHM channel: two stages, BRIGHT, and CRUNCH adds a cold-clipped stage.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Block120Model : public AmpModel
{
public:
    // In front-panel order.
    enum Param { RhythmPre, Bright, Crunch, LeadPre, Low, Mid, High, RhythmPost, LeadPost, Resonance, Presence, Channel, NumParams };
    enum ChannelType { Rhythm = 0, Lead = 1 };

    std::string id() const override          { return "block120"; }
    std::string name() const override        { return "Block 120"; }
    std::string description() const override { return "Early-90s American 120W high gain: tight, aggressive, rhythm and lead channels, 6L6"; }
    int year() const override { return 1992; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;

    float outputDamping() const override { return 3.0f; }   // 6L6s with negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();
    float rhythmPath (float x) noexcept;
    float leadPath (float x) noexcept;

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    HotGridStageOn<325, 100, 1500> rg1, rg2;
    ColdStage rc1;
    // Lead stages: a stronger, slightly slower grid-bias shift than the generic high-gain stage.
    // Hit harder and the stages give back gain for a moment, so harder picking opens up and
    // brightens instead of compressing into the lows (measured on 6505 captures).
    BiasShiftStage<triode<325, 100, 1500>, 196, 50, 51> lg1, lg2, lg3;
    BiasShiftStage<coldClip, 49, 20, 51> lc1, lc2;
    PushPullStage pa;
    SpeakerDrive spk;
    Biquad hpIn, rC1, rMid, rKnobLo, rKnobHi, rLpA, rBright, rC2, rLpB, rLp, lC1, lShelf, lMid, lC2, lLp2, lC3, lLp3, lC4, lLp4, postMid, postLow, rPostMid, rPostAir, rPostLow, c5, presence, resonance;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    QuietExpander nr;   // hidden noise reduction at the input (see Dynamics.h)
    Biquad rOutLow;     // rhythm channel: a little less low end at the output (6505 captures)
    Smoother rPre, lPre, rPost, lPost, crunchWet, chMix, brightDb, presDb, resDb;
};

} // namespace amp
