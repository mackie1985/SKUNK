#pragma once
// Stomp boxes in front of the amp (STOMP page). JUCE-free; runs at the oversampled rate,
// before the amp model. The pedals:
//
//   Squeeze (OTA compressor, "Dyna Comp" style), Round Fuzz (germanium "Fuzz Face" style),
//   Green 808 (TS-808 style overdrive), Silver Boost (EP Booster style JFET boost),
//   Orange One (DS-1 style distortion), FET 76 (1176LN style FET compressor), Gold Horse
//   (Klon Centaur style overdrive), Big Pi (Big Muff Pi style fuzz), Pink Echo (DM-2 style delay),
//   White Seven (GE-7 style graphic EQ), Black Wah (Cry Baby style wah), Blue Octave (OC-2 style octaver),
//   Aqua Chorus (CE-2), Purple Flange (BF-2), Orange Phase (Phase 90), Swirl Vibe (Uni-Vibe),
//   Chrome Filter (Mu-Tron III envelope filter), White Hush (NS-2 noise suppressor).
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

// Short modulated delay line (BBD-style chorus / flanger), linear interpolation.
class BbdLine
{
public:
    void prepare (double fs, double maxMs)
    {
        size = 1; while (size < (int) (fs * maxMs / 1000.0) + 4) size <<= 1;
        buf.assign ((size_t) size, 0.0f); w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & (size - 1); }
    float read (float delaySamples) const noexcept   // after push: delay 1 = the newest sample
    {
        const float d = std::clamp (delaySamples, 1.0f, (float) (size - 3));
        const int i = (int) d; const float f = d - (float) i;
        const float a = buf[(size_t) ((w - i) & (size - 1))], b = buf[(size_t) ((w - i - 1) & (size - 1))];
        return a + (b - a) * f;
    }
private:
    std::vector<float> buf; int size = 1, w = 0;
};

// Triangle LFO, 0..1.
struct PedalTriLfo
{
    double ph = 0.0, inc = 0.0;
    void setRate (double hz, double fs) { inc = hz / fs; }
    float next() noexcept { ph += inc; if (ph >= 1.0) ph -= 1.0; return (float) (ph < 0.5 ? ph * 2.0 : 2.0 - ph * 2.0); }
};

// CE-2 style chorus: one BBD line, about 4 ms, swept by a triangle LFO, mixed 50/50 with the
// dry signal. RATE 0.3 - 6 Hz, DEPTH = sweep width. The wet path is band-limited like a BBD.
class AquaChorus : public Pedal
{
public:
    float rate = 4.0f, depth = 5.0f;
    void prepare (double fs) override
    {
        sr = fs; line.prepare (fs, 20.0);
        wetLp.setup (Biquad::Type::LowPass, fs, 6500.0, -3.0);
        update(); reset();
    }
    void reset() override { line.reset(); wetLp.reset(); }
    void update() override
    {
        lfo.setRate (0.3 * std::pow (20.0, rate / 10.0), sr);
        baseMs = 4.0f; sweepMs = 0.2f + 3.2f * depth / 10.0f;
    }
    float process (float x) noexcept override
    {
        line.push (x);
        const float d = (baseMs + sweepMs * (lfo.next() - 0.5f)) * (float) sr / 1000.0f;
        const float wet = wetLp.process (line.read (d));
        return (x + wet) * 0.72f;    // CE-2: dry + wet, about unity loudness
    }
private:
    double sr = 48000; BbdLine line; PedalTriLfo lfo; Biquad wetLp;
    float baseMs = 4, sweepMs = 1;
};

// BF-2 style flanger: a short BBD line (0.4 - 7 ms) with feedback (RES) and a slow triangle
// sweep. MANUAL sets where the notches sit (higher = shorter delay), DEPTH how far they move.
class PurpleFlange : public Pedal
{
public:
    float manual = 5.0f, depth = 5.0f, rate = 3.0f, res = 5.0f;
    void prepare (double fs) override
    {
        sr = fs; line.prepare (fs, 20.0);
        wetLp.setup (Biquad::Type::LowPass, fs, 7000.0, -3.0);
        update(); reset();
    }
    void reset() override { line.reset(); wetLp.reset(); fb = 0.0f; }
    void update() override
    {
        lfo.setRate (0.05 * std::pow (100.0, rate / 10.0), sr);   // 0.05 .. 5 Hz
        centreMs = (float) (7.0 * std::pow (0.4 / 7.0, manual / 10.0));
        sweep = depth / 10.0f;
        feedback = 0.85f * res / 10.0f;
    }
    float process (float x) noexcept override
    {
        line.push (x + fb * feedback);
        const float l = lfo.next();
        const float ms = centreMs * std::pow (4.0f, sweep * (l - 0.5f));    // sweeps up to 2x either way
        const float wet = wetLp.process (line.read (std::max (0.2f, ms) * (float) sr / 1000.0f));
        fb = std::tanh (wet);
        return (x + wet) * 0.62f;
    }
private:
    double sr = 48000; BbdLine line; PedalTriLfo lfo; Biquad wetLp;
    float centreMs = 2, sweep = 0.5f, feedback = 0.4f, fb = 0;
};

// Phase 90 style phaser: four JFET all-pass stages swept by an LFO, mixed with the dry
// signal (two notches), a little feedback. One knob: SPEED (0.1 - 8 Hz).
class OrangePhase : public Pedal
{
public:
    float speed = 3.0f;
    void prepare (double fs) override { sr = fs; update(); reset(); }
    void reset() override { for (auto& z : st) z = 0.0f; fb = 0.0f; counter = 0; a = 0.0f; }
    void update() override { lfo.setRate (0.1 * std::pow (80.0, speed / 10.0), sr); }
    float process (float x) noexcept override
    {
        const float l = lfo.next();
        if (++counter >= 8)
        {
            counter = 0;
            const double fc = 250.0 * std::pow (7.0, (double) (l * l * (3.0f - 2.0f * l)));   // 250 Hz .. 1.75 kHz, smoothed
            const double t = std::tan (kPi * fc / sr);
            a = (float) ((t - 1.0) / (t + 1.0));
        }
        float y = x + fb * 0.3f;
        for (auto& z : st) { const float o = a * y + z; z = y - a * o; y = o; }
        fb = y;
        return (x + y) * 0.75f;
    }
private:
    double sr = 48000; PedalTriLfo lfo; float st[4] {}; float a = 0, fb = 0; int counter = 0;
};

