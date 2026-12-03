#pragma once
// Stomp boxes in front of the amp (STOMP page). JUCE-free; runs at the oversampled rate,
// before the amp model. The pedals:
//
//   Squeeze (OTA compressor, "Dyna Comp" style), Round Fuzz (germanium "Fuzz Face" style),
//   Green 808 (TS-808 style overdrive), Silver Boost (EP Booster style JFET boost),
//   Orange One (DS-1 style distortion), FET 76 (1176LN style FET compressor), Gold Horse
//   (Klon Centaur style overdrive), Big Pi (Big Muff Pi style fuzz), Pink Echo (DM-2 style delay),
//   White Seven (GE-7 style graphic EQ), Black Wah (Cry Baby style wah), Blue Octave (OC-2 style octaver).
//   The board's slots (left to right) decide the order.
//
// Signal scale: 1.0 = 0 dBFS. A guitar DI peaking around -12 dBFS is treated as roughly
// 250 mV, which is where the clipping thresholds below come from.
// Every pedal's output is calibrated so that its Level / Volume / Output knob at 12 o'clock
// (5) is about as loud as the pedal bypassed with the other knobs at 5.
#include "Filters.h"
#include <cmath>
#include <algorithm>
#include <array>
#include <vector>

namespace amp {

// First-order sections (6 dB/oct), bilinear.
class OnePole
{
public:
    enum class Kind { LowPass, HighPass };
    void setup (Kind k, double fs, double fc)
    {
        kind = k;
        const double K = std::tan (kPi * std::min (fc, fs * 0.45) / fs);
        a1 = (K - 1.0) / (K + 1.0);
        b0 = kind == Kind::LowPass ? K / (K + 1.0) : 1.0 / (K + 1.0);
        b1 = kind == Kind::LowPass ? b0 : -b0;
    }
    void reset() { x1 = y1 = 0.0; }
    inline float process (float xin) noexcept
    {
        const double x = xin, y = b0 * x + b1 * x1 - a1 * y1;
        x1 = x; y1 = y;
        return (float) y;
    }
private:
    Kind kind = Kind::LowPass;
    double b0 = 1, b1 = 0, a1 = 0, x1 = 0, y1 = 0;
};

namespace pedalmath
{
    inline float dB (float d) { return std::pow (10.0f, d / 20.0f); }
    // Soft symmetric limiter with adjustable knee hardness (n: 2 soft ... 6 hard).
    inline float knee (float v, float t, float n)
    {
        const float r = std::abs (v) / t;
        return v / std::pow (1.0f + std::pow (r, n), 1.0f / n);
    }
    inline float audioTaper (float k01) { return k01 * k01; } // log-ish pot
}

//==============================================================================
class Pedal
{
public:
    virtual ~Pedal() = default;
    virtual void prepare (double fs) = 0;
    virtual void reset() = 0;
    virtual void update() = 0;                 // after knob changes (block rate)
    virtual float process (float x) noexcept = 0;
};

// OTA compressor: fast attack, slow-ish release, high ratio, a touch dark.
class SqueezeComp : public Pedal
{
public:
    float sensitivity = 5.0f, output = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        att = (float) std::exp (-1.0 / (0.003 * fs));
        rel = (float) std::exp (-1.0 / (0.15 * fs));
        tone.setup (Biquad::Type::LowPass, fs, 8000.0, -3.0);
        update(); reset();
    }
    void reset() override { env = 0.0f; tone.reset(); }
    void update() override
    {
        threshDb = -14.0f - 3.2f * sensitivity;                      // -14 .. -46 dBFS
        makeup = pedalmath::dB (0.906f * (-threshDb - 14.0f) - 2.7f); // more squash = a bit louder, like the original (measured)
        outGain = pedalmath::dB ((output - 5.0f) * 3.6f) * kCal;
    }
    float process (float x) noexcept override
    {
        const float a = std::abs (x);
        env = a > env ? att * env + (1.0f - att) * a : rel * env + (1.0f - rel) * a;
        const float levDb = 20.0f * std::log10 (env + 1e-9f);
        float over = levDb - threshDb;                                // soft 6 dB knee
        float grDb = over <= -3.0f ? 0.0f : over >= 3.0f ? over * (1.0f - 1.0f / kRatio)
                                                         : (over + 3.0f) * (over + 3.0f) / 12.0f * (1.0f - 1.0f / kRatio);
        return tone.process (x * pedalmath::dB (-grDb) * makeup) * outGain;
    }
    static constexpr float kRatio = 8.0f;
    static inline const float kCal = pedalmath::dB (1.8f); // level knob at 5 = bypass loudness (measured)
private:
    double sr = 48000;
    float att = 0, rel = 0, env = 0, threshDb = -30, makeup = 1, outGain = 1;
    Biquad tone;
};

