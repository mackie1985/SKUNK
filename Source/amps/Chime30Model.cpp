#include "Chime30Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Top Boost stack: 1M treble, 1M bass, 10k fixed mid, 100k slope, 50p / 22n / 22n.
static constexpr ToneStackParts kStackTopBoost { 1e6, 1e6, 10e3, 100e3, 50e-12, 22e-9, 22e-9 };

// Cathode-biased class A EL84s without feedback: soft knee, a touch
// asymmetric (even harmonics), compresses early.

std::vector<ParamSpec> Chime30Model::params() const
{
    return {
        ParamSpec::knob ("volume", "VOLUME", 5.0f),
        ParamSpec::knob ("treble", "TREBLE", 6.0f),
        ParamSpec::knob ("bass",   "BASS",   5.0f),
        ParamSpec::knob ("cut",    "TONE CUT", 3.0f),
        ParamSpec::choice ("ch",   "CHANNEL", { "NORMAL", "TOP BOOST" }, 1),
    };
}

PanelTheme Chime30Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff222222; t.tolexBottom = 0xff0c0c0c;  // black tolex
    t.faceTop  = 0xff9e1a1c; t.faceBottom  = 0xff6a0e10;  // deep red control panel
    t.faceInk  = 0xffe6e3df;                              // silver printing
    t.plateInk = 0xfff1ede8;
    t.knobCap  = 0xff1d1d1f;                              // black chicken heads
    t.piping   = 0x90d8d4ce;
    t.knob     = KnobStyle::ChickenHead;
    t.groupStyle = GroupStyle::Outline;
    t.groups = { { 0, 2, "TOP BOOST" }, { 3, 3, "MASTER" } };
    return t;
}

void Chime30Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.2f, 0.04f, 0.9f, PowerTube::EL84 });
    spk.prepare (sampleRate);
    for (auto* g : { &gs1, &gs2, &gs3 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup  (T::HighPass, fs, 25,   0.0);
    c1.setup    (T::HighPass, fs, 20,   0.0);
    tbC.setup   (T::HighPass, fs, 40,   0.0);
    nDark.setup (T::LowPass,  fs, 5500, 0.0);   // Normal channel: no stack, darker
    c2.setup    (T::HighPass, fs, 30,   0.0);
    cut.setup   (T::LowPass,  fs, 12000, 0.0);
    c3.setup    (T::HighPass, fs, 35,   0.0);
    body.setup  (T::Peaking,  fs, 110,  1.0, 1.5);

    for (auto* s : { &vol, &tbMix, &nMix, &cutHz }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStackTopBoost);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-17.0f, 14.0f, 2.5f, 0.012f, 0.25f); // GZ34 rectifier

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Chime30Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gs2, &gs3 }) g->reset();
    for (auto* b : { &hpIn, &c1, &tbC, &nDark, &c2, &cut, &c3, &body }) b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &vol, &tbMix, &nMix, &cutHz }) s->advance (1 << 30);
    stack.snap();
    cut.setFreq (cutHz.get());
}

void Chime30Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Chime30Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    const bool tb = std::lround (p[Channel]) == TopBoost;
    tbMix.setTarget (tb ? 1.0f : 0.0f);
    nMix.setTarget (tb ? 0.0f : 1.0f);
    vol.setTarget (std::pow (p[Volume] / 10.0f, 2.0f));
    cutHz.setTarget (12000.0f * std::pow (2000.0f / 12000.0f, p[Cut] / 10.0f)); // 12 kHz .. 2 kHz
    stack.setKnobs (p[Treble], 10.0f, p[Bass]);
}

void Chime30Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        cut.setFreq (cutHz.advance (n));
        stack.update (n);
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = hpIn.process (s[i]);
            x = gs1.process (x * 1.4f);                               // V1
            x = c1.process (x);

            // Top Boost: extra ECC83 stage + cathode follower + treble/bass stack
            float t = hNow * gs2.process ((x * 1.8f) / hNow);
            t = tbC.process (t);
            t = std::tanh (t * 1.1f) / 1.1f;
            t = stack.process (t) * 3.4f;
            // Normal channel: straight to the volume, darker
            const float nr = nDark.process (x) * 1.15f;

            x = (t * tbMix.next() + nr * nMix.next()) * vol.next();
            x = hNow * gs3.process ((x * 3.5f) / hNow);                               // second stage / PI drive
            x = c2.process (x);
            x = cut.process (x);                               // CUT
            x = c3.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.8f);                               // 4 x EL84, class A, no NFB
            x = body.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = x * 0.513f;   // +1.75 dB: makes up for the preamp bias shift and the speaker compression
        }
    }
}

} // namespace amp