// BOSS TR-2 style tremolo: an LFO drives a VCA. RATE about 1 - 12 Hz, WAVE morphs the LFO
// from a rounded triangle (smooth throb) to nearly square (choppy on / off), DEPTH from no
// change to almost silent at the bottom of each cycle. The peaks stay at unity, as on the
// original; a 1 ms slew keeps the square edges from clicking.
class MintTrem : public Pedal
{
public:
    float rate = 5.0f, wave = 3.0f, depth = 6.0f;
    void prepare (double fs) override
    {
        sr = fs;
        slew = (float) (1.0 - std::exp (-1.0 / (0.001 * fs)));
        update(); reset();
    }
    void reset() override { lfo.ph = 0.0; g = 1.0f; }
    void update() override
    {
        lfo.setRate (std::pow (12.0, rate / 10.0), sr);
        const float w = std::clamp (wave / 10.0f, 0.0f, 1.0f);
        steep = 1.2f + 14.0f * w * std::sqrt (w);
        norm = 1.0f / std::tanh (steep);
        d = 0.97f * std::clamp (depth / 10.0f, 0.0f, 1.0f);
    }
    float process (float x) noexcept override
    {
        const float tri = lfo.next();                                            // 0 .. 1 .. 0
        const float shape = 0.5f + 0.5f * std::tanh (steep * (2.0f * tri - 1.0f)) * norm;   // 0 .. 1
        g += slew * ((1.0f - d * (1.0f - shape)) - g);
        return x * g;
    }
private:
    double sr = 48000; PedalTriLfo lfo;
    float steep = 2.0f, norm = 1.0f, d = 0.0f, g = 1.0f, slew = 0.02f;
};

// Uni-Vibe style: four all-pass stages with very different capacitors share one light
// dependent resistor, lit by a lamp driven from the LFO. The lamp heats fast and cools slowly
// and the LDR is non-linear, so the throb is lopsided, not a sine. CHORUS mixes the dry
// signal in (VIBRATO knob below 5); VIBRATO is the shifted signal alone (5 and up).
class SwirlVibe : public Pedal
{
public:
    float speed = 4.0f, intensity = 6.0f, volume = 5.0f, vibrato = 0.0f;
    void prepare (double fs) override
    {
        sr = fs;
        lampUp = (float) (1.0 - std::exp (-1.0 / (0.012 * fs)));
        lampDown = (float) (1.0 - std::exp (-1.0 / (0.070 * fs)));
        update(); reset();
    }
    void reset() override { for (auto& z : st) z = 0.0f; lamp = 0.0f; counter = 0; }
    void update() override
    {
        lfoInc = 0.5 * std::pow (24.0, speed / 10.0) / sr;   // 0.5 .. 12 Hz
        depth = 0.25f + 0.75f * intensity / 10.0f;
        gain = 1.5f * pedalmath::dB ((volume - 5.0f) * 2.4f);   // 5 = about bypass loudness (measured), +/-12 dB
        vib = vibrato >= 5.0f;
    }
    float process (float x) noexcept override
    {
        ph += lfoInc; if (ph >= 1.0) ph -= 1.0;
        const float drive = 0.5f + 0.5f * (float) std::sin (2.0 * kPi * ph);
        const float want = 1.0f - depth + depth * drive;                     // lamp current
        lamp += (want > lamp ? lampUp : lampDown) * (want - lamp);
        if (++counter >= 8)
        {
            counter = 0;
            const double R = 8e3 * std::pow (120e3 / 8e3, 1.0 - std::pow ((double) lamp, 1.5));   // LDR: bright = low R
            static constexpr double C[4] { 15e-9, 220e-9, 470e-12, 4.7e-9 };
            for (int i = 0; i < 4; ++i)
            {
                const double fc = std::min (1.0 / (2.0 * kPi * R * C[i]), sr * 0.45);
                const double t = std::tan (kPi * fc / sr);
                a[i] = (float) ((t - 1.0) / (t + 1.0));
            }
        }
        float y = x;
        for (int i = 0; i < 4; ++i) { const float o = a[i] * y + st[i]; st[i] = y - a[i] * o; y = o; }
        const float out = vib ? y : (x + y) * 0.5f;
        return std::tanh (out * gain * 0.8f) / 0.8f;
    }
private:
    double sr = 48000, ph = 0.0, lfoInc = 0.0;
    float st[4] {}, a[4] {}, lamp = 0, lampUp = 0, lampDown = 0, depth = 0.7f, gain = 1;
    bool vib = false; int counter = 0;
};

// Mu-Tron III style envelope filter: a state-variable filter whose frequency follows how
// hard you play. MODE = low-pass / band-pass / high-pass, PEAK = resonance, GAIN = input level
// into the envelope, RANGE switch = low or high sweep, DRIVE switch = sweep up (normal) or down.
class ChromeFilter : public Pedal
{
public:
    float sens = 5.0f, peak = 6.0f, range = 0.0f, mode = 5.0f, drive = 10.0f;
    void prepare (double fs) override
    {
        sr = fs;
        att = (float) (1.0 - std::exp (-1.0 / (0.004 * fs)));
        rel = (float) (1.0 - std::exp (-1.0 / (0.090 * fs)));
        update(); reset();
    }
    void reset() override { ic1 = ic2 = 0.0f; env = 0.0f; counter = 0; design (down ? 1.0f : 0.0f); }
    void update() override
    {
        envGain = 4.0f * std::pow (10.0f, (sens - 5.0f) / 10.0f);   // +/-10 dB around x4
        q = 0.8f + 9.0f * std::pow (peak / 10.0f, 1.5f);
        const bool high = range >= 5.0f;
        lowHz = high ? 300.0f : 150.0f; topHz = high ? 4500.0f : 1500.0f;   // RANGE: LOW / HIGH
        down = drive < 5.0f;                                              // DRIVE: DOWN sweeps the other way
        md = mode < 3.3f ? 0 : mode < 6.7f ? 1 : 2;
    }
    float process (float x) noexcept override
    {
        const float a = std::abs (x) * envGain;
        env += (a > env ? att : rel) * (a - env);
        if (++counter >= 8) { counter = 0; const float e = std::min (1.0f, env); design (down ? 1.0f - e : e); }
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        const float lp = v2, bp = v1 * kq, hp = x - kq * v1 - v2;
        const float y = md == 0 ? lp * 1.4f : md == 1 ? bp * 8.0f : hp * 1.4f;   // the band-pass is the quiet one (level-matched, measured)
        return std::tanh (y * 0.9f) / 0.9f;
    }
private:
    void design (float e)
    {
        const double fc = lowHz * std::pow ((double) topHz / lowHz, (double) e);
        const double g = std::tan (kPi * std::min (fc, sr * 0.45) / sr);
        kq = 1.0f / q;
        a1 = (float) (1.0 / (1.0 + g * (g + kq))); a2 = (float) (g * a1); a3 = (float) (g * a2);
    }
    double sr = 48000;
    float ic1 = 0, ic2 = 0, a1 = 1, a2 = 0, a3 = 0, kq = 1, q = 2, env = 0, att = 0, rel = 0, envGain = 4, topHz = 1500, lowHz = 150;
    int md = 1, counter = 0; bool down = false;
};

