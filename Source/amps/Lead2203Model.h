#pragma once
// "Lead 22/03" - a model voiced after the 2203 (JCM800 era) 100W master-volume head.
// Signal path: V1a input stage -> bright-capped PRE-AMP pot -> V1b (820R/0.68uF
// cathode, tight bass) -> V2a cold clipper (10k unbypassed) -> cathode follower
// -> TMB tone stack -> MASTER -> EL34 power amp.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Lead2203Model : public AmpModel
{
public:
    enum Param { Presence, Bass, Middle, Treble, Master, PreAmp, Input, NumParams };

    std::string id() const override          { return "lead2203"; }
    std::string name() const override        { return "Lead 22/03"; }
    std::string description() const override { return "Early-80s British 100W master volume: cold-clipper preamp, EL34"; }
    int year() const override { return 1981; }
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

    HotGridStageOn<300, 100, 2700> gs1;   // 2203: V1a 2.7k cathode
    HotGridStageOn<300, 100, 820> gs2;    // the hot 820R stage   // preamp tubes with grid conduction (bloom / touch)
    ColdStage cs1;
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, v1Shelf, c1, bright, v2Shelf, c2, c3hp, miller, c4, presence, resonance;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother inGain, preGain, master, brightDb, presDb;
};

} // namespace amp
