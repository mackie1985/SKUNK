#include "Bass300Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

static constexpr double kMidFreqs[] { 220.0, 450.0, 800.0, 1600.0, 3000.0 };

std::vector<ParamSpec> Bass300Model::params() const
{
    return {
        ParamSpec::knob ("gain",     "GAIN",     4.0f),
        ParamSpec::toggleSwitch ("ultrahi", "ULTRA HI", false).inKnobRow(),
        ParamSpec::toggleSwitch ("ultralo", "ULTRA LO", false).inKnobRow(),
        ParamSpec::knob ("bass",     "BASS",     6.0f),
        ParamSpec::knob ("midrange", "MIDRANGE", 5.0f),
        ParamSpec::choice ("freq",   "FREQUENCY", { "220", "450", "800", "1.6K", "3K" }, 1).asRotary(),
        ParamSpec::knob ("treble",   "TREBLE",   5.0f),
        ParamSpec::knob ("master",   "MASTER",   5.0f),
    };
}

PanelTheme Bass300Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1d1d1f; t.tolexBottom = 0xff0a0a0b;  // black tolex
    t.faceTop  = 0xff1b1c1e; t.faceBottom  = 0xff0f1011;  // black control panel
    t.faceInk  = 0xffeeeeee;                              // white print
    t.plateInk = 0xffd9dce0;
    t.knobCap  = 0xffd4d6da;
    t.piping   = 0x80c8ccd2;                              // chrome piping
    t.knob     = KnobStyle::SmoothBlack;                  // black knobs, white line
    t.chromeTrim = true;
    return t;
}

void Bass300Model::prepare (double sampleRate, int)
{
    pa.prepare (sampleRate); pa.configure ({ -0.6f, 0.01f, 0.4f, PowerTube::Six550 });
    spk.prepare (sampleRate);
    for (auto* g : { &gs1, &gs2 }) g->prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup   (T::HighPass,  fs, 18,    -3.0);
    c1.setup     (T::HighPass,  fs, 12,    -3.0);
    bassSh.setup (T::LowShelf,  fs, 80,    0.0, 0.0);
    trebSh.setup (T::HighShelf, fs, 3500,  0.0, 0.0);
    mid.setup    (T::Peaking,   fs, 450,   0.9, 0.0);
    uloLow.setup (T::LowShelf,  fs, 45,    0.0, 0.0);
    uloMid.setup (T::Peaking,   fs, 500,   0.7, 0.0);
    uhi.setup    (T::HighShelf, fs, 7000,  0.0, 0.0);
    c2.setup     (T::HighPass,  fs, 15,    -3.0);
    lp2.setup    (T::LowPass,   fs, 9000,  -3.0);
    c3.setup     (T::HighPass,  fs, 20,    -3.0);
    outHp.setup  (T::HighPass,  fs, 25,    -3.0);  // output transformer
    outLp.setup  (T::LowPass,   fs, 12000, -3.0);

    for (auto* s : { &drive, &master, &bassDb, &trebDb, &midDb, &uloLowDb, &uloMidDb, &uhiDb }) s->prepare (fs, 0.02);
    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);
    sag.set (-14.0f, 12.0f, 2.2f, 0.012f, 0.25f);  // big supply, a little give on low notes

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    midFreqIdx = -1;
    dirty = true;
    reset();
}

void Bass300Model::reset()
{
    pa.reset(); spk.reset();
    for (auto* g : { &gs1, &gs2 }) g->reset();
    for (auto* b : { &hpIn, &c1, &bassSh, &trebSh, &mid, &uloLow, &uloMid, &uhi, &c2, &lp2, &c3, &outHp, &outLp }) b->reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &drive, &master, &bassDb, &trebDb, &midDb, &uloLowDb, &uloMidDb, &uhiDb }) s->advance (1 << 30);
    bassSh.setGainDb (bassDb.get()); trebSh.setGainDb (trebDb.get()); mid.setGainDb (midDb.get());
    uloLow.setGainDb (uloLowDb.get()); uloMid.setGainDb (uloMidDb.get()); uhi.setGainDb (uhiDb.get());
}

void Bass300Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Bass300Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    drive.setTarget (dbToGain (-20.0f + 38.0f * p[GainP] / 10.0f));
    master.setTarget (std::pow (p[MasterP] / 10.0f, 2.0f));
    bassDb.setTarget ((p[BassP] - 5.0f) * 3.0f);       // +/-15 dB
    trebDb.setTarget ((p[TrebleP] - 5.0f) * 3.0f);     // +/-15 dB
    midDb.setTarget ((p[MidP] - 5.0f) * 2.4f);         // +/-12 dB
    const bool ulo = std::lround (p[UltraLoP]) == 1, uh = std::lround (p[UltraHiP]) == 1;
    uloLowDb.setTarget (ulo ? 3.0f : 0.0f);
    uloMidDb.setTarget (ulo ? -9.0f : 0.0f);
    uhiDb.setTarget (uh ? 9.0f : 0.0f);
    const int fi = std::clamp ((int) std::lround (p[FreqP]), 0, 4);
    if (fi != midFreqIdx) { midFreqIdx = fi; mid.setFreq (kMidFreqs[fi]); }
}

void Bass300Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        bassSh.setGainDb (bassDb.advance (n));
        trebSh.setGainDb (trebDb.advance (n));
        mid.setGainDb (midDb.advance (n));
        uloLow.setGainDb (uloLowDb.advance (n));
        uloMid.setGainDb (uloMidDb.advance (n));
        uhi.setGainDb (uhiDb.advance (n));
        for (int i = start; i < start + n; ++i)
        {
            hNow = supply.headroom();
            float x = hpIn.process (s[i]);
            x = gs1.process (x * 1.7783f);                              // V1 12AX7, +5 dB (clean on a DI)
            x = c1.process (x);
            x = uhi.process (uloMid.process (uloLow.process (x)));
            x = mid.process (trebSh.process (bassSh.process (x)));
            x = x * drive.next();                                 // GAIN
            x = hNow * gs2.process ((x * 2.2387f) / hNow);                               // V2 12AX7, +7 dB
            x = lp2.process (c2.process (x));
            x = std::tanh (x * 0.9f) / 0.9f;                      // 12AU7 driver
            x = c3.process (x) * 2.6f * master.next();
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 1.1f);                            // 6 x 6550
            x = outLp.process (outHp.process (x));
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = x * 1.15f;                                    // level-matched to the guitar amps (measured)
        }
    }
}

} // namespace amp
