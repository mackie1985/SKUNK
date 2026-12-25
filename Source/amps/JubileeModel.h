#pragma once
// "Silver 25/55" – a model voiced after the 1987 Silver Jubilee (2555) head.
// Direct port of the browser prototype that was approved by ear.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"

namespace amp {

class JubileeModel : public AmpModel
{
public:
    enum Param { Presence, Bass, Middle, Treble, Output, LeadMaster, Gain, Mode, PowerSel, NumParams };
    enum ModeType { Clean = 0, RhythmClip = 1, Lead = 2 };

    std::string id() const override          { return "jubilee"; }
    std::string name() const override        { return "Silver 25/55"; }
    std::string description() const override { return "Late-80s British 100W: diode-clipped preamp, EL34 power amp"; }
    int year() const override { return 1987; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override { PanelTheme t; t.numberedScale = 1; return t; }   // default silver face, printed 0-10 scale

    float outputDamping() const override { return 4.0f; }   // EL34s with negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

    // Exposed for tests.
    static void toneStackCoefs (double t, double m, double l, double fs, double ff[4], double fb[4]);

private:
    void updateTargets();
    void updateBlockFilters (int n);

    double fs = 192000.0;
    float p[NumParams] {};
    Smoother boost;     // extra drive at the input (the drive channels were too clean)
    QuietExpander nr;   // hidden noise reduction at the input (see Dynamics.h)
    TightPair tight;    // less bass into the preamp, given back at the output (see Filters.h)
    bool dirty = true;

    HotGridStageOn<300, 100, 2700> gs1;   // 2555: 2.7k first stage
    HotGridStageOn<300, 100, 1500> gs2;   // preamp tubes with grid conduction (bloom / touch)
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hp0, c1, bright, midP, c2, lp1, c3, presence, resonance;
    ThirdOrderIIR toneStack;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag

    // per-sample smoothed gains
    Smoother d1, d2, dWet, dDry, dDrv, master, pDrv, pOut;
    // block-rate smoothed filter parameters
    Smoother brightDb, midDb, hp0Hz, presDb, tsT, tsM, tsL;
    float lastT = -1, lastM = -1, lastL = -1;
};

} // namespace amp
