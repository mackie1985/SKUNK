#pragma once
// Power amp and speaker behaviour, shared by the tube amp models.
//
// PushPullStage: two output tubes driven in opposite phase by the phase inverter, their
// plate currents subtracted by the output transformer. Each tube cuts off below its bias
// point and saturates on top; with a cold (class AB) bias one tube hands over to the other
// as the signal grows, so the gain changes shape with level, and a few percent of mismatch
// between the two adds the even harmonics a real pair has. The transformer's core then
// saturates on big, low notes (its flux grows as the frequency drops): the lows compress
// and thicken when the power amp is pushed.
//
// Normalised like the static curve it replaces: small signals pass at unity gain and the
// output tops out at about 1, so every amp keeps its level and its voicing.
//
// SpeakerDrive: a real speaker pushed hard. The voice coil heats up and its resistance rises
// (the level sags over a few hundred ms: "speaker compression"), big low-frequency cone
// movement runs out of suspension (soft, slightly asymmetric clipping of the lows), and the
// cone's upper-mid break-up gets grittier. All of it scales with how hard the speaker is
// driven, so quiet playing is untouched. Vintage low-wattage speakers (alnico) go first,
// hi-fi and big cabinets last.
//
// From 2.1 the lows and the heating come from the speaker's motor itself (speakerMotorEnabled):
// the cone is a mass on a spring at the speaker's resonance in its box, driven by the voice coil
// through the magnet's force factor Bl. Pushed far, the suspension stiffens (the resonance rises,
// the lows tighten up) and the coil leaves the magnet gap (Bl drops: less drive, and less of the
// coil's own damping, so the cone rings a little), a bit more one way than the other. A hot coil
// has more resistance: less current everywhere, except around the resonance where the cone's
// own motion sets the impedance, so the low end compresses less and blooms. Only the difference
// from the same speaker played softly is added, so quiet playing is exactly as before.
//
// The power amp and the speaker, coupled (speakerCouplingEnabled): the speaker's impedance -
// its resonance peak, the voice coil's resistance and the inductive rise in the treble -
// shapes the voltage an amp with a soft output (little feedback) puts across it. loadIn()
// applies it *before* the power tubes clip, so the tubes run out of swing first where the
// impedance is high (the low "flub" and the treble bite of a cranked non-master amp), and it
// follows the speaker live: a hot coil raises the impedance everywhere (the amp pushes back
// against the compression, more so at the resonance), a cone at the end of its travel has
// its resonance pushed up and flattened. Small and cold, it is the fixed SpeakerLoad curve.
#include "Filters.h"
#include "Cabinet.h"
#include "SpeakerLoad.h"
#include <cmath>
#include <algorithm>

