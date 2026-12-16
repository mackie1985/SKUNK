#include "SuperBass70Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> SuperBass70Model::params() const
{
    return {
        ParamSpec::knob ("presence", "PRESENCE",   5.0f),
        ParamSpec::knob ("bass",     "BASS",       4.0f),
        ParamSpec::knob ("middle",   "MIDDLE",     7.0f),
        ParamSpec::knob ("treble",   "TREBLE",     7.0f),
        ParamSpec::knob ("vol1",     "VOLUME I",   6.0f),
        ParamSpec::knob ("vol2",     "VOLUME II",  7.0f),
        ParamSpec::choice ("ch",     "INPUT", { "I", "II", "JUMPED" }, 2),
    };
}

PanelTheme SuperBass70Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff2c2622; t.tolexBottom = 0xff120f0d;  // dark brown-black
    t.faceTop  = 0xfff6e2a2; t.faceBottom  = 0xffd8b25a;  // gold plexi
    t.faceInk  = 0xff1b140a;
    t.plateInk = 0xfff3ead2;
    t.knobCap  = 0xffe2c36f;
    t.piping   = 0xccf3ead2;                              // cream piping
    t.numberedScale = 2;
    return t;
}

void SuperBass70Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.5f, 0.02f, 0.8f, PowerTube::EL34 });
    spk.prepare (sampleRate);
    for (auto* g : { &gs1, &gs2, &gs3 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 20,   0.0);
    nShelf.setup    (T::LowShelf,  fs, 120,  0.0, 1.5);   // shared, fully bypassed V1 cathode: full lows
    nC.setup        (T::HighPass,  fs, 6,    0.0);        // 0.1 uF coupling
    nDark.setup     (T::LowPass,   fs, 4600, 0.0);        // channel I is the darker one
    bShelf.setup    (T::LowShelf,  fs, 120,  0.0, 1.5);   // channel II: same cathode, no 0.68 uF bass cut
    bC.setup        (T::HighPass,  fs, 6,    0.0);
    bCap.setup      (T::HighShelf, fs, 1200, 0.0, 0.0);   // no bright cap: stays flat
    c2.setup        (T::HighPass,  fs, 10,   0.0);        // 0.1 uF into V2 and the phase inverter
    miller.setup    (T::LowPass,   fs, 7000, 0.0);
    c3.setup        (T::HighPass,  fs, 14,   0.0);
    presence.setup  (T::HighShelf, fs, 3200, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 90,   1.0, 3.0);

    for (auto* s : { &volN, &volB, &capDb, &presDb }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStack1992);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-16.0f, 14.0f, 2.5f, 0.012f, 0.25f); // no master: power section works harder

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void SuperBass70Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gs2, &gs3 }) g->reset();
    for (auto* b : { &hpIn, &nShelf, &nC, &nDark, &bShelf, &bC, &bCap, &c2, &miller, &c3, &presence, &resonance })
        b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &volN, &volB, &capDb, &presDb }) s->advance (1 << 30);
    stack.snap();
    bCap.setGainDb (capDb.get());
    presence.setGainDb (presDb.get());
}

void SuperBass70Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void SuperBass70Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    const int ch = (int) std::lround (p[Channel]);
    // Log-taper pots. With one input used, the other channel's pot loads the
    // mixing node less, so single-channel use gets a little more level.
    const float mixN = ch == Jumped ? 0.5f : (ch == Normal ? 0.7f : 0.0f);
    const float mixB = ch == Jumped ? 0.5f : (ch == HighTreble ? 0.7f : 0.0f);
    volN.setTarget (std::pow (p[VolNormal] / 10.0f, 2.2f) * mixN);
    volB.setTarget (std::pow (p[VolBright] / 10.0f, 2.2f) * mixB);
    capDb.setTarget (0.0f);                                   // the Super Bass has no bright cap
    presDb.setTarget ((p[Presence] - 5.0f) * 1.7f);
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
}

void SuperBass70Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        bCap.setGainDb (capDb.advance (n));
        presence.setGainDb (presDb.advance (n));
        stack.update (n);

        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            const float in = hpIn.process (s[i]);

            float nrm = gs1.process (nShelf.process (in) * 2.1135f);   // V1a, +6.5 dB (shared cathode)
            nrm = nDark.process (nC.process (nrm));
            float brt = gs2.process (bShelf.process (in) * 2.1135f);   // V1b, +6.5 dB
            brt = bCap.process (bC.process (brt));

            float x = nrm * volN.next() + brt * volB.next();
            x = hNow * gs3.process ((x * 4.4668f) / hNow);                             // V2a, +13 dB
            x = c2.process (x);
            x = miller.process (x);
            x = std::tanh (x * 1.1f) / 1.1f;                    // cathode follower
            x = stack.process (x) * 3.0f;
            x = c3.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.8f);                          // no master: driven hard
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = x * 0.39f;    // close to the Super 59's level (measured), a little more headroom left
        }
    }
}

} // namespace amp
