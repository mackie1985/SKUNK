#include "Dual100Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Post-gain stack in the American high-gain style: 250k treble, 250k bass, 25k mid, 47k slope,
// 500p / 22n / 22n (wide treble range, deep mid notch near noon).
static constexpr ToneStackParts kStackDual { 250e3, 250e3, 25e3, 47e3, 500e-12, 22e-9, 22e-9 };

std::vector<ParamSpec> Dual100Model::params() const
{
    return {
        ParamSpec::knob ("gain",     "GAIN",     6.5f),
        ParamSpec::knob ("treble",   "TREBLE",   6.0f),
        ParamSpec::knob ("mid",      "MID",      4.0f),
        ParamSpec::knob ("bass",     "BASS",     6.0f),
        ParamSpec::knob ("presence", "PRESENCE", 5.0f),
        ParamSpec::knob ("master",   "MASTER",   5.0f),
        ParamSpec::choice ("mode",   "MODE",     { "VINTAGE", "MODERN" }, 1),
        ParamSpec::choice ("rect",   "RECTIFIER", { "DIODE", "TUBE" }, 0),
    };
}

PanelTheme Dual100Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1c1c1e; t.tolexBottom = 0xff070708;  // black tolex
    t.faceTop  = 0xff2a2b2e; t.faceBottom  = 0xff121214;  // black control panel
    t.faceInk  = 0xffe9eaec;                              // white print
    t.plateInk = 0xff141416;                              // black logo on the diamond plate
    t.knobCap  = 0xffd8dbdf;                              // black knurled knobs, chrome caps
    t.piping   = 0x70c0c4ca;
    t.knob     = KnobStyle::GoldCap;
    t.diamondPlate = true;                                // chrome diamond-plate front
    return t;
}

void Dual100Model::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    nr.prepare (sampleRate);
    pa.prepare (sampleRate); pa.configure ({ -0.6f, 0.02f, 0.6f, PowerTube::SixL6 });
    spk.prepare (sampleRate);
    // Stage curves, gains and filters fitted to NAM captures of a real Dual Rectifier (Rev G, red
    // channel, GAIN 2 to MAX): its stages clip gradually, so it keeps getting louder and brighter
    // well past the point where it starts to distort, and the GAIN pot also brings in the low end.
    for (auto* g : { &gs1, &gs2, &gs3 }) g->configure (5.79f, 1.0f, 292, 50);
    cs1.configure (1.484f, 0.326f, 20, 20);
    for (auto* g : { &gs1, &gs2, &gs3 }) g->prepare (sampleRate);
    for (auto* g : { &cs1 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 12.25,   0.0);
    c1.setup        (T::HighPass,  fs, 25.2,   0.0);
    bright.setup    (T::HighShelf, fs, 1500, 0.0, 0.0);
    v2Shelf.setup   (T::LowShelf,  fs, 592,  0.0, -6.15);
    c2.setup        (T::HighPass,  fs, 25,   0.0);
    c3.setup        (T::HighPass,  fs, 6.95,   0.0);
    lp3.setup       (T::LowPass,   fs, 11460, 0.0);
    c4.setup        (T::HighPass,  fs, 40,   0.0);
    lp4.setup       (T::LowPass,   fs, 2837, 0.0);
    c5.setup        (T::HighPass,  fs, 25,   0.0);
    scoop.setup     (T::Peaking,   fs, 650,  0.8, 0.0);
    presence.setup  (T::HighShelf, fs, 3000, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 85,   1.1, 3.0);
    fizz.setup      (T::Peaking,   fs, 5200, 1.5, 0.0);
    gainLow.setup   (T::LowShelf,  fs, 322,  0.0, 0.0);   // the GAIN pot: less low end when turned down

    for (auto* s : { &preGain, &s4Wet, &master, &brightDb, &presDb, &scoopDb, &resDb, &outTrim }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStackDual);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sagMode = -1;

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Dual100Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gs2, &gs3 }) g->reset();
    for (auto* g : { &cs1 }) g->reset();
    for (auto* b : { &gainLow, &hpIn, &c1, &bright, &v2Shelf, &c2, &c3, &lp3, &c4, &lp4, &c5, &scoop, &presence, &resonance, &fizz }) b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &preGain, &s4Wet, &master, &brightDb, &presDb, &scoopDb, &resDb, &outTrim }) s->advance (1 << 30);
    stack.snap();
    bright.setGainDb (brightDb.get());
    presence.setGainDb (presDb.get());
    scoop.setGainDb (scoopDb.get());
    resonance.setGainDb (resDb.get());
    fizz.setGainDb (s4Wet.get() * 8.0);
    gainLow.setGainDb (-18.3f * (1.0f - p[Gain] / 10.0f));
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
}

