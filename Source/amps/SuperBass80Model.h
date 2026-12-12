#pragma once
// "Super 92 80's" - a model voiced after the JCM800-era (1981) 1992 Super Bass 100W head.
// Unlike the 70s Super Bass this one is a different design: no second channel, and a tone
// section with a swept MIDDLE (MID SWEEP, 400 Hz - 1 kHz) and a SLOPE control in place of the classic TMB
// stack. Signal path: V1 input stage -> VOLUME -> V2a -> cathode follower -> BASS / MIDDLE at
// MID SWEEP / TREBLE, with SLOPE setting how much of the low end and drive gets through ->
// PRESENCE -> four EL34s (no master volume).
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"

namespace amp {

class SuperBass80Model : public AmpModel
{
public:
    enum Param { Slope, Bass, Middle, Frequency, Treble, Volume, Input, NumParams };   // panel order (no presence control)

    std::string id() const override          { return "superbass80"; }
    std::string name() const override        { return "Super 92 80's"; }
    AmpFamily family() const override { return AmpFamily::Bass; }
    std::string description() const override { return "Early-80s British 100W bass head (JCM800 era): swept middle, slope control, no master volume, EL34"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;

    int preferredCabinet() const override { return Cab::Bass4x12; }
    int year() const override { return 1981; }
    float outputDamping() const override { return 4.0f; }   // EL34s with negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;
    float lastFreq = -1.0f;

    GridStageOn<300, 100, 2700> gs1;   // JCM800-era: 2.7k on V1a
    GridStageOn<300, 100, 820> gs2;   // and a hot 820R stage after it
    PushPullStage pa;
    SpeakerDrive spk;
    Biquad hpIn, v1Shelf, c1, c2, miller, bass, mid, treble, slopeSh, c3, resonance;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother inGain, vol, slopeGain, bassDb, midDb, trebDb, slopeDb;
};

} // namespace amp
