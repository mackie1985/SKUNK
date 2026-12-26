#include "CaliCPlusModel.h"
#include <cmath>
#include <algorithm>

namespace amp {

// The early stack (right after V1a): 250k treble, 250k bass, 10k mid, 100k slope,
// 750p / 22n / 47n. Placed before the gain, so BASS low = a tight, focused lead.
static constexpr ToneStackParts kStackCali { 250e3, 250e3, 10e3, 100e3, 750e-12, 22e-9, 47e-9 };
static constexpr double kEqHz[5] = { 80.0, 240.0, 750.0, 2200.0, 6600.0 };

std::vector<ParamSpec> CaliCPlusModel::params() const
{
    return {
        ParamSpec::knob ("volume",   "VOLUME 1",    7.0f),
        ParamSpec::knob ("treble",   "TREBLE",      8.0f),
        ParamSpec::knob ("bass",     "BASS",        2.5f),
        ParamSpec::knob ("middle",   "MIDDLE",      4.5f),
        ParamSpec::knob ("master",   "MASTER 1",    5.0f),
        ParamSpec::knob ("drive",    "LEAD DRIVE",  7.0f),
        ParamSpec::knob ("leadmaster", "LEAD MASTER", 5.0f),
        // the graphic EQ, in dB, as sliders like the real amp; default: the classic "V"
        ParamSpec::knob ("eq80",   "80",   3.0f, -12.0f, 12.0f).asFader(),
        ParamSpec::knob ("eq240",  "240",  1.0f, -12.0f, 12.0f).asFader(),
        ParamSpec::knob ("eq750",  "750", -4.0f, -12.0f, 12.0f).asFader(),
        ParamSpec::knob ("eq2200", "2200", 1.0f, -12.0f, 12.0f).asFader(),
        ParamSpec::knob ("eq6600", "6600", 3.0f, -12.0f, 12.0f).asFader(),
        ParamSpec::knob ("presence", "PRESENCE", 6.0f),
        ParamSpec::knob ("reverb",   "REVERB",   0.0f),   // 0: off, as the amp was before it had one
        ParamSpec::choice ("ch",     "CHANNEL",    { "RHYTHM", "LEAD" }, 1),
        // AUTO: the EQ comes in with the lead channel only
        ParamSpec::choice ("eq",     "EQ",         { "OUT", "IN", "AUTO" }, 1),
    };
}

PanelTheme CaliCPlusModel::theme() const
{
    PanelTheme t;
    t.tolexTop = 0xff1d1d1f; t.tolexBottom = 0xff09090a;  // black
    t.faceTop  = 0xff1f2022; t.faceBottom  = 0xff0f1011;  // black face
    t.faceInk  = 0xffeeeeee;                              // white print
    t.plateInk = 0xffd9dbde;
    t.knobCap  = 0xff1a1a1c;                              // black knobs, numbers printed around them
    t.piping   = 0x70b8bcc2;
    t.knob     = KnobStyle::NumberedGrey;
    t.chromeTrim = true;
    t.groupStyle = GroupStyle::Outline;
    // the EQ sliders sit on a light plate (cells 7-11), black slider caps
    t.groups = { { 7, 11, "", 0xffd9dad6, 0xff111111 } };
    return t;
}

void CaliCPlusModel::prepare (double sampleRate, int)
{
    boost.prepare (sampleRate, 0.02);
    tight.prepare (sampleRate, 60, 7.7);     // bass into the preamp -7.7 dB below about 60 Hz, given back at the output
    nr.prepare (sampleRate);
    fs = sampleRate;
    pa.prepare (fs); pa.configure ({ -0.55f, 0.02f, 0.5f, PowerTube::SixL6 });
    spk.prepare (fs);
    // The V1b and lead stage curves, gains and filters were fitted to NAM captures of a real
    // Mark IIC+ (four lead and rhythm tones, 11.5 dBu): the stages clip gradually and the lead
    // circuit hears less low end, so it stays clear and gets brighter as you dig in.
    gs2.configure (1.492f, 1.0f,   80, 50);
    gs3.configure (2.189f, 1.0f,   80, 50);
    cs1.configure (0.942f, 1.127f, 20, 20);
    gs1.prepare (fs); gs2.prepare (fs); gs3.prepare (fs); cs1.prepare (fs);
    using T = Biquad::Type;
    hpIn.setup      (T::HighPass,  fs, 30,   0.0);
    c1.setup        (T::HighPass,  fs, 20,   0.0);
    bright.setup    (T::HighShelf, fs, 2000, 0.0, 2.0);   // a little bright on the volume
    c2.setup        (T::HighPass,  fs, 40,   0.0);
    leadLow.setup   (T::LowShelf,  fs, 359,  0.0, -7.3);  // small coupling caps into the lead stages: tight lows
    c3.setup        (T::HighPass,  fs, 130,   0.0);
    lp3.setup       (T::LowPass,   fs, 2546, 0.0);
    c4.setup        (T::HighPass,  fs, 50,   0.0);
    lp4.setup       (T::LowPass,   fs, 5259, 0.0);
    c5.setup        (T::HighPass,  fs, 30,   0.0);
    presence.setup  (T::HighShelf, fs, 3500, 0.0, 0.0);
    resonance.setup (T::Peaking,   fs, 100,  1.0, 1.5);
    for (int b = 0; b < 5; ++b) eq[b].setup (T::Peaking, fs, kEqHz[b], 1.2, 0.0);

    for (auto* s : { &vol, &drive, &leadWet, &master, &leadMaster, &revMix, &outTrim }) s->prepare (fs, 0.02);
    spring.prepare (fs);
    stack.prepare (fs, kStackCali);
    sag.prepare (fs);
    sag.set (-13.0f, 14.0f, 2.5f, 0.010f, 0.20f);   // silicon rectifier: firm
    supply.prepare (fs, 1.0f, 80.0f);

    const auto specs = params();
    for (int i = 0; i < NumParams; ++i) p[i] = specs[(size_t) i].defaultValue;
    dirty = true;
    reset();
}

void CaliCPlusModel::reset()
{
    pa.reset(); spk.reset();
    gs1.reset(); gs2.reset(); gs3.reset(); cs1.reset();
    for (auto* b : { &hpIn, &c1, &bright, &c2, &leadLow, &c3, &lp3, &c4, &lp4, &c5, &presence, &resonance }) b->reset();
    for (auto& b : eq) b.reset();
    stack.reset();
    sag.reset();
    supply.reset();
    spring.reset();
    dirty = true;
    updateTargets();
    for (auto* s : { &vol, &drive, &leadWet, &master, &leadMaster, &revMix, &outTrim }) s->advance (1 << 30);
    stack.snap();
    dirty = true;
    updateTargets();
    boost.advance (1 << 30);
    nr.reset();
    tight.reset();
}

void CaliCPlusModel::setParam (int index, float value)
{
    if (index < 0 || index >= NumParams) return;
    if (p[index] != value) { p[index] = value; dirty = true; }
}

void CaliCPlusModel::updateTargets()
{
    if (! dirty) return;
    dirty = false;
    // More drive into the lead channel (clean channel: as before), so the gain at each number is
    // near the real amp's (fitted to Mark IIC+ captures).
    boost.setTarget (std::lround (p[Channel]) == Lead ? dbToGain (16.45f) : 1.0f);
    const bool lead = (int) std::lround (p[Channel]) == Lead;
    vol.setTarget (std::pow (p[Volume] / 10.0f, 2.0f));
    drive.setTarget (dbToGain (-26.0f + 40.0f * p[LeadDrive] / 10.0f));
    leadWet.setTarget (lead ? 1.0f : 0.0f);
    master.setTarget (std::pow (p[Master] / 10.0f, 2.0f));
    leadMaster.setTarget (std::pow (p[LeadMaster] / 10.0f, 2.0f));
    outTrim.setTarget (lead ? 0.947f : 2.78f);   // level-matched to the other amps at default settings (measured)
    presence.setGainDb ((p[Presence] - 5.0f) * 1.6f);
    revMix.setTarget (std::pow (p[Reverb] / 10.0f, 1.5f) * 1.4f);
    stack.setKnobs (p[Treble], p[Middle], p[Bass]);
    const int em = (int) std::lround (p[EqMode]);
    const bool eqOn = em == EqIn || (em == EqAuto && lead);
    for (int b = 0; b < 5; ++b) eq[b].setGainDb (eqOn ? p[Eq80 + b] : 0.0f);
}

void CaliCPlusModel::process (float* s, int numSamples) noexcept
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
            float x = tight.in (nr.process (hpIn.process (s[i]))) * boost.next();
            x = gs1.process (x);                                    // V1a, 150k plate
            x = c1.process (x);
            x = stack.process (x) * 4.0f;                           // the early tone stack
            x = bright.process (x) * vol.next();                    // VOLUME
            x = hNow * gs2.process ((x * 4.718f) / hNow);             // V1b
            x = c2.process (x);

