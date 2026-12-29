#pragma once
// JUCE-free filter primitives.
// Biquad designs follow the Web Audio API BiquadFilterNode formulas exactly
// (lowpass/highpass Q is in dB, shelves use S = 1) so the plugin matches the
// browser prototype that was voiced by ear.
#include <cmath>
#include <complex>

namespace amp {

constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::pow (10.0f, db / 20.0f); }

class Biquad
{
public:
    enum class Type { LowPass, HighPass, Peaking, HighShelf, LowShelf };

    void setup (Type t, double fs, double freq, double q, double gainDb = 0.0)
    {
        type = t; sampleRate = fs; f = freq; Q = q; g = gainDb;
        design();
    }
    void setFreq (double freq)  { if (freq != f) { f = freq; design(); } }
    void setGainDb (double gdb) { if (gdb != g) { g = gdb; design(); } }

    void reset() { z1 = z2 = 0.0; }

    // |H| at a frequency (for level matching).
    double magnitudeAt (double hz) const
    {
        const double w = 2.0 * 3.14159265358979323846 * hz / sampleRate;
        const std::complex<double> z1i = std::polar (1.0, -w), z2i = std::polar (1.0, -2.0 * w);
        return std::abs ((b0 + b1 * z1i + b2 * z2i) / (1.0 + a1 * z1i + a2 * z2i));
    }

    inline float process (float xin) noexcept
    {
        const double x = xin;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }

private:
    void design()
    {
        const double nyq = sampleRate * 0.5;
        const double fc  = std::fmin (f, nyq * 0.999);
        const double w0  = 2.0 * kPi * fc / sampleRate;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double A  = std::pow (10.0, g / 40.0);
        double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;

        switch (type)
        {
            case Type::LowPass:
            {
                const double alpha = sw / (2.0 * std::pow (10.0, Q / 20.0));
                B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha;
                break;
            }
            case Type::HighPass:
            {
                const double alpha = sw / (2.0 * std::pow (10.0, Q / 20.0));
                B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2;
                A0 = 1 + alpha; A1 = -2 * cw; A2 = 1 - alpha;
                break;
            }
            case Type::Peaking:
            {
                const double alpha = sw / (2.0 * Q);
                B0 = 1 + alpha * A; B1 = -2 * cw; B2 = 1 - alpha * A;
                A0 = 1 + alpha / A; A1 = -2 * cw; A2 = 1 - alpha / A;
                break;
            }
            case Type::HighShelf:
            {
                const double alpha = sw / 2.0 * std::sqrt (2.0);
                const double sA = 2.0 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) + (A - 1) * cw + sA);
                B1 = -2 * A * ((A - 1) + (A + 1) * cw);
                B2 = A * ((A + 1) + (A - 1) * cw - sA);
                A0 = (A + 1) - (A - 1) * cw + sA;
                A1 = 2 * ((A - 1) - (A + 1) * cw);
                A2 = (A + 1) - (A - 1) * cw - sA;
                break;
            }
            case Type::LowShelf:
            {
                const double alpha = sw / 2.0 * std::sqrt (2.0);
                const double sA = 2.0 * std::sqrt (A) * alpha;
                B0 = A * ((A + 1) - (A - 1) * cw + sA);
                B1 = 2 * A * ((A - 1) - (A + 1) * cw);
                B2 = A * ((A + 1) - (A - 1) * cw - sA);
                A0 = (A + 1) + (A - 1) * cw + sA;
                A1 = -2 * ((A - 1) + (A + 1) * cw);
                A2 = (A + 1) + (A - 1) * cw - sA;
                break;
            }
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    Type type = Type::LowPass;
    double sampleRate = 48000, f = 1000, Q = 0.7, g = 0;
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

// 3rd-order IIR (transposed direct form II) for analog-modelled tone stacks.
class ThirdOrderIIR
{
public:
    void setCoefs (const double ff[4], const double fb[4])
    {
        for (int i = 0; i < 4; ++i) { b[i] = ff[i] / fb[0]; a[i] = fb[i] / fb[0]; }
    }
    void reset() { z[0] = z[1] = z[2] = 0.0; }
    inline float process (float xin) noexcept
    {
        const double x = xin;
        const double y = b[0] * x + z[0];
        z[0] = b[1] * x - a[1] * y + z[1];
        z[1] = b[2] * x - a[2] * y + z[2];
        z[2] = b[3] * x - a[3] * y;
        return (float) y;
    }
private:
    double b[4] { 1, 0, 0, 0 }, a[4] { 1, 0, 0, 0 }, z[3] { 0, 0, 0 };
};

// One-pole parameter smoother, equivalent to AudioParam.setTargetAtTime.
// "Tight" pair for a high-gain amp: a low shelf cut in front of the preamp and the same shelf as a
// boost at the amp's output. Played clean the two cancel; driven, less bass reaches the clipping
// stages, so the low end stops swamping the distortion and harder picking stays clear, while the
// output keeps its bass (the lesson from matching Block 120 to a real 6505).
class TightPair
{
public:
    void prepare (double fs, double freq, double cutDb)
    {
        pre.setup (Biquad::Type::LowShelf, fs, freq, 0.0, -cutDb);
        post.setup (Biquad::Type::LowShelf, fs, freq, 0.0, cutDb);
    }
    void reset() { pre.reset(); post.reset(); }
    inline float in (float x) noexcept  { return pre.process (x); }
    inline float out (float x) noexcept { return post.process (x); }
private:
    Biquad pre, post;
};

class Smoother
{
public:
    void prepare (double fs, double timeConstantSec)
    {
        coef = (float) std::exp (-1.0 / (timeConstantSec * fs));
    }
    void setTarget (float t) { target = t; }
    void snap (float v)      { target = current = v; }
    inline float next() noexcept { current = target + (current - target) * coef; return current; }
    // Advance by n samples at once (for block-rate filter parameters).
    float advance (int n) noexcept
    {
        current = target + (current - target) * std::pow (coef, (float) n);
        return current;
    }
    float get() const { return current; }
    // The last bit of the way: float rounding stops the approach a few 1e-5 short of the target,
    // at a place that depends on where it came from.
    void settle (float within) noexcept { if (std::abs (current - target) <= within) current = target; }
private:
    float coef = 0.0f, target = 0.0f, current = 0.0f;
};

} // namespace amp