namespace amp {

// Fast tanh (Pade 3/2, exact enough for saturation curves; clamps outside +-3).
inline float fastTanh (float x) noexcept
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline bool pushPullEnabled = true, speakerDriveEnabled = true, speakerMotorEnabled = true;   // before/after comparisons only (demo renderer)
inline bool speakerCouplingEnabled = true;   // before/after: the power amp sees the speaker live (else: SpeakerLoad, a fixed filter after it)
inline float speakerMotorScale = 4.0f;   // power amp output (1 = flat out) to cone excursion, relative to the speaker's excursion spec
inline bool powerTubeModelEnabled = true;   // before/after: the 1.9 generic tube curve

// The power tube type. Each one's plate current follows Koren's pentode model in shape: a soft
// cutoff whose sharpness is kp / mu, then a current that grows with the ~1.35th power of the
// grid drive (not in a straight line), which is what shapes the hand-over between the two tubes
// of a push-pull pair. The top is where the plate swings down to the knee: softer for EL34,
// EL84 and 6V6 (they break up early and smoothly), harder for 6L6 and 6550 (more headroom, then
// abrupt). Driven past 0 V the grid draws current and the driver can't push it much further.
enum class PowerTube { Generic, EL34, SixL6, SixV6, EL84, Six550 };
struct PowerTubeShape { float sharp, power, knee; };
inline PowerTubeShape powerTubeShape (PowerTube t)
{
    switch (t)
    {
        case PowerTube::EL34:   return { 5.5f, 1.35f, 2.0f };   // mu 11, kp 60
        case PowerTube::SixL6:  return { 5.5f, 1.35f, 3.5f };   // mu 8.7, kp 48
        case PowerTube::SixV6:  return { 3.9f, 1.31f, 1.8f };   // mu 10.7, kp 41
        case PowerTube::EL84:   return { 7.5f, 1.35f, 1.8f };   // mu ~19, a sharp cutoff
        case PowerTube::Six550: return { 7.6f, 1.35f, 4.0f };   // mu 7.9, kp 60
        case PowerTube::Generic:
        default:                return { 0.0f, 1.0f, 0.0f };
    }
}

struct PushPullSpec
{
    float bias;        // grid bias relative to cutoff at -1: around -0.2 class A, -0.5..-0.6 class AB
    float imbalance;   // mismatch between the two tubes (0.01 - 0.05)
    float otDrive;     // output transformer saturation: 0 = none, ~1 = small vintage transformer pushed
    PowerTube tube = PowerTube::Generic;
};

class PushPullStage
{
public:
    void prepare (double fs)
    {
        aFlux = std::exp (-2.0f * 3.14159265f * 30.0f / (float) fs);   // flux ~ integral of the voltage above ~30 Hz
        reset();
    }
    void reset() { flux = 0.0f; }

    void configure (const PushPullSpec& s)
    {
        spec = s;
        shape = powerTubeShape (s.tube);
        useTube = s.tube != PowerTube::Generic && powerTubeModelEnabled;
        tableReady = false;
        // Solve for the saturation level that makes the curve unity-gain at rest and topped
        // out at 1 (a few fixed-point steps), then measure its offset at rest.
        sat = 1.0f; norm = 1.0f; dc = 0.0f;
        for (int it = 0; it < 8; ++it)
        {
            const float d = 1e-3f;
            const float slope = (raw (d) - raw (-d)) / (2.0f * d);
            norm = 1.0f / slope;
            const float top = raw (8.0f) - raw (0.0f);
            sat *= 1.0f / std::max (0.05f, top * norm);
        }
        dc = raw (0.0f);
        if (useTube)
        {   // the tube curve as a table (its pow/exp/log would cost more than the rest of the amp)
            for (int i = 0; i <= kTable; ++i) table[i] = tubeDirect (kLo + (kHi - kLo) * (float) i / kTable);
            tableReady = true;
        }
    }

    inline float process (float x) noexcept
    {
        if (! pushPullEnabled) { x = std::clamp (x, -5.0f, 5.0f); return std::tanh (x) * 0.9f + 0.1f * x / (1.0f + std::abs (x)); }
        x = std::clamp (x, -8.0f, 8.0f);
        float y = (raw (x) - dc) * norm;
        if (spec.otDrive > 0.0f)
        {   // core saturation: the part of the flux beyond the linear range is lost from the output
            flux = aFlux * flux + (1.0f - aFlux) * y;
            const float D = 2.5f * spec.otDrive;
            const float fluxSat = fastTanh (flux * D) / D;
            y -= 2.0f * (flux - fluxSat);
        }
        return y;
    }

private:
    // one tube's plate current: smooth cutoff at -1 (a hyperbola: cheap, and the same shape
    // as a softplus), soft saturation at sat
    inline float tubeI (float v) const noexcept
    {
        if (useTube && tableReady)
        {
            const float f = (std::clamp (v, kLo, kHi - 1e-4f) - kLo) * ((float) kTable / (kHi - kLo));
            const int i = (int) f;
            const float u = f - (float) i;
            return table[i] + u * (table[i + 1] - table[i]);
        }
        return tubeDirect (v);
    }
    inline float tubeDirect (float v) const noexcept
    {
        if (useTube)
        {
            if (v > 0.0f) v = 0.3f * fastTanh (v / 0.3f) + 0.05f * v;   // grid current holds the grid near 0 V
            const float z = shape.sharp * (v + 1.0f);
            const float e = (z > 20.0f ? z : std::log1p (std::exp (z))) / shape.sharp;   // Koren's soft cutoff
            const float i = std::pow (e, shape.power);
            const float r = i / sat;
            return i / std::pow (1.0f + std::pow (r, shape.knee), 1.0f / shape.knee);   // the plate knee
        }
        const float a = v + 1.0f;
        const float i = 0.5f * (a + std::sqrt (a * a + 0.04f));
        return sat * fastTanh (i / sat);
    }
    inline float raw (float x) const noexcept
    {
        return tubeI (spec.bias + x * (1.0f + spec.imbalance)) * (1.0f + 0.5f * spec.imbalance)
             - tubeI (spec.bias - x * (1.0f - spec.imbalance));
    }

