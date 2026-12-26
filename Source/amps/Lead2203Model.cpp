#include "Lead2203Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> Lead2203Model::params() const
{
    return {
        ParamSpec::knob ("presence", "PRESENCE", 5.0f),
        ParamSpec::knob ("bass",     "BASS",     5.0f),
        ParamSpec::knob ("middle",   "MIDDLE",   6.0f),
        ParamSpec::knob ("treble",   "TREBLE",   6.0f),
        ParamSpec::knob ("master",   "MASTER",   5.0f),
        ParamSpec::knob ("preamp",   "PRE-AMP",  6.0f),
        ParamSpec::choice ("input",  "INPUT", { "HIGH", "LOW" }, 0),
    };
}

PanelTheme Lead2203Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff2a2a2c; t.tolexBottom = 0xff0e0e0f;  // black levant
    t.faceTop  = 0xffe9cf86; t.faceBottom  = 0xffbf9845;  // brushed gold
    t.faceInk  = 0xff17130c;
    t.plateInk = 0xfff2f0ea;
    t.knobCap  = 0xffd8b864;                              // gold caps
    t.piping   = 0x80e8e4d8;
    t.numberedScale = 1;
    return t;
}

void Lead2203Model::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    tight.prepare (sampleRate, 150, 6.0);   // bass into the preamp -6.0 dB below about 150 Hz, given back at the output
    nr.prepare (sampleRate);
    pa.prepare (sampleRate); pa.configure ({ -0.55f, 0.02f, 0.6f, PowerTube::EL34 });
    spk.prepare (sampleRate);
    gs1.prepare (sampleRate); gs2.prepare (sampleRate);
    for (auto* g : { &cs1 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 30,   0.0);
    v1Shelf.setup   (T::LowShelf,  fs, 90,   0.0, -6.0);  // 2.7k / 0.68uF cathode
    c1.setup        (T::HighPass,  fs, 20,   0.0);
    bright.setup    (T::HighShelf, fs, 2000, 0.0, 0.0);   // 470pF across PRE-AMP pot
    v2Shelf.setup   (T::LowShelf,  fs, 300,  0.0, -9.0);  // 820R / 0.68uF: the famous tight low end
    c2.setup        (T::HighPass,  fs, 35,   0.0);
    c3hp.setup      (T::HighPass,  fs, 25,   0.0);
    miller.setup    (T::LowPass,   fs, 6800, 0.0);
    c4.setup        (T::HighPass,  fs, 30,   0.0);
    presence.setup  (T::HighShelf, fs, 3500, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 100,  1.0, 2.0);

    for (auto* s : { &inGain, &preGain, &master, &brightDb, &presDb }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStack2203);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-14.0f, 14.0f, 2.5f, 0.012f, 0.22f);

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Lead2203Model::reset()
{
    pa.reset(); spk.reset();
    gs1.reset(); gs2.reset();
    for (auto* g : { &cs1 }) g->reset();
    for (auto* b : { &hpIn, &v1Shelf, &c1, &bright, &v2Shelf, &c2, &c3hp, &miller, &c4, &presence, &resonance })
        b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &inGain, &preGain, &master, &brightDb, &presDb }) s->advance (1 << 30);
    stack.snap();
    bright.setGainDb (brightDb.get());
    presence.setGainDb (presDb.get());
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
    tight.reset();
}

void Lead2203Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Lead2203Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // 20 dB more drive than before, so the gain at each number is near the real amp's. It goes in
    // after V1a, at the PRE-AMP pot: in front of V1a it made the first stage clip, so the amp never
    // cleaned up with the pot turned down (a real 2203 does: NAM captures at PRE-AMP 2 to 10).
    boost.setTarget (dbToGain (20.0f));
    const float k = p[PreAmp] / 10.0f;
    inGain.setTarget (std::lround (p[Input]) == 1 ? dbToGain (-6.0f) : 1.0f);
    preGain.setTarget (dbToGain (-30.0f + 52.0f * k));      // audio-taper PRE-AMP
    brightDb.setTarget ((1.0f - k) * 6.0f + 1.5f);           // bright cap fades as gain goes up
    master.setTarget (std::pow (p[Master] / 10.0f, 2.0f));
    presDb.setTarget ((p[Presence] - 5.0f) * 1.7f);
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
}

void Lead2203Model::process (float* s, int numSamples) noexcept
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
            float x = tight.in (nr.process (hpIn.process (s[i]))) * inGain.next();
            x = gs1.process (v1Shelf.process (x) * 2.8184f);      // V1a
            x = c1.process (x);
            x = bright.process (x) * preGain.next() * boost.next(); // PRE-AMP pot (the extra drive comes after V1a)
            x = hNow * gs2.process ((v2Shelf.process (x) * 1.9953f) / hNow);      // V1b
            x = c2.process (x);
            x = hNow * cs1.process ((x * 3.1623f) / hNow);                   // V2a cold clipper
            x = c3hp.process (x);
            x = miller.process (x);
            x = std::tanh (x * 1.1f) / 1.1f;                       // cathode follower
            x = stack.process (x) * 3.0f * master.next();
            x = c4.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.3f);
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = tight.out (x * 0.542f);   // +0.7 dB: makes up for the preamp bias shift (grid conduction)
        }
    }
}

} // namespace amp