// NS-2 style noise suppressor: a smooth downward expander on its own input. THRESHOLD
// (-80 .. -20 dBFS) sets where it starts to close, DECAY how slowly it closes (20 ms .. 1.2 s).
class WhiteHush : public Pedal
{
public:
    float threshold = 4.0f, decay = 5.0f;
    void prepare (double fs) override { sr = fs; envRel = (float) (1.0 - std::exp (-1.0 / (0.010 * fs))); update(); reset(); }
    void reset() override { env = 0.0f; g = 1.0f; }
    void update() override
    {
        thr = pedalmath::dB (-80.0f + 6.0f * threshold);
        const double decS = 0.02 * std::pow (60.0, decay / 10.0);
        gRel = (float) (1.0 - std::exp (-1.0 / (decS * sr)));
        gAtt = (float) (1.0 - std::exp (-1.0 / (0.0007 * sr)));
    }
    float process (float x) noexcept override
    {
        const float a = std::abs (x);
        env = a > env ? a : env + envRel * (a - env);              // peak follower
        const float r = env / thr;
        const float want = r >= 1.0f ? 1.0f : std::max (1e-4f, r * r * r);   // 1:4 expander below the threshold
        g += (want > g ? gAtt : gRel) * (want - g);
        return x * g;
    }
private:
    double sr = 48000;
    float env = 0, g = 1, thr = 0.001f, envRel = 0, gAtt = 0, gRel = 0;
};

// SD-1 style overdrive: the Tube Screamer's mid-hump op-amp stage, but with asymmetric clipping
// (two diodes one way, one the other), so it is a bit brighter and grittier. LEVEL, TONE, DRIVE.
class YellowOne : public Pedal
{
public:
    float level = 5.0f, tone = 5.0f, drive = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 30.0);
        midHp.setup (OnePole::Kind::HighPass, fs, 720.0);
        fixLp.setup (OnePole::Kind::LowPass, fs, 7000.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); midHp.reset(); fbLp.reset(); fixLp.reset(); toneShelf.reset(); }
    void update() override
    {
        const double r = 10e3 + 1e6 * pedalmath::audioTaper (drive / 10.0f);
        g = (float) (r / 4.7e3);
        fbLp.setup (OnePole::Kind::LowPass, sr, 1.0 / (2.0 * kPi * r * 51e-12));
        toneShelf.setup (Biquad::Type::HighShelf, sr, 1400.0, 0.0, -12.0 + 2.2 * tone);
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        const float v = fbLp.process (midHp.process (in) * g);
        // asymmetric: the positive side clips at one diode drop, the negative at two
        const float c = v >= 0.0f ? pedalmath::knee (v, 0.5f, 2.5f) : pedalmath::knee (v, 0.85f, 2.5f);
        return fixLp.process (toneShelf.process (in + c)) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-12.0f);
private:
    double sr = 48000;
    OnePole inHp, midHp, fbLp, fixLp;
    Biquad toneShelf;
    float g = 10, outGain = 1;
};

// BD-2 style overdrive: two discrete op-amp gain stages with soft, slightly asymmetric
// clipping, full-range (no mid hump), very touch sensitive; TONE is a wide treble control.
class BlueDrive : public Pedal
{
public:
    float level = 5.0f, tone = 5.0f, gain = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 90.0);
        midHp.setup (OnePole::Kind::HighPass, fs, 40.0);
        lp.setup (Biquad::Type::LowPass, fs, 7500.0, -3.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); midHp.reset(); lp.reset(); toneShelf.reset(); }
    void update() override
    {
        g1 = pedalmath::dB (6.0f + 24.0f * gain / 10.0f);
        g2 = pedalmath::dB (2.0f + 18.0f * gain / 10.0f);
        toneShelf.setup (Biquad::Type::HighShelf, sr, 1800.0, 0.0, -12.0 + 2.4 * tone);
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        float v = inHp.process (x) * g1;
        v = std::tanh (v + 0.12f) - 0.1194f;                      // stage 1, a touch asymmetric
        v = midHp.process (v) * g2;
        v = std::tanh (v * 0.8f) / 0.8f;                          // stage 2
        return lp.process (toneShelf.process (v)) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-12.0f);
private:
    double sr = 48000;
    OnePole inHp, midHp;
    Biquad lp, toneShelf;
    float g1 = 4, g2 = 2, outGain = 1;
};

// ProCo RAT style distortion: an LM308 op-amp with up to about +67 dB of gain that rises
// with frequency, its slow slew rate rolling off the top as the gain goes up, into two
// 1N914 diodes to ground (hard clipping). FILTER is a low-pass: turning it UP makes it darker.
class Rodent : public Pedal
{
public:
    float distortion = 5.0f, filter = 4.0f, volume = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 30.0);
        leg1.setup (OnePole::Kind::HighPass, fs, 60.0);     // 560R + 4.7u
        leg2.setup (OnePole::Kind::HighPass, fs, 1500.0);   // 47R + 2.2u
        dcHp.setup (OnePole::Kind::HighPass, fs, 20.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); leg1.reset(); leg2.reset(); gbw.reset(); dcHp.reset(); filt.reset(); }
    void update() override
    {
        const float r = 100e3f * pedalmath::audioTaper (distortion / 10.0f);
        a1 = r / 560.0f; a2 = r / 47.0f;
        const double gainNow = 1.0 + (double) a2;
        gbw.setup (OnePole::Kind::LowPass, sr, std::clamp (1.0e6 / gainNow * 0.6, 3000.0, 20000.0));   // LM308 bandwidth
        filt.setup (OnePole::Kind::LowPass, sr, 32000.0 * std::pow (475.0 / 32000.0, filter / 10.0));
        outGain = 2.0f * pedalmath::audioTaper (volume / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        float v = in + leg1.process (in) * a1 * 0.25f + leg2.process (in) * a2 * 0.75f;
        v = gbw.process (v);
        v = pedalmath::knee (v, 4.5f, 4.0f);                // the op-amp rails
        v = pedalmath::knee (dcHp.process (v), 0.55f, 5.0f);   // 1N914s to ground
        return filt.process (v) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-6.0f);
private:
    double sr = 48000;
    OnePole inHp, leg1, leg2, gbw, dcHp, filt;
    float a1 = 1, a2 = 10, outGain = 1;
};

