#pragma once
// A loudspeaker cone as a sound source, for working out what a microphone (or a listener)
// hears at a given spot in front of it.
//
// The cone is split into concentric rings, each a ring of point sources:
//   - the dust cap in the middle, domed slightly forward, driven straight by the voice coil
//     and ringing at its own resonance (the bite you get with the mic on the cap),
//   - the cone around it, set back towards the rim of a real cone's depth. Its motion starts
//     at the voice coil and travels outwards as a bending wave, so the outer parts move later,
//     and less and less as the frequency rises (the cone "breaks up": only the middle still
//     radiates the top end).
// Each point's sound reaches the listening spot after its own path, falling off with distance,
// and weighted by the microphone's pickup pattern (omni, cardioid or figure-8) for the angle
// it arrives from. Summing them gives the comb filtering and treble loss that make moving a
// mic by a centimetre change the sound, and the smooth, rounder sound further away.
//
// Used offline (when a setting changes), never per sample.
#include <cmath>
#include <complex>
#include <algorithm>

namespace amp {

struct ConeSpec
{
    float a;        // cone radius at the surround (m)
    float capR;     // dust cap radius (m)
    float depth;    // cone depth from the rim plane to the voice coil (m)
    float dome;     // how far the dust cap bulges forward of the cone's neck (m)
    float fcRim;    // above this the outer edge stops following the voice coil (Hz)
    float bend;     // bending-wave speed across the cone (m/s)
    float capRes;   // dust cap resonance (Hz)
};

// size in inches: 10, 12, 15, 18
inline ConeSpec coneSpecFor (int inches)
{
    switch (inches)
    {
        case 10: return { 0.105f, 0.045f, 0.045f, 0.010f, 1200.0f, 1200.0f, 5500.0f };
        case 15: return { 0.165f, 0.055f, 0.070f, 0.014f,  650.0f, 1200.0f, 4000.0f };
        case 18: return { 0.200f, 0.060f, 0.090f, 0.016f,  500.0f, 1200.0f, 3500.0f };
        case 12:
        default: return { 0.125f, 0.050f, 0.055f, 0.012f, 1000.0f, 1200.0f, 5000.0f };
    }
}

// Complex pressure at a spot in front of the cone for each frequency.
//   x:       sideways offset from the cone's centre (m)
//   z:       distance in front of the rim plane (m, > 0)
//   pattern: 0 = omni, 0.5 = cardioid, 1 = figure-8 (pointed at the cone)
inline void conePressure (const ConeSpec& s, float x, float z, float pattern,
                          const float* freqs, int numFreqs, std::complex<float>* out)
{
    using C = std::complex<float>;
    constexpr float c0 = 343.0f, twoPi = 6.2831853f;
    constexpr int capRings = 4, coneRings = 10, arc = 12;  // arc points over a half circle (mirrored)
    for (int k = 0; k < numFreqs; ++k) out[k] = C (0.0f, 0.0f);

    auto addRing = [&] (float r, float dr, float zs, bool cap)
    {
        const float area = twoPi * std::max (r, 0.25f * dr) * dr / (2.0f * arc);
        for (int m = 0; m < arc; ++m)
        {
            const float phi = (m + 0.5f) * 3.14159265f / arc;   // 0..pi, mirrored to the other side
            const float px = r * std::cos (phi), py = r * std::sin (phi);
            const float dx = px - x, dz = zs + z;                // zs: behind the rim plane
            const float R = std::sqrt (dx * dx + py * py + dz * dz);
            const float cosT = dz / R;
            const float dir = (1.0f - pattern) + pattern * cosT;
            const float w = 2.0f * area * dir / R;               // both mirrored points
            const float offAxis = 1.0f - cosT;                   // how far off this bit's own axis
            for (int k = 0; k < numFreqs; ++k)
            {
                const float f = freqs[k];
                C v;
                // each bit of the cone faces forward: from ~1.5 kHz up it beams that way
                const float beam = 1.0f - offAxis * std::min (1.0f, f / 1500.0f);
                if (cap)
                {   // driven directly; a resonance (Q 2) and the usual top-end roll-off
                    const float u = f / s.capRes;
                    const C res = C (1.0f, 0.0f) + C (0.0f, u / 2.0f) / C (1.0f - u * u, u / 2.0f);
                    v = 2.0f * res / C (1.0f, f / 12000.0f);   // light and stiff: it carries the top end
                }
                else
                {   // bending wave from the neck outwards: later and weaker towards the rim
                    const float fc = s.fcRim * std::pow (s.a / r, 1.2f);
                    const float lag = twoPi * f * (r - s.capR) / s.bend;
                    v = std::polar (std::exp (-lag / twoPi), -lag) / C (1.0f, f / fc);   // and damped on the way
                }
                out[k] += w * beam * v * std::polar (1.0f, -twoPi * f * R / c0);
            }
        }
    };
    const float neckZ = s.depth;
    for (int i = 0; i < capRings; ++i)
    {
        const float r = (i + 0.5f) * s.capR / capRings;
        const float zs = neckZ - s.dome * (1.0f - (r / s.capR) * (r / s.capR));
        addRing (r, s.capR / capRings, zs, true);
    }
    for (int i = 0; i < coneRings; ++i)
    {
        const float r = s.capR + (i + 0.5f) * (s.a - s.capR) / coneRings;
        const float zs = neckZ * (s.a - r) / (s.a - s.capR);
        addRing (r, (s.a - s.capR) / coneRings, zs, false);
    }
}

// The pressure-gradient part of a mic boosts the bass close to the source (proximity effect).
// Magnitude for a source at distance R: |(1 - p) + p (1 + 1 / (j k R))|.
inline float proximityGain (float f, float R, float pattern)
{
    const float k = 6.2831853f * f / 343.0f;
    const std::complex<float> g ((1.0f - pattern) + pattern, -pattern / (k * R));
    return std::abs (g);
}

} // namespace amp
