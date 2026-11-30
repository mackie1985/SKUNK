#include "Crystal120Model.h"
#include "../dsp/TubeMath.h"
#include <cmath>
#include <algorithm>

namespace amp {

namespace {
    // Solid-state power amp: clean and linear until the rails, then a firm clip.
    inline float solidState (float x)
    {
        x = clampR (x, 4.0f);
        const float a = std::abs (x);
        return x / std::pow (1.0f + std::pow (a, 8.0f), 1.0f / 8.0f);
    }
}

std::vector<ParamSpec> Crystal120Model::params() const
{
    return {
        ParamSpec::knob ("volume",     "VOLUME",     4.0f),
        ParamSpec::knob ("treble",     "TREBLE",     5.0f),
        ParamSpec::knob ("middle",     "MIDDLE",     5.0f),
        ParamSpec::knob ("bass",       "BASS",       5.0f),
        ParamSpec::knob ("distortion", "DISTORTION", 0.0f),
        ParamSpec::knob ("reverb",     "REVERB",     3.0f),
        ParamSpec::knob ("speed",      "SPEED",      3.0f),
        ParamSpec::knob ("depth",      "DEPTH",      5.0f),
        ParamSpec::choice ("effect",   "EFFECT", { "OFF", "CHORUS", "VIBRATO" }, 1).asRotary(),
        ParamSpec::choice ("bright",   "BRIGHT", { "OFF", "ON" }, 1),
    };
}

PanelTheme Crystal120Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1f1f21; t.tolexBottom = 0xff0a0a0b;  // black
    t.faceTop  = 0xff2b2d30; t.faceBottom  = 0xff1c1d20;  // dark charcoal panel
    t.faceInk  = 0xfff1f2f3;                              // white lettering
    t.plateInk = 0xfff1f2f3;
    t.knobCap  = 0xffc9ccd1;
    t.piping   = 0xa0c8ccd2;                              // silver edge
    t.knob     = KnobStyle::RibbedSilver;
    t.chromeTrim = true;
    t.groupStyle = GroupStyle::Header;
    t.groups = { { 0, 5, "CHANNEL" }, { 6, 8, "CHORUS", 0xff8e8052, 0xff16140e } };   // gold-olive chorus section
    return t;
}

void Crystal120Model::prepare (double sampleRate, int)
{
    fs = sampleRate;
    using T = Biquad::Type;
    hpIn.setup   (T::HighPass,  fs, 40,   0.0);
    bass.setup   (T::LowShelf,  fs, 120,  0.0, 0.0);
    mid.setup    (T::Peaking,   fs, 800,  0.7, 0.0);
    treble.setup (T::HighShelf, fs, 3200, 0.0, 0.0);
    bright.setup (T::HighShelf, fs, 4500, 0.0, 0.0);
    fuzzLp.setup (T::LowPass,   fs, 4200, 0.0);
    c2.setup     (T::HighPass,  fs, 30,   0.0);

    for (auto* s : { &vol, &fuzzMix, &fuzzDrive, &revMix, &dryG, &wetA, &wetB, &wetAR, &brightDb, &bassDb, &midDb, &trebleDb })
        s->prepare (fs, 0.02);
    spring.prepare (fs);
    bbd.prepare (fs, 0.03);

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Crystal120Model::reset()
{
    for (auto* b : { &hpIn, &bass, &mid, &treble, &bright, &fuzzLp, &c2 }) b->reset();
    spring.reset();
    bbd.reset();
    lfoPhase = 0.0f;
    dirty = true;
    updateTargets();
    for (auto* s : { &vol, &fuzzMix, &fuzzDrive, &revMix, &dryG, &wetA, &wetB, &wetAR, &brightDb, &bassDb, &midDb, &trebleDb })
        s->advance (1 << 30);
    bass.setGainDb (bassDb.get()); mid.setGainDb (midDb.get());
    treble.setGainDb (trebleDb.get()); bright.setGainDb (brightDb.get());
}

void Crystal120Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Crystal120Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // Active-style EQ: +/-15 dB bass and treble, +/-12 dB middle, flat at 5.
    bassDb.setTarget   ((p[Bass] - 5.0f) * 3.0f);
    midDb.setTarget    ((p[Middle] - 5.0f) * 2.4f);
    trebleDb.setTarget ((p[Treble] - 5.0f) * 3.0f);
    brightDb.setTarget (std::lround (p[Bright]) == 1 ? 5.0f : 0.0f);

    vol.setTarget (std::pow (p[Volume] / 10.0f, 1.2f) * 4.0f);
    const float d = p[Distortion] / 10.0f;
    fuzzMix.setTarget (std::min (1.0f, d * 8.0f));
    fuzzDrive.setTarget (dbToGain (6.0f + 30.0f * d));
    revMix.setTarget (std::pow (p[Reverb] / 10.0f, 1.5f) * 1.4f);

    const int fx = (int) std::lround (p[Effect]);
    // Each side carries the dry signal plus its own chorus voice; the two voices sweep
    // in opposite directions, so the image stays centred but wide (balanced headphones/DI).
    // Vibrato is 100% wet and identical on both sides.
    dryG.setTarget  (fx == Off ? 1.0f : (fx == Chorus ? 0.80f : 0.0f));
    wetA.setTarget  (fx == Chorus ? 0.42f : (fx == Vibrato ? 1.0f : 0.0f)); // left voice
    wetB.setTarget  (fx == Chorus ? 0.42f : 0.0f);                          // right voice (inverted sweep)
    wetAR.setTarget (fx == Vibrato ? 1.0f : 0.0f);                          // vibrato on the right
    if (fx == Vibrato)
    {
        lfoRate  = 0.5f + 0.75f * p[Speed];         // 0.5 .. 8 Hz
        lfoDepth = 0.0003f * p[Depth];              // up to +/-3 ms
    }
    else
    {
        lfoRate  = 0.6f;                            // fixed chorus
        lfoDepth = 0.0018f;
    }
}