// HM-2 style "Heavy Metal": lots of op-amp gain into hard diode clipping, then the active
// COLOR MIX: LOW (a big peak around 100 Hz) and HIGH (around 1 kHz, with some top). Both
// maxed out is the famous Swedish chainsaw. DIST, LOW, HIGH, LEVEL.
class HeavyTwo : public Pedal
{
public:
    float dist = 6.0f, low = 5.0f, high = 5.0f, level = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 80.0);
        pre.setup (Biquad::Type::Peaking, fs, 1000.0, 0.7, 6.0);
        post.setup (Biquad::Type::LowPass, fs, 6500.0, -3.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); pre.reset(); post.reset(); lowPk.reset(); highPk.reset(); topSh.reset(); }
    void update() override
    {
        g = pedalmath::dB (20.0f + 30.0f * dist / 10.0f);
        lowPk.setup (Biquad::Type::Peaking, sr, 100.0, 0.9, (low - 5.0f) * 3.0f);       // +/-15 dB
        highPk.setup (Biquad::Type::Peaking, sr, 1100.0, 0.9, (high - 5.0f) * 3.0f);
        topSh.setup (Biquad::Type::HighShelf, sr, 3500.0, 0.0, (high - 5.0f) * 1.2f);
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        float v = pre.process (inHp.process (x)) * g;
        v = pedalmath::knee (v, 0.5f, 6.0f);                          // hard clipping
        v = topSh.process (highPk.process (lowPk.process (v)));       // COLOR MIX
        return post.process (v) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-8.0f);
private:
    double sr = 48000;
    OnePole inHp;
    Biquad pre, post, lowPk, highPk, topSh;
    float g = 30, outGain = 1;
};

// SansAmp Bass Driver DI style: a tube bass amp in a box. DRIVE (soft, warm saturation),
// active BASS (80 Hz) and TREBLE (3.5 kHz) +/-12 dB, PRESENCE (upper mids and grind), a
// speaker-style top roll-off, BLEND (clean <-> amp) and LEVEL.
class SteelBass : public Pedal
{
public:
    float level = 5.0f, blend = 10.0f, treble = 5.0f, bass = 5.0f, drive = 4.0f, presence = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 25.0);
        spk.setup (Biquad::Type::LowPass, fs, 4500.0, -3.0);
        spk2.setup (Biquad::Type::LowPass, fs, 7000.0, -3.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); bassSh.reset(); trebSh.reset(); presPk.reset(); spk.reset(); spk2.reset(); }
    void update() override
    {
        g = pedalmath::dB (-4.0f + 34.0f * drive / 10.0f);
        bassSh.setup (Biquad::Type::LowShelf, sr, 80.0, 0.0, (bass - 5.0f) * 2.4f);
        trebSh.setup (Biquad::Type::HighShelf, sr, 3500.0, 0.0, (treble - 5.0f) * 2.4f);
        presPk.setup (Biquad::Type::Peaking, sr, 1800.0, 0.8, (presence - 5.0f) * 2.0f);
        mix = std::clamp (blend / 10.0f, 0.0f, 1.0f);
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        float v = bassSh.process (in) * g;
        v = std::tanh (v + 0.15f) - 0.1489f;                          // tube-like, a little asymmetric
        v = presPk.process (v);
        v = spk2.process (spk.process (trebSh.process (v)));
        const float wet = v / std::max (1.0f, g * 0.25f) * 1.4f;     // keep loudness steady as DRIVE goes up
        return (in * (1.0f - mix) + wet * mix) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-6.0f);
private:
    double sr = 48000;
    OnePole inHp;
    Biquad bassSh, trebSh, presPk, spk, spk2;
    float g = 4, mix = 1, outGain = 1;
};

// Darkglass B7K style bass overdrive: the clean bass blended with a gritty, tight CMOS-style
// distortion, then a 4-band EQ on the whole sound: BASS (100 Hz), LO MIDS (500 Hz), HI MIDS
// (1.5 kHz), TREBLE (5 kHz). GRUNT sets how much low end goes into the distortion.
class Dark7 : public Pedal
{
public:
    float level = 5.0f, blend = 5.0f, drive = 5.0f, bass = 5.0f, loMid = 5.0f, hiMid = 5.0f, treble = 5.0f, grunt = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 25.0);
        distLp.setup (Biquad::Type::LowPass, fs, 5500.0, -3.0);
        update(); reset();
    }
    void reset() override { inHp.reset(); gruntHp.reset(); distLp.reset(); for (auto* b : { &eqB, &eqL, &eqH, &eqT }) b->reset(); }
    void update() override
    {
        gruntHp.setup (OnePole::Kind::HighPass, sr, 400.0 * std::pow (0.1, grunt / 10.0));   // 400 Hz (tight) .. 40 Hz (fat)
        g = pedalmath::dB (6.0f + 40.0f * drive / 10.0f);
        mix = std::clamp (blend / 10.0f, 0.0f, 1.0f);
        eqB.setup (Biquad::Type::LowShelf, sr, 100.0, 0.0, (bass - 5.0f) * 2.4f);
        eqL.setup (Biquad::Type::Peaking, sr, 500.0, 0.8, (loMid - 5.0f) * 2.4f);
        eqH.setup (Biquad::Type::Peaking, sr, 1500.0, 0.8, (hiMid - 5.0f) * 2.4f);
        eqT.setup (Biquad::Type::HighShelf, sr, 5000.0, 0.0, (treble - 5.0f) * 2.4f);
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        float d = gruntHp.process (in) * g;
        d = pedalmath::knee (d + 0.1f, 0.6f, 3.0f) - pedalmath::knee (0.1f, 0.6f, 3.0f);   // CMOS-ish, slightly asymmetric
        d = distLp.process (d) * 0.9f;
        float y = in * (1.0f - mix) + d * mix;
        y = eqT.process (eqH.process (eqL.process (eqB.process (y))));
        return y * outGain;
    }
    static inline const float kCal = pedalmath::dB (-4.0f);
private:
    double sr = 48000;
    OnePole inHp, gruntHp;
    Biquad distLp, eqB, eqL, eqH, eqT;
    float g = 10, mix = 0.5f, outGain = 1;
};

