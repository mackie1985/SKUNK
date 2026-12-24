#include "Block120Model.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Post-preamp stack: 250k treble, 1M bass, 25k mid, 47k slope, 470p / 22n / 22n.
static constexpr ToneStackParts kStack5150 { 250e3, 1e6, 25e3, 47e3, 470e-12, 22e-9, 22e-9 };

std::vector<ParamSpec> Block120Model::params() const
{
    return {
        ParamSpec::knob ("rpre",      "PRE GAIN",   4.0f),
        ParamSpec::toggleSwitch ("bright", "BRIGHT", false).inKnobRow(),
        ParamSpec::toggleSwitch ("crunch", "CRUNCH", false).inKnobRow(),
        ParamSpec::knob ("lpre",      "PRE GAIN ",  6.5f),     // the LEAD one (names must differ)
        ParamSpec::knob ("low",       "LOW",        6.0f),
        ParamSpec::knob ("mid",       "MID",        5.0f),
        ParamSpec::knob ("high",      "HIGH",       6.0f),
        ParamSpec::knob ("rpost",     "POST GAIN",  4.0f),
        ParamSpec::knob ("lpost",     "POST GAIN ", 3.5f),
        ParamSpec::knob ("resonance", "RESONANCE",  5.0f),
        ParamSpec::knob ("presence",  "PRESENCE",   5.0f),
        ParamSpec::choice ("ch",      "CHANNEL", { "RHYTHM", "LEAD" }, 1),
    };
}

PanelTheme Block120Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1e1e20; t.tolexBottom = 0xff0a0a0b;  // black tolex
    t.faceTop  = 0xffdfe1e3; t.faceBottom  = 0xffb9bcc0;  // brushed aluminium control panel
    t.faceInk  = 0xff111111;                              // black print
    t.plateInk = 0xffeeeeec;
    t.knobCap  = 0xff1a1a1a;
    t.piping   = 0x70c8ccd0;
    t.knob     = KnobStyle::PointerBlack;                 // black pointer knobs, printed 0-10
    t.hexGrille = true;                                   // black honeycomb grille
    t.grilleLogo = "120";
    t.groups = { { 0, 1, "RHYTHM" }, { 2, 2, "LEAD" }, { 3, 5, "EQUALIZATION" }, { 6, 6, "RHYTHM" }, { 7, 7, "LEAD" }, { 8, 9, "POWER AMP" } };
    t.groupStyle = GroupStyle::Header;
    return t;
}

