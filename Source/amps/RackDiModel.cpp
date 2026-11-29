#include "RackDiModel.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> RackDiModel::params() const
{
    return {
        ParamSpec::knob ("drive",    "DRIVE",    4.5f),
        ParamSpec::knob ("presence", "PRESENCE", 4.5f),
        ParamSpec::knob ("blend",    "BLEND",   10.0f),
        ParamSpec::knob ("bass",     "BASS",     5.0f).centred(),
        ParamSpec::knob ("mid",      "MID",      5.0f).centred(),
        ParamSpec::knob ("treble",   "TREBLE",   5.0f).centred(),
        ParamSpec::knob ("level",    "LEVEL",    5.0f),
    };
}

PanelTheme RackDiModel::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1b1c1e; t.tolexBottom = 0xff111213;  // black rack panel
    t.faceTop  = 0xff151617; t.faceBottom  = 0xff0e0f10;  // black control area
    t.faceInk  = 0xfff0f0f0;                              // white print
    t.plateInk = 0xfff0f0f0;
    t.knobCap  = 0xffc9ccd1;
    t.piping   = 0x60b0b4ba;
    t.knob     = KnobStyle::PointerBlack;                 // black pointer knobs with a white line
    t.rackEars = true;
    return t;
}

void RackDiModel::prepare (double sampleRate, int)
{
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup     (T::HighPass,  fs, 22,    -3.0);
    preMid.setup   (T::Peaking,   fs, 700,   0.7, 4.0);    // the emulation drives the mids harder
    preHi.setup    (T::HighShelf, fs, 2500,  0.0, 0.0);    // presence: attack into the clipper
    dcBlock.setup  (T::HighPass,  fs, 15,    -3.0);
    spkLow.setup   (T::Peaking,   fs, 90,    0.9, 3.0);    // built-in speaker voicing
    spkDip.setup   (T::Peaking,   fs, 450,   0.9, -2.5);
    spkLp1.setup   (T::LowPass,   fs, 4800,  -3.0);
    spkLp2.setup   (T::LowPass,   fs, 6500,  -3.0);
    presence.setup (T::HighShelf, fs, 3000,  0.0, 0.0);
    bass.setup     (T::LowShelf,  fs, 80,    0.0, 0.0);
    mid.setup      (T::Peaking,   fs, 1000,  0.7, 0.0);
    treble.setup   (T::HighShelf, fs, 3200,  0.0, 0.0);
    outLp.setup    (T::LowPass,   fs, 16000, -3.0);

    for (auto* s : { &drive, &blend, &level, &presDb, &bassDb, &midDb, &trebDb, &makeup }) s->prepare (fs, 0.02);
    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void RackDiModel::reset()
{
    for (auto* b : { &hpIn, &preMid, &preHi, &dcBlock, &spkLow, &spkDip, &spkLp1, &spkLp2, &presence, &bass, &mid, &treble, &outLp }) b->reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &drive, &blend, &level, &presDb, &bassDb, &midDb, &trebDb, &makeup }) s->advance (1 << 30);
    preHi.setGainDb (presDb.get() * 0.6); presence.setGainDb (presDb.get());
    bass.setGainDb (bassDb.get()); mid.setGainDb (midDb.get()); treble.setGainDb (trebDb.get());
}

void RackDiModel::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void RackDiModel::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    const float k = p[DriveP] / 10.0f;
    const float driveDb = -4.0f + 40.0f * k * k * 0.7f + 12.0f * k;    // gentle at first, then real overdrive
    drive.setTarget (dbToGain (driveDb));
    makeup.setTarget (dbToGain (-0.55f * std::max (0.0f, driveDb)));   // the emulation's output stays usable
    blend.setTarget (p[BlendP] / 10.0f);
    level.setTarget (dbToGain ((p[LevelP] - 5.0f) * 4.0f));
    presDb.setTarget ((p[PresenceP] - 5.0f) * 2.4f);                   // +/-12 dB
    bassDb.setTarget ((p[BassP] - 5.0f) * 2.4f);
    midDb.setTarget ((p[MidP] - 5.0f) * 2.4f);
    trebDb.setTarget ((p[TrebleP] - 5.0f) * 2.4f);
}

void RackDiModel::process (float* s, int numSamples) noexcept
{
    updateTargets();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        const float pd = presDb.advance (n);
        preHi.setGainDb (pd * 0.6f);
        presence.setGainDb (pd);
        bass.setGainDb (bassDb.advance (n));
        mid.setGainDb (midDb.advance (n));
        treble.setGainDb (trebDb.advance (n));
        for (int i = start; i < start + n; ++i)
        {
            const float dry = hpIn.process (s[i]);

            // tube amp emulation: driven, slightly asymmetric soft clipping, then the speaker voicing
            float x = preHi.process (preMid.process (dry)) * drive.next();
            x = x + 0.12f;
            x = (x / (1.0f + std::abs (x)) * 0.6f + std::tanh (x) * 0.4f) - (0.12f / 1.12f * 0.6f + std::tanh (0.12f) * 0.4f);
            x = dcBlock.process (x) * makeup.next() * 2.2f;
            x = spkLp2.process (spkLp1.process (spkDip.process (spkLow.process (x))));
            x = presence.process (x);

            const float b = blend.next();
            float y = dry * 2.7f * (1.0f - b) + x * b;              // clean DI level-matched to the emulation
            y = treble.process (mid.process (bass.process (y)));
            s[i] = outLp.process (y) * level.next() * 1.48f;          // level-matched to the other amps (measured)
        }
    }
}

} // namespace amp