// Germanium two-transistor fuzz: asymmetric, bass-heavy, cleans up when the guitar is turned down.
class RoundFuzz : public Pedal
{
public:
    float fuzz = 5.0f, volume = 5.0f;
    void prepare (double fs) override
    {
        inHp.setup (OnePole::Kind::HighPass, fs, 70.0);
        inLp.setup (OnePole::Kind::LowPass, fs, 6000.0);   // guitar loaded by the low input impedance
        outLp.setup (Biquad::Type::LowPass, fs, 4800.0, -3.0);
        outHp.setup (OnePole::Kind::HighPass, fs, 40.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); inLp.reset(); outLp.reset(); outHp.reset(); bias = 0.0f; }
    void update() override
    {
        gain = pedalmath::dB (12.0f + 36.0f * pedalmath::audioTaper (fuzz / 10.0f) * 1.2f);
        outGain = pedalmath::dB (-26.0f + 5.2f * volume) * kCal;
    }
    float process (float x) noexcept override
    {
        float v = inLp.process (inHp.process (x)) * gain;
        // bias shifts with the signal (a little "sag" and sputter on big notes)
        bias += 0.0004f * (std::min (std::abs (v), 4.0f) - bias);
        const float b = 0.35f - 0.12f * bias;
        float y = std::tanh (v + b) - std::tanh (b);                  // transistor 1, asymmetric
        y = std::tanh (1.6f * y) / 1.6f;                              // transistor 2
        return outHp.process (outLp.process (y)) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-12.5f); // level knob at 5 = bypass loudness (measured)
private:
    OnePole inHp, inLp, outHp;
    Biquad outLp;
    float gain = 1, outGain = 1, bias = 0;
};

// TS-808 style: the op-amp only drives the mids (720 Hz high-pass in the gain leg), diodes
// in the feedback loop clip softly, the clean bass passes at unity; then the tone/volume stage.
class Green808 : public Pedal
{
public:
    float drive = 5.0f, tone = 5.0f, level = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 20.0);
        midHp.setup (OnePole::Kind::HighPass, fs, 720.0);
        fixLp.setup (OnePole::Kind::LowPass, fs, 6000.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); midHp.reset(); fbLp.reset(); fixLp.reset(); toneShelf.reset(); }
    void update() override
    {
        const double r = 51e3 + 500e3 * pedalmath::audioTaper (drive / 10.0f);
        g = (float) (r / 4.7e3);                                      // gain of the clipped leg (+1 = clean)
        fbLp.setup (OnePole::Kind::LowPass, sr, 1.0 / (2.0 * kPi * r * 51e-12));
        toneShelf.setup (Biquad::Type::HighShelf, sr, 1200.0, 0.0, -14.0 + 2.0 * tone);
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        const float v = fbLp.process (midHp.process (in) * g);
        const float y = in + pedalmath::knee (v, 0.55f, 2.5f);
        return fixLp.process (toneShelf.process (y)) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-12.75f); // level knob at 5 = bypass loudness (measured)
private:
    double sr = 48000;
    OnePole inHp, midHp, fbLp, fixLp;
    Biquad toneShelf;
    float g = 10, outGain = 1;
};

// EP Booster style: JFET preamp from the Echoplex EP-3. A clean boost (0 = unity, 10 =
// +20 dB) that also fattens the lows a little and adds presence; it starts to saturate
// softly (and slightly asymmetrically) when pushed. "Bright" adds top end.
class SilverBoost : public Pedal
{
public:
    float boost = 3.0f;
    int bright = 0;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 25.0);
        lowShelf.setup (Biquad::Type::LowShelf, fs, 110.0, 0.0, 2.0);
        presence.setup (Biquad::Type::Peaking, fs, 2800.0, 0.8, 1.5);
        topLp.setup (Biquad::Type::LowPass, fs, 13000.0, -3.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); lowShelf.reset(); presence.reset(); brightShelf.reset(); topLp.reset(); }
    void update() override
    {
        gain = pedalmath::dB (2.0f * boost);
        brightShelf.setup (Biquad::Type::HighShelf, sr, 3500.0, 0.0, bright ? 4.0 : 0.0);
    }
    float process (float x) noexcept override
    {
        float v = presence.process (lowShelf.process (inHp.process (x))) * gain;
        v = pedalmath::knee (v + 0.08f * v * v, 1.4f, 3.0f);                  // JFET: soft, a touch asymmetric
        return topLp.process (brightShelf.process (v)) * kCal;
    }
    static inline const float kCal = pedalmath::dB (-0.5f); // boost 0 = bypass loudness (measured)
