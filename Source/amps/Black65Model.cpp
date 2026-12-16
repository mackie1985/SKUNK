#include "Black65Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

// AB763 Deluxe Reverb stack: 250k treble, 250k bass, 6.8k fixed mid,
// 100k slope, 250p / 100n / 47n. The mid "pot" is a fixed resistor, so m = 1.
static constexpr ToneStackParts kStackAB763 { 250e3, 250e3, 6.8e3, 100e3, 250e-12, 100e-9, 47e-9 };

std::vector<ParamSpec> Black65Model::params() const
{
    return {
        ParamSpec::knob ("volume",    "VOLUME",    4.0f),
        ParamSpec::knob ("treble",    "TREBLE",    6.0f),
        ParamSpec::knob ("bass",      "BASS",      4.0f),
        ParamSpec::knob ("reverb",    "REVERB",    3.0f),
        ParamSpec::knob ("speed",     "SPEED",     5.0f),
        ParamSpec::knob ("intensity", "INTENSITY", 0.0f),
    };
}

PanelTheme Black65Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1f1f21; t.tolexBottom = 0xff0b0b0c;  // black tolex
    t.faceTop  = 0xff262628; t.faceBottom  = 0xff121213;  // black control panel
    t.faceInk  = 0xfff2f0ea;                              // white lettering
    t.plateInk = 0xfff2f0ea;
    t.knobCap  = 0xffd0d3d8;                              // chrome caps
    t.piping   = 0x60e8e8e8;
    t.knob     = KnobStyle::Skirted;
    t.chromeTrim = true;
    t.labelsBelow = true;
    return t;
}

void Black65Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.55f, 0.03f, 1.0f, PowerTube::SixV6 });
    spk.prepare (sampleRate);
    for (auto* g : { &gs1, &gs2 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup   (T::HighPass, fs, 20,    0.0);
    c1.setup     (T::HighPass, fs, 15,    0.0);
    c2.setup     (T::HighPass, fs, 20,    0.0);
    miller.setup (T::LowPass,  fs, 11000, 0.0);
    c3.setup     (T::HighPass, fs, 30,    0.0);
    nfb.setup    (T::HighShelf, fs, 4000, 0.0, 1.5); // negative feedback keeps the top open

    for (auto* s : { &vol, &revMix }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStackAB763);
    spring.prepare (fs);
    trem.prepare (fs);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-18.0f, 14.0f, 2.5f, 0.015f, 0.30f); // tube rectifier: soft, deep sag

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Black65Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gs2 }) g->reset();
    for (auto* b : { &hpIn, &c1, &c2, &miller, &c3, &nfb }) b->reset();
    stack.reset();
    spring.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &vol, &revMix }) s->advance (1 << 30);
    stack.snap();
}

void Black65Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Black65Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    vol.setTarget (std::pow (p[Volume] / 10.0f, 2.0f));      // audio-taper VOLUME
    revMix.setTarget (std::pow (p[Reverb] / 10.0f, 1.5f) * 1.6f);
    trem.set (p[Speed], p[Intensity]);
    stack.setKnobs (p[Treble], 10.0f, p[Bass]);                // fixed mid resistor
}

void Black65Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        stack.update (n);
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = hpIn.process (s[i]);
            x = gs1.process (x * 1.6f);                        // V1: clean with most guitars
            x = c1.process (x);
            x = stack.process (x) * 3.2f * vol.next();  // stack before VOLUME (Fender layout)
            x = hNow * gs2.process ((x * 3.2f) / hNow);                        // V2: breaks up when VOLUME is high
            x = c2.process (x);
            x = miller.process (x);

            const float wet = spring.process (x);       // reverb send / return
            x += wet * revMix.next();

            x *= trem.gain();                           // tremolo
            x = c3.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.5f);                  // two 6V6s
            x = nfb.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = x * 0.42f;
        }
    }
}

} // namespace amp
