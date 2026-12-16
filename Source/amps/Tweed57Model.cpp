#include "Tweed57Model.h"
#include <cmath>
#include <algorithm>

namespace amp {

std::vector<ParamSpec> Tweed57Model::params() const
{
    return {
        ParamSpec::knob ("mic",  "MIC VOL",  0.0f, 0.0f, 12.0f),   // tweed knobs read 1-12
        ParamSpec::knob ("inst", "INST VOL", 4.5f, 0.0f, 12.0f),
        ParamSpec::knob ("tone", "TONE",       7.0f, 0.0f, 12.0f),
    };
}

PanelTheme Tweed57Model::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xffc9ad74; t.tolexBottom = 0xff9a7c45;  // lacquered tweed
    t.faceTop  = 0xffd9d9d5; t.faceBottom  = 0xffb7b8b4;  // chrome top panel
    t.faceInk  = 0xff1b1712;                              // dark print
    t.plateInk = 0xff3a2414;                              // script logo on the tweed
    t.knobCap  = 0xff151515;                              // black pointer knobs
    t.piping   = 0x90f4ead2;
    t.knob     = KnobStyle::ChickenHead;
    return t;
}

void Tweed57Model::prepare (double sampleRate, int)
{
    fs = sampleRate;
    // cathode bias and a small output transformer: a bias point nearer class A, more mismatch,
    // and the transformer saturating when pushed
    pa.prepare (fs); pa.configure ({ -0.38f, 0.045f, 1.25f, PowerTube::SixV6 });
    spk.prepare (fs);
    v1.prepare (fs); v2.prepare (fs);
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 25,   0.0);
    c1.setup        (T::HighPass,  fs, 12,   0.0);   // 0.1 uF into 1M volume pots: full lows
    micDark.setup   (T::LowPass,   fs, 2800, 0.0);   // the microphone channel (jumped) is the darker one
    toneLp.setup    (T::LowPass,   fs, 6000, 0.0);
    toneShelf.setup (T::HighShelf, fs, 2500, 0.0, 0.0);
    c2.setup        (T::HighPass,  fs, 20,   0.0);
    piLp.setup      (T::LowPass,   fs, 9000, 0.0);   // cathodyne + Miller
    c3.setup        (T::HighPass,  fs, 35,   0.0);
    otLow.setup     (T::HighPass,  fs, 70,   0.0);   // small output transformer
    otHigh.setup    (T::LowPass,   fs, 7500, 0.0);

    for (auto* s : { &inst, &mic, &piDrive }) s->prepare (fs, 0.02);
    sag.prepare (fs);
    sag.set (-20.0f, 14.0f, 3.0f, 0.02f, 0.38f);    // 5Y3: the softest, deepest sag of all the amps
    supply.prepare (fs, 1.2f, 70.0f);                // a simple supply: the preamp feels it more

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void Tweed57Model::reset()
{
    pa.reset(); spk.reset();
    v1.reset(); v2.reset();
    for (auto* b : { &hpIn, &c1, &micDark, &toneLp, &toneShelf, &c2, &piLp, &c3, &otLow, &otHigh }) b->reset();
    sag.reset();
    supply.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &inst, &mic, &piDrive }) s->advance (1 << 30);
}

void Tweed57Model::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void Tweed57Model::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    const float a = p[InstVolume] / 12.0f, b = p[MicVolume] / 12.0f;
    inst.setTarget (std::pow (a, 2.2f));             // 1M audio-taper pots
    mic.setTarget (std::pow (b, 2.2f));
    // TONE: a treble bleed across the mixed volumes. Low = dark and thick, up = bright and
    // glassy. The other channel's volume loads the mix and takes a little top off.
    const float t = p[Tone] / 12.0f;
    toneLp.setFreq (1500.0 * std::pow (12000.0 / 1500.0, (double) t) * (1.0 - 0.35 * b));
    toneShelf.setGainDb (-3.0 + 6.0 * t);
    piDrive.setTarget (1.0f);
}

void Tweed57Model::process (float* s, int numSamples) noexcept
{
    updateTargets();
    spk.setCabinet (speakerCab, outputDamping());
    speakerLoadInside = spk.loadInside();
    for (int i = 0; i < numSamples; ++i)
    {
        hNow = supply.headroom();
        float x = hpIn.process (s[i]);
        x = hNow * v1.process ((x * 1.1f) / hNow);         // 12AY7: low gain, lots of headroom
        x = c1.process (x);
        const float jumped = micDark.process (x);
        x = x * inst.next() + jumped * mic.next() * 0.8f;  // the two volumes, mixed
        x = toneShelf.process (toneLp.process (x));
        x = hNow * v2.process ((x * 15.0f) / hNow);          // V2a: no tone stack loss before it
        x = c2.process (x);
        // cathodyne phase inverter: unity gain, it runs out of swing (softly, one-sided) when
        // V2a is driving it hard, which adds to the compressed tweed sound
        x = piLp.process (x);
        x = x > 0.0f ? std::tanh (x * 1.15f) / 1.15f : std::tanh (x * 0.9f) / 0.9f;
        x = c3.process (x);
        x = sag.process (x);
        supply.update (sag.gainReductionDb());
        x = pa.process (spk.loadIn (x) * 1.7f * piDrive.next());         // two 6V6s, no feedback
        x = otHigh.process (otLow.process (x));
        x = spk.process (x);
        s[i] = x * 0.42f;
    }
}

} // namespace amp