    PushPullSpec spec { -0.55f, 0.02f, 0.0f };
    PowerTubeShape shape { 0.0f, 1.0f, 0.0f };
    bool useTube = false, tableReady = false;
    static constexpr int kTable = 4096;
    static constexpr float kLo = -9.5f, kHi = 9.5f;
    float table[kTable + 1] {};
    float sat = 1.0f, norm = 1.0f, dc = 0.0f;
    float aFlux = 0.0f, flux = 0.0f;
};

struct SpeakerSpec
{
    float thermal;     // voice-coil heating: how much the level sags when driven hard
    float excursion;   // low-frequency cone excursion limit (clipping drive of the lows)
    float breakup;     // upper-mid cone break-up grit (amount of added harmonics)
};

inline SpeakerSpec speakerSpecFor (int cab)
{
    switch (cab)
    {
        case Cab::Open1x12:      return { 1.0f, 0.8f, 1.5f };   // ceramic 12" in a combo
        case Cab::Open2x12:      return { 1.6f, 1.1f, 2.5f };   // low-wattage alnicos: the first to give
        case Cab::Open1x12Tweed: return { 1.8f, 1.2f, 2.5f };   // one 15 W alnico: gives first of all
        case Cab::Combo1x12:     return { 0.25f, 0.4f, 0.8f };  // 200 W hi-fi 12": stays clean
        case Cab::Closed4x12T75: return { 0.45f, 0.45f, 1.5f }; // four 75 W 12"s
        case Cab::Closed4x12Birch: return { 0.6f, 0.55f, 1.7f }; // four 60 W 12"s: gritty upper mids
        case Cab::Open2x12Clean: return { 0.3f, 0.5f, 1.0f };   // hi-fi 12"s with lots of headroom
        case Cab::Bass8x10:      return { 0.4f, 0.7f, 1.0f };   // eight 10"s share the work
        case Cab::Bass4x12:      return { 0.5f, 0.6f, 1.4f };   // heavy-duty 12"s
        case Cab::Bass4x10Horn:  return { 0.4f, 0.8f, 0.8f };
        case Cab::Bass1x15:      return { 0.7f, 0.9f, 1.2f };   // one 15" does all the work
        case Cab::Bass1x18:      return { 0.6f, 0.6f, 0.8f };   // long-throw 18": lots of excursion   // 10"s in a ported box, the horn takes the top
        case Cab::Closed2x12:    return { 0.7f, 0.6f, 1.8f };   // two 60 W 12"s: tight, gritty upper mids, a little more work each than in a 4x12
        case Cab::Closed4x12Vintage: return { 1.0f, 0.7f, 2.0f };   // 25 W "green" 12"s: compress and break up early
        case Cab::Closed4x12:
        default:                 return { 0.5f, 0.5f, 1.6f };   // four 12"s in a sealed box (also for loaded IRs)
    }
}

class SpeakerDrive
{
public:
    void prepare (double fs)
    {
        sampleRate = fs;
        aAtt = std::exp (-1.0f / (float) (0.030 * fs));   // coil heats in tens of ms
        aRel = std::exp (-1.0f / (float) (0.400 * fs));   // and cools over a few hundred
        auto onePole = [fs] (double hz) { return (float) std::exp (-2.0 * 3.14159265358979 * hz / fs); };
        aLow = onePole (150.0); aMidLp = onePole (4000.0); aMidHp = onePole (1000.0);
        cab = -2;
        reset();
    }
    void reset()
    {
        env = 0.0f; low = 0.0f; midLp = 0.0f; midHpLp = 0.0f; xn = un = xl = ul = 0.0f; loadRes.reset(); loadHf.reset(); zEnv = 0.0f; eNow = 1.0f; loadCount = 0;
        if (glideLeft > 0) { glideLeft = 0; imp = impTo; loadTrim = trimTo; w0 = w0To; dampMech = dmTo; dampElec = deTo; spec = specTo; }   // starting over: at the new speaker
    }

