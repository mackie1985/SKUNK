#include "Citrus50Model.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Dirty channel stack after the gain stages: 250k treble, 1M bass, 25k mid, 39k slope,
// 470p / 22n / 22n: lots of low end on tap, and a MIDDLE that really pushes.
static constexpr ToneStackParts kStackCitrus { 250e3, 1e6, 25e3, 39e3, 470e-12, 22e-9, 22e-9 };

std::vector<ParamSpec> Citrus50Model::params() const
{
    return {
        ParamSpec::knob ("reverb",  "REVERB",  2.0f),
        ParamSpec::knob ("volume",  "VOLUME",  5.0f),
        ParamSpec::knob ("treble",  "TREBLE",  5.0f),
        ParamSpec::knob ("middle",  "MIDDLE",  6.0f),
        ParamSpec::knob ("bass",    "BASS",    5.5f),
        ParamSpec::knob ("gain",    "GAIN",    6.5f),
        ParamSpec::knob ("ctreble", "TREBLE",  5.5f),
        ParamSpec::knob ("cbass",   "BASS",    5.0f),
        ParamSpec::knob ("cvol",    "VOLUME",  5.0f),
        ParamSpec::choice ("ch",    "CHANNEL", { "CLEAN", "DIRTY" }, 1),
    };
}

PanelTheme Citrus50Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xffee7a22; t.tolexBottom = 0xffc4580c;  // orange tolex
    t.faceTop  = 0xfff2f0ea; t.faceBottom  = 0xffdedbd2;  // white face
    t.faceInk  = 0xff16130f;                              // black print
    t.plateInk = 0xfff7efe2;                              // light logo on the orange
    t.knobCap  = 0xff151515;
    t.piping   = 0x90fff3e0;
    t.knob     = KnobStyle::SmoothBlack;                  // black knobs with a white line
    t.groupStyle = GroupStyle::Outline;
    // the controls sit in orange printed sections on the white face
    t.groups = { { 0, 0, "REVERB", 0xffe8731e, 0xff111111 }, { 1, 5, "DIRTY", 0xffe8731e, 0xff111111 },
                 { 6, 8, "CLEAN", 0xffe8731e, 0xff111111 } };
    return t;
}

void Citrus50Model::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    tight.prepare (sampleRate, 150, 10.0);   // bass into the preamp -10.0 dB below about 150 Hz, given back at the output
    nr.prepare (sampleRate);
    fs = sampleRate;
    pa.prepare (fs); pa.configure ({ -0.55f, 0.025f, 0.7f, PowerTube::EL34 });
    spk.prepare (fs);
    for (auto* g : { &gs1, &gsClean }) g->prepare (fs);
    for (auto* g : { &gs2, &gs3, &gs4 }) g->prepare (fs);
    using T = Biquad::Type;
    hpIn.setup        (T::HighPass,  fs, 25,   0.0);
    c1.setup          (T::HighPass,  fs, 18,   0.0);
    cleanBass.setup   (T::LowShelf,  fs, 150,  0.0, 0.0);
    cleanTreble.setup (T::HighShelf, fs, 2500, 0.0, 0.0);
    cleanLp.setup     (T::LowPass,   fs, 9000, 0.0);
    d1.setup          (T::HighPass,  fs, 30,   0.0);
    d1Low.setup       (T::LowShelf,  fs, 200,  0.0, -3.0);
    d2.setup          (T::HighPass,  fs, 45,   0.0);
    d2Lp.setup        (T::LowPass,   fs, 7500, 0.0);
    d3.setup          (T::HighPass,  fs, 40,   0.0);
    d3Lp.setup        (T::LowPass,   fs, 6000, 0.0);
    d4.setup          (T::HighPass,  fs, 35,   0.0);
    d4Lp.setup        (T::LowPass,   fs, 5200, 0.0);   // the dark, smooth top of the dirty channel
    thick.setup       (T::Peaking,   fs, 1100, 0.7, 2.5);  // the upper-mid push
    c5.setup          (T::HighPass,  fs, 25,   0.0);
    presence.setup    (T::HighShelf, fs, 3500, 0.0, 0.5);
    resonance.setup   (T::Peaking,   fs, 90,   1.0, 2.5);

    for (auto* s : { &cleanVol, &gain, &vol, &dirtyWet, &revMix, &outTrim }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStackCitrus);
    spring.prepare (fs);
    sag.prepare (fs);
    sag.set (-14.0f, 14.0f, 2.5f, 0.012f, 0.22f);
    supply.prepare (fs, 1.0f, 80.0f);

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Citrus50Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gsClean }) g->reset();
    for (auto* g : { &gs2, &gs3, &gs4 }) g->reset();
    for (auto* b : { &hpIn, &c1, &cleanBass, &cleanTreble, &cleanLp, &d1, &d1Low, &d2, &d2Lp, &d3, &d3Lp, &d4, &d4Lp, &thick, &c5, &presence, &resonance }) b->reset();
    stack.reset();
    spring.reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &cleanVol, &gain, &vol, &dirtyWet, &revMix, &outTrim }) s->advance (1 << 30);
    stack.snap();
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
    tight.reset();
}