private:
    double sr = 48000;
    OnePole inHp;
    Biquad lowShelf, presence, brightShelf, topLp;
    float gain = 1;
};

// DS-1 style: bright transistor booster, op-amp gain, hard diode clipping to ground, and a
// tone control that blends a low-pass and a high-pass (mid scoop around noon).
class OrangeOne : public Pedal
{
public:
    float dist = 5.0f, tone = 5.0f, level = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 100.0);
        preShelf.setup (Biquad::Type::HighShelf, fs, 1000.0, 0.0, 6.0);
        gainHp.setup (OnePole::Kind::HighPass, fs, 220.0);
        tLp.setup (OnePole::Kind::LowPass, fs, 500.0);
        tHp.setup (OnePole::Kind::HighPass, fs, 1200.0);
        postLp.setup (Biquad::Type::LowPass, fs, 6500.0, -3.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); preShelf.reset(); gainHp.reset(); tLp.reset(); tHp.reset(); postLp.reset(); }
    void update() override
    {
        g = pedalmath::dB (14.0f + 34.0f * pedalmath::audioTaper (dist / 10.0f) * 1.15f);
        t = tone / 10.0f;
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float pre = preShelf.process (inHp.process (x)) * 4.0f;          // transistor booster
        const float v = gainHp.process (pre) * g + pre;
        const float y = pedalmath::knee (v, 0.5f, 6.0f);                      // 1N4148 pair to ground
        const float tn = (1.0f - t) * tLp.process (y) * 1.6f + t * tHp.process (y);
        return postLp.process (tn) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-8.1f); // level knob at 5 = bypass loudness (measured)
private:
    double sr = 48000;
    OnePole inHp, gainHp, tLp, tHp;
    Biquad preShelf, postLp;
    float g = 10, t = 0.5f, outGain = 1;
};

// 1176LN style FET limiter. Fixed threshold: INPUT drives the signal into it, OUTPUT is the
// make-up. ATTACK (20 us .. 800 us) and RELEASE (50 ms .. 1.1 s) are fastest at 10, as on the
// original (knob clockwise = faster). RATIO 4 / 8 / 12 / 20 and "ALL" (all buttons in): a
// wider, harder knee that over-compresses peaks, with more FET grit. Release slows down after
// long, deep gain reduction (program dependent). The class A output stage adds a little
// warmth when driven.
class FetComp : public Pedal
{
public:
    float input = 5.0f, output = 5.0f, attack = 5.0f, release = 5.0f;
    int ratio = 0; // 0..4 = 4, 8, 12, 20, ALL
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 10.0);
        dcHp.setup (OnePole::Kind::HighPass, fs, 8.0);
        update(); reset();
    }
    void reset() override { env = 0.0f; grDb = 0.0f; hold = 0.0f; outMs = 0.0f; inHp.reset(); dcHp.reset(); }
    void update() override
    {
        const double atkSec = 800e-6 * std::pow (20.0 / 800.0, attack / 10.0);
        const double relSec = 1.1 * std::pow (0.05 / 1.1, release / 10.0);
        const bool all = ratio >= 4;
        atkCoef = (float) std::exp (-1.0 / ((all ? atkSec * 1.6 : atkSec) * sr));
        relCoef = (float) std::exp (-1.0 / (relSec * sr));
        slowCoef = (float) std::exp (-1.0 / (relSec * 2.5 * sr));
        envCoef = (float) std::exp (-1.0 / (0.0005 * sr));
        msCoef = (float) std::exp (-1.0 / (0.05 * sr));
        static constexpr float ratios[] { 4.0f, 8.0f, 12.0f, 20.0f, 20.0f };
        static constexpr float knees[]  { 10.0f, 7.0f, 5.0f, 3.0f, 10.0f };
        slope = 1.0f - 1.0f / ratios[std::clamp (ratio, 0, 4)];
        kneeDb = knees[std::clamp (ratio, 0, 4)];
        over = all ? 1.3f : 1.0f;
        grit = all ? 0.10f : 0.035f;
        inGain = pedalmath::dB ((input - 5.0f) * 4.0f + 6.0f);
        // output knob at 5 = about bypass loudness at INPUT 5, for every ratio (measured, averaged
        // over a quiet clean and two hot recordings: within about 3 dB, ALL within about 5 dB)
        static constexpr float calDb[] { 0.7f, 1.8f, 2.1f, 2.4f, 5.1f };
        outGain = pedalmath::dB ((output - 5.0f) * 4.0f + calDb[std::clamp (ratio, 0, 4)]);
    }
    float process (float x) noexcept override
    {
        const float v = inHp.process (x) * inGain;
        const float a = std::abs (v);
        env = a > env ? a : envCoef * env + (1.0f - envCoef) * a;            // peak detector
        const float levDb = 20.0f * std::log10 (env + 1e-9f);
        const float o = levDb - kThreshDb;
        float target = o <= -kneeDb * 0.5f ? 0.0f
                     : o >= kneeDb * 0.5f ? o * slope
                     : (o + kneeDb * 0.5f) * (o + kneeDb * 0.5f) / (2.0f * kneeDb) * slope;
        target *= over;
        if (target > grDb) grDb = atkCoef * grDb + (1.0f - atkCoef) * target;
        else
        {
            // program-dependent release: deep, sustained reduction recovers more slowly
            hold += 0.00002f * (std::min (grDb, 20.0f) / 20.0f - hold);
            const float c = relCoef + (slowCoef - relCoef) * std::clamp (hold * 1.5f, 0.0f, 1.0f);
            grDb = c * grDb + (1.0f - c) * target;
        }
        float y = v * pedalmath::dB (-grDb);
        const float d = grit * std::min (grDb, 20.0f) / 20.0f;               // FET: even harmonics
        y = dcHp.process (y + d * y * y * 2.0f);
        y = std::tanh (y * 0.7f) / 0.7f * outGain;                            // class A output stage
        outMs = msCoef * outMs + (1.0f - msCoef) * y * y;                     // for the output meter
        return y;
    }
    float gainReductionDb() const { return grDb; }
    float outputRmsDb() const { return 10.0f * std::log10 (outMs + 1e-12f); }
    static constexpr float kThreshDb = -14.0f;