void Crystal120Model::processStereo (float* L, float* R, int numSamples) noexcept
{
    updateTargets();
    constexpr int sub = 64;
    for (int start = 0; start < numSamples; start += sub)
    {
        const int n = std::min (sub, numSamples - start);
        bass.setGainDb (bassDb.advance (n));
        mid.setGainDb (midDb.advance (n));
        treble.setGainDb (trebleDb.advance (n));
        bright.setGainDb (brightDb.advance (n));

        for (int i = start; i < start + n; ++i)
        {
            float x = hpIn.process (L[i]) * 1.5f;               // transistor input stage, very linear
            x = std::tanh (x * 0.6f) / 0.6f;                     // only clips with very hot input

            // DISTORTION: hard-clipping fuzz, blended in as soon as the knob leaves 0
            const float fz = fuzzLp.process (diode (x * fuzzDrive.next()) * 0.7f);
            const float fm = fuzzMix.next();
            x = x * (1.0f - fm) + fz * fm;

            x = bright.process (treble.process (mid.process (bass.process (x))));
            x *= vol.next();
            x += spring.process (x) * revMix.next();
            x = c2.process (x);

            // BBD chorus / vibrato: triangle LFO around a 5 ms delay
            lfoPhase += lfoRate / (float) fs;
            if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;
            const float tri = 4.0f * std::abs (lfoPhase - 0.5f) - 1.0f;   // -1..1
            float va, vb;
            bbd.process2 (x, 0.005f + lfoDepth * tri, 0.005f - lfoDepth * tri, va, vb);

            const float d = dryG.next(), a = wetA.next(), b = wetB.next(), ar = wetAR.next();
            float l = x * d + va * a;
            float r = x * d + vb * b + va * ar;
            l = solidState (l * 0.9f) * 0.72f;                   // 2 x 60 W solid-state power amps
            r = solidState (r * 0.9f) * 0.72f;
            L[i] = l; R[i] = r;
        }
    }
}

void Crystal120Model::process (float* s, int numSamples) noexcept
{
    // Mono use: both speakers summed (what a single mic in front would hear).
    constexpr int chunk = 256;
    float r[chunk];
    for (int start = 0; start < numSamples; start += chunk)
    {
        const int n = std::min (chunk, numSamples - start);
        std::copy (s + start, s + start + n, r);
        processStereo (s + start, r, n);
        for (int i = 0; i < n; ++i) s[start + i] = 0.5f * (s[start + i] + r[i]);
    }
}

} // namespace amp
