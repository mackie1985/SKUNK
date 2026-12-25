#pragma once
// "Hot 100" - a model voiced after the SLO-100 (Super Lead Overdrive).
// Hot-rodded British lineage: cascaded 12AX7 stages (one cold-clipped) into a
// cathode follower and TMB stack, master volume, 6L6-family power amp.
// CLEAN / CRUNCH / OVERDRIVE switch how many gain stages are in the path.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Hot100Model : public AmpModel
{
public:
    enum Param { PreAmp, Bass, Middle, Treble, Master, Presence, Channel, NumParams };   // panel order
    enum ChannelType { Clean = 0, Crunch = 1, Overdrive = 2 };

    std::string id() const override          { return "hot100"; }
    std::string name() const override        { return "Hot 100"; }
    std::string description() const override { return "Hot-rodded American 100W: cascaded high gain, clean/crunch/overdrive, 6L6"; }
    int year() const override { return 1987; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;

    float outputDamping() const override { return 4.0f; }   // EL34s with negative feedback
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

    HotGridStageOn<300, 100, 1500> gs1, gs2, gs3;   // preamp tubes with grid conduction (bloom / touch)
    ColdStage cs1;
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, c1, bright, v2Shelf, c2, c3, lp3, c4, lp4, c5, presence, resonance;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother preGain, s3Wet, s4Wet, chGain, master, brightDb, presDb;
};

} // namespace amp
