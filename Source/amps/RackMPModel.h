#pragma once
// "Rack MP" - a model voiced after the late-80s MIDI programmable tube preamp in a 1U rack
// (A/DA MP-1, two 12AX7s), played through a stereo tube rack power amp (6L6) into a 4x12.
// Three voicings, as on the original:
//   CLEAN TUBE:  one tube stage at low gain, the other as a clean make-up stage.
//   DIST TUBE:   OD 1 drives the first 12AX7 into the second, OD 2 sets how hard: the tight,
//                dry, saturated late-80s rack lead / thrash rhythm.
//   SOLID STATE: op-amp gain into silicon clipping diodes, the tubes only as clean stages.
// Then the wide-range tone section (BASS / MIDDLE / TREBLE: the MIDDLE boosts or cuts),
// PRESENCE and MASTER into the power amp.
#include "AmpModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/PowerAmp.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"

namespace amp {

class RackMPModel : public AmpModel
{
public:
    enum Param { OD1, OD2, Master, Bass, Middle, Treble, Presence, Voicing, NumParams };   // key order on the unit
    enum VoicingType { CleanTube = 0, DistTube = 1, SolidState = 2 };

    std::string id() const override          { return "rackmp"; }
    std::string name() const override        { return "Rack MP"; }
    std::string description() const override { return "Late-80s MIDI rack tube preamp into a tube power amp: tight, dry, saturated rack lead and thrash rhythm"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Closed4x12T75; }
    int year() const override { return 1987; }

    float outputDamping() const override { return 4.0f; }   // rack power amp, plenty of feedback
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
    bool dirty = true;
    int voicingNow = -1;

    // the two 12AX7s run at ~270 V (as in the original)
    HotGridStageOn<270, 100, 1500> v1, v2;
    PushPullStage pa;
    SpeakerDrive spk;
    Biquad hpIn, preHp, preLp, c1, c1Lp, c2, c2Lp, ssHp, ssLp, bass, middle, treble, c3, presence, resonance;
    Compressor sag;
    PreampSupply supply;
    float hNow = 1.0f;
    Smoother od1, od2, master, tubeWet, ssWet, cleanWet, outTrim;
};

} // namespace amp