private:
    double sr = 48000;
    OnePole inHp, dcHp;
    float env = 0, grDb = 0, hold = 0, atkCoef = 0, relCoef = 0, slowCoef = 0, envCoef = 0, msCoef = 0, outMs = 0;
    float slope = 0.75f, kneeDb = 10.0f, over = 1.0f, grit = 0.035f, inGain = 1, outGain = 1;
};

// Klon Centaur style overdrive. The GAIN pot is dual-ganged: as it goes up, the clean
// path is turned down and the mid-focused, germanium-diode clipped path up, so it stays
// open and touch-sensitive at low gain and gets thick at high gain. TREBLE is an active
// treble control, OUTPUT has lots of level on tap (a favourite clean boost too).
class GoldHorse : public Pedal
{
public:
    float gain = 4.0f, treble = 5.0f, output = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 20.0);
        driveHp.setup (OnePole::Kind::HighPass, fs, 380.0);    // the drive leg skips the lows
        driveLp.setup (OnePole::Kind::LowPass, fs, 3200.0);
        postLp.setup (OnePole::Kind::LowPass, fs, 5200.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); driveHp.reset(); driveLp.reset(); postLp.reset(); trebleShelf.reset(); }
    void update() override
    {
        const float k = gain / 10.0f;
        driveGain = pedalmath::dB (8.0f + 34.0f * std::pow (k, 1.2f));
        driveMix = 0.25f + 0.75f * k;
        cleanMix = 1.0f - 0.85f * k;
        trebleShelf.setup (Biquad::Type::HighShelf, sr, 1800.0, 0.0, (treble - 5.0f) * 2.4f);
        outGain = pedalmath::dB ((output - 5.0f) * 4.0f) * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        float d = driveLp.process (driveHp.process (in) * driveGain);
        d = pedalmath::knee (d + 0.02f, 0.32f, 2.2f) - pedalmath::knee (0.02f, 0.32f, 2.2f); // germanium diodes
        const float y = in * cleanMix * 1.6f + d * driveMix;
        return postLp.process (trebleShelf.process (y)) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-6.9f); // output knob at 5 = bypass loudness (measured)
private:
    double sr = 48000;
    OnePole inHp, driveHp, driveLp, postLp;
    Biquad trebleShelf;
    float driveGain = 10, driveMix = 0.5f, cleanMix = 0.6f, outGain = 1;
};

