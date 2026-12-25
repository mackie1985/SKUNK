#pragma once
// "Cali C+" - a model voiced after the mid-80s Californian lead amp with the five-band graphic
// EQ (Mark IIC+), 60W from two 6L6s with negative feedback.
// Signal path: V1a input -> treble / bass / middle stack straight after the first stage (it
// shapes what the gain stages see: bass kept low for a tight lead) -> VOLUME -> V1b ->
//   RHYTHM: on to the master.
//   LEAD:   LEAD DRIVE -> cold-biased clipper stage -> one more gain stage -> cathode follower.
// -> MASTER -> five-band graphic EQ (80 / 240 / 750 / 2200 / 6600 Hz, the famous "V" by
// default) -> 6L6 pair with PRESENCE in the feedback loop.
// REVERB (on the back panel, next to PRESENCE): the tube-driven spring tank, mixed back in
// after the masters, before the graphic EQ.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"
#include "../dsp/Modulation.h"

namespace amp {

class CaliCPlusModel : public AmpModel
{
public:
    // panel order as on the amp: VOLUME 1, TREBLE, BASS, MIDDLE, MASTER 1, LEAD DRIVE, LEAD MASTER,
    // then the five EQ sliders; PRESENCE and REVERB (on the back panel) and the EQ OUT / IN / AUTO switch below
    enum Param { Volume, Treble, Bass, Middle, Master, LeadDrive, LeadMaster,
                 Eq80, Eq240, Eq750, Eq2200, Eq6600, Presence, Reverb, Channel, EqMode, NumParams };
    enum ChannelType { Rhythm = 0, Lead = 1 };
    enum EqModeType { EqOut = 0, EqIn = 1, EqAuto = 2 };

    std::string id() const override          { return "calicplus"; }
    std::string name() const override        { return "Cali C+"; }
    std::string description() const override { return "Mid-80s Californian lead amp, 60W: tight, singing cascaded lead, five-band graphic EQ, 6L6"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Combo1x12; }
    int year() const override { return 1984; }

    float outputDamping() const override { return 3.5f; }   // 6L6s with negative feedback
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

    // 12AX7s on a ~300 V preamp supply; V1 with a 150k plate and 1.5k cathode, the lead stages
    // hotter and tighter
    GridStageOn<300, 150, 1500> gs1;
    HotGridStageOn<300, 100, 1500> gs2, gs3;
    ColdStage cs1;
    PushPullStage pa;
    SpeakerDrive spk;
    ToneStack stack;
    Biquad hpIn, c1, bright, c2, leadLow, c3, lp3, c4, lp4, c5, presence, resonance;
    Biquad eq[5];
    Compressor sag;
    PreampSupply supply;
    float hNow = 1.0f;
    SpringReverb spring;
    Smoother vol, drive, leadWet, master, leadMaster, revMix, outTrim;
};

} // namespace amp
