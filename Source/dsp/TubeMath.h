#pragma once
// Static transfer curves shared by the amp models.
#include <cmath>
#include <algorithm>

namespace amp {

inline float clampR (float x, float r) { return x > r ? r : (x < -r ? -r : x); }

// 12AX7 gain stage, from the tube itself: Koren's 12AX7 equation on a 100k plate load, 300 V
// supply and a bypassed 2.7k cathode resistor, solved once into a table. The stage stays almost
// linear right up to grid conduction and then flattens hard on that side; the other side runs
// into cutoff. Scaled to the same peak-to-peak headroom as the curve it replaced, with unity
// small-signal gain. (The old curve, a tanh, started squashing quiet notes already.)
inline bool realTriodeEnabled = true;   // before/after comparisons only (demo renderer)
inline bool perStageTriodeEnabled = true;   // before/after: every stage on the 1.9 generic curve
struct TriodeCurve
{
    static constexpr int N = 4096;
    static constexpr float lo = -8.0f, hi = 8.0f;
    float t[N + 1];
    // B: supply at the top of the plate resistor (V), Ra: plate resistor, Rk: bypassed cathode resistor
    explicit TriodeCurve (double B = 300, double Ra = 100e3, double Rk = 2.7e3)
    {
        const double mu = 100, ex = 1.4, kg1 = 1060, kp = 600, kvb = 300;   // Koren 12AX7
        auto ip = [&] (double vg, double vp)
        {
            vp = std::max (vp, 1e-3);
            const double a = kp * (1.0 / mu + vg / std::sqrt (kvb + vp * vp));
            const double e1 = vp / kp * (a > 40 ? a : std::log1p (std::exp (a)));
            return e1 > 0 ? std::pow (e1, ex) / kg1 * 2.0 : 0.0;
        };
        auto plate = [&] (double vgk, double b)
        {
            double l = 0, h = b;
            for (int i = 0; i < 60; ++i) { const double m = 0.5 * (l + h); if (b - Ra * ip (vgk, m) - m > 0) l = m; else h = m; }
            return 0.5 * (l + h);
        };
        double vk = 1.0;                      // DC operating point (cathode bias)
        for (int i = 0; i < 100; ++i) { const double vp = plate (-vk, B - vk); vk = 0.5 * vk + 0.5 * (B - vk - vp) / Ra * Rk; }
        const double vp0 = plate (-vk, B - vk);
        auto out = [&] (double x)             // x: grid swing in units of the bias voltage
        {
            double vgk = x * vk - vk;
            if (vgk > 0) vgk = 0.35 * std::tanh (vgk / 0.35);   // grid current clamps the grid
            return vp0 - plate (vgk, B - vk);
        };
        const double d = 1e-4, g = (out (d) - out (-d)) / (2 * d);
        const double top = out (20) / g, bottom = out (-20) / g;
        const double s = (1.0 + 1.0 / 1.4) / (top - bottom);   // same peak-to-peak as the old curve
        for (int i = 0; i <= N; ++i)
        {
            const double x = lo + (hi - lo) * i / N;
            t[i] = (float) (s * out (x / s) / g);
        }
    }
    inline float operator() (float x) const noexcept
    {
        x = clampR (x, 7.999f);
        const float f = (x - lo) * (N / (hi - lo));
        const int i = (int) f;
        const float u = f - (float) i;
        return t[i] + u * (t[i + 1] - t[i]);
    }
};
inline const TriodeCurve& triodeCurve() { static const TriodeCurve c; return c; }

inline float tube (float x)
{
    if (realTriodeEnabled) return triodeCurve() (x);
    x = clampR (x, 6.0f);
    return x >= 0.0f ? std::tanh (x) : (std::exp (1.4f * x) - 1.0f) / 1.4f;
}

// A 12AX7 stage on its own circuit values: supply volts, plate resistor (kOhm), cathode resistor
// (Ohm). The bias point sets which side clips first: a hot stage (820R) runs into grid conduction
// early and has room towards cutoff; a colder one (2.7k) the other way round. Same normalisation
// as tube(): unity small-signal gain and the same peak-to-peak headroom, so only the shape moves.
template <int SupplyV, int PlateK, int CathodeOhm>
inline float triode (float x)
{
    static const TriodeCurve c ((double) SupplyV, PlateK * 1e3, (double) CathodeOhm);
    return perStageTriodeEnabled && realTriodeEnabled ? c (x) : tube (x);
}

// "Cold clipper" stage (unbypassed cathode biased near cutoff, as in the 2203):
// clean side is soft, the cutoff side flattens early and hard -> strong even harmonics.
inline float coldClip (float x)
{
    x = clampR (x, 6.0f);
    return x >= 0.0f ? std::tanh (x) : 0.42f * std::tanh (x * 2.4f);
}

// Silicon diode pair: hard knee.
inline float diode (float x)
{
    x = clampR (x, 8.0f);
    const float a = std::abs (x * 1.6f);
    return x / std::pow (1.0f + a * a * a * std::sqrt (a), 1.0f / 3.5f) * 0.8f;
}

// EL34 push-pull power stage: symmetric, slightly open top.
inline float powerStage (float x)
{
    x = clampR (x, 5.0f);
    return std::tanh (x) * 0.9f + 0.1f * x / (1.0f + std::abs (x));
}

// A preamp tube stage with grid conduction. When the signal drives the grid positive, grid
// current charges the coupling capacitor in front of it, which pushes the stage's bias colder for
// a moment and lets it drift back through the grid-leak resistor. Hit the strings hard and the
// stage briefly loses gain and clips more asymmetrically, then recovers: the "bloom" and the
// touch response of a real amp. Played softly it behaves exactly like the static curve.
// The output is measured from the shifted operating point, so the shift itself makes no thump.
inline bool biasShiftEnabled = true;   // for before/after comparisons only (demo renderer)
inline bool preampSagEnabled = true;   // for before/after comparisons only (demo renderer)

// The preamp's share of power-supply sag. When the power tubes draw hard the B+ drops; through
// the supply's RC decoupling the preamp plates see a smaller, slower dip. A stage with less
// supply voltage has less headroom: it clips earlier and lower, then recovers as the caps
// recharge. Feed it the power section's sag (gain reduction in dB); headroom() scales a stage:
// y = h * stage (x / h).
class PreampSupply
{
public:
    void prepare (double fs, float share, float tauMs)
    {
        k = share;
        a = std::exp (-1.0f / (float) (tauMs * 0.001 * fs));
        reset();
    }
    void reset() { db = 0.0f; }
    inline void update (float sagDb) noexcept { db = a * db + (1.0f - a) * (k * sagDb); }
    inline float headroom() const noexcept { return preampSagEnabled ? std::pow (10.0f, db * 0.05f) : 1.0f; }
private:
    float k = 0.0f, a = 0.0f, db = 0.0f;
};

template <float (*Curve) (float), int DepthPermille, int MaxShiftPercent, int LeakMs = 45>
class BiasShiftStage
{
public:
    void prepare (double fs)
    {
        kCharge = 1.0f - std::exp (-1.0f / (float) (0.0006 * fs));   // ~0.6 ms: grid current is quick
        kLeak   = 1.0f - std::exp (-1.0f / (float) (LeakMs * 0.001 * fs));   // ~45 ms: grid-leak recovery
        reset();
    }
    void reset() { bias = 0.0f; }