    // Line Out (no speaker) turns it off. damping: the amp's outputDamping() (0 = no coupling).
    void setCabinet (int c, float damping = 0.0f)
    {
        if (c == cab && damping == ampDamping) return;
        // Changed while playing (another cabinet picked, a scene switch): the load filters and
        // the cone keep running and glide to the new speaker over 10 ms, so the change doesn't
        // click. A fresh start (after prepare), or a speaker that wasn't there before, starts
        // from rest with the new one at once, as before.
        const bool fresh = cab == -2, wasCoupled = coupled && ! fresh, wasActive = active && ! fresh;
        cab = c;
        ampDamping = damping;
        coupled = speakerCouplingEnabled && damping > 0.0f && c != Cab::LineOut && speakerLoadEnabled;
        active = c != Cab::LineOut;
        const auto impT = speakerImpedanceFor (c);
        float trimT = loadTrim;
        if (coupled)
        {   // the cold, quiet load: the same curve and loudness trim as SpeakerLoad
            Biquad r, h;
            r.setup (Biquad::Type::Peaking, sampleRate, impT.resHz, impT.resQ, divDb (impT.resRatio));
            h.setup (Biquad::Type::HighShelf, sampleRate, 3000.0, 0.5, divDb (impT.hfRatio));
            double pw = 0.0, w = 0.0;
            for (double hz = 80.0; hz < 6000.0; hz *= 1.05)
            {
                const double m = r.magnitudeAt (hz) * h.magnitudeAt (hz);
                pw += m * m; w += 1.0;
            }
            trimT = (float) (1.0 / std::sqrt (pw / w));
            aZ = std::exp (-1.0f / (float) (0.020 * sampleRate));
        }
        // the motor: resonance in the box (as the impedance peak), total Q, and how it splits
        // into the suspension's own losses and the coil's electrical damping
        const bool closed = c == Cab::Closed2x12 || c == Cab::Closed4x12 || c == Cab::Closed4x12Vintage || c == Cab::Closed4x12T75
                         || c == Cab::Closed4x12Birch || c == Cab::Bass8x10 || c == Cab::Bass4x12 || c == Cab::Bass1x15;
        const float qts = closed ? 0.85f : 0.55f, qms = 5.0f;
        const float w0T = 2.0f * 3.14159265f * impT.resHz;
        const float dmT = w0T / qms, deT = w0T * (1.0f / qts - 1.0f / qms);
        dt = (float) (1.0 / sampleRate);
        const auto specT = speakerSpecFor (c);

        if (wasActive && active && (wasCoupled || ! coupled))
        {   // glide
            glideLen = glideLeft = std::max (1, (int) (0.01 * sampleRate));
            const float k = 1.0f / (float) glideLen;
            impFrom = imp; impTo = impT; trimFrom = loadTrim; trimTo = trimT;
            w0To = w0T; dmTo = dmT; deTo = deT; specTo = specT;
            w0Step = (w0T - w0) * k; dmStep = (dmT - dampMech) * k; deStep = (deT - dampElec) * k;
            specStep = { (specT.thermal - spec.thermal) * k, (specT.excursion - spec.excursion) * k, (specT.breakup - spec.breakup) * k };
            loadCount = 0;
            return;
        }
        glideLeft = 0;
        imp = impT; loadTrim = trimT; spec = specT;
        w0 = w0T; dampMech = dmT; dampElec = deT;
        if (coupled)
        {
            loadRes.setup (Biquad::Type::Peaking, sampleRate, imp.resHz, imp.resQ, divDb (imp.resRatio));
            loadHf.setup (Biquad::Type::HighShelf, sampleRate, 3000.0, 0.5, divDb (imp.hfRatio));
            if (! wasCoupled) { loadRes.reset(); loadHf.reset(); zEnv = 0.0f; eNow = 1.0f; }
            loadCount = 0;
        }
        if (! wasActive) xn = un = xl = ul = 0.0f;
    }