// Big Muff Pi style fuzz: two cascaded clipping stages for the long, thick sustain, and
// the passive TONE control that crossfades a low-pass and a high-pass (the famous mid
// scoop at 12 o'clock). SUSTAIN sets the gain, VOLUME the level.
class BigPi : public Pedal
{
public:
    float volume = 5.0f, tone = 5.0f, sustain = 6.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 70.0);
        s1Hp.setup (OnePole::Kind::HighPass, fs, 110.0);
        s1Lp.setup (OnePole::Kind::LowPass, fs, 4000.0);
        s2Hp.setup (OnePole::Kind::HighPass, fs, 90.0);
        s2Lp.setup (OnePole::Kind::LowPass, fs, 3000.0);
        toneLp.setup (OnePole::Kind::LowPass, fs, 450.0);
        toneHp.setup (OnePole::Kind::HighPass, fs, 1100.0);
        update(); reset();
    }
    void reset() override { for (auto* f : { &inHp, &s1Hp, &s1Lp, &s2Hp, &s2Lp, &toneLp, &toneHp }) f->reset(); }
    void update() override
    {
        g1 = pedalmath::dB (8.0f + 36.0f * pedalmath::audioTaper (sustain / 10.0f) + 6.0f * sustain / 10.0f);
        t = tone / 10.0f;
        outGain = pedalmath::dB ((volume - 5.0f) * 4.0f) * kCal;
    }
    float process (float x) noexcept override
    {
        float v = s1Hp.process (inHp.process (x) * g1);
        v = s1Lp.process (pedalmath::knee (v, 0.5f, 2.5f));                    // stage 1 diodes
        v = s2Hp.process (v * 18.0f);
        v = s2Lp.process (pedalmath::knee (v + 0.04f, 0.55f, 3.0f) - pedalmath::knee (0.04f, 0.55f, 3.0f)); // stage 2
        const float y = toneLp.process (v) * (1.0f - t) * 1.25f + toneHp.process (v) * t;   // tone crossfade
        return y * outGain;
    }
    static inline const float kCal = pedalmath::dB (-8.7f); // volume knob at 5 = bypass loudness (measured)
private:
    double sr = 48000;
    OnePole inHp, s1Hp, s1Lp, s2Hp, s2Lp, toneLp, toneHp;
    float g1 = 10, t = 0.5f, outGain = 1;
};

// BOSS DM-2 style analog (bucket-brigade) delay: 20-300 ms, warm, darkening repeats.
// REPEAT RATE sets the time (turning it while repeats ring makes the pitch sweep, as on the
// original), ECHO the level of the repeats, INTENSITY the feedback (near the top it runs away
// into self-oscillation). The bandwidth narrows as the delay gets longer, like a BBD's clock,
// with a little wow and soft saturation in the loop. The dry signal passes unchanged.
class PinkEcho : public Pedal
{
public:
    float rate = 5.0f, echo = 4.0f, intensity = 3.0f;
    void prepare (double fs) override
    {
        sr = fs;
        int size = 1;
        while (size < (int) (0.34 * fs) + 8) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        dcHp.setup (OnePole::Kind::HighPass, fs, 60.0);
        update(); reset();
        delaySamples = targetDelay;
    }
    void reset() override
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        lp1.reset(); lp2.reset(); outLp.reset(); dcHp.reset();
        wPos = 0; wow = 0.0;
        delaySamples = targetDelay;
    }
    void update() override
    {
        const double ms = 20.0 + 280.0 * std::pow (rate / 10.0f, 1.3);
        targetDelay = ms * 0.001 * sr;
        const double bw = std::clamp (5200.0 * std::pow (20.0 / ms, 0.32), 1800.0, 5200.0);   // BBD clock
        lp1.setup (OnePole::Kind::LowPass, sr, bw);
        lp2.setup (OnePole::Kind::LowPass, sr, bw * 1.3);
        outLp.setup (OnePole::Kind::LowPass, sr, bw * 1.1);
        wet = 1.1f * std::pow (echo / 10.0f, 1.4f);
        fb = 1.08f * std::pow (intensity / 10.0f, 0.8f);
        glide = (float) (1.0 - std::exp (-1.0 / (0.12 * sr)));   // delay time follows the knob smoothly
        wowInc = 2.0 * kPi * 0.55 / sr;
    }
    float process (float x) noexcept override
    {
        delaySamples += (targetDelay - delaySamples) * glide;
        wow += wowInc; if (wow > 2.0 * kPi) wow -= 2.0 * kPi;
        const double d = std::clamp (delaySamples * (1.0 + 0.0025 * std::sin (wow)), 2.0, (double) mask - 2.0);
        const double rp = (double) wPos - d;
        const int i0 = (int) std::floor (rp);
        const float fr = (float) (rp - i0);
        const float a = buf[(size_t) (i0 & mask)], b = buf[(size_t) ((i0 + 1) & mask)];
        const float tap = lp2.process (lp1.process (a + (b - a) * fr));
        buf[(size_t) wPos] = dcHp.process (std::tanh ((x + tap * fb) * 0.9f) / 0.9f);   // compander / BBD headroom
        wPos = (wPos + 1) & mask;
        return x + outLp.process (tap) * wet;
    }