// DOD 250 style overdrive / preamp (the late-70s grey box): a 741 op-amp in non-inverting gain,
// GAIN a 500k reverse-log pot in the ground leg (10k + pot, 47 nF: the less resistance, the more
// gain and the higher the bass cut), then a pair of silicon 1N914s to ground behind 10k with
// 1 nF across them, and LEVEL. No tone control. The 741's slow slew rate and narrow bandwidth
// at high gain take the edge off the top: grainy rather than fizzy. Low gain with the level up
// is the classic "preamp" use, pushing an amp; up full it is a raw, open distortion.
class Grey250 : public Pedal
{
public:
    float gain = 5.0f, level = 5.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 32.0);     // 10 nF into 500k
        dcHp.setup (OnePole::Kind::HighPass, fs, 16.0);     // 10 uF out, into the diodes
        clipLp.setup (OnePole::Kind::LowPass, fs, 15900.0); // 10k + 1 nF across the diodes
        update(); reset();
    }
    void reset() override { inHp.reset(); leg.reset(); gbw.reset(); dcHp.reset(); clipLp.reset(); slew = 0.0f; }
    void update() override
    {
        const float rg = 10e3f + 500e3f * (1.0f - pedalmath::audioTaper (gain / 10.0f));   // reverse-log: gain comes on late
        a = 1e6f / rg;
        leg.setup (OnePole::Kind::HighPass, sr, 1.0 / (2.0 * 3.14159265358979 * (double) rg * 47e-9));
        gbw.setup (OnePole::Kind::LowPass, sr, std::clamp (1.0e6 / (1.0 + (double) a), 3000.0, 20000.0));   // 741: 1 MHz
        maxStep = (float) (0.5e6 / sr);   // 0.5 V/us slew rate (signal units ~ volts, as the rails below)
        outGain = 2.0f * pedalmath::audioTaper (level / 10.0f) * 2.0f * kCal;
    }
    float process (float x) noexcept override
    {
        const float in = inHp.process (x);
        float v = in + leg.process (in) * a;
        v = gbw.process (v);
        v = pedalmath::knee (v, 4.0f, 4.0f);                 // the op-amp runs out of swing on a 9 V battery
        slew += std::clamp (v - slew, -maxStep, maxStep);    // 741 slew limit
        v = pedalmath::knee (dcHp.process (slew), 0.55f, 4.5f);    // 1N914 pair to ground
        return clipLp.process (v) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-5.5f); // level 5, gain 4: as loud as the Green 808 at its defaults (measured)
private:
    double sr = 48000;
    OnePole inHp, leg, gbw, dcHp, clipLp;
    float a = 10, maxStep = 1, slew = 0, outGain = 1;
};


// Mid-60s germanium treble booster (Rangemaster style): one PNP germanium transistor in common
// emitter, a 5 nF input cap that only lets the treble in (the pickup sees a ~30k load: the lows
// roll off below ~1 kHz), high gain, and a small output cap into the volume pot. The germanium
// clips softly and lopsidedly (cutoff one way, a slower saturation the other) - pushed into a
// British amp it adds bite and sustain rather than fuzz. One knob: BOOST (the output volume).
class CopperTreble : public Pedal
{
public:
    float boost = 6.0f;
    void prepare (double fs) override
    {
        sr = fs;
        inHp.setup (OnePole::Kind::HighPass, fs, 950.0);     // 5 nF into the base bias network
        leak.setup (OnePole::Kind::LowPass, fs, 400.0);      // what the pickup still pushes through below it
        outHp.setup (OnePole::Kind::HighPass, fs, 320.0);    // 10 nF out, into the pot and the amp
        topLp.setup (OnePole::Kind::LowPass, fs, 9000.0);    // a slow germanium transistor
        update(); reset();
    }
    void reset() override { inHp.reset(); leak.reset(); outHp.reset(); topLp.reset(); }
    void update() override { outGain = 2.2f * pedalmath::audioTaper (boost / 10.0f) * kCal; }
    float process (float x) noexcept override
    {
        float v = (inHp.process (x) + 0.12f * leak.process (x)) * 18.0f;   // ~25 dB of gain on the treble
        // PNP germanium: soft cutoff one way, a rounder, later saturation the other
        v = v >= 0.0f ? pedalmath::knee (v, 1.1f, 2.6f) : pedalmath::knee (v, 1.8f, 1.7f);
        return topLp.process (outHp.process (v)) * outGain;
    }
    static inline const float kCal = pedalmath::dB (-9.5f);  // boost 6: as loud as the Silver Boost at its default (measured)
private:
    double sr = 48000;
    OnePole inHp, leak, outHp, topLp;
    float outGain = 1;
};

// MXR M117 style flanger: a 1024-stage BBD, swept by a triangle LFO *up* from where MANUAL sets
// it (WIDTH = how far), REGEN feeding the delayed signal back (up to a metallic jet whine), and
// the wet path half-and-half with the dry. Wider and more resonant than the Purple Flange.
class NightFlange : public Pedal
{
public:
    float manual = 5.0f, width = 5.0f, speed = 3.0f, regen = 5.0f;
    void prepare (double fs) override
    {
        sr = fs; line.prepare (fs, 30.0);
        wetLp.setup (Biquad::Type::LowPass, fs, 9000.0, -3.0);
        fbHp.setup (OnePole::Kind::HighPass, fs, 40.0);
        update(); reset();
    }
    void reset() override { line.reset(); wetLp.reset(); fbHp.reset(); fb = 0.0f; }
    void update() override
    {
        lfo.setRate (0.06 * std::pow (160.0, speed / 10.0), sr);       // 0.06 .. ~10 Hz
        minMs = (float) (5.0 * std::pow (0.3 / 5.0, manual / 10.0));   // MANUAL up = shorter delay = higher notches
        oct = 3.5f * width / 10.0f;                                    // up to 3.5 octaves of sweep
        feedback = 0.93f * std::pow (regen / 10.0f, 0.8f);
    }
    float process (float x) noexcept override
    {
        line.push (x + fbHp.process (fb) * feedback);
        const float ms = minMs * std::pow (2.0f, oct * lfo.next());   // the clock sweeps the delay up from MANUAL
        const float wet = wetLp.process (line.read (std::max (0.15f, ms) * (float) sr / 1000.0f));
        fb = std::tanh (wet * 1.2f) / 1.2f;
        return (x + wet) * 0.6f;
    }
private:
    double sr = 48000; BbdLine line; PedalTriLfo lfo; Biquad wetLp; OnePole fbHp;
    float minMs = 1, oct = 1.5f, feedback = 0.4f, fb = 0;
};