void Block120Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.6f, 0.02f, 0.6f, PowerTube::SixL6 });
    spk.prepare (sampleRate);
    for (auto* g : { &rg1, &rg2, &lg1, &lg2, &lg3 }) g->prepare (sampleRate);
    for (auto* g : { &rc1, &lc1, &lc2 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 40,   0.0);
    // Rhythm coupling and treble loss, matched to captures of a real 6505 rhythm channel.
    rC1.setup       (T::HighPass,  fs, 133,  0.0);
    rMid.setup      (T::HighShelf, fs, 830,  0.0, 4.0);    // V1b hears mids more than lows
    rKnobLo.setup   (T::LowShelf,  fs, 150,  0.0, 0.0);    // PRE GAIN tilt, set in updateTargets()
    rKnobHi.setup   (T::HighShelf, fs, 2900, 0.0, 0.0);
    rLpA.setup      (T::LowPass,   fs, 2330, 0.0);
    rBright.setup   (T::HighShelf, fs, 2000, 0.0, 0.0);
    rC2.setup       (T::HighPass,  fs, 96,   0.0);
    rLpB.setup      (T::LowPass,   fs, 3720, 0.0);
    rLp.setup       (T::LowPass,   fs, 8000, 0.0);
    lC1.setup       (T::HighPass,  fs, 57,   0.0);
    lShelf.setup    (T::LowShelf,  fs, 182,  0.0, -5.1);   // small cathode caps: tight, fast lows
    lMid.setup      (T::HighShelf, fs, 490,  0.0, 5.85);   // the lead stages hear mids more than lows
    // Lead coupling: smaller caps and more treble loss between the stages than before, matched to
    // captures of a real 6505 (tight lows, a firm 1-2 kHz, no fizz above 4 kHz before clipping).
    lC2.setup       (T::HighPass,  fs, 219,  0.0);
    lLp2.setup      (T::LowPass,   fs, 8500, 0.0);
    lC3.setup       (T::HighPass,  fs, 83,   0.0);
    lLp3.setup      (T::LowPass,   fs, 2500, 0.0);
    lC4.setup       (T::HighPass,  fs, 30,   0.0);
    lLp4.setup      (T::LowPass,   fs, 2570, 0.0);
    // After the tone stack, each channel's own voicing, measured on 6505 captures.
    // Lead: a firm 1 kHz and the low thump. Rhythm: a firm 1 kHz, some air, a leaner 250 Hz.
    postMid.setup   (T::Peaking,   fs, 1100, 1.69, 2.4);
    postLow.setup   (T::Peaking,   fs, 121,  1.0,  8.5);
    rPostMid.setup  (T::Peaking,   fs, 1000, 1.0,  3.9);
    rPostAir.setup  (T::HighShelf, fs, 4850, 0.0,  2.4);
    rPostLow.setup  (T::Peaking,   fs, 250,  1.0, -2.6);
    c5.setup        (T::HighPass,  fs, 30,   0.0);
    presence.setup  (T::HighShelf, fs, 3000, 0.0, 0.0);
    resonance.setup (T::LowShelf,  fs, 100,  0.0, 0.0);

    for (auto* s : { &rPre, &lPre, &rPost, &lPost, &crunchWet, &chMix, &brightDb, &presDb, &resDb }) s->prepare (fs, 0.02);
    stack.prepare (fs, kStack5150);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    nrAvg   = (float) (1.0 - std::exp (-1.0 / (0.005 * fs)));   // 5 ms level
    nrOpen  = (float) std::exp (-1.0 / (0.0005 * fs));          // opens in 0.5 ms (pick attack)
    nrClose = (float) std::exp (-1.0 / (0.12 * fs));            // closes over 120 ms (no chatter)
    sag.set (-13.0f, 14.0f, 2.5f, 0.010f, 0.20f);   // solid-state rectifier: stiff

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Block120Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &rg1, &rg2, &lg1, &lg2, &lg3 }) g->reset();
    for (auto* g : { &rc1, &lc1, &lc2 }) g->reset();
    for (auto* b : { &hpIn, &rC1, &rMid, &rKnobLo, &rKnobHi, &rLpA, &rBright, &rC2, &rLpB, &rLp, &lC1, &lShelf, &lMid, &lC2, &lLp2, &lC3, &lLp3, &lC4, &lLp4, &postMid, &postLow, &rPostMid, &rPostAir, &rPostLow, &c5, &presence, &resonance })
        b->reset();
    stack.reset();
    sag.reset();
    supply.reset();
    nrE2 = 0.0f; nrG = nrTarget = 1.0f; nrCount = 0;
    dirty = true;
    updateTargets();
    for (auto* s : { &rPre, &lPre, &rPost, &lPost, &crunchWet, &chMix, &brightDb, &presDb, &resDb }) s->advance (1 << 30);
    stack.snap();
    rBright.setGainDb (brightDb.get());
    presence.setGainDb (presDb.get());
    resonance.setGainDb (resDb.get());
}

void Block120Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Block120Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // RHYTHM PRE GAIN, matched to 6505 captures (Pre Gain 5 to 8): about 7.2 dB per step. On the
    // real amp the rhythm tone also gets fuller and darker as the knob goes up (the pot works
    // against the next stage's input capacitance), so the knob tilts the tone too.
    rPre.setTarget (dbToGain (-11.6f + 7.22f * p[RhythmPre]));
    {
        const float k = std::clamp (p[RhythmPre], 3.0f, 10.0f) - 5.0f;
        rKnobLo.setGainDb (0.84f * k);
        rKnobHi.setGainDb (-2.85f * k);
    }
    // LEAD PRE GAIN, matched to captures of a real 6505 (Pre Gain 2 to 6, lead channel):
    // about 6 dB per step, and as much drive at each number as the real amp.
    lPre.setTarget (dbToGain (-15.55f + 5.95f * p[LeadPre]));
    rPost.setTarget (std::pow (p[RhythmPost] / 10.0f, 2.0f));
    lPost.setTarget (std::pow (p[LeadPost] / 10.0f, 2.0f));
    crunchWet.setTarget (std::lround (p[Crunch]) == 1 ? 1.0f : 0.0f);
    brightDb.setTarget (std::lround (p[Bright]) == 1 ? 6.0f : 0.0f);
    chMix.setTarget (std::lround (p[Channel]) == Lead ? 1.0f : 0.0f);
    presDb.setTarget (p[Presence] * 0.9f);        // the depth / presence controls only add
    resDb.setTarget (p[Resonance] * 0.9f);
    stack.setKnobs (p[High], p[Mid], p[Low]);
}