            // lead circuit: drive pot -> cold clipper -> another stage -> cathode follower
            const float w = leadWet.next();
            float y = leadLow.process (x) * drive.next();
            y = hNow * cs1.process ((y * 7.734f) / hNow);
            y = lp3.process (c3.process (y));
            y = hNow * gs3.process ((y * 4.868f) / hNow);
            y = lp4.process (c4.process (y));
            y = std::tanh (y * 1.785f) / 1.785f;
            const float mR = master.next(), mL = leadMaster.next();
            x = y * w * mL + x * 0.6f * (1.0f - w) * mR;           // MASTER 1 for rhythm, LEAD MASTER for lead
            {   // REVERB (the tank sleeps while the knob is at 0: it costs a few % CPU)
                const float rm = revMix.next();
                if (rm > 1.0e-6f || p[Reverb] > 0.0f) x += spring.process (x) * rm;
            }
            for (auto& b : eq) x = b.process (x);                   // graphic EQ (before the power amp)
            x = c5.process (x);
            x = sag.process (x);
            supply.update (sag.gainReductionDb());
            x = pa.process (spk.loadIn (x) * 2.2f);                              // two 6L6s
            x = presence.process (x);
            x = resonance.process (x);
            x = spk.process (x);
            s[i] = tight.out (x * 0.5f * outTrim.next());
        }
    }
}

} // namespace amp