private:
    double sr = 48000, delaySamples = 0, targetDelay = 0, wow = 0, wowInc = 0;
    std::vector<float> buf;
    int mask = 0, wPos = 0;
    OnePole lp1, lp2, outLp, dcHp;
    float wet = 0.4f, fb = 0.3f, glide = 0.001f;
};

// BOSS GE-7 style 7-band graphic EQ: 100 / 200 / 400 / 800 / 1.6k / 3.2k / 6.4k Hz, each
// +-15 dB (slider at 5 = flat), and a LEVEL slider (+-15 dB). Clean and flat when centred.
class WhiteSeven : public Pedal
{
public:
    static constexpr int kBands = 7;
    static constexpr double kFreq[kBands] { 100.0, 200.0, 400.0, 800.0, 1600.0, 3200.0, 6400.0 };
    float band[kBands] { 5, 5, 5, 5, 5, 5, 5 };
    float level = 5.0f;
    static float toDb (float k) { return (k - 5.0f) * 3.0f; }   // slider 0..10 -> -15..+15 dB
    void prepare (double fs) override { sr = fs; for (auto& b : last) b = 999.0f; update(); reset(); }
    void reset() override { for (auto& f : eq) f.reset(); }
    void update() override
    {
        for (int i = 0; i < kBands; ++i)
            if (band[i] != last[i])
            {
                last[i] = band[i];
                // the GE-7's gyrator bands get a little narrower as they are pushed further
                const double dB = toDb (band[i]);
                eq[i].setup (Biquad::Type::Peaking, sr, kFreq[i], 0.9 + 0.035 * std::abs (dB), dB);
                active[i] = std::abs (dB) > 0.01;
            }
        outGain = pedalmath::dB (toDb (level));
    }
    float process (float x) noexcept override
    {
        for (int i = 0; i < kBands; ++i) if (active[i]) x = eq[i].process (x);
        return x * outGain;
    }
private:
    double sr = 48000;
    Biquad eq[kBands];
    bool active[kBands] {};
    float last[kBands] {};
    float outGain = 1;
};

// Cry Baby style wah: the inductor / transistor circuit is a resonant band-pass that sweeps
// from about 420 Hz (heel down) to 2.2 kHz (toe down), narrow at the heel and wider at the
// toe, with some low end leaking through. PEDAL = rocker position (automate it, or map a MIDI
// expression pedal to it). AUTO (0 = off) turns it into an envelope wah: picking harder
// opens it from where the PEDAL is set.
class BlackWah : public Pedal
{
public:
    float pedal = 5.0f, autoAmt = 0.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 40.0);
        outLp.setup (OnePole::Kind::LowPass, fs, 9000.0);
        envAtt = (float) (1.0 - std::exp (-1.0 / (0.004 * fs)));
        envRel = (float) (1.0 - std::exp (-1.0 / (0.12 * fs)));
        posGlide = (float) (1.0 - std::exp (-1.0 / (0.012 * fs)));
        update(); reset();
        pos = target;
        design (pos);
    }
    void reset() override { ic1 = ic2 = 0.0f; env = 0.0f; inHp.reset(); outLp.reset(); pos = target; counter = 0; }
    void update() override { target = std::clamp (pedal / 10.0f, 0.0f, 1.0f); amt = std::clamp (autoAmt / 10.0f, 0.0f, 1.0f); }
    float process (float xin) noexcept override
    {
        const float x = inHp.process (xin);
        float want = target;
        if (amt > 0.0f)
        {
            const float a = std::abs (x);
            env += (a > env ? envAtt : envRel) * (a - env);
            want = std::min (1.0f, target + amt * std::min (1.0f, env * 14.0f));
        }
        pos += posGlide * (want - pos);
        if (++counter >= 8) { counter = 0; design (pos); }
        // TPT state-variable filter
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        const float bp = v1, lp = v2;
        float y = bp * peak + lp * kLeak;
        y = std::tanh (y * 0.8f) / 0.8f;                      // the transistor stage when pushed
        return outLp.process (y) * kCal;
    }
    static constexpr float kLeak = 0.28f;
    static inline const float kCal = pedalmath::dB (4.5f); // mid position = about bypass loudness (measured)
private:
    void design (float p)
    {
        const double fc = 420.0 * std::pow (2200.0 / 420.0, (double) p);
        const double q = 7.0 - 3.5 * p;                       // narrow heel, wider toe
        const double g = std::tan (kPi * std::min (fc, sr * 0.45) / sr), k = 1.0 / q;
        a1 = (float) (1.0 / (1.0 + g * (g + k)));
        a2 = (float) (g * a1);
        a3 = (float) (g * a2);
        peak = (float) (k * (2.2 + 1.6 * p));                 // band-pass normalised to 0 dB, then the peak level
    }
    double sr = 48000;
    OnePole inHp, outLp;
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, peak = 1;
    float pos = 0.5f, target = 0.5f, amt = 0, env = 0, envAtt = 0, envRel = 0, posGlide = 0.001f;
    int counter = 0;
};

