#pragma once
// "Rack DI" - a bass preamp / DI voiced after the SansAmp RBI (the rackmount Bass Driver DI).
// A tube-amp emulation circuit with its own speaker voicing (DRIVE sets the gain and
// overdrive, PRESENCE the upper harmonics and attack), BLEND mixing the clean DI with the
// emulation, then active BASS (80 Hz), MID (1 kHz) and TREBLE (3.2 kHz), +/-12 dB each,
// flat at 12 o'clock, and LEVEL. It goes "direct to the desk", so it picks Line Out
// (no cabinet) when selected.
#include "AmpModel.h"
#include "../dsp/Filters.h"

namespace amp {

class RackDiModel : public AmpModel
{
public:
    enum Param { DriveP, PresenceP, BlendP, BassP, MidP, TrebleP, LevelP, NumParams };

    std::string id() const override          { return "rackdi"; }
    std::string name() const override        { return "Rack DI"; }
    std::string description() const override { return "Rackmount bass preamp / DI with tube amp emulation, blend and active 3-band EQ"; }
    std::vector<ParamSpec> params() const override;
    PanelTheme theme() const override;
    int preferredCabinet() const override { return Cab::LineOut; }
    int year() const override { return 2001; }
    AmpFamily family() const override { return AmpFamily::Bass; }

    void prepare (double fs, int maxBlockSize) override;
    void reset() override;
    void setParam (int index, float value) override;
    void process (float* samples, int numSamples) noexcept override;

private:
    void updateTargets();

    double fs = 192000.0;
    float p[NumParams] {};
    bool dirty = true;

    Biquad hpIn, preMid, preHi, dcBlock, spkLow, spkDip, spkLp1, spkLp2, presence, bass, mid, treble, outLp;
    Smoother drive, blend, level, presDb, bassDb, midDb, trebDb, makeup;
};

} // namespace amp
