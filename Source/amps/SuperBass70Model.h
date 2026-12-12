#pragma once
// "Super 92 70's" - a model voiced after the 1992 Super Bass 100W head, the Super Lead's
// bass sibling. The same layout as the Super 59,
// with the Super Bass differences: both V1 triodes share one fully bypassed cathode
// (a little less gain, full lows on both channels), no bright cap on VOLUME II, 0.1 uF
// coupling caps (more low end into V2 and the power amp) and a smoother tone stack
// (smaller treble cap, larger slope resistor). Fatter, warmer, smoother on top, with
// more headroom before it breaks up.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"

namespace amp {

class SuperBass70Model : public AmpModel
{
public:
    enum Param { Presence, Bass, Middle, Treble, VolNormal, VolBright, Channel, NumParams };
    enum ChannelType { Normal = 0, HighTreble = 1, Jumped = 2 };

    std::string id() const override          { return "superbass70"; }
    std::string name() const override        { return "Super 92 70's"; }
    AmpFamily family() const override { return AmpFamily::Bass; }
    std::string description() const override { return "70s British 100W bass head: the plexi's fatter, smoother sibling, no bright cap, EL34"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;

    int preferredCabinet() const override { return Cab::Bass4x12; }   // its own British 4x12 bass cab
    int year() const override { return 1972; }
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

    GridStageOn<300, 100, 820> gs1, gs2, gs3;   // Super Bass: shared, fully bypassed 820R V1   // preamp tubes with grid conduction (bloom / touch)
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
