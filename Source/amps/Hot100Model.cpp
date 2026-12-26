#include "Hot100Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Hot-rod lead stack: 250k treble, 1M bass, 25k mid, 47k slope, 470p / 22n / 22n.
static constexpr ToneStackParts kStackSLO { 250e3, 1e6, 25e3, 47e3, 470e-12, 22e-9, 22e-9 };

std::vector<ParamSpec> Hot100Model::params() const
{
    return {
        ParamSpec::knob ("preamp",   "PREAMP",   6.0f),
        ParamSpec::knob ("bass",     "BASS",     5.0f),
        ParamSpec::knob ("middle",   "MIDDLE",   6.0f),
        ParamSpec::knob ("treble",   "TREBLE",   6.0f),
        ParamSpec::knob ("master",   "MASTER",   5.0f),
        ParamSpec::knob ("presence", "PRESENCE", 5.0f),
        ParamSpec::choice ("ch",     "CHANNEL", { "CLEAN", "CRUNCH", "OVERDRIVE" }, 2),
    };
}

PanelTheme Hot100Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff202022; t.tolexBottom = 0xff0a0a0b;  // black tolex
    t.faceTop  = 0xfff3f4f5; t.faceBottom  = 0xffdcdee1;  // pale grey control panel
    t.faceInk  = 0xff121214;
    t.plateInk = 0xfff4f5f6;
    t.knobCap  = 0xffd4d6d9;                              // light grey knobs
    t.piping   = 0x90d0d4d9;
    t.knob     = KnobStyle::NumberedGrey;
    t.meshGrille = true;
    return t;
}

void Hot100Model::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    tight.prepare (sampleRate, 150, 8.0);   // bass into the preamp -8.0 dB below about 150 Hz, given back at the output
    nr.prepare (sampleRate);
    pa.prepare (sampleRate); pa.configure ({ -0.55f, 0.02f, 0.6f, PowerTube::SixL6 });
    spk.prepare (sampleRate);
    for (auto* g : { &gs1, &gs2, &gs3 }) g->prepare (sampleRate);
    for (auto* g : { &cs1 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 35,   0.0);
    c1.setup        (T::HighPass,  fs, 20,   0.0);
    bright.setup    (T::HighShelf, fs, 1800, 0.0, 0.0);
    v2Shelf.setup   (T::LowShelf,  fs, 250,  0.0, -7.0);  // small cathode cap: tight lows
    c2.setup        (T::HighPass,  fs, 30,   0.0);
    c3.setup        (T::HighPass,  fs, 60,   0.0);
    lp3.setup       (T::LowPass,   fs, 7500, 0.0);
    c4.setup        (T::HighPass,  fs, 45,   0.0);
    lp4.setup       (T::LowPass,   fs, 6500, 0.0);
    c5.setup        (T::HighPass,  fs, 30,   0.0);
    presence.setup  (T::HighShelf, fs, 3300, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 90,   1.0, 2.0);

    for (auto* s : { &preGain, &s3Wet, &s4Wet, &chGain, &master, &brightDb, &presDb }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStackSLO);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-13.0f, 14.0f, 2.5f, 0.010f, 0.20f); // stiff, solid-state rectified supply

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Hot100Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gs2, &gs3 }) g->reset();
    for (auto* g : { &cs1 }) g->reset();
    for (auto* b : { &hpIn, &c1, &bright, &v2Shelf, &c2, &c3, &lp3, &c4, &lp4, &c5, &presence, &resonance }) b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &preGain, &s3Wet, &s4Wet, &chGain, &master, &brightDb, &presDb }) s->advance (1 << 30);
    stack.snap();
    bright.setGainDb (brightDb.get());
    presence.setGainDb (presDb.get());
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
    tight.reset();
}

void Hot100Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Hot100Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // 25 dB more drive than before (clean channel: as before), after the first stage, so the gain at each number is near
    // the real amp's (measured against a real 6505 for Block 120, the others moved the same way).
    boost.setTarget (std::lround (p[Channel]) >= 1 ? dbToGain (25.0f) : 1.0f);
    const int ch = (int) std::lround (p[Channel]);
    const float k = p[PreAmp] / 10.0f;
    // Clean: V1a/V1b only. Crunch: + cold-clipped V2a. Overdrive: + V2b as well.
    const float range = ch == Clean ? 34.0f : (ch == Crunch ? 44.0f : 52.0f);
    preGain.setTarget (dbToGain (-30.0f + range * k));
    s3Wet.setTarget (ch >= Crunch ? 1.0f : 0.0f);
    s4Wet.setTarget (ch == Overdrive ? 1.0f : 0.0f);
    chGain.setTarget (ch == Clean ? 2.5f : 1.0f);
    brightDb.setTarget (ch == Clean ? (1.0f - k) * 6.0f + 2.0f : 2.0f);
    master.setTarget (std::pow (p[Master] / 10.0f, 2.0f));
    presDb.setTarget ((p[Presence] - 5.0f) * 1.7f);
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
}

void Hot100Model::process (float* s, int numSamples) noexcept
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
        stack.update (n);
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = tight.in (nr.process (hpIn.process (s[i])));
            x = gs1.process (x * 2.8184f);                               // V1a, +9 dB
            x = c1.process (x);
            x = bright.process (x) * preGain.next() * boost.next(); // PREAMP pot (extra drive after V1a, so it still cleans up)
            x = hNow * gs2.process ((v2Shelf.process (x) * 2.2387f) / hNow);             // V1b, +7 dB
            x = c2.process (x);

            // V2a cold clipper (crunch + overdrive)
            const float w3 = s3Wet.next();
            float y = hNow * cs1.process ((x * 3.5481f) / hNow);                     // +11 dB
            y = lp3.process (c3.process (y));
            x = y * w3 + x * (1.0f - w3);

            // V2b extra stage (overdrive)
            const float w4 = s4Wet.next();
            float z = hNow * gs3.process ((x * 2.8184f) / hNow);                         // +9 dB
            z = lp4.process (c4.process (z));
            x = z * w4 + x * (1.0f - w4);

            x = std::tanh (x * 1.1f) / 1.1f;                      // cathode follower
            x = stack.process (x) * 3.0f * chGain.next() * master.next();
            x = c5.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.2f);                            // 6L6-family pair-of-pairs
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = tight.out (x * 0.542f);   // +0.7 dB: makes up for the preamp bias shift (grid conduction)
        }
    }
}

} // namespace amp
