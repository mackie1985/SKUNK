#include "RackMPModel.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> RackMPModel::params() const
{
    return {
        ParamSpec::knob ("od1",      "OVER DRIVE 1", 6.0f),
        ParamSpec::knob ("od2",      "OVER DRIVE 2", 7.0f),
        ParamSpec::knob ("master",   "MASTER GAIN",  5.0f),
        ParamSpec::knob ("bass",     "BASS",         6.0f),
        ParamSpec::knob ("middle",   "MID",          4.0f),
        ParamSpec::knob ("treble",   "TREBLE",       6.0f),
        ParamSpec::knob ("presence", "PRESENCE",     6.0f),
        ParamSpec::choice ("voicing", "VOICING", { "CLEAN TUBE", "DIST TUBE", "SOLID STATE" }, 1),
    };
}

PanelTheme RackMPModel::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1a1b1d; t.tolexBottom = 0xff0f1011;  // black rack panel
    t.faceTop  = 0xff141516; t.faceBottom  = 0xff0c0d0e;
    t.faceInk  = 0xffe8e9eb;
    t.plateInk = 0xffe8e9eb;
    t.knobCap  = 0xffc9ccd1;
    t.piping   = 0x60b0b4ba;
    t.knob     = KnobStyle::LedKey;                       // programmed with keys and a red LED display
    t.knobCap  = 0xff3d9fd6;                              // light blue keys
    t.rackEars = true;
    return t;
}

void RackMPModel::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    nr.prepare (sampleRate);
    fs = sampleRate;
    pa.prepare (fs); pa.configure ({ -0.6f, 0.02f, 0.4f, PowerTube::SixL6 });
    spk.prepare (fs);
    v1.prepare (fs); v2.prepare (fs);
    using T = Biquad::Type;
    hpIn.setup     (T::HighPass,  fs, 30,   0.0);
    preHp.setup    (T::HighPass,  fs, 120,  0.0);    // op-amp input stage: lows trimmed before the drive
    preLp.setup    (T::LowPass,   fs, 9000, 0.0);
    c1.setup       (T::HighPass,  fs, 60,   0.0);
    c1Lp.setup     (T::LowPass,   fs, 7000, 0.0);
    c2.setup       (T::HighPass,  fs, 50,   0.0);
    c2Lp.setup     (T::LowPass,   fs, 6000, 0.0);
    ssHp.setup     (T::HighPass,  fs, 150,  0.0);
    ssLp.setup     (T::LowPass,   fs, 4500, 0.0);    // diode clipping is filtered after the op-amp
    bass.setup     (T::LowShelf,  fs, 120,  0.0, 0.0);
    middle.setup   (T::Peaking,   fs, 650,  0.8, 0.0);
    treble.setup   (T::HighShelf, fs, 2400, 0.0, 0.0);
    c3.setup       (T::HighPass,  fs, 25,   0.0);
    presence.setup (T::HighShelf, fs, 3800, 0.0, 0.0);
    resonance.setup(T::Peaking,   fs, 95,   1.0, 2.0);

    for (auto* s : { &od1, &od2, &master, &tubeWet, &ssWet, &cleanWet, &outTrim }) s->prepare (fs, 0.02);
    sag.prepare (fs);
    sag.set (-13.0f, 14.0f, 2.5f, 0.010f, 0.18f);
    supply.prepare (fs, 0.6f, 80.0f);    // the preamp has its own supply in another box: little sag reaches it
    voicingNow = -1;

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void RackMPModel::reset()
{
    pa.reset(); spk.reset();
    v1.reset(); v2.reset();
    for (auto* b : { &hpIn, &preHp, &preLp, &c1, &c1Lp, &c2, &c2Lp, &ssHp, &ssLp, &bass, &middle, &treble, &c3, &presence, &resonance }) b->reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &od1, &od2, &master, &tubeWet, &ssWet, &cleanWet, &outTrim }) s->advance (1 << 30);
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
}

void RackMPModel::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void RackMPModel::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // 25 dB more drive at the input than before (clean channel: as before), so the gain at each number is near
    // the real amp's (measured against a real 6505 for Block 120, the others moved the same way).
    boost.setTarget (std::lround (p[Voicing]) >= 1 ? dbToGain (25.0f) : 1.0f);
    const int v = std::clamp ((int) std::lround (p[Voicing]), 0, 2);
    const float k1 = p[OD1] / 10.0f, k2 = p[OD2] / 10.0f;
    if (v == CleanTube)       { od1.setTarget (dbToGain (-20.0f + 22.0f * k1)); od2.setTarget (dbToGain (-14.0f + 12.0f * k2)); }
    else if (v == DistTube)   { od1.setTarget (dbToGain (-12.0f + 34.0f * k1)); od2.setTarget (dbToGain (-14.0f + 30.0f * k2)); }
    else                      { od1.setTarget (dbToGain (  0.0f + 34.0f * k1)); od2.setTarget (dbToGain (-12.0f + 16.0f * k2)); }
    tubeWet.setTarget (v == DistTube ? 1.0f : 0.0f);
    ssWet.setTarget (v == SolidState ? 1.0f : 0.0f);
    cleanWet.setTarget (v == CleanTube ? 1.0f : 0.0f);
    outTrim.setTarget (v == CleanTube ? 4.0f : v == SolidState ? 1.5f : 0.95f);   // level-matched (measured)
    master.setTarget (std::pow (p[Master] / 10.0f, 2.0f));
    bass.setGainDb ((p[Bass] - 5.0f) * 2.6f);
    middle.setGainDb ((p[Middle] - 5.0f) * 2.8f);      // wide range: boost the mids or scoop them
    treble.setGainDb ((p[Treble] - 5.0f) * 2.4f);
    presence.setGainDb ((p[Presence] - 5.0f) * 1.6f);
}

void RackMPModel::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    for (int i = 0; i < numSamples; ++i)
    {
        hNow = supply.headroom();
        const float in = nr.process (hpIn.process (s[i])) * boost.next();
        const float wT = tubeWet.next(), wS = ssWet.next(), wC = cleanWet.next();
        const float g1 = od1.next(), g2 = od2.next();

        // DIST TUBE / CLEAN TUBE: op-amp input -> OD 1 -> V1 -> OD 2 -> V2
        float t = preLp.process (preHp.process (in)) * 2.0f;
        t = hNow * v1.process ((t * g1 * (wT + wC)) / hNow);
        t = c1Lp.process (c1.process (t));
        t = hNow * v2.process ((t * g2 * 3.0f) / hNow);
        t = c2Lp.process (c2.process (t));

        // SOLID STATE: op-amp gain into silicon diodes, then the tubes clean
        float d = ssHp.process (in) * g1 * 4.0f;
        d = ssLp.process (diode (d));
        d *= g2;                                         // the tube stages only as clean make-up gain

        float x = t * (wT + wC) + d * wS;
        x = treble.process (middle.process (bass.process (x)));
        x = c3.process (x) * master.next();
        x = sag.process (x);
        supply.update (sag.gainReductionDb());
        x = pa.process (spk.loadIn (x) * 1.8f);
        x = presence.process (x);
        x = resonance.process (x);
        x = spk.process (x);
        s[i] = x * 0.5f * outTrim.next();
    }
}

} // namespace amp
