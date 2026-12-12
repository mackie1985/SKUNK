#pragma once
// "Bass 800" - a solid-state bass head voiced after the early-80s 800RB: a punchy, bright,
// fast bass amp. VOLUME sets the preamp gain, three VOICING FILTERS (LO CUT: bass roll-off
// for stage rumble, MID CONTOUR: a notch around 500 Hz for a round, mellow sound, HI BOOST: edge
// and definition), an active 4-band EQ (BASS 60 Hz, LO MID 250 Hz, HI MID 1 kHz, TREBLE
// 4 kHz), BOOST (a post-EQ gain stage that adds the famous growl as it is turned up) and
// MASTER into a clean, stiff solid-state power amp that clips hard only when pushed.
#include "AmpModel.h"
#include "../dsp/Filters.h"
#include "../dsp/Dynamics.h"

namespace amp {

class Bass800Model : public AmpModel
{
public:
    // In front-panel order.
    enum Param { VolumeP, LoCutP, ContourP, HiBoostP, TrebleP, HiMidP, LoMidP, BassP, BoostP, MasterP, NumParams };

    std::string id() const override          { return "bass800"; }
    std::string name() const override        { return "Bass 800"; }
    std::string description() const override { return "Early-80s American solid-state bass head: punchy and bright, voicing filters, 4-band EQ, growling boost"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::Bass4x10Horn; }
    int year() const override { return 1980; }
    AmpFamily family() const override { return AmpFamily::Bass; }

    float outputDamping() const override { return 60.0f; }   // solid-state power amp
    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    Biquad hpIn, loCut, midCut, hiBoost, bass, loMid, hiMid, treble, preLp, growlHp, growlLp, outHp, outLp;
    Compressor sag;
    Smoother vol, boostIn, boostOut, master, loCutDb, midCutDb, hiBoostDb, bassDb, loMidDb, hiMidDb, trebDb;
};

} // namespace amp