    inline float process (float x) noexcept
    {
        if (! biasShiftEnabled) return Curve (x);
        const float v = x + bias;
        const float y = Curve (v) - Curve (bias);
        if (v > kOnset) bias -= kCharge * kDepth * (v - kOnset);
        bias -= kLeak * bias;
        if (bias < -kMaxShift) bias = -kMaxShift;
        return y;
    }

private:
    static constexpr float kOnset = 0.4f;      // grid starts to conduct
    static constexpr float kDepth = DepthPermille * 0.001f;        // how much of the overshoot charges the cap
    static constexpr float kMaxShift = MaxShiftPercent * 0.01f;    // furthest the bias can be pushed
    float bias = 0.0f, kCharge = 0.0f, kLeak = 0.0f;
};
// Vintage amps played at the edge of break-up get the full effect. The preamps of the high-gain
// amps are driven all the time, where a big shift would mostly cost gain, so they get less, and
// their cold-clipper stages (already biased to clip hard) less still.
using GridStage    = BiasShiftStage<tube, 250, 80>;
using HotGridStage = BiasShiftStage<tube, 80, 50>;
// the same stages on a given circuit: <supply V, plate resistor kOhm, cathode resistor Ohm>
template <int V, int RaK, int RkOhm> using GridStageOn    = BiasShiftStage<triode<V, RaK, RkOhm>, 250, 80>;
template <int V, int RaK, int RkOhm> using HotGridStageOn = BiasShiftStage<triode<V, RaK, RkOhm>, 80, 50>;
using ColdStage    = BiasShiftStage<coldClip, 20, 20>;

// A preamp stage whose clipping comes on gradually: y = x / (1 + |x|^p)^(1/p), the cutoff side
// scaled by `neg` (below 1: it flattens sooner). Low p is soft (the stage keeps getting louder
// well past the point where it starts to distort), high p is close to a hard clip. Fitted per amp
// to NAM captures of the real amps. Same grid-current bias shift as BiasShiftStage. A table, so it
// costs no more than the triode curve.
class SoftStage
{
public:
    void configure (float p, float neg, int depthPermille, int maxShiftPercent, int leakMs = 45)
    {
        sp = p; sn = neg; kDepth = depthPermille * 0.001f; kMaxShift = maxShiftPercent * 0.01f; leak = (float) leakMs;
        for (int i = 0; i <= N; ++i)
        {
            const double x = lo + (hi - lo) * i / N;
            const double u = x >= 0 ? x : -x / sn;
            const double y = u / std::pow (1.0 + std::pow (u, (double) sp), 1.0 / sp);
            t[i] = (float) (x >= 0 ? y : -sn * y);
        }
    }
    void prepare (double fs)
    {
        kCharge = 1.0f - std::exp (-1.0f / (float) (0.0006 * fs));
        kLeak   = 1.0f - std::exp (-1.0f / (float) (leak * 0.001f * fs));
        reset();
    }
    void reset() { bias = 0.0f; }
    inline float process (float x) noexcept
    {
        const float v = x + bias;
        const float y = curve (v) - curve (bias);
        if (biasShiftEnabled)
        {
            if (v > 0.4f) bias -= kCharge * kDepth * (v - 0.4f);
            bias -= kLeak * bias;
            if (bias < -kMaxShift) bias = -kMaxShift;
        }
        return y;
    }
private:
    static constexpr int N = 8192;
    static constexpr float lo = -16.0f, hi = 16.0f;
    inline float curve (float x) const noexcept
    {
        x = clampR (x, 15.999f);
        const float f = (x - lo) * (N / (hi - lo));
        const int i = (int) f;
        const float u = f - (float) i;
        return t[i] + u * (t[i + 1] - t[i]);
    }
    float t[N + 1] {};
    float sp = 2.0f, sn = 1.0f, kDepth = 0.08f, kMaxShift = 0.5f, leak = 45.0f;
    float bias = 0.0f, kCharge = 0.0f, kLeak = 0.0f;
};

} // namespace amp
