#include "Brown100Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> Brown100Model::params() const
{
    return {
        ParamSpec::knob ("gain",     "GAIN",     6.0f),
        ParamSpec::toggleSwitch ("sat",   "SAT",   false).inKnobRow(),
        ParamSpec::toggleSwitch ("tight", "TIGHT", false).inKnobRow(),
        ParamSpec::knob ("bass",     "BASS",     5.0f),
        ParamSpec::knob ("middle",   "MIDDLE",   6.0f),
        ParamSpec::knob ("treble",   "TREBLE",   6.0f),
        ParamSpec::knob ("master",   "MASTER",   5.0f),
        ParamSpec::knob ("presence", "PRESENCE", 5.0f),
        ParamSpec::knob ("density",  "DENSITY",  5.0f),
        ParamSpec::choice ("mode",   "MODE", { "CLASSIC", "HOT" }, 0),
    };
}

PanelTheme Brown100Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff262628; t.tolexBottom = 0xff0c0c0d;  // black tolex
    t.faceTop  = 0xff3a3a3d; t.faceBottom  = 0xff1e1e20;  // black anodised panel
    t.faceInk  = 0xffe9e4d6;                              // cream print
    t.plateInk = 0xffe9e4d6;
    t.knobCap  = 0xffc9cbce;                              // silver caps
    t.piping   = 0x60e9e4d6;
    t.chromeTrim = true;
    t.numberedScale = 1;
    return t;
}

void Brown100Model::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    tight.prepare (sampleRate, 194, 6.9);    // bass into the preamp -6.9 dB below about 190 Hz, given back at the output
    nr.prepare (sampleRate);
    pa.prepare (sampleRate); pa.configure ({ -0.55f, 0.02f, 0.65f, PowerTube::EL34 });
    spk.prepare (sampleRate);
    // Stage curves and filters fitted to NAM captures of a real BE-100 (HBE channel at 14:00, with
    // and without SAT, 14.2 dBu): the stages clip gradually, so harder picking still gets louder and
    // brighter, and much less bass reaches the clipping stages than before.
    gs1.configure (1.501f, 1.0f,   80, 50);
    gs2.configure (3.698f, 1.0f,  285, 50);
    cs1.configure (3.094f, 0.291f, 20, 20);
    gs1.prepare (sampleRate); gs2.prepare (sampleRate);
    cs1.prepare (sampleRate); gs3.prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup       (T::HighPass,  fs, 12.5,   0.0);
    tightShelf.setup (T::LowShelf,  fs, 180,  0.0, 0.0);  // TIGHT: a smaller coupling cap into V1
    v1Shelf.setup    (T::LowShelf,  fs, 99,   0.0, -21.8); // V1a cathode
    c1.setup         (T::HighPass,  fs, 20,   0.0);
    bright.setup     (T::HighShelf, fs, 1800, 0.0, 0.0);   // bright cap across GAIN
    v2Shelf.setup    (T::LowShelf,  fs, 378,  0.0, -13.4);  // 820R / small bypass cap: tight low end
    c2.setup         (T::HighPass,  fs, 35,   0.0);
    c3hp.setup       (T::HighPass,  fs, 10,   0.0);
    hotHp.setup      (T::HighPass,  fs, 60,   0.0);        // the extra stage's coupling cap
    hotLp.setup      (T::LowPass,   fs, 7500, 0.0);
    satMid.setup     (T::Peaking,   fs, 750,  0.7, 0.0);   // SAT: a little more mid push
    miller.setup     (T::LowPass,   fs, 6426, 0.0);
    c4.setup         (T::HighPass,  fs, 30,   0.0);
    presence.setup   (T::HighShelf, fs, 3500, 0.0, 0.0);
    density.setup    (T::Peaking,   fs, 95,   0.9, 0.0);   // DENSITY: low-end resonance in the feedback loop

    for (auto* s : { &preGain, &master, &brightDb, &presDb, &densDb, &tightDb, &hotMix, &satAmt, &satMidDb }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStack2203);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-14.0f, 14.0f, 2.5f, 0.012f, 0.22f);

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Brown100Model::reset()
{
    pa.reset(); spk.reset();
    gs1.reset(); gs2.reset();
    cs1.reset(); gs3.reset();
    for (auto* b : { &hpIn, &tightShelf, &v1Shelf, &c1, &bright, &v2Shelf, &c2, &c3hp, &hotHp, &hotLp, &satMid, &miller, &c4, &presence, &density })
        b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &preGain, &master, &brightDb, &presDb, &densDb, &tightDb, &hotMix, &satAmt, &satMidDb }) s->advance (1 << 30);
    stack.snap();
    bright.setGainDb (brightDb.get());
    presence.setGainDb (presDb.get());
    density.setGainDb (densDb.get());
    tightShelf.setGainDb (tightDb.get());
    satMid.setGainDb (satMidDb.get());
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
    tight.reset();
}

