#pragma once
// Passive treble/middle/bass tone stack (Fender/Marshall topology).
// Analog transfer function after D. Yeh & J. O. Smith, discretised with the
// bilinear transform. Component values select the voicing.
#include "Filters.h"
#include <algorithm>

namespace amp {

struct ToneStackParts
{
    double R1, R2, R3, R4; // treble pot, bass pot, mid pot, slope resistor
    double C1, C2, C3;     // treble cap, bass cap, mid cap
};

// 2555 Jubilee: 220k / 1M / 22k / 33k, 470p / 22n / 22n
inline constexpr ToneStackParts kStack2555 { 220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9 };
// 2203 JCM800: 220k / 1M / 25k / 33k, 470p / 22n / 22n
inline constexpr ToneStackParts kStack2203 { 220e3, 1e6, 25e3, 33e3, 470e-12, 22e-9, 22e-9 };
// 1959 Super Lead (plexi era): 220k / 1M / 25k / 33k, 500p / 22n / 22n
inline constexpr ToneStackParts kStack1959 { 220e3, 1e6, 25e3, 33e3, 500e-12, 22e-9, 22e-9 };
// 1992 Super Bass: 220k / 1M / 25k / 56k, 250p / 22n / 22n (smoother top, a little less mid)
inline constexpr ToneStackParts kStack1992 { 220e3, 1e6, 25e3, 56e3, 250e-12, 22e-9, 22e-9 };

// t, m in 0..1 (linear pots), l = bass pot position after log taper.
inline void toneStackCoefs (const ToneStackParts& p, double t, double m, double l, double sr,
                            double ff[4], double fb[4])
{
    const double C1 = p.C1, C2 = p.C2, C3 = p.C3, R1 = p.R1, R2 = p.R2, R3 = p.R3, R4 = p.R4;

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

// Tone stack with smoothed knobs (0..10), recomputed at block rate.
class ToneStack
{
public:
    void prepare (double fs, const ToneStackParts& parts)
    {
        sampleRate = fs; p = parts;
        t.prepare (fs, 0.008); m.prepare (fs, 0.008); l.prepare (fs, 0.008);
        last[0] = last[1] = last[2] = -1;
        filter.reset();
    }
    void setKnobs (float treble, float middle, float bass)
    {
        t.setTarget (std::max (0.001f, treble / 10.0f));
        m.setTarget (std::max (0.001f, middle / 10.0f));
        l.setTarget ((float) std::exp ((bass / 10.0 - 1.0) * 3.4));
    }
    void snap() { t.advance (1 << 30); m.advance (1 << 30); l.advance (1 << 30); update (0); }
    void reset() { filter.reset(); last[0] = last[1] = last[2] = -1; }

    void update (int n)
    {
        const float tv = t.advance (n), mv = m.advance (n), lv = l.advance (n);
        if (tv == last[0] && mv == last[1] && lv == last[2]) return;
        double ff[4], fb[4];
        toneStackCoefs (p, tv, mv, lv, sampleRate, ff, fb);
        filter.setCoefs (ff, fb);
        last[0] = tv; last[1] = mv; last[2] = lv;
    }
    inline float process (float x) noexcept { return filter.process (x); }

private:
    double sampleRate = 192000;
    ToneStackParts p = kStack2555;
    Smoother t, m, l;
    float last[3] { -1, -1, -1 };
    ThirdOrderIIR filter;
};

} // namespace amp
