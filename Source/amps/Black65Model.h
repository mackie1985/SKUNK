#pragma once
// "Black 65" - a model voiced after the 1965 blackface Deluxe Reverb (AB763),
// vibrato channel. 22W, two 6V6s, tube rectifier.
// Signal path: V1 input stage -> passive treble/bass stack (fixed mid) ->
// VOLUME -> V2 gain stage -> spring reverb (parallel) -> optical tremolo -> 6V6 pair.
// The tone stack sits before the volume pot, so the amp stays clean and
// sparkly at low volume and breaks up in the power stage when turned up.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"
#include "../dsp/ToneStack.h"
#include "../dsp/Modulation.h"

namespace amp {

class Black65Model : public AmpModel
{
public:
    enum Param { Volume, Treble, Bass, Reverb, Speed, Intensity, NumParams };

    std::string id() const override          { return "black65"; }
    std::string name() const override        { return "Black 65"; }
    std::string description() const override { return "Mid-60s American 22W combo: sparkling clean, spring reverb, tremolo, 6V6"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Open1x12; } // 1x12 open back
    int year() const override { return 1965; }

    float outputDamping() const override { return 4.0f; }   // 6V6 pair with negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    GridStageOn<220, 100, 1500> gs1, gs2;   // AB763: 100k plates, 1.5k cathodes, ~220 V   // preamp tubes with grid conduction (bloom / touch)
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, c1, c2, miller, c3, nfb;
    ToneStack stack;
    SpringReverb spring;
    Tremolo trem;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother vol, revMix;
};

} // namespace amp