// MXR Carbon Copy style analog delay: two BBD chips, 20 - 600 ms, dark repeats that darken
// further each time round, REGEN up to self-oscillation, MIX for the echo level (the dry
// signal passes untouched), and MOD - the internal wobble of the repeats (0 = off).
class MossEcho : public Pedal
{
public:
    float regen = 4.0f, mix = 4.0f, delay = 5.0f, mod = 0.0f;
    void prepare (double fs) override
    {
        sr = fs;
        int size = 1;
        while (size < (int) (0.65 * fs) + 8) size <<= 1;
        buf.assign ((size_t) size, 0.0f);
        mask = size - 1;
        dcHp.setup (OnePole::Kind::HighPass, fs, 70.0);
        update(); reset();
        delaySamples = targetDelay;
    }
    void reset() override
    {
        std::fill (buf.begin(), buf.end(), 0.0f);
        lp1.reset(); lp2.reset(); outLp.reset(); dcHp.reset();
        wPos = 0; ph = 0.0;
        delaySamples = targetDelay;
    }
    void update() override
    {
        const double ms = 20.0 * std::pow (30.0, delay / 10.0);                                  // 20 .. 600 ms
        targetDelay = ms * 0.001 * sr;
        const double bw = std::clamp (6000.0 * std::pow (20.0 / ms, 0.28), 2200.0, 6000.0);     // slower BBD clock = darker
        lp1.setup (OnePole::Kind::LowPass, sr, bw);
        lp2.setup (OnePole::Kind::LowPass, sr, bw * 1.25);
        outLp.setup (OnePole::Kind::LowPass, sr, bw * 1.1);
        wet = 1.2f * std::pow (mix / 10.0f, 1.2f);
        fb = 1.1f * std::pow (regen / 10.0f, 0.85f);
        glide = (float) (1.0 - std::exp (-1.0 / (0.15 * sr)));
        modDepth = 0.008 * mod / 10.0;                         // up to +-0.8 % of the delay: a gentle chorus on the repeats
        phInc = 2.0 * kPi * (0.5 + 1.2 * mod / 10.0) / sr;
    }
    float process (float x) noexcept override
    {
        delaySamples += (targetDelay - delaySamples) * glide;
        ph += phInc; if (ph > 2.0 * kPi) ph -= 2.0 * kPi;
        const double d = std::clamp (delaySamples * (1.0 + 0.0015 * std::sin (0.37 * ph) + modDepth * std::sin (ph)), 2.0, (double) mask - 2.0);
        const double rp = (double) wPos - d;
        const int i0 = (int) std::floor (rp);
        const float fr = (float) (rp - i0);
        const float a = buf[(size_t) (i0 & mask)], b = buf[(size_t) ((i0 + 1) & mask)];
        const float tap = lp2.process (lp1.process (a + (b - a) * fr));
        buf[(size_t) wPos] = dcHp.process (std::tanh ((x + tap * fb) * 0.8f) / 0.8f);
        wPos = (wPos + 1) & mask;
        return x + outLp.process (tap) * wet;
    }
private:
    double sr = 48000, delaySamples = 0, targetDelay = 0, ph = 0, phInc = 0, modDepth = 0;
    std::vector<float> buf;
    int mask = 0, wPos = 0;
    OnePole lp1, lp2, outLp, dcHp;
    float wet = 0.4f, fb = 0.3f, glide = 0.001f;
};

// Intelligent harmonizer for guitar solos (the "orchestrated" lead of multitracked 70s rock):
// one or two extra voices a diatonic interval away - a third and a fifth above by default -
// following the KEY and SCALE you set, so a third is major or minor wherever the scale says.
//   - pitch: a streaming YIN on a decimated copy (every ~8 ms, 75 Hz .. 1.2 kHz),
//   - voices: TD-PSOLA - two-period Hann grains taken one period apart from the input and laid
//     down at the new period, so the shifted voice keeps the guitar's attack and tone (no
//     chorus-like smear); bends stay parallel (the interval is chosen per note, the ratio is
//     a fixed number of semitones),
//   - the voices come in about 25 ms behind the guitar (they need two periods of the lowest
//     note), which reads as a second player rather than a pitch effect,
//   - no clear pitch (chords, noise, the attack itself): the voices fade out.
// Knobs: KEY (C .. B), SCALE (major / minor), VOICE 1 and VOICE 2 (off, -oct, -6th, -5th,
// -4th, -3rd, +3rd, +4th, +5th, +6th, +oct), MIX (voice level; the guitar stays as it is).
class IvoryHarmony : public Pedal
{
public:
    float key = 0.0f, scale = 0.0f, voice1 = 6.0f, voice2 = 8.0f, mix = 6.0f;

    static int keyIndex (float k)   { return std::clamp ((int) std::lround (k * 1.1f), 0, 11); }
    static bool minorScale (float k) { return k >= 5.0f; }
    static int voiceIndex (float k) { return std::clamp ((int) std::lround (k), 0, 10); }
    static const char* voiceName (int i)
    {
        static const char* n[] = { "off", "-oct", "-6th", "-5th", "-4th", "-3rd", "+3rd", "+4th", "+5th", "+6th", "+oct" };
        return n[std::clamp (i, 0, 10)];
    }

    void prepare (double fs) override
    {
        sr = fs;
        dec = std::max (1, (int) std::lround (fs / 12000.0));
        dfs = fs / dec;
        int size = 1;
        while (size < (int) (fs * 0.12)) size <<= 1;
        in.assign ((size_t) size, 0.0f); out1.assign ((size_t) size, 0.0f); out2.assign ((size_t) size, 0.0f);
        mask = size - 1;
        pMax = fs / 75.0;
        latency = 2.0 * pMax + 8.0;
        win.assign (kWin + kMaxTau + 2, 0.0f);
        aLp.setup (OnePole::Kind::LowPass, fs, 1400.0);
        aLp2.setup (OnePole::Kind::LowPass, fs, 1400.0);
        voicedA = (float) std::exp (-1.0 / (0.012 * fs));
        update(); reset();
    }
    void reset() override
    {
        std::fill (in.begin(), in.end(), 0.0f); std::fill (out1.begin(), out1.end(), 0.0f); std::fill (out2.begin(), out2.end(), 0.0f);
        std::fill (win.begin(), win.end(), 0.0f);
        aLp.reset(); aLp2.reset();
        now = 0; decAcc = 0.0f; decCount = 0; wPos = 0; hopCount = 0;
        period = sr / 200.0; voiced = false; vGain = 0.0f; note = -1;
        v[0] = Voice{}; v[1] = Voice{};
    }
    void update() override
    {
        keyRoot = keyIndex (key); minor = minorScale (scale);
        vIdx[0] = voiceIndex (voice1); vIdx[1] = voiceIndex (voice2);
        level = 1.1f * std::pow (mix / 10.0f, 1.3f);
    }