void Dual100Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Dual100Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // Extra drive after V1a, at the GAIN pot (fitted to the Rectifier captures): the gain at each
    // number is near the real amp's and it still cleans up with GAIN turned down.
    boost.setTarget (dbToGain (27.33f));
    const bool modern = (int) std::lround (p[Mode]) == Modern;
    const bool tubeRect = (int) std::lround (p[Rectifier]) == 1;
    const float k = p[Gain] / 10.0f;
    preGain.setTarget (dbToGain (modern ? -39.68f + (69.87f - 33.97f * k) * k : -21.24f + (43.12f - 10.31f * k) * k));
    s4Wet.setTarget (modern ? 1.0f : 0.0f);            // modern: the extra gain stage
    brightDb.setTarget (-6.0f);
    scoopDb.setTarget (modern ? 1.83f : 6.0f);   // fitted: the real amp is not scooped here
    resDb.setTarget (modern ? 4.31f : 7.07f);
    // level-matched to the other amps at default settings (measured); the tube rectifier's
    // sag compressor would otherwise make it louder, not softer
    outTrim.setTarget ((modern ? 5.04f : 5.57f) * (tubeRect ? 0.66f : 1.0f));
    master.setTarget (std::pow (p[Master] / 10.0f, 2.0f));
    presDb.setTarget ((p[Presence] - 5.0f) * 1.8f);
    stack.setKnobs (p[Treble], p[Mid], p[Bass]);

    const int sm = tubeRect ? 1 : 0;
    if (sm != sagMode)
    {
        sagMode = sm;
        if (tubeRect) sag.set (-17.0f, 10.0f, 3.2f, 0.018f, 0.32f); // 5U4 tube rectifier: sag and bloom
        else          sag.set (-12.0f, 14.0f, 2.0f, 0.010f, 0.18f); // silicon: stiff and immediate
    }
}

void Dual100Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        bright.setGainDb (brightDb.advance (n));
        presence.setGainDb (presDb.advance (n));
        scoop.setGainDb (scoopDb.advance (n));
        resonance.setGainDb (resDb.advance (n));
        fizz.setGainDb (s4Wet.get() * 8.0);
        gainLow.setGainDb (-18.3f * (1.0f - p[Gain] / 10.0f));
        stack.update (n);
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = nr.process (hpIn.process (s[i]));
            x = gs1.process (x * 4.13f);                                 // V1a, +12 dB
            x = c1.process (x);
            x = gainLow.process (bright.process (x)) * preGain.next() * boost.next();   // GAIN pot
            x = hNow * gs2.process ((v2Shelf.process (x) * 2.40f) / hNow);             // V1b, +8 dB
            x = c2.process (x);

            float y = hNow * cs1.process ((x * 3.672f) / hNow);                     // V2a cold clipper, +12 dB
            x = lp3.process (c3.process (y));

            const float w4 = s4Wet.next();                        // V2b (modern)
            float z = hNow * gs3.process ((x * 3.882f) / hNow);                         // +10 dB
            z = lp4.process (c4.process (z));
            x = z * w4 + x * (1.0f - w4);

            x = std::tanh (x * 1.004f) / 1.004f;                  // cathode follower
            x = stack.process (x) * 0.5f * master.next();
            x = scoop.process (c5.process (x));
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.25f);                           // 4 x 6L6
            x = presence.process (x);
            x = resonance.process (x);
            x = fizz.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = x * 0.533f * outTrim.next();   // +0.55 dB: makes up for the preamp bias shift
        }
    }
}

} // namespace amp
