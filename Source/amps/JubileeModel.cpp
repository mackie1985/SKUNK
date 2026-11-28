#include "JubileeModel.h"
#include <cmath>
#include <algorithm>

namespace amp {

namespace {
    inline float clampR (float x, float r) { return x > r ? r : (x < -r ? -r : x); }

    // 12AX7 stage: grid-conduction side soft-limits to 1, cutoff side to -0.714.
    inline float tube (float x)
    {
        x = clampR (x, 6.0f);
        return x >= 0.0f ? std::tanh (x) : (std::exp (1.4f * x) - 1.0f) / 1.4f;
    }
    // Silicon diode pair: hard knee.
    inline float diode (float x)
    {
        x = clampR (x, 8.0f);
        const float a = std::abs (x * 1.6f);
        return x / std::pow (1.0f + a * a * a * std::sqrt (a), 1.0f / 3.5f) * 0.8f;
    }
    // EL34 push-pull: symmetric, slightly open top.
    inline float powerStage (float x)
    {
        x = clampR (x, 5.0f);
        return std::tanh (x) * 0.9f + 0.1f * x / (1.0f + std::abs (x));
    }
}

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

std::vector<AmpPreset> JubileeModel::presets() const
{
    auto mk = [] (const char* n, float pr, float b, float m, float t, float o, float l, float g, float mode)
    {
        return AmpPreset { n, { { "presence", pr }, { "bass", b }, { "middle", m }, { "treble", t },
                                { "output", o }, { "lead", l }, { "gain", g }, { "mode", mode } } };
    };
    return {
        mk ("Clean",         5, 5, 6, 6, 6, 5, 4,  Clean),
        mk ("Crunch",        5, 5, 7, 6, 5, 5, 6,  RhythmClip),
        mk ("Jubilee Lead",  6, 5, 7, 7, 6, 6, 8,  Lead),
        mk ("Tight Rock",    6, 3, 8, 6, 6, 6, 10, Lead),
    };
}

void JubileeModel::prepare (double sampleRate, int)
{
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

    for (int i = 0; i < NumParams; ++i) p[i] = params()[(size_t) i].defaultValue;
    dirty = true;
    updateTargets();
    reset();
}

void JubileeModel::reset()
{
    for (auto* b : { &hp0, &c1, &bright, &midP, &c2, &lp1, &c3, &presence, &resonance })
        b->reset();
    toneStack.reset();
    sag.reset();
    updateTargets();
    for (auto* s : { &d1, &d2, &dWet, &dDry, &dDrv, &master, &pDrv, &pOut,
                     &brightDb, &midDb, &hp0Hz, &presDb, &tsT, &tsM, &tsL })
        s->advance (1 << 30); // jump straight to target
    lastT = lastM = lastL = -1;
    updateBlockFilters (0);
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
    pDrv.setTarget (half ? 2.2f : 1.3f);
    pOut.setTarget (half ? 0.75f : 0.6f);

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
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        updateBlockFilters (n);
        for (int i = start; i < start + n; ++i)
        {
            float x = hp0.process (s[i]);
            x = tube (x * d1.next());
            x = c1.process (x);
            x = bright.process (x);
            x = midP.process (x);
            x = tube (x * d2.next());
            x = c2.process (x);
            x = lp1.process (x);

            const float wet = diode (x * dDrv.next());
            x = wet * dWet.next() + x * dDry.next();

            x = c3.process (x);
            x = toneStack.process (x) * 3.0f * master.next();
            x = sag.process (x);
            x = powerStage (x * pDrv.next());
            x = presence.process (x);
            x = resonance.process (x);
            s[i] = x * pOut.next();
        }
    }
}

// Marshall TMB tone stack: 220k treble, 1M bass, 22k mid, 33k slope,
// 470p / 22n / 22n. Analog transfer function after D. Yeh & J. O. Smith,
// discretised with the bilinear transform.
void JubileeModel::toneStackCoefs (double t, double m, double l, double sr, double ff[4], double fb[4])
{
    const double C1 = 470e-12, C2 = 22e-9, C3 = 22e-9, R1 = 220e3, R2 = 1e6, R3 = 22e3, R4 = 33e3;

    const double b1 = t*C1*R1 + m*C3*R3 + l*(C1*R2 + C2*R2) + (C1*R3 + C2*R3);
    const double b2 = t*(C1*C2*R1*R4 + C1*C3*R1*R4) - m*m*(C1*C3*R3*R3 + C2*C3*R3*R3)
                    + m*(C1*C3*R1*R3 + C1*C3*R3*R3 + C2*C3*R3*R3)
                    + l*(C1*C2*R1*R2 + C1*C2*R2*R4 + C1*C3*R2*R4)
                    + l*m*(C1*C3*R2*R3 + C2*C3*R2*R3)
                    + (C1*C2*R1*R3 + C1*C2*R3*R4 + C1*C3*R3*R4);
    const double b3 = l*m*(C1*C2*C3*R1*R2*R3 + C1*C2*C3*R2*R3*R4)
                    - m*m*(C1*C2*C3*R1*R3*R3 + C1*C2*C3*R3*R3*R4)
                    + m*(C1*C2*C3*R1*R3*R3 + C1*C2*C3*R3*R3*R4)
                    + t*C1*C2*C3*R1*R3*R4 - t*m*C1*C2*C3*R1*R3*R4
                    + t*l*C1*C2*C3*R1*R2*R4;
    const double a1 = (C1*R1 + C1*R3 + C2*R3 + C2*R4 + C3*R4) + m*C3*R3 + l*(C1*R2 + C2*R2);
    const double a2 = m*(C1*C3*R1*R3 - C2*C3*R3*R4 + C1*C3*R3*R3 + C2*C3*R3*R3)
                    + l*m*(C1*C3*R2*R3 + C2*C3*R2*R3)
                    - m*m*(C1*C3*R3*R3 + C2*C3*R3*R3)
                    + l*(C1*C2*R2*R4 + C1*C2*R1*R2 + C1*C3*R2*R4 + C2*C3*R2*R4)
                    + (C1*C2*R1*R4 + C1*C3*R1*R4 + C1*C2*R3*R4 + C1*C2*R1*R3 + C1*C3*R3*R4 + C2*C3*R3*R4);
    const double a3 = l*m*(C1*C2*C3*R1*R2*R3 + C1*C2*C3*R2*R3*R4)
                    - m*m*(C1*C2*C3*R1*R3*R3 + C1*C2*C3*R3*R3*R4)
                    + m*(C1*C2*C3*R3*R3*R4 + C1*C2*C3*R1*R3*R3 - C1*C2*C3*R1*R3*R4)
                    + l*C1*C2*C3*R1*R2*R4 + C1*C2*C3*R1*R3*R4;

    const double c = 2.0 * sr, c2 = c * c, c3 = c2 * c;
    ff[0] = -b1*c - b2*c2 - b3*c3;
    ff[1] = -b1*c + b2*c2 + 3*b3*c3;
    ff[2] =  b1*c + b2*c2 - 3*b3*c3;
    ff[3] =  b1*c - b2*c2 + b3*c3;
    fb[0] = -1 - a1*c - a2*c2 - a3*c3;
    fb[1] = -3 - a1*c + a2*c2 + 3*a3*c3;
    fb[2] = -3 + a1*c + a2*c2 - 3*a3*c3;
    fb[3] = -1 + a1*c - a2*c2 + a3*c3;
}

} // namespace amp
