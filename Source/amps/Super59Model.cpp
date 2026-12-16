#include "Super59Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> Super59Model::params() const
{
    return {
        ParamSpec::knob ("presence", "PRESENCE",   5.0f),
        ParamSpec::knob ("bass",     "BASS",       5.0f),
        ParamSpec::knob ("middle",   "MIDDLE",     7.0f),
        ParamSpec::knob ("treble",   "TREBLE",     6.0f),
        ParamSpec::knob ("vol1",     "VOLUME I",   6.0f),
        ParamSpec::knob ("vol2",     "VOLUME II",  7.0f),
        ParamSpec::choice ("ch",     "INPUT", { "NORMAL", "HIGH TREBLE", "JUMPED" }, 2),
    };
}

PanelTheme Super59Model::theme() const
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

void Super59Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.5f, 0.02f, 0.8f, PowerTube::EL34 });
    spk.prepare (sampleRate);
    for (auto* g : { &gs1, &gs2, &gs3 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 20,   0.0);
    nShelf.setup    (T::LowShelf,  fs, 120,  0.0, 1.5);   // Normal: 250uF bypass, full lows
    nC.setup        (T::HighPass,  fs, 12,   0.0);
    nDark.setup     (T::LowPass,   fs, 5200, 0.0);        // Normal channel is darker
    bShelf.setup    (T::LowShelf,  fs, 90,   0.0, -6.0);  // High Treble: 0.68uF bypass
    bC.setup        (T::HighPass,  fs, 15,   0.0);
    bCap.setup      (T::HighShelf, fs, 1200, 0.0, 0.0);   // 5000pF bright cap on VOLUME II
    c2.setup        (T::HighPass,  fs, 25,   0.0);
    miller.setup    (T::LowPass,   fs, 8000, 0.0);
    c3.setup        (T::HighPass,  fs, 30,   0.0);
    presence.setup  (T::HighShelf, fs, 3200, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 90,   1.0, 3.0);

    for (auto* s : { &volN, &volB, &capDb, &presDb }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStack1959);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-16.0f, 14.0f, 2.5f, 0.012f, 0.25f); // no master: power section works harder

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Super59Model::reset()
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

void Super59Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Super59Model::updateTargets()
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
    capDb.setTarget ((1.0f - p[VolBright] / 10.0f) * 12.0f); // bright cap: strongest at low volume
    presDb.setTarget ((p[Presence] - 5.0f) * 1.7f);
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
}

void Super59Model::process (float* s, int numSamples) noexcept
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

            float nrm = gs1.process (nShelf.process (in) * 2.5119f);   // V1a, +8 dB
            nrm = nDark.process (nC.process (nrm));
            float brt = gs2.process (bShelf.process (in) * 2.5119f);   // V1b, +8 dB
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
            s[i] = x * 0.346f;   // +1.2 dB: makes up for the preamp bias shift and the speaker compression
        }
    }
}

} // namespace amp
