#pragma once
// "Brown 100" - a model voiced after a modern hot-rodded plexi 100W head (the BE-100 kind):
// a plexi-style circuit with an extra cascaded gain stage and a master volume, the "brown
// sound" of late-70s hot-rodded British heads as built in the 2010s.
// Signal path: V1a input stage (TIGHT trims the lows going in) -> bright-capped GAIN pot ->
// V1b (hot 820R stage) -> V2a cold clipper -> HOT: one more cascaded stage -> cathode follower
// -> TMB tone stack -> MASTER -> EL34 power amp with PRESENCE and DENSITY (low-end resonance
// in the feedback loop). SAT pushes the cold clipper harder: more gain and compression.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Brown100Model : public AmpModel
{
public:
    enum Param { Gain, Sat, Tight, Bass, Middle, Treble, Master, Presence, Density, Mode, NumParams };

    std::string id() const override          { return "brown100"; }
    std::string name() const override        { return "Brown 100"; }
    std::string description() const override { return "2010s hot-rodded British 100W: cascaded plexi preamp, master volume, EL34"; }
    int year() const override { return 2010; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;

    float outputDamping() const override { return 3.5f; }   // EL34s, moderate feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    Smoother boost;     // extra drive at the input (the drive channels were too clean)
    QuietExpander nr;   // hidden noise reduction at the input (see Dynamics.h)
    TightPair tight;    // less bass into the preamp, given back at the output (see Filters.h)
    bool dirty = true;

    HotGridStageOn<300, 100, 2700> gs1;   // V1a
    HotGridStageOn<300, 100, 820> gs2;    // V1b, the hot plexi stage
    ColdStage cs1;                        // V2a cold clipper
    GridStageOn<300, 100, 1500> gs3;      // the extra cascaded stage (HOT)
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, tightShelf, v1Shelf, c1, bright, v2Shelf, c2, c3hp, hotHp, hotLp, satMid, miller, c4, presence, density;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother preGain, master, brightDb, presDb, densDb, tightDb, hotMix, satAmt, satMidDb;
};

} // namespace amp