void Citrus50Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Citrus50Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // 25 dB more drive than before (clean channel: as before), after the first stage, so the gain at each number is near
    // the real amp's (measured against a real 6505 for Block 120, the others moved the same way).
    boost.setTarget (std::lround (p[Channel]) == 1 ? dbToGain (25.0f) : 1.0f);
    const bool dirtyCh = (int) std::lround (p[Channel]) == Dirty;
    cleanVol.setTarget (std::pow (p[CleanVol] / 10.0f, 2.0f));
    cleanBass.setGainDb ((p[CleanBass] - 5.0f) * 2.4f);
    cleanTreble.setGainDb ((p[CleanTreble] - 5.0f) * 2.4f);
    gain.setTarget (dbToGain (-30.0f + 46.0f * p[Gain] / 10.0f));
    vol.setTarget (std::pow (p[Volume] / 10.0f, 2.0f));
    dirtyWet.setTarget (dirtyCh ? 1.0f : 0.0f);
    revMix.setTarget (std::pow (p[Reverb] / 10.0f, 1.5f) * 1.4f);
    outTrim.setTarget (dirtyCh ? 0.68f : 1.0f);   // level-matched to the other amps at default settings (measured)
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
}

void Citrus50Model::process (float* s, int numSamples) noexcept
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
            float in = tight.in (nr.process (hpIn.process (s[i])));
            in = gs1.process (in * 2.8f);                            // shared input stage
            in = c1.process (in);

            // clean channel
            float cl = cleanTreble.process (cleanBass.process (in)) * cleanVol.next();
            cl = hNow * gsClean.process ((cl * 2.5f) / hNow);
            cl = cleanLp.process (cl) * 1.3f;

            // dirty channel: four stages
            float d = d1Low.process (d1.process (in)) * gain.next() * boost.next();   // extra drive after the input stage
            d = hNow * gs2.process ((d * 3.5f) / hNow);
            d = d2Lp.process (d2.process (d));
            d = hNow * gs3.process ((d * 3.2f) / hNow);
            d = d3Lp.process (d3.process (d));
            d = hNow * gs4.process ((d * 2.8f) / hNow);
            d = d4Lp.process (d4.process (d));
            d = std::tanh (d * 1.1f) / 1.1f;                         // cathode follower
            d = thick.process (stack.process (d) * 3.0f) * vol.next();

            const float w = dirtyWet.next();
            float x = d * w + cl * (1.0f - w);
            x += spring.process (x) * revMix.next();
            x = c5.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.6f);                               // two EL34s
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);
            s[i] = tight.out (x * 0.5f * outTrim.next());
        }
    }
}

} // namespace amp
