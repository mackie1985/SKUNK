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
    for (auto* g : { &gs1, &gs2, &gs3 }) g->prepare (sampleRate);
    for (auto* g : { &cs1 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 30,   0.0);
    c1.setup        (T::HighPass,  fs, 18,   0.0);
    bright.setup    (T::HighShelf, fs, 1500, 0.0, 0.0);
    v2Shelf.setup   (T::LowShelf,  fs, 220,  0.0, -4.0);
    c2.setup        (T::HighPass,  fs, 25,   0.0);
    c3.setup        (T::HighPass,  fs, 45,   0.0);
    lp3.setup       (T::LowPass,   fs, 8500, 0.0);
    c4.setup        (T::HighPass,  fs, 40,   0.0);
    lp4.setup       (T::LowPass,   fs, 7000, 0.0);
    c5.setup        (T::HighPass,  fs, 25,   0.0);
    scoop.setup     (T::Peaking,   fs, 650,  0.8, 0.0);
    presence.setup  (T::HighShelf, fs, 3000, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 85,   1.1, 3.0);
    fizz.setup      (T::Peaking,   fs, 5200, 1.5, 0.0);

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
    for (auto* b : { &hpIn, &c1, &bright, &v2Shelf, &c2, &c3, &lp3, &c4, &lp4, &c5, &scoop, &presence, &resonance, &fizz }) b->reset();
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
    fizz.setGainDb (s4Wet.get() * 2.5);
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
    // 25 dB more drive at the input than before, so the gain at each number is near
    // the real amp's (measured against a real 6505 for Block 120, the others moved the same way).
    boost.setTarget (dbToGain (25.0f));
    const bool modern = (int) std::lround (p[Mode]) == Modern;
    const bool tubeRect = (int) std::lround (p[Rectifier]) == 1;
    const float k = p[Gain] / 10.0f;
    preGain.setTarget (dbToGain (modern ? -34.0f + 54.0f * k : -32.0f + 46.0f * k));
    s4Wet.setTarget (modern ? 1.0f : 0.0f);            // modern: the extra gain stage
    brightDb.setTarget (modern ? 3.0f : 1.5f);
    scoopDb.setTarget (modern ? -4.5f : -1.0f);
    resDb.setTarget (modern ? 4.5f : 2.5f);
    // level-matched to the other amps at default settings (measured); the tube rectifier's
    // sag compressor would otherwise make it louder, not softer
    outTrim.setTarget ((modern ? 0.95f : 1.32f) * (tubeRect ? 0.82f : 1.0f));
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
        fizz.setGainDb (s4Wet.get() * 2.5);
        stack.update (n);
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = nr.process (hpIn.process (s[i])) * boost.next();
            x = gs1.process (x * 2.8184f);                               // V1a, +9 dB
            x = c1.process (x);
            x = bright.process (x) * preGain.next();              // GAIN pot
            x = hNow * gs2.process ((v2Shelf.process (x) * 2.5119f) / hNow);             // V1b, +8 dB
            x = c2.process (x);

            float y = hNow * cs1.process ((x * 3.9811f) / hNow);                     // V2a cold clipper, +12 dB
            x = lp3.process (c3.process (y));

            const float w4 = s4Wet.next();                        // V2b (modern)
            float z = hNow * gs3.process ((x * 3.1623f) / hNow);                         // +10 dB
            z = lp4.process (c4.process (z));
            x = z * w4 + x * (1.0f - w4);

            x = std::tanh (x * 1.1f) / 1.1f;                      // cathode follower
            x = stack.process (x) * 3.2f * master.next();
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
