#include "Bass800Model.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> Bass800Model::params() const
{
    return {
        ParamSpec::knob ("volume",  "VOLUME",  4.0f),
        ParamSpec::toggleSwitch ("locut",   "LO CUT",      false).inKnobRow(),
        ParamSpec::toggleSwitch ("contour", "MID CONTOUR", false).inKnobRow(),
        ParamSpec::toggleSwitch ("hiboost", "HI BOOST",    false).inKnobRow(),
        ParamSpec::knob ("treble",  "TREBLE",  5.0f).centred(),
        ParamSpec::knob ("himid",   "HI-MID",  5.0f).centred(),
        ParamSpec::knob ("lomid",   "LO-MID",  5.0f).centred(),
        ParamSpec::knob ("bass",    "BASS",    5.0f).centred(),
        ParamSpec::knob ("boost",   "LEVEL",   3.0f),
        ParamSpec::knob ("master",  "MASTER",  5.0f),
    };
}

PanelTheme Bass800Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff222326; t.tolexBottom = 0xff0b0b0c;  // black steel chassis
    t.faceTop  = 0xffb4b8bd; t.faceBottom  = 0xff989ca2;  // grey front panel
    t.faceInk  = 0xff16171a;                              // black print
    t.plateInk = 0xfff0f0ec;
    t.knobCap  = 0xffd4d6da;
    t.piping   = 0x60c8ccd2;
    t.knob     = KnobStyle::RibbedSilver;                 // dark skirts, silver tops
    t.rackEars = true;                                    // a rack-width head
    t.pushButtons = true;
    // printed sections, as on the panel: cells are VOLUME, the voicing buttons, the four EQ
    // knobs, BOOST LEVEL and MASTER
    t.groups = { { 0, 0, "VOLUME" }, { 1, 1, "VOICING FILTERS" }, { 2, 5, "ACTIVE EQUALIZATION" },
                 { 6, 6, "BOOST" }, { 7, 7, "MASTER VOLUME" } };
    t.groupStyle = GroupStyle::Header;
    return t;
}

void Bass800Model::prepare (double sampleRate, int)
{
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup    (T::HighPass,  fs, 15,   -3.0);
    loCut.setup   (T::LowShelf,  fs, 90,   0.0, 0.0);
    midCut.setup  (T::Peaking,   fs, 500,  0.9, 0.0);
    hiBoost.setup (T::HighShelf, fs, 2800, 0.0, 0.0);
    bass.setup    (T::LowShelf,  fs, 60,   0.0, 0.0);
    loMid.setup   (T::Peaking,   fs, 250,  0.9, 0.0);
    hiMid.setup   (T::Peaking,   fs, 1000, 0.9, 0.0);
    treble.setup  (T::HighShelf, fs, 4000, 0.0, 0.0);
    preLp.setup   (T::LowPass,   fs, 14000, -3.0);
    growlHp.setup (T::HighPass,  fs, 30,   -3.0);
    growlLp.setup (T::LowPass,   fs, 9000, -3.0);
    outHp.setup   (T::HighPass,  fs, 28,   -3.0);
    outLp.setup   (T::LowPass,   fs, 16000, -3.0);
    for (auto* s : { &vol, &boostIn, &boostOut, &master, &loCutDb, &midCutDb, &hiBoostDb, &bassDb, &loMidDb, &hiMidDb, &trebDb })
        s->prepare (fs, 0.02);
    sag.prepare (fs);
    sag.set (-8.0f, 8.0f, 1.6f, 0.004f, 0.12f);   // a stiff supply: only a little give when slammed

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Bass800Model::reset()
{
    for (auto* b : { &hpIn, &loCut, &midCut, &hiBoost, &bass, &loMid, &hiMid, &treble, &preLp, &growlHp, &growlLp, &outHp, &outLp })
        b->reset();
    sag.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &vol, &boostIn, &boostOut, &master, &loCutDb, &midCutDb, &hiBoostDb, &bassDb, &loMidDb, &hiMidDb, &trebDb })
        s->advance (1 << 30);
    loCut.setGainDb (loCutDb.get()); midCut.setGainDb (midCutDb.get()); hiBoost.setGainDb (hiBoostDb.get());
    bass.setGainDb (bassDb.get()); loMid.setGainDb (loMidDb.get()); hiMid.setGainDb (hiMidDb.get()); treble.setGainDb (trebDb.get());
}

void Bass800Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Bass800Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    vol.setTarget (dbToGain (-12.0f + 30.0f * p[VolumeP] / 10.0f));      // op-amp preamp gain
    const float b = p[BoostP] / 10.0f;
    boostIn.setTarget (dbToGain (24.0f * b));                            // into the clipping stage
    boostOut.setTarget (dbToGain (-14.0f * b));                          // the rest of it comes out as level and grit
    master.setTarget (std::pow (p[MasterP] / 10.0f, 2.0f));
    loCutDb.setTarget (std::lround (p[LoCutP]) == 1 ? -12.0f : 0.0f);
    midCutDb.setTarget (std::lround (p[ContourP]) == 1 ? -10.0f : 0.0f);
    hiBoostDb.setTarget (std::lround (p[HiBoostP]) == 1 ? 8.0f : 0.0f);
    bassDb.setTarget ((p[BassP] - 5.0f) * 2.4f);                        // +/-12 dB
    loMidDb.setTarget ((p[LoMidP] - 5.0f) * 2.4f);
    hiMidDb.setTarget ((p[HiMidP] - 5.0f) * 2.4f);
    trebDb.setTarget ((p[TrebleP] - 5.0f) * 2.8f);                      // +/-14 dB
}

void Bass800Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        loCut.setGainDb (loCutDb.advance (n)); midCut.setGainDb (midCutDb.advance (n)); hiBoost.setGainDb (hiBoostDb.advance (n));
        bass.setGainDb (bassDb.advance (n)); loMid.setGainDb (loMidDb.advance (n));
        hiMid.setGainDb (hiMidDb.advance (n)); treble.setGainDb (trebDb.advance (n));
        for (int i = start; i < start + n; ++i)
        {
            float x = hpIn.process (s[i]) * vol.next() * 2.0f;
            x = preLp.process (x);
            const float pk = 2.2f;                                               // op-amp rails: clean, then a hard-ish edge
            x = x / std::pow (1.0f + std::pow (std::abs (x) / pk, 5.0f), 0.2f);
            x = hiBoost.process (midCut.process (loCut.process (x)));          // voicing filters
            x = treble.process (hiMid.process (loMid.process (bass.process (x))));
            // BOOST: post-EQ gain into a soft, slightly asymmetric transistor clip: the growl
            float g = growlHp.process (x) * boostIn.next();
            g = std::tanh (g * 0.7f + 0.08f) - 0.0798f;                         // tanh (0.08) = 0.0798
            g = growlLp.process (g / 0.7f);
            x = g * boostOut.next();
            x = x * master.next() * 1.6f;
            x = sag.process (x);
            const float rail = 1.0f;                                             // solid-state power amp: clean up to the rails
            x = x / std::pow (1.0f + std::pow (std::abs (x) / rail, 8.0f), 0.125f);
            x = outLp.process (outHp.process (x));
            s[i] = x * 1.6f;                                                    // level-matched to Bass 300 (measured)
        }
    }
}

} // namespace amp