    // true when loadIn() carries the speaker's impedance (the processor then skips SpeakerLoad)
    bool loadInside() const noexcept { return coupled && active && speakerDriveEnabled; }

    // The speaker's impedance as the power amp sees it, before the power tubes.
    inline float loadIn (float x) noexcept
    {
        if (! loadInside()) return x;
        if (loadCount-- <= 0)
        {   // follow the speaker every 32 samples: coil temperature and cone travel
            loadCount = 32;
            if (glideLeft > 0)
            {   // on the way to another speaker (see setCabinet)
                const float f = 1.0f - (float) glideLeft / (float) glideLen;
                auto mix = [f] (float a, float b) { return a + (b - a) * f; };
                imp = { mix (impFrom.resHz, impTo.resHz), mix (impFrom.resRatio, impTo.resRatio), mix (impFrom.resQ, impTo.resQ), mix (impFrom.hfRatio, impTo.hfRatio) };
                loadTrim = mix (trimFrom, trimTo);
            }
            const float rHot = 1.0f / eNow;                                       // coil resistance / cold
            const float kap = 1.0f + 0.6f * zEnv;                                 // stiffer suspension (mean of z^2)
            const float bet = 1.0f / (1.0f + 0.5f * zEnv);                        // weaker motor
            const float zMid = rHot;
            const float zRes = rHot + (imp.resRatio - 1.0f) * bet * bet;
            const float zHf  = rHot + (imp.hfRatio - 1.0f);
            const float mid = divDb (zMid);
            loadMid = std::pow (10.0f, mid / 20.0f);
            loadRes.setup (Biquad::Type::Peaking, sampleRate, imp.resHz * std::sqrt (kap), imp.resQ, divDb (zRes) - mid);
            loadHf.setup  (Biquad::Type::HighShelf, sampleRate, 3000.0, 0.5, divDb (zHf) - mid);
        }
        return loadHf.process (loadRes.process (x)) * loadTrim * loadMid;
    }

