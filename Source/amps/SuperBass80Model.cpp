#include "SuperBass80Model.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> SuperBass80Model::params() const
{
    return {
        ParamSpec::knob ("slope",     "SLOPE",     5.0f),
        ParamSpec::knob ("bass",      "BASS",      5.0f).centred(),    // printed -5 .. 0 .. +5
        ParamSpec::knob ("middle",    "MIDDLE",    6.0f),
        ParamSpec::knob ("frequency", "MID SWEEP", 5.0f),
        ParamSpec::knob ("treble",    "TREBLE",    5.5f).centred(),
        ParamSpec::knob ("volume",    "VOLUME",    6.0f),
        ParamSpec::choice ("input",   "INPUT", { "HIGH", "LOW" }, 0),
    };
}

PanelTheme SuperBass80Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff2a2a2c; t.tolexBottom = 0xff0e0e0f;  // black levant
    t.faceTop  = 0xffe9cf86; t.faceBottom  = 0xffbf9845;  // brushed gold, JCM800 style
    t.faceInk  = 0xff17130c;
    t.plateInk = 0xfff2f0ea;
    t.knobCap  = 0xffd9dadd;                              // silver caps
    t.piping   = 0x80e8e4d8;
    t.numberedScale = 1;
    return t;
}

void SuperBass80Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.55f, 0.02f, 0.7f, PowerTube::EL34 });
    spk.prepare (sampleRate);
    gs1.prepare (sampleRate); gs2.prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 18,   0.0);
    v1Shelf.setup   (T::LowShelf,  fs, 120,  0.0, 1.0);   // fully bypassed V1: all the lows
    c1.setup        (T::HighPass,  fs, 8,    0.0);
    c2.setup        (T::HighPass,  fs, 12,   0.0);
    miller.setup    (T::LowPass,   fs, 7500, 0.0);
    bass.setup      (T::LowShelf,  fs, 90,   0.0, 0.0);
    mid.setup       (T::Peaking,   fs, 600,  0.8, 0.0);
    treble.setup    (T::HighShelf, fs, 2800, 0.0, 0.0);
    slopeSh.setup   (T::LowShelf,  fs, 250,  0.0, 0.0);
    c3.setup        (T::HighPass,  fs, 15,   0.0);
    resonance.setup (T::Peaking,   fs, 90,   1.0, 2.5);
    for (auto* s : { &inGain, &vol, &slopeGain, &bassDb, &midDb, &trebDb, &slopeDb }) s->prepare (fs, 0.02);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-15.0f, 14.0f, 2.4f, 0.012f, 0.25f);   // no master: the power section works hard

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    lastFreq = -1.0f;
    dirty = true;
    reset();
}

void SuperBass80Model::reset()
{
    pa.reset(); spk.reset();
    gs1.reset(); gs2.reset();
    for (auto* b : { &hpIn, &v1Shelf, &c1, &c2, &miller, &bass, &mid, &treble, &slopeSh, &c3, &resonance }) b->reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &inGain, &vol, &slopeGain, &bassDb, &midDb, &trebDb, &slopeDb }) s->advance (1 << 30);
    bass.setGainDb (bassDb.get()); mid.setGainDb (midDb.get()); treble.setGainDb (trebDb.get());
    slopeSh.setGainDb (slopeDb.get());
}

void SuperBass80Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void SuperBass80Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    inGain.setTarget (std::lround (p[Input]) == 1 ? dbToGain (-6.0f) : 1.0f);
    vol.setTarget (std::pow (p[Volume] / 10.0f, 2.2f));                 // log-taper VOLUME, no master
    bassDb.setTarget ((p[Bass] - 5.0f) * 2.4f);
    midDb.setTarget ((p[Middle] - 5.0f) * 2.4f);
    trebDb.setTarget ((p[Treble] - 5.0f) * 2.4f);
    // SLOPE: low = round and full (more lows, less drive), high = tighter lows and more drive
    const float sl = p[Slope] / 10.0f;
    slopeDb.setTarget (4.0f - 10.0f * sl);
    slopeGain.setTarget (dbToGain (-5.0f + 10.0f * sl));
    const float f = (float) (400.0 * std::pow (2.5, p[Frequency] / 10.0));    // MID SWEEP: 400 Hz .. 1 kHz
    if (std::abs (f - lastFreq) > 0.5f) { lastFreq = f; mid.setFreq (f); }
}

void SuperBass80Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        bass.setGainDb (bassDb.advance (n)); mid.setGainDb (midDb.advance (n)); treble.setGainDb (trebDb.advance (n));
        slopeSh.setGainDb (slopeDb.advance (n));
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = hpIn.process (s[i]) * inGain.next();
            x = gs1.process (v1Shelf.process (x) * 2.5119f);           // V1, +8 dB
            x = c1.process (x) * vol.next();                          // VOLUME
            x = hNow * gs2.process ((x * 4.4668f) / hNow);                            // V2a, +13 dB
            x = miller.process (c2.process (x));
            x = std::tanh (x * 1.1f) / 1.1f;                          // cathode follower
            x = slopeSh.process (x) * slopeGain.next();               // SLOPE
            x = treble.process (mid.process (bass.process (x))) * 2.6f;
            x = c3.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.7f);                                // no master: driven by VOLUME
            x = resonance.process (x);
            x = spk.process (x);
            s[i] = x * 0.40f;
        }
    }
}

} // namespace amp
