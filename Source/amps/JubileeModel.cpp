#include "JubileeModel.h"
#include "../dsp/TubeMath.h"
#include "../dsp/ToneStack.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> JubileeModel::params() const
{
    return {
        ParamSpec::knob ("presence", "PRESENCE", 5.0f),
        ParamSpec::knob ("bass",     "BASS",     5.0f),
        ParamSpec::knob ("middle",   "MIDDLE",   5.0f),
        ParamSpec::knob ("treble",   "TREBLE",   6.0f),
        ParamSpec::knob ("output",   "OUTPUT MASTER", 5.0f),
        ParamSpec::knob ("lead",     "LEAD MASTER",   5.0f),
        ParamSpec::knob ("gain",     "INPUT GAIN",    6.0f),
        ParamSpec::choice ("mode",   "MODE",   { "CLEAN", "RHYTHM CLIP", "LEAD" }, 1),
        ParamSpec::choice ("power",  "OUTPUT", { "100W", "50W" }, 0),
    };
}

void JubileeModel::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    tight.prepare (sampleRate, 150, 8.0);   // bass into the preamp -8.0 dB below about 150 Hz, given back at the output
    nr.prepare (sampleRate);
    pa.prepare (sampleRate); pa.configure ({ -0.55f, 0.02f, 0.6f, PowerTube::EL34 });
    spk.prepare (sampleRate);
    gs1.prepare (sampleRate); gs2.prepare (sampleRate);
    fs = sampleRate;
    using T = Biquad::Type;
    hp0.setup       (T::HighPass,  fs, 45,   0.7);
    c1.setup        (T::HighPass,  fs, 25,   0.7);
    bright.setup    (T::HighShelf, fs, 1800, 0.0, 0.0);
    midP.setup      (T::Peaking,   fs, 750,  0.8, 0.0);
    c2.setup        (T::HighPass,  fs, 70,   0.7);
    lp1.setup       (T::LowPass,   fs, 7000, 0.6);
    c3.setup        (T::HighPass,  fs, 35,   0.7);
    presence.setup  (T::HighShelf, fs, 3200, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 95,   1.0, 2.5);

    for (auto* s : { &d1, &d2, &dWet, &dDry, &dDrv, &master, &pDrv, &pOut,
                     &brightDb, &midDb, &hp0Hz, &presDb })
        s->prepare (fs, 0.02);
    for (auto* s : { &tsT, &tsM, &tsL })
        s->prepare (fs, 0.008);

    sag.prepare (fs);
    supply.prepare (fs, 1.0f, 80.0f);

    for (int i = 0; i < NumParams; ++i) p[i] = params()[(size_t) i].defaultValue;
    dirty = true;
    updateTargets();
    reset();
}

void JubileeModel::reset()
{
    pa.reset(); spk.reset();
    gs1.reset(); gs2.reset();
    for (auto* b : { &hp0, &c1, &bright, &midP, &c2, &lp1, &c3, &presence, &resonance })
        b->reset();
    toneStack.reset();
    sag.reset();
    supply.reset();
    updateTargets();
    for (auto* s : { &d1, &d2, &dWet, &dDry, &dDrv, &master, &pDrv, &pOut,
                     &brightDb, &midDb, &hp0Hz, &presDb, &tsT, &tsM, &tsL })
        s->advance (1 << 30); // jump straight to target
    lastT = lastM = lastL = -1;
    updateBlockFilters (0);
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
    tight.reset();
}

void JubileeModel::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void JubileeModel::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // 25 dB more drive than before (clean channel: as before), after the first stage, so the gain at each number is near
    // the real amp's (measured against a real 6505 for Block 120, the others moved the same way).
    boost.setTarget (std::lround (p[Mode]) >= 1 ? dbToGain (25.0f) : 1.0f);

    const int   M = (int) std::lround (p[Mode]);
    const float k = p[Gain] / 10.0f;

    const float s1 = M == Clean ? -6.0f + 20.0f * k : M == RhythmClip ? 4.0f + 18.0f * k : 10.0f + 20.0f * k;
    const float s2 = M == Clean ? -6.0f + 8.0f * k  : M == RhythmClip ? 0.0f + 10.0f * k : 6.0f + 12.0f * k;
    d1.setTarget (dbToGain (s1));
    d2.setTarget (dbToGain (s2));

    brightDb.setTarget (M == Lead ? 2.0f : (1.0f - k) * 7.0f);   // bright cap
    midDb.setTarget (M == Lead ? 4.0f : M == RhythmClip ? 1.5f : 0.0f);
    hp0Hz.setTarget (M == Lead ? 90.0f : 45.0f);

    const bool diodes = M != Clean;
    dWet.setTarget (diodes ? 1.0f : 0.0f);
    dDry.setTarget (diodes ? 0.0f : 1.0f);
    dDrv.setTarget (M == Lead ? dbToGain (10.0f) : dbToGain (5.0f));

    const float out = std::pow (p[Output] / 10.0f, 2.0f);
    const float ld  = M == Lead ? std::pow (p[LeadMaster] / 10.0f, 1.3f) * 1.7f : 1.0f;
    master.setTarget (out * ld);

    const bool half = std::lround (p[PowerSel]) == 1;
    sag.set (half ? -22.0f : -14.0f, 14.0f, 2.5f, 0.012f, 0.22f);
    pDrv.setTarget (half ? 1.9f : 1.3f);  // less headroom
    pOut.setTarget (half ? 0.32f : 0.6f); // 50W: earlier breakup, a little quieter (like the real switch)

    presDb.setTarget ((p[Presence] - 5.0f) * 1.7f);

    tsT.setTarget (std::max (0.001f, p[Treble] / 10.0f));
    tsM.setTarget (std::max (0.001f, p[Middle] / 10.0f));
    tsL.setTarget ((float) std::exp ((p[Bass] / 10.0 - 1.0) * 3.4));
}

void JubileeModel::updateBlockFilters (int n)
{
    bright.setGainDb   (brightDb.advance (n));
    midP.setGainDb     (midDb.advance (n));
    hp0.setFreq        (hp0Hz.advance (n));
    presence.setGainDb (presDb.advance (n));

    const float t = tsT.advance (n), m = tsM.advance (n), l = tsL.advance (n);
    if (t != lastT || m != lastM || l != lastL)
    {
        double ff[4], fb[4];
        toneStackCoefs (t, m, l, fs, ff, fb);
        toneStack.setCoefs (ff, fb);
        lastT = t; lastM = m; lastL = l;
    }
}

void JubileeModel::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        updateBlockFilters (n);
        for (int i = start; i < start + n; ++i)
        {
            float x = tight.in (nr.process (hp0.process (s[i])));
            const float h = supply.headroom();
            x = gs1.process (x * d1.next()) * boost.next();   // extra drive after V1a, so it still cleans up
            x = c1.process (x);
            x = bright.process (x);
            x = midP.process (x);
            x = h * gs2.process (x * d2.next() / h);
            x = c2.process (x);
            x = lp1.process (x);

            const float wet = h * diode (x * dDrv.next() / h);
            x = wet * dWet.next() + x * dDry.next();

            x = c3.process (x);
            x = toneStack.process (x) * 3.0f * master.next();
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * pDrv.next());
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);                                  // the speaker, pushed
            s[i] = tight.out (x * pOut.next() * 1.072f);   // +0.6 dB: makes up for the preamp bias shift
        }
    }
}

void JubileeModel::toneStackCoefs (double t, double m, double l, double sr, double ff[4], double fb[4])
{
    amp::toneStackCoefs (kStack2555, t, m, l, sr, ff, fb);
}

} // namespace amp