    inline float process (float x) noexcept
    {
        if (! active || ! speakerDriveEnabled) return x;
        if (glideLeft > 0)
        {
            if (--glideLeft == 0)
            {
                imp = impTo; loadTrim = trimTo; w0 = w0To; dampMech = dmTo; dampElec = deTo; spec = specTo;
                loadCount = 0;
            }
            else
            {
                w0 += w0Step; dampMech += dmStep; dampElec += deStep;
                spec.thermal += specStep.thermal; spec.excursion += specStep.excursion; spec.breakup += specStep.breakup;
            }
        }
        // voice-coil heating
        const float p = x * x;
        env = p > env ? aAtt * env + (1.0f - aAtt) * p : aRel * env + (1.0f - aRel) * p;
        const float over = env - 0.12f;                              // only when the power amp is really pushing it
        const float g = over > 0.0f ? 1.0f / std::sqrt (1.0f + spec.thermal * over) : 1.0f;
        if (speakerMotorEnabled)
        {
            // The cone, twice: as it moves now (hot coil, stiffening spider, coil leaving the
            // gap) and as the same speaker would move played softly. x is in units where a
            // slow push moves the cone by x; E scales that to the excursion limit.
            const float E = spec.excursion * speakerMotorScale;
            const float z = std::clamp (xn * E, -3.0f, 3.0f);
            const float kappa = 1.0f + 0.6f * z * z;                         // suspension stiffens
            const float zb = z + 0.15f;                                      // the coil sits a little off-centre
            const float beta = (1.0f + 0.5f * 0.0225f) / (1.0f + 0.5f * zb * zb);   // Bl falls off out of the gap
            const float e = g;                                               // hot coil: 1 / (R hot / R cold)
            eNow = e;
            zEnv = aZ * zEnv + (1.0f - aZ) * z * z;
            const float aN = w0 * w0 * (e * beta * x - kappa * xn) - (dampMech + dampElec * e * beta * beta) * un;
            un += dt * aN; xn += dt * un;
            const float aL = w0 * w0 * (x - xl) - (dampMech + dampElec) * ul;
            ul += dt * aL; xl += dt * ul;
            // breakup grit as before, on the hot coil's level
            midLp = aMidLp * midLp + (1.0f - aMidLp) * x;
            midHpLp = aMidHp * midHpLp + (1.0f - aMidHp) * midLp;
            const float mid = midLp - midHpLp;
            const float grit = 0.12f * spec.breakup * mid * mid * mid / (1.0f + mid * mid);
            // what the cone radiates is its acceleration; add only how it differs from soft playing
            return x + (aN - aL) / (w0 * w0) + grit * e;
        }
        // cone excursion: the lows run out of suspension (slightly more one way than the other)
        low = aLow * low + (1.0f - aLow) * x;
        const float E = spec.excursion;
        const float loSat = (fastTanh (low * E + 0.1f) - kTanh01) / E;
        // break-up: the upper mids pick up grit (added harmonics, the band keeps its level)
        midLp = aMidLp * midLp + (1.0f - aMidLp) * x;
        midHpLp = aMidHp * midHpLp + (1.0f - aMidHp) * midLp;
        const float mid = midLp - midHpLp;
        const float grit = 0.12f * spec.breakup * mid * mid * mid / (1.0f + mid * mid);
        return (x + (loSat - low) + grit) * g;
    }

private:
    double sampleRate = 48000;
    int cab = -2;
    bool active = true;
    SpeakerSpec spec { 0.5f, 1.0f, 1.6f };
    float env = 0.0f, aAtt = 0.0f, aRel = 0.0f;
    float aLow = 0.0f, aMidLp = 0.0f, aMidHp = 0.0f, low = 0.0f, midLp = 0.0f, midHpLp = 0.0f;
    float w0 = 600.0f, dampMech = 120.0f, dampElec = 600.0f, dt = 1.0f / 48000.0f;
    float xn = 0.0f, un = 0.0f, xl = 0.0f, ul = 0.0f;   // the cone now / played softly: position, velocity
    // the coupled load
    float divDb (float zRatio) const noexcept   // voltage across the speaker vs into the nominal load, dB
    {
        const float zo = 1.0f / ampDamping;
        return 20.0f * std::log10 ((zRatio / (zRatio + zo)) / (1.0f / (1.0f + zo)));
    }
    float ampDamping = -1.0f, loadTrim = 1.0f, loadMid = 1.0f, zEnv = 0.0f, eNow = 1.0f, aZ = 0.999f;
    bool coupled = false;
    int loadCount = 0;
    SpeakerImpedance imp { 100.0f, 4.0f, 3.0f, 2.5f };
    // gliding to another speaker (setCabinet while playing)
    int glideLeft = 0, glideLen = 1;
    SpeakerImpedance impFrom { imp }, impTo { imp };
    SpeakerSpec specTo { 0.5f, 1.0f, 1.6f }, specStep { 0.0f, 0.0f, 0.0f };
    float trimFrom = 1.0f, trimTo = 1.0f, w0To = 600.0f, dmTo = 120.0f, deTo = 600.0f, w0Step = 0.0f, dmStep = 0.0f, deStep = 0.0f;
    Biquad loadRes, loadHf;
    static constexpr float kTanh01 = 0.0996679946f;   // tanh (0.1)
};

} // namespace amp