void Brown100Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Brown100Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // Extra drive after V1a, at the GAIN pot: with it the gain at each number is near a real
    // BE-100's (NAM captures, 14.2 dBu), and the amp still cleans up with GAIN turned down.
    boost.setTarget (dbToGain (15.6f));
    const float k = p[Gain] / 10.0f;
    const bool sat = std::lround (p[Sat]) == 1, tight = std::lround (p[Tight]) == 1, hot = std::lround (p[Mode]) == 1;
    preGain.setTarget (dbToGain (-20.0f + 50.0f * k));       // audio-taper GAIN
    brightDb.setTarget ((1.0f - k) * 6.0f + 1.0f);           // bright cap fades as gain goes up
    master.setTarget (std::pow (p[Master] / 10.0f, 2.0f));
    presDb.setTarget ((p[Presence] - 5.0f) * 1.7f);
    densDb.setTarget (-14.0f + p[Density] * 0.9f);           // -14 .. -5 dB around 95 Hz (the real amp is lean here)
    tightDb.setTarget (tight ? -10.0f : 0.0f);
    hotMix.setTarget (hot ? 1.0f : 0.0f);
    satAmt.setTarget (sat ? 1.0f : 0.0f);
    satMidDb.setTarget (sat ? 2.0f : 0.0f);
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
}

void Brown100Model::process (float* s, int numSamples) noexcept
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
        density.setGainDb (densDb.advance (n));
        tightShelf.setGainDb (tightDb.advance (n));
        satMid.setGainDb (satMidDb.advance (n));
        stack.update (n);

        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = tightShelf.process (tight.in (nr.process (hpIn.process (s[i]))));
            x = gs1.process (v1Shelf.process (x) * 2.158f);       // V1a
            x = c1.process (x);
            x = bright.process (x) * preGain.next() * boost.next();                // GAIN pot
            x = hNow * gs2.process ((v2Shelf.process (x) * 2.741f) / hNow);   // V1b
            x = c2.process (x);
            const float drive = 7.468f * (1.0f + 0.78f * satAmt.next());     // SAT: about +5 dB into V2a
            x = hNow * cs1.process ((satMid.process (x) * drive) / hNow);      // V2a cold clipper
            x = c3hp.process (x);
            const float hm = hotMix.next();
            const float extra = hotLp.process (hNow * gs3.process ((hotHp.process (x) * 3.1623f) / hNow)) * 0.7f;   // HOT: one more stage
            x += hm * (extra - x);
            x = miller.process (x);
            x = std::tanh (x * 3.0f) / 3.0f;                        // cathode follower
            x = stack.process (x) * 2.687f * master.next();
            x = c4.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.3f);
            x = presence.process (x);
            x = density.process (x);
            x = spk.process (x);                                    // the speaker, pushed
            s[i] = tight.out (x * 2.013f);   // level-matched to before at default settings (measured)
        }
    }
}

} // namespace amp
