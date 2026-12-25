#pragma once
// "Dual 100" - a model voiced after the early-90s Dual Rectifier.
// Four cascaded 12AX7 stages (one cold-clipped) into a cathode follower and a post-gain
// TMB stack, master volume, four 6L6s. VINTAGE / MODERN set the gain and the voicing
// (MODERN: more gain, looser lows, scooped mids, more top sizzle). The RECTIFIER switch
// picks silicon diodes (tight, punchy) or a tube rectifier (sag, bloom, softer attack).
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Dual100Model : public AmpModel
{
public:
    enum Param { Gain, Treble, Mid, Bass, Presence, Master, Mode, Rectifier, NumParams };
    enum ModeType { Vintage = 0, Modern = 1 };

    std::string id() const override          { return "dual100"; }
    std::string name() const override        { return "Dual 100"; }
    std::string description() const override { return "Early-90s American 100W: modern high gain, vintage/modern, diode or tube rectifier, 6L6"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Closed4x12; }
    int year() const override { return 1991; }

    float outputDamping() const override { return 3.0f; }   // 6L6s, modest feedback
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
    bool dirty = true;
    int sagMode = -1;

    HotGridStageOn<400, 100, 1500> gs1, gs2, gs3;   // Rectifier: high-voltage preamp supply   // preamp tubes with grid conduction (bloom / touch)
    ColdStage cs1;
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, c1, bright, v2Shelf, c2, c3, lp3, c4, lp4, c5, scoop, presence, resonance, fizz;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother preGain, s4Wet, master, brightDb, presDb, scoopDb, resDb, outTrim;
};

} // namespace amp