    float process (float x) noexcept override
    {
        in[(size_t) (now & mask)] = x;
        // decimated copy for the pitch tracker
        decAcc += aLp2.process (aLp.process (x));
        if (++decCount >= dec)
        {
            pushWin (decAcc / (float) dec); decAcc = 0.0f; decCount = 0;
            if (++hopCount >= kHop) { hopCount = 0; track(); }
        }
        // voices: lay down a grain whenever the output clock reaches the next synthesis mark
        float y = 0.0f;
        for (int i = 0; i < 2; ++i)
        {
            auto& vc = v[i];
            const int steps = kSteps[vIdx[i]];
            if (vIdx[i] == 0) { vc.active = false; continue; }
            if (! vc.active) { vc.active = true; vc.next = (double) now; }
            while ((double) now >= vc.next) placeGrain (vc, i == 0 ? out1 : out2, steps);
            const size_t o = (size_t) (now & mask);
            y += (i == 0 ? out1 : out2)[o];
            (i == 0 ? out1 : out2)[o] = 0.0f;   // consumed
        }
        vGain = voicedA * vGain + (1.0f - voicedA) * (voiced ? 1.0f : 0.0f);
        ++now;
        return x + y * vGain * level;
    }

private:
    struct Voice { bool active = false; double next = 0.0, ta = 0.0; float ratio = 1.0f; };
    static constexpr int kWin = 600, kMaxTau = 170, kHop = 96;     // at ~12 kHz: 50 ms window, 70 Hz, 8 ms hop
    static constexpr int kSteps[11] = { 0, -7, -5, -4, -3, -2, 2, 3, 4, 5, 7 };

    void pushWin (float s) noexcept
    {
        win[(size_t) wPos] = s;
        wPos = (wPos + 1) % (int) win.size();
    }

    void track() noexcept
    {
        // linearise the newest kWin + kMaxTau samples
        const int N = kWin + kMaxTau;
        float buf[kWin + kMaxTau];
        const int sz = (int) win.size();
        for (int i = 0; i < N; ++i) buf[i] = win[(size_t) ((wPos - N + i + 2 * sz) % sz)];
        float e = 0.0f; for (int i = N - kWin; i < N; ++i) e += buf[i] * buf[i];
        if (e < 1.0e-7f * kWin) { voiced = false; return; }
        // YIN difference with cumulative mean normalisation
        const int tMin = (int) (dfs / 1200.0), tMax = std::min (kMaxTau - 1, (int) (dfs / 75.0));
        float d[kMaxTau]; d[0] = 1.0f;
        float run = 0.0f; int best = -1;
        for (int t = 1; t <= tMax; ++t)
        {
            float acc = 0.0f;
            const float* a = buf + kMaxTau; const float* b = buf + kMaxTau - t;
            for (int i = 0; i < kWin - kMaxTau; ++i) { const float q = a[i] - b[i]; acc += q * q; }
            run += acc;
            d[t] = run > 0.0f ? acc * (float) t / run : 1.0f;
            if (best < 0 && t >= tMin && t >= 2 && d[t - 1] < 0.25f && d[t] > d[t - 1]) best = t - 1;
        }
        if (best < 0)
        {   // no dip under the threshold: take the deepest one if it is still fairly periodic
            int m = -1;
            for (int t = std::max (2, tMin); t < tMax; ++t) if (m < 0 || d[t] < d[m]) m = t;
            if (m > 0 && d[m] < 0.4f) best = m;
        }
        if (best < 1 || best >= tMax) { voiced = false; return; }
        const float a = d[best - 1], b = d[best], c = d[best + 1];
        const float den = a - 2.0f * b + c;
        const float tau = (float) best + (std::abs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.0f);
        const double hz = dfs / tau;
        if (hz < 75.0 || hz > 1200.0) { voiced = false; return; }
        voiced = true;
        period = sr / hz;
        // the note, with a little hysteresis, then each voice's diatonic interval in semitones
        const float m = 69.0f + 12.0f * std::log2 ((float) hz / 440.0f);
        if (note < 0 || std::abs (m - (float) note) > 0.65f) note = (int) std::lround (m);
        for (int i = 0; i < 2; ++i) v[i].ratio = std::pow (2.0f, (float) semitones (note, kSteps[vIdx[i]]) / 12.0f);
    }

    int semitones (int midi, int steps) const noexcept
    {
        static const int maj[7] = { 0, 2, 4, 5, 7, 9, 11 }, mnr[7] = { 0, 2, 3, 5, 7, 8, 10 };
        const int* sc = minor ? mnr : maj;
        const int rel = ((midi - keyRoot) % 12 + 12) % 12;
        int deg = 0;                                     // the scale degree at or just below the note
        for (int k = 0; k < 7; ++k) if (sc[k] <= rel) deg = k;
        const int oct = (deg + steps) >= 0 ? (deg + steps) / 7 : -((6 - (deg + steps)) / 7);
        const int tdeg = (deg + steps) - oct * 7;
        return sc[tdeg] + 12 * oct - sc[deg];
    }

    // TD-PSOLA: one grain, two periods long, centred on an analysis mark one period after the last
    void placeGrain (Voice& vc, std::vector<float>& out, int steps) noexcept
    {
        const double P = std::clamp (period, sr / 1200.0, pMax);
        const float r = steps == 0 ? 1.0f : vc.ratio;
        const double target = vc.next + P - latency;            // input time this grain stands for
        double& ta = vc.ta;
        if (ta < target - 4.0 * P || ta > target + P) ta = target; // (re)start the marks near here
        while (ta + P * 0.5 < target) ta += P;                  // analysis marks, a period apart
        const int L = (int) (2.0 * P);
        const double inStart = ta - P, outStart = vc.next;
        const float g = 1.0f / std::max (r, 0.25f);               // Hann overlap at a hop of P / r sums to r
        for (int k = 0; k < L; ++k)
        {
            const float w = 0.5f - 0.5f * std::cos (6.28318530718f * (float) k / (float) L);
            const double ip = inStart + k;
            const long long i0 = (long long) std::floor (ip);
            const float fr = (float) (ip - (double) i0);
            const float a = in[(size_t) (i0 & mask)], b = in[(size_t) ((i0 + 1) & mask)];
            out[(size_t) (((long long) outStart + k) & mask)] += (a + (b - a) * fr) * w * g;
        }
        vc.next += P / r;
    }

    double sr = 48000, dfs = 12000, period = 240, pMax = 640, latency = 1300;
    int dec = 4, decCount = 0, mask = 0, wPos = 0, hopCount = 0, note = -1, keyRoot = 0;
    long long now = 0;
    float decAcc = 0.0f, vGain = 0.0f, voicedA = 0.999f, level = 0.6f;
    bool voiced = false, minor = false;
    int vIdx[2] { 6, 8 };
    Voice v[2];
    std::vector<float> in, out1, out2, win;
    OnePole aLp, aLp2;
};

