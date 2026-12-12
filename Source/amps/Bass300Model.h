#pragma once
// "Bass 300" - a bass amp voiced after the late-60s SVT: 300W, six 6550s.
// 12AX7 input stage, active BASS / TREBLE shelves and a MIDRANGE control with a 5-way
// FREQUENCY selector (220 Hz .. 3 kHz), ULTRA LO (deep lows up, mids scooped) and ULTRA HI
// (top end lift), a 12AX7 / 12AU7 drive section (GAIN) and the 6550 power amp (MASTER).
// Clean and round at low gain, the classic growl when pushed.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"

namespace amp {

class Bass300Model : public AmpModel
{
public:
    // In front-panel order: Gain, Ultra Hi / Ultra Lo, Bass, Midrange, Frequency, Treble, Master.
    enum Param { GainP, UltraHiP, UltraLoP, BassP, MidP, FreqP, TrebleP, MasterP, NumParams };

    std::string id() const override          { return "bass300"; }
    std::string name() const override        { return "Bass 300"; }
    std::string description() const override { return "Late-60s American 300W bass head: 6550 power, 5-way midrange, ultra lo / ultra hi"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Bass8x10; }
    int year() const override { return 1969; }
    AmpFamily family() const override { return AmpFamily::Bass; }

    float outputDamping() const override { return 5.0f; }   // 6550s with negative feedback
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;
    int midFreqIdx = -1;

    GridStageOn<300, 100, 1500> gs1, gs2;   // preamp tubes with grid conduction (bloom / touch)
    PushPullStage pa;   // output tubes + transformer
    SpeakerDrive spk;   // the speaker, pushed
    Biquad hpIn, c1, bassSh, trebSh, mid, uloLow, uloMid, uhi, c2, lp2, c3, outHp, outLp;
    Compressor sag;
    PreampSupply supply;   // the preamp's share of the sag
    float hNow = 1.0f;
    Smoother drive, master, bassDb, trebDb, midDb, uloLowDb, uloMidDb, uhiDb;
};

} // namespace amp