// OC-2 style analog octaver: the input is low-passed, squared up (with hysteresis) and fed
// to two flip-flops (one and two octaves down). Each flip-flop flips the polarity of the
// low-passed signal, so the octaves keep the note's own envelope and a warm, slightly
// synthy tone. Tracks single notes; chords and high notes make it glitch like the original.
class BlueOctave : public Pedal
{
public:
    float oct2 = 0.0f, oct1 = 5.0f, direct = 5.0f;
    void prepare (double fs) override
    {
        trackHp.setup (OnePole::Kind::HighPass, fs, 60.0);
        trackLp1.setup (Biquad::Type::LowPass, fs, 320.0, -3.0);
        trackLp2.setup (Biquad::Type::LowPass, fs, 320.0, -3.0);
        sub1Lp.setup (Biquad::Type::LowPass, fs, 900.0, -3.0);
        sub2Lp.setup (Biquad::Type::LowPass, fs, 600.0, -3.0);
        dcHp.setup (OnePole::Kind::HighPass, fs, 20.0);
        envAtt = (float) (1.0 - std::exp (-1.0 / (0.002 * fs)));
        envRel = (float) (1.0 - std::exp (-1.0 / (0.06 * fs)));
        update(); reset();
    }
    void reset() override
    {
        trackHp.reset(); trackLp1.reset(); trackLp2.reset(); sub1Lp.reset(); sub2Lp.reset(); dcHp.reset();
        env = 0.0f; sq = false; ff1 = ff2 = 1.0f; gate = 0.0f;
    }
    void update() override
    {
        auto lvl = [] (float k) { return 2.83f * std::pow (std::clamp (k / 10.0f, 0.0f, 1.0f), 1.5f); };   // 5 = unity
        gDirect = lvl (direct); g1 = lvl (oct1) * kSubCal; g2 = lvl (oct2) * kSubCal;
    }
    float process (float x) noexcept override
    {
        const float t = trackLp2.process (trackLp1.process (trackHp.process (x)));
        const float a = std::abs (t);
        env += (a > env ? envAtt : envRel) * (a - env);
        // Schmitt trigger; each rising edge clocks the first flip-flop, its rising edge the second
        const float h = 0.25f * env;
        if (! sq && t > h)       { sq = true; ff1 = -ff1; if (ff1 > 0.0f) ff2 = -ff2; }
        else if (sq && t < -h)   sq = false;
        // the octave output fades out on quiet signals instead of chattering
        const float want = env > 0.004f ? 1.0f : 0.0f;
        gate += (want > gate ? 0.01f : 0.0005f) * (want - gate);
        const float s1 = sub1Lp.process (t * ff1) * gate;
        const float s2 = sub2Lp.process (t * ff2) * gate;
        return x * gDirect + dcHp.process (s1 * g1 + s2 * g2);
    }
    static inline const float kSubCal = pedalmath::dB (6.0f); // an octave knob at 5 about as loud as DIRECT at 5 (measured)
private:
    OnePole trackHp, dcHp;
    Biquad trackLp1, trackLp2, sub1Lp, sub2Lp;
    float env = 0, envAtt = 0, envRel = 0, ff1 = 1, ff2 = 1, gate = 0;
    float gDirect = 1, g1 = 1, g2 = 0;
    bool sq = false;
};

//==============================================================================
// The board: up to 4 slots, wired left to right. Each slot holds one pedal type (or is
// empty), can be switched on/off without clicks (10 ms fade), and crossfades when its
// pedal type changes.
namespace PedalType { constexpr int Empty = 0, Comp = 1, Fuzz = 2, OD = 3, Boost = 4, Dist = 5, Fet = 6,
                      Klon = 7, Muff = 8, Delay = 9, Geq = 10, Wah = 11,
                      Octave = 12, Count = 13; }

class PedalSlot
{
public:
    SqueezeComp comp; RoundFuzz fuzz; Green808 od; SilverBoost boost; OrangeOne ds; FetComp fet;
    GoldHorse klon; BigPi muff; PinkEcho delay; WhiteSeven geq; BlackWah wah; BlueOctave oct;

    void prepare (double fs)
    {
        for (auto* p : all()) p->prepare (fs);
        fadeStep = (float) (1.0 / (0.01 * fs));
        prevType = type; xfade = 1.0f;
        mix = (on && type != PedalType::Empty) ? 1.0f : 0.0f;
    }
    void reset() { for (auto* p : all()) p->reset(); }

