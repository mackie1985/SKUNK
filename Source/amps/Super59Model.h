#pragma once
// "Super 59" - a model voiced after the 1959 Super Lead ("plexi") 100W head.
// No master volume: VOLUME I (Normal) and VOLUME II (High Treble) channels,
// each with its own V1 triode, mix into V2a, cathode follower, TMB stack and
// four EL34s. Most of the grind comes from the power amp and V2a, and the
// two channels can be jumped together.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class Super59Model : public AmpModel
{
public:
    enum Param { Presence, Bass, Middle, Treble, VolNormal, VolBright, Channel, NumParams };
    enum ChannelType { Normal = 0, HighTreble = 1, Jumped = 2 };

    std::string id() const override          { return "super59"; }
    std::string name() const override        { return "Super 59"; }
    std::string description() const override { return "Late-60s British 100W: no master volume, jumpable channels, EL34"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;

    int preferredCabinet() const override { return Cab::Closed4x12Vintage; }   // a plexi into vintage 25 W speakers
    int year() const override { return 1969; }
    float outputDamping() const override { return 3.0f; }   // EL34s, modest feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    GridStageOn<300, 100, 820> gs1, gs2, gs3;   // plexi: hot 820R cathodes   // preamp tubes with grid conduction (bloom / touch)
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, nShelf, nC, nDark, bShelf, bC, bCap, c2, miller, c3, presence, resonance;
    ToneStack stack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother volN, volB, capDb, presDb;
};

} // namespace amp