inline float Block120Model::rhythmPath (float x) noexcept
{
    x = -rg1.process (x * 2.736f);                       // V1a, +9 dB (each stage inverts)
    x = rBright.process (rC1.process (x)) * rPre.next(); // PRE GAIN (+ BRIGHT)
    x = rLpA.process (rKnobHi.process (rKnobLo.process (rMid.process (x))));
    x = -hNow * rg2.process ((x * 2.366f) / hNow);                       // V1b, +7.5 dB
    x = rLpB.process (rC2.process (x));
    const float w = crunchWet.next();                     // CRUNCH: one more, cold-clipped, stage
    const float y = rLp.process (hNow * rc1.process ((x * 3.1623f) / hNow));
    x = y * w + x * (1.0f - w);
    return x * 1.6f * rPost.next();
}

inline float Block120Model::leadPath (float x) noexcept
{
    // Each triode stage inverts, so the side that clips first alternates from stage to stage and
    // the clipping evens out (odd harmonics, little 2nd), as in the real amp. Five stages: the
    // last sign flip puts the polarity back.
    x = -lg1.process (x * 3.967f);                        // V1a, +12 dB
    x = lC1.process (x) * lPre.next();                   // PRE GAIN
    x = -hNow * lg2.process ((lMid.process (lShelf.process (x)) * 2.8184f) / hNow);   // +9 dB
    x = lLp2.process (lC2.process (x));
    x = -hNow * lc1.process ((x * 3.5481f) / hNow);                       // cold clipper, +11 dB
    x = lLp3.process (lC3.process (x));
    x = -hNow * lg3.process ((x * 2.5119f) / hNow);                       // +8 dB
    x = lLp4.process (lC4.process (x));
    x = -hNow * lc2.process ((x * 2.2387f) / hNow);                       // second cold clipper, +7 dB
    return -x * 1.4f * lPost.next();   // level-matched to the rhythm channel (measured)
}

void Block120Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        rBright.setGainDb (brightDb.advance (n));
        presence.setGainDb (presDb.advance (n));
        resonance.setGainDb (resDb.advance (n));
        stack.update (n);
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float in = hpIn.process (s[i]);
            {   // noise reduction: below -72 dBFS (RMS) the input is turned down 1.5 dB per dB, at most 40 dB
                nrE2 += nrAvg * (in * in - nrE2);
                if ((++nrCount & 15) == 0)
                {
                    const float d = 10.0f * std::log10 (nrE2 + 1.0e-20f) + 72.0f;
                    nrTarget = d >= 0.0f ? 1.0f : dbToGain (std::max (-40.0f, 1.5f * d));
                }
                nrG = nrTarget + (nrG - nrTarget) * (nrTarget > nrG ? nrOpen : nrClose);
                in *= nrG;
            }
            const float m = chMix.next();
            // only the active channel runs, both during the 20 ms channel switch
            float x = m <= 0.0f ? rhythmPath (in) : m >= 1.0f ? leadPath (in) : rhythmPath (in) * (1.0f - m) + leadPath (in) * m;
            x = std::tanh (x * 1.1f) / 1.1f;                  // cathode follower
            x = stack.process (x);
            // each channel's own voicing after the stack (6505 captures)
            const float xl = postLow.process (postMid.process (x)) * 1.86f;
            const float xr = rPostLow.process (rPostAir.process (rPostMid.process (x))) * 2.25f;
            x = xr * (1.0f - m) + xl * m;
            x = c5.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.3f);                       // four 6L6s
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);
            s[i] = x * 0.5f * (1.0f + 1.239f * m);  // lead +7 dB: about as loud as before at the default POST GAIN
        }
    }
}

} // namespace amp
