#pragma once
// "Citrus 50" - a model voiced after the 2000s British two-channel head with reverb
// (Rockerverb 50), two EL34s with negative feedback.
//   CLEAN: one gain stage, VOLUME, a two-knob BASS / TREBLE: big, round and warm.
//   DIRTY: four cascaded gain stages after GAIN, then a passive BASS / MIDDLE / TREBLE stack and
//          VOLUME: thick, saturated upper mids without fizz, a loose and heavy low end.
// Then a spring REVERB (both channels) and the EL34 pair into a closed 4x12.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"
#include "../dsp/Modulation.h"

namespace amp {

class Citrus50Model : public AmpModel
{
public:
    // panel order as on the amp (right to left signal flow, the way it is printed)
    enum Param { Reverb, Volume, Treble, Middle, Bass, Gain, CleanTreble, CleanBass, CleanVol, Channel, NumParams };
    enum ChannelType { Clean = 0, Dirty = 1 };

    std::string id() const override          { return "citrus50"; }
    std::string name() const override        { return "Citrus 50"; }
    std::string description() const override { return "2000s British two-channel head, 50W: big warm clean, thick saturated mids, reverb, EL34"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Closed4x12Birch; }
    int year() const override { return 2003; }

    float outputDamping() const override { return 3.0f; }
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

    GridStageOn<310, 100, 1500> gs1, gsClean;
    HotGridStageOn<310, 100, 1500> gs2, gs3, gs4;
    PushPullStage pa;
    SpeakerDrive spk;
    ToneStack stack;
    Biquad hpIn, c1, cleanBass, cleanTreble, cleanLp, d1, d1Low, d2, d2Lp, d3, d3Lp, d4, d4Lp, thick, c5, presence, resonance;
    SpringReverb spring;
    Compressor sag;
    PreampSupply supply;
    float hNow = 1.0f;
    Smoother cleanVol, gain, vol, dirtyWet, revMix, outTrim;
};

} // namespace amp