//==============================================================================
// The board: up to 4 slots, wired left to right. Each slot holds one pedal type (or is
// empty), can be switched on/off without clicks (10 ms fade), and crossfades when its
// pedal type changes.
namespace PedalType { constexpr int Empty = 0, Comp = 1, Fuzz = 2, OD = 3, Boost = 4, Dist = 5, Fet = 6,
                      Klon = 7, Muff = 8, Delay = 9, Geq = 10, Wah = 11,
                      Octave = 12, Chorus = 13, Flanger = 14, Phaser = 15, Vibe = 16,
                      EnvFilter = 17, NoiseSup = 18, SD1 = 19, BD2 = 20, Rat = 21, HM2 = 22,
                      BassDI = 23, B7K = 24, OD250 = 25, Treble = 26, Flanger117 = 27, CarbonDelay = 28, Harmony = 29, Trem = 30, Count = 31; }

class PedalSlot
{
public:
    SqueezeComp comp; RoundFuzz fuzz; Green808 od; SilverBoost boost; OrangeOne ds; FetComp fet;
    GoldHorse klon; BigPi muff; PinkEcho delay; WhiteSeven geq; BlackWah wah; BlueOctave oct;
    AquaChorus chorus; PurpleFlange flanger; OrangePhase phaser; SwirlVibe vibe; ChromeFilter envf; WhiteHush ns;
    YellowOne sd1; BlueDrive bd2; Rodent rat; HeavyTwo hm2; SteelBass bassdi; Dark7 b7k; Grey250 od250;
    CopperTreble treble; NightFlange flanger117; MossEcho carbon; IvoryHarmony harmony; MintTrem trem;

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
        chorus.rate = k[0]; chorus.depth = k[1];
        flanger.manual = k[0]; flanger.depth = k[1]; flanger.rate = k[2]; flanger.res = k[3];
        phaser.speed = k[0];
        vibe.speed = k[0]; vibe.intensity = k[1]; vibe.volume = k[2]; vibe.vibrato = k[3];
        envf.mode = k[0]; envf.peak = k[1]; envf.sens = k[2]; envf.range = k[3]; envf.drive = k[4];
        ns.threshold = k[0]; ns.decay = k[1];
        sd1.level = k[0]; sd1.tone = k[1]; sd1.drive = k[2];
        bd2.level = k[0]; bd2.tone = k[1]; bd2.gain = k[2];
        rat.distortion = k[0]; rat.filter = k[1]; rat.volume = k[2];
        hm2.level = k[0]; hm2.low = k[1]; hm2.high = k[2]; hm2.dist = k[3];
        bassdi.level = k[0]; bassdi.blend = k[1]; bassdi.treble = k[2]; bassdi.bass = k[3]; bassdi.drive = k[4]; bassdi.presence = k[5];
        b7k.level = k[0]; b7k.blend = k[1]; b7k.drive = k[2]; b7k.bass = k[3]; b7k.loMid = k[4]; b7k.hiMid = k[5]; b7k.treble = k[6]; b7k.grunt = k[7];
        od250.level = k[0]; od250.gain = k[1];
        treble.boost = k[0];
        flanger117.manual = k[0]; flanger117.width = k[1]; flanger117.speed = k[2]; flanger117.regen = k[3];
        carbon.regen = k[0]; carbon.mix = k[1]; carbon.delay = k[2]; carbon.mod = k[3];
        harmony.key = k[0]; harmony.scale = k[1]; harmony.voice1 = k[2]; harmony.voice2 = k[3]; harmony.mix = k[4];
        trem.rate = k[0]; trem.wave = k[1]; trem.depth = k[2];
        // only the pedals that can sound need their coefficients (a new type is updated here too)
        if (Pedal* p = get (type)) p->update();
        if (prevType != type) if (Pedal* p = get (prevType)) p->update();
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
    std::array<Pedal*, 30> all() { return { &comp, &fuzz, &od, &boost, &ds, &fet, &klon, &muff, &delay, &geq, &wah, &oct,
                                             &chorus, &flanger, &phaser, &vibe, &envf, &ns, &sd1, &bd2, &rat, &hm2, &bassdi, &b7k, &od250,
                                             &treble, &flanger117, &carbon, &harmony, &trem }; }
    Pedal* get (int t)
    {
        switch (t) { case PedalType::Comp: return &comp; case PedalType::Fuzz: return &fuzz; case PedalType::OD: return &od;
                     case PedalType::Boost: return &boost; case PedalType::Dist: return &ds; case PedalType::Fet: return &fet;
                     case PedalType::Klon: return &klon; case PedalType::Muff: return &muff; case PedalType::Delay: return &delay;
                     case PedalType::Geq: return &geq; case PedalType::Wah: return &wah; case PedalType::Octave: return &oct;
                     case PedalType::Chorus: return &chorus; case PedalType::Flanger: return &flanger; case PedalType::Phaser: return &phaser;
                     case PedalType::Vibe: return &vibe; case PedalType::EnvFilter: return &envf; case PedalType::NoiseSup: return &ns;
                     case PedalType::SD1: return &sd1; case PedalType::BD2: return &bd2; case PedalType::Rat: return &rat;
                     case PedalType::HM2: return &hm2; case PedalType::BassDI: return &bassdi; case PedalType::B7K: return &b7k; case PedalType::OD250: return &od250;
                     case PedalType::Treble: return &treble; case PedalType::Flanger117: return &flanger117; case PedalType::CarbonDelay: return &carbon; case PedalType::Harmony: return &harmony;
                     case PedalType::Trem: return &trem;
                     default: return nullptr; }
    }
    int type = PedalType::Empty, prevType = PedalType::Empty;
    bool on = true;
    float mix = 0.0f, xfade = 1.0f, fadeStep = 0.001f;
};

class PedalBoard
{
public:
    static constexpr int kSlots = 16;   // the STOMP page shows them 4 at a time
    PedalSlot slot[kSlots];
    void prepare (double fs) { for (auto& s : slot) s.prepare (fs); }
    void reset() { for (auto& s : slot) s.reset(); }
    // True when no slot is active: the board is skipped entirely (bit-exact bypass).
    bool idle() const { for (auto& s : slot) if (! s.idle()) return false; return true; }
    void process (float* x, int n) noexcept { for (auto& s : slot) if (! s.idle()) s.process (x, n); }
};

} // namespace amp
