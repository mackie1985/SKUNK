#pragma once
// "Chime 30" - a model voiced after the AC30 with Top Boost.
// Four EL84s in cathode-biased class A with no negative feedback and a tube
// rectifier: chimey, compressed, bright. The Top Boost channel adds a gain
// stage and a cathode-follower driven treble/bass stack; CUT is a high-cut in
// the phase inverter.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Chime30Model : public AmpModel
{
public:
    enum Param { Volume, Treble, Bass, Cut, Channel, NumParams };
    enum ChannelType { Normal = 0, TopBoost = 1 };

    std::string id() const override          { return "chime30"; }
    std::string name() const override        { return "Chime 30"; }
    std::string description() const override { return "British class A 30W: EL84 chime, treble boost channel, no feedback, CUT control"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Open2x12; } // 2x12 alnico
    int year() const override { return 1966; }

    float outputDamping() const override { return 1.2f; }   // EL84 class A, no negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    GridStageOn<275, 220, 1500> gs1, gs2, gs3;   // AC30 TB: 220k plates, 1.5k cathodes   // preamp tubes with grid conduction (bloom / touch)
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, c1, tbC, nDark, c2, cut, c3, body;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother vol, tbMix, nMix, cutHz;
};

} // namespace amp