    // Knobs in pedalDefs order (k[0..7]); bright = Silver Boost "Bright" switch;
    // ratio = FET 76 ratio button (0..4).
    void set (int newType, bool isOn, const float* k, int bright, int ratio = 0)
    {
        if (newType != type)
        {
            prevType = type; type = newType; xfade = 0.0f;
            if (Pedal* p = get (type)) p->reset();
        }
        on = isOn;
        comp.output = k[0]; comp.sensitivity = k[1];
        fuzz.volume = k[0]; fuzz.fuzz = k[1];
        od.drive = k[0]; od.tone = k[1]; od.level = k[2];
        boost.boost = k[0]; boost.bright = bright;
        ds.level = k[0]; ds.tone = k[1]; ds.dist = k[2];
        fet.input = k[0]; fet.output = k[1]; fet.attack = k[2]; fet.release = k[3]; fet.ratio = ratio;
        klon.gain = k[0]; klon.treble = k[1]; klon.output = k[2];
        muff.volume = k[0]; muff.tone = k[1]; muff.sustain = k[2];
        delay.rate = k[0]; delay.echo = k[1]; delay.intensity = k[2];
        for (int b = 0; b < WhiteSeven::kBands; ++b) geq.band[b] = k[b];
        geq.level = k[7];
        wah.pedal = k[0]; wah.autoAmt = k[1];
        oct.oct2 = k[0]; oct.direct = k[1]; oct.oct1 = k[2];
        for (auto* p : all()) p->update();
    }

    bool idle() const { return mix <= 0.0f && ! (on && type != PedalType::Empty); }
    // FET 76 gain reduction for the meter (dB, 0 when another pedal or off).
    float gainReductionDb() const { return type == PedalType::Fet ? fet.gainReductionDb() * mix : 0.0f; }
    // FET 76 output level (RMS dBFS) for the meter's +4 / +8 settings.
    float outputRmsDb() const { return type == PedalType::Fet && mix > 0.0f ? fet.outputRmsDb() : -120.0f; }

    void process (float* x, int n) noexcept
    {
        const bool want = on && type != PedalType::Empty;
        Pedal* cur = get (type);
        Pedal* prev = get (prevType);
        if (want && mix >= 1.0f && xfade >= 1.0f && cur != nullptr)
        {
            for (int i = 0; i < n; ++i) x[i] = cur->process (x[i]);
            return;
        }
        for (int i = 0; i < n; ++i)
        {
            mix = std::clamp (mix + (want ? fadeStep : -fadeStep), 0.0f, 1.0f);
            xfade = std::min (1.0f, xfade + fadeStep);
            const float dry = x[i];
            const float a = cur  != nullptr ? cur->process (dry)  : dry;
            const float b = (xfade < 1.0f && prev != nullptr) ? prev->process (dry) : dry;
            const float wet = xfade < 1.0f ? a * xfade + b * (1.0f - xfade) : a;
            x[i] = dry + mix * (wet - dry);
        }
        if (mix <= 0.0f) reset();
    }

private:
    std::array<Pedal*, 12> all() { return { &comp, &fuzz, &od, &boost, &ds, &fet, &klon, &muff, &delay, &geq, &wah, &oct }; }
    Pedal* get (int t)
    {
        switch (t) { case PedalType::Comp: return &comp; case PedalType::Fuzz: return &fuzz; case PedalType::OD: return &od;
                     case PedalType::Boost: return &boost; case PedalType::Dist: return &ds; case PedalType::Fet: return &fet;
                     case PedalType::Klon: return &klon; case PedalType::Muff: return &muff; case PedalType::Delay: return &delay;
                     case PedalType::Geq: return &geq; case PedalType::Wah: return &wah; case PedalType::Octave: return &oct;
                     default: return nullptr; }
    }
    int type = PedalType::Empty, prevType = PedalType::Empty;
    bool on = true;
    float mix = 0.0f, xfade = 1.0f, fadeStep = 0.001f;
};

class PedalBoard
{
public:
    static constexpr int kSlots = 4;
    PedalSlot slot[kSlots];
    void prepare (double fs) { for (auto& s : slot) s.prepare (fs); }
    void reset() { for (auto& s : slot) s.reset(); }
    // True when no slot is active: the board is skipped entirely (bit-exact bypass).
    bool idle() const { for (auto& s : slot) if (! s.idle()) return false; return true; }
    void process (float* x, int n) noexcept { for (auto& s : slot) if (! s.idle()) s.process (x, n); }
};

} // namespace amp
