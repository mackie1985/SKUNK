#pragma once
// The cabinet in a room: the impulse response a stereo pair of room mics hears when the
// cabinet stands at a given spot on the floor of a rectangular room. JUCE-free.
//
// What the position changes (and what it doesn't): a close mic hears the cone and almost
// nothing of the room, so the close-mic sound (Cabinet / CabinetIR / Mic) stays as it is.
// Moving the cabinet changes what the room mics hear:
//   - when each reflection arrives and how strong it is (image-source method: every wall,
//     the floor and the ceiling mirror the cabinet; up to kMaxOrder bounces),
//   - the low end: near a wall or in a corner the first reflections arrive almost at once and
//     add up in phase below a few hundred Hz (the "corner bass" of a real room),
//   - the cabinet's directivity: a 12" cone beams its top end forwards, a row of them beams
//     more, so sound that leaves sideways or backwards (most reflections) is darker; a closed
//     box sends only its lows backwards, an open back sends the rear of the cone (opposite
//     polarity) out of the back.
// After the mixing time the reflections are too dense to list one by one: the tail is
// exponentially decaying noise, its level from the room's absorption (Sabine), its decay
// faster up top.
//
// Coordinates (metres): x across the room (0 = left wall), y front to back (0 = back wall,
// the cabinet faces +y, towards the room mics), z up (0 = floor). The cabinet's position is
// the centre of its front baffle on the floor.
#include "Cabinet.h"
#include "Filters.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <string>
#include <vector>

namespace amp {

struct RoomSpec
{
    std::string name;
    float w, d, h;        // inside dimensions, m (x, y, z)
    float wallReflect;    // pressure reflection coefficient of walls and ceiling (0..1)
    float floorReflect;   // of the floor
    float bounceLpHz;     // each bounce also loses top end: a one-pole low-pass per reflection
    float hfDecayRatio;   // the tail's top end decays this much faster (RT high / RT low)
};

// Room choices, in menu order. Index = what a "room.type" parameter would store.
inline const std::vector<RoomSpec>& roomTypes()
{
    static const std::vector<RoomSpec> r {
        { "Small Booth", 2.4f,  2.0f,  2.3f, 0.55f, 0.80f, 3000.0f, 0.60f },   // treated vocal-booth size, dead
        { "Bedroom",     3.6f,  3.2f,  2.4f, 0.70f, 0.75f, 4000.0f, 0.70f },   // furniture, carpet, curtains
        { "Live Room",   7.0f,  5.5f,  3.4f, 0.85f, 0.90f, 7000.0f, 0.75f },   // studio live room, wood floor
        { "Garage",      6.0f,  3.4f,  2.6f, 0.92f, 0.95f, 9000.0f, 0.85f },   // concrete and plaster, bright
        { "Hall",       20.0f, 14.0f,  8.0f, 0.88f, 0.90f, 6000.0f, 0.70f },   // a small concert hall
    };
    return r;
}

// How a cabinet radiates (from its type).
struct CabRadiation
{
    bool  openBack;
    float width, depth;   // outside, m
    float speakerZ;       // height of the speakers' centre, m (cab on the floor)
    float beamRadius;     // effective radiating radius across x, m (one cone, or a row of them)
};

inline CabRadiation cabRadiationFor (int cab)
{
    switch (cab)
    {
        case Cab::Open1x12: case Cab::Open1x12Tweed: case Cab::Combo1x12:
            return { true,  0.60f, 0.24f, 0.32f, 0.13f };
        case Cab::Open2x12: case Cab::Open2x12Clean:
            return { true,  0.70f, 0.26f, 0.35f, 0.24f };
        case Cab::Closed2x12:
            return { false, 0.72f, 0.28f, 0.25f, 0.24f };
        case Cab::Bass8x10:
            return { false, 0.60f, 0.42f, 0.65f, 0.20f };
        case Cab::Bass4x10Horn:
            return { false, 0.60f, 0.42f, 0.35f, 0.20f };
        case Cab::Bass1x15:
            return { false, 0.55f, 0.36f, 0.32f, 0.16f };
        case Cab::Bass1x18:
            return { false, 0.62f, 0.47f, 0.38f, 0.19f };
        default: // the 4x12s and the British 4x12 bass cab
            return { false, 0.76f, 0.36f, 0.38f, 0.24f };
    }
}

struct RoomPlacement
{
    float cabX, cabY;              // front baffle centre on the floor, m
    float micX, micY;              // centre of the room-mic pair, m
    float micZ = 1.5f;
    float micSpacing = 0.17f;      // ORTF-like pair: two cardioids, splayed +-55 degrees
    float micSplayDeg = 55.0f;
};

// Keeps a placement inside the room (the cabinet's back can touch the back wall, its sides
// the side walls; the mics stay 0.3 m off every wall).
inline RoomPlacement clampPlacement (RoomPlacement p, const RoomSpec& r, const CabRadiation& c)
{
    p.cabX = std::clamp (p.cabX, c.width * 0.5f + 0.01f, r.w - c.width * 0.5f - 0.01f);
    p.cabY = std::clamp (p.cabY, c.depth + 0.01f, r.d - 0.05f);
    p.micX = std::clamp (p.micX, 0.3f, r.w - 0.3f);
    p.micY = std::clamp (p.micY, 0.3f, r.d - 0.3f);
    p.micZ = std::clamp (p.micZ, 0.3f, r.h - 0.3f);
    return p;
}

// How loud the room mics are mixed in. ROOM 0 dB = kRoomGainRef x the IR from makeRoomIR (with
// a 4x12 2.5 m from the mics that puts the room about 3 dB under the close mic: far too much).
// kRoomSuggestedDb was picked by ear (2026-12-19, cutting DI, crunch 4x12 and clean open-back 1x12):
// the room about 9 dB under the close mic, "room air" without a fake-sounding delay.
// The ROOM parameter itself stays off by default, so older sessions and presets sound as before;
// the plugin sets it to kRoomSuggestedDb when a room is first switched on.
constexpr float kRoomGainRef = 4.45f;
constexpr float kRoomSuggestedDb = -12.0f;

// The room parameters store positions as 0..1 fractions of the room, so they keep their
// meaning when the room changes: x 0 = left wall .. 1 = right wall; y 0 = cab's back against
// the back wall / mics 0.3 m off it .. 1 = as far forward as they go.
inline RoomPlacement placementFromNormalised (const RoomSpec& room, const CabRadiation& c, const float* n)
{
    RoomPlacement p;
    p.cabX = c.width * 0.5f + n[0] * (room.w - c.width);
    p.cabY = c.depth + 0.01f + n[1] * (room.d - c.depth - 0.06f);
    p.micX = 0.3f + n[2] * (room.w - 0.6f);
    p.micY = 0.3f + n[3] * (room.d - 0.6f);
    return p;
}

inline void normalisedFromPlacement (const RoomSpec& room, const CabRadiation& c, const RoomPlacement& p, float* n)
{
    auto cl = [] (float v) { return std::clamp (v, 0.0f, 1.0f); };
    n[0] = cl ((p.cabX - c.width * 0.5f) / std::max (0.01f, room.w - c.width));
    n[1] = cl ((p.cabY - c.depth - 0.01f) / std::max (0.01f, room.d - c.depth - 0.06f));
    n[2] = cl ((p.micX - 0.3f) / std::max (0.01f, room.w - 0.6f));
    n[3] = cl ((p.micY - 0.3f) / std::max (0.01f, room.d - 0.6f));
}

struct RoomIR { std::vector<float> left, right; float rt60 = 0.0f, mixingTime = 0.0f; int reflections = 0; };

namespace roomdetail
{
    struct V3 { float x, y, z; };
    inline V3 sub (V3 a, V3 b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
    inline float dot (V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
    inline float len (V3 a) { return std::sqrt (dot (a, a)); }

    // Adds gain * (impulse at `delay` samples, through cascaded one-pole low-passes) into ir.
    inline void addPath (std::vector<float>& ir, double delay, float gain, const float* lpHz, int numLp, double fs,
                         std::vector<double>& scratch)
    {
        const int start = (int) delay;
        if (start >= (int) ir.size() || gain == 0.0f) return;
        const double frac = delay - start;
        // length: long enough for the lowest low-pass to settle (to about -80 dB)
        double minHz = 20000.0;
        for (int i = 0; i < numLp; ++i) minHz = std::min (minHz, (double) lpHz[i]);
        const int n = std::min ((int) ir.size() - start, 8 + (int) std::ceil (1.5 * fs / (2.0 * kPi * std::max (40.0, minHz)) * (numLp + 2)));
        scratch.assign ((size_t) n, 0.0);
        scratch[0] = 1.0 - frac;
        if (n > 1) scratch[1] = frac;                        // fractional delay (linear)
        for (int s = 0; s < numLp; ++s)
        {
            const double a = std::exp (-2.0 * kPi * std::min ((double) lpHz[s], 0.45 * fs) / fs);
            double y = 0.0;
            for (int i = 0; i < n; ++i) { y = (1.0 - a) * scratch[(size_t) i] + a * y; scratch[(size_t) i] = y; }
        }
        for (int i = 0; i < n; ++i) ir[(size_t) (start + i)] += gain * (float) scratch[(size_t) i];
    }

    // Top-end cut-off for sound leaving the baffle at angle theta (radians from the front axis):
    // a piston of radius a is down about 3 dB where k a sin(theta) = 1.6.
    inline float beamHz (float theta, float a)
    {
        const float s = std::max (0.02f, std::sin (std::min (theta, 1.5707963f)));
        return std::min (20000.0f, 1.6f * 343.0f / (2.0f * (float) kPi * a * s));
    }
}

// Sabine reverberation time of the room (s).
inline float roomRT60 (const RoomSpec& r)
{
    const float V = r.w * r.d * r.h;
    const float Sw = 2.0f * (r.w * r.h + r.d * r.h) + r.w * r.d;    // walls + ceiling
    const float Sf = r.w * r.d;
    const float A = Sw * (1.0f - r.wallReflect * r.wallReflect) + Sf * (1.0f - r.floorReflect * r.floorReflect);
    return 0.161f * V / std::max (0.01f, A);
}

// The room mics' impulse response for the cabinet's sound (its close-miked signal is the input).
// Level: the direct sound of an on-axis mic 1 m away = 1.
inline RoomIR makeRoomIR (const RoomSpec& room, RoomPlacement pl, int cab, double fs, unsigned seed = 0x5ca1ab1eu)
{
    using namespace roomdetail;
    constexpr int kMaxOrder = 6;
    const CabRadiation c = cabRadiationFor (cab);
    pl = clampPlacement (pl, room, c);

    RoomIR out;
    const float V = room.w * room.d * room.h;
    const float S = 2.0f * (room.w * room.d + room.w * room.h + room.d * room.h);
    out.rt60 = roomRT60 (room);
    // reflections are listed one by one for this long after the direct sound (~3 sqrt(V) ms)
    const float early = std::max (0.030f, 0.003f * std::sqrt (V));

    // the two mics, each aimed at the cabinet and splayed outwards
    const V3 front { pl.cabX, pl.cabY, c.speakerZ };
    const V3 back  { pl.cabX, pl.cabY - c.depth, c.speakerZ };
    const V3 mc { pl.micX, pl.micY, pl.micZ };
    V3 toCab = sub (front, mc); { const float l = len (toCab); toCab = { toCab.x / l, toCab.y / l, toCab.z / l }; }
    // "left" = towards x = 0 when the mics face the back wall (x = 0 is the left wall seen from the front)
    const V3 side { toCab.y, -toCab.x, 0.0f };
    const float sideLen = std::max (1e-6f, std::sqrt (side.x * side.x + side.y * side.y));
    const V3 lDir { side.x / sideLen, side.y / sideLen, 0.0f };
    out.mixingTime = len (sub (front, mc)) / 343.0f + early;
    const float lenSec = out.mixingTime + std::min (2.0f, 1.1f * out.rt60);
    const size_t irLen = (size_t) std::ceil (lenSec * fs);
    out.left.assign (irLen, 0.0f);
    out.right.assign (irLen, 0.0f);
    V3 micPos[2] { { mc.x + lDir.x * pl.micSpacing * 0.5f, mc.y + lDir.y * pl.micSpacing * 0.5f, mc.z },
                   { mc.x - lDir.x * pl.micSpacing * 0.5f, mc.y - lDir.y * pl.micSpacing * 0.5f, mc.z } };
    const float sp = pl.micSplayDeg * (float) kPi / 180.0f;
    V3 micAxis[2];
    for (int m = 0; m < 2; ++m)
    {
        const float sgn = m == 0 ? 1.0f : -1.0f;   // left mic turns left
        const float cs = std::cos (sp), sn = std::sin (sp);
        micAxis[m] = { toCab.x * cs + lDir.x * sn * sgn, toCab.y * cs + lDir.y * sn * sgn, toCab.z * cs };
    }

    std::vector<double> scratch;
    const float maxDist = out.mixingTime * 343.0f;
    // Image sources (Allen & Berkley): per axis, mirror index n and parity q.
    auto bounces = [] (int n, int q) { return std::abs (n - q) + std::abs (n); };
    struct Src { V3 pos; float facingY; float polarity; float gain; bool rear; };
    const Src sources[2] { { front, 1.0f, 1.0f, 1.0f, false },
                           { back, -1.0f, -1.0f, c.openBack ? 0.7f : 0.0f, true } };
    const int N = (int) std::ceil (maxDist / std::min ({ room.w, room.d, room.h })) + 1;
    for (const auto& src : sources)
    {
        if (src.rear && ! c.openBack) continue;   // a closed box: its rear is the front source's back lobe
        for (int nx = -N; nx <= N; ++nx) for (int qx = 0; qx < 2; ++qx)
        for (int ny = -N; ny <= N; ++ny) for (int qy = 0; qy < 2; ++qy)
        for (int nz = -N; nz <= N; ++nz) for (int qz = 0; qz < 2; ++qz)
        {
            const int bx = bounces (nx, qx), by = bounces (ny, qy);
            // z: the floor is at 0, the ceiling at h. Reflections off the floor are |nz - qz|... per Allen & Berkley
            // the wall at 0 is hit |n - q| times and the wall at L |n| times.
            const int bzFloor = std::abs (nz - qz), bzCeil = std::abs (nz);
            const int order = bx + by + bzFloor + bzCeil;
            if (order > kMaxOrder) continue;
            const V3 ip { (1 - 2 * qx) * src.pos.x + 2.0f * nx * room.w,
                          (1 - 2 * qy) * src.pos.y + 2.0f * ny * room.d,
                          (1 - 2 * qz) * src.pos.z + 2.0f * nz * room.h };
            // the image faces the mirrored way: an odd number of y-mirrors turns it round
            const V3 facing { 0.0f, (qy ? -1.0f : 1.0f) * src.facingY, 0.0f };
            const float reflect = std::pow (room.wallReflect, (float) (bx + by + bzCeil)) * std::pow (room.floorReflect, (float) bzFloor);
            for (int m = 0; m < 2; ++m)
            {
                const V3 v = sub (micPos[m], ip);
                const float r = std::max (0.05f, len (v));
                if (r > maxDist) continue;
                const float cosT = dot (v, facing) / r;
                const float theta = std::acos (std::clamp (cosT, -1.0f, 1.0f));
                // The cone beams its top end forwards (a piston's roll-off off its axis), but not
                // all of it: the dust cap and the cone's break-up still send some top sideways, so
                // the off-axis cut levels out about 10 dB down (kSpill) instead of falling forever.
                constexpr float kSpill = 0.3f;
                float g = src.polarity * reflect / r;
                float beam = 0.0f;               // 0 = no directional low-pass on this path
                if (! src.rear)
                {
                    if (theta <= 1.5707963f) beam = beamHz (theta, c.beamRadius);
                    else if (c.openBack) { beam = beamHz (1.5707963f, c.beamRadius); g *= 0.5f; }
                    else beam = -220.0f;         // a closed box: only its lows get round to the back
                }
                else
                {   // the back of the cone through the open back: beams backwards, a little duller
                    if (theta > 1.5707963f) continue;   // its forward-going part is in the front source's rear lobe
                    g *= src.gain;
                    beam = 0.7f * beamHz (theta, c.beamRadius);
                }
                float lp[kMaxOrder + 4]; int nl = 0;
                for (int b = 0; b < std::min (order, kMaxOrder); ++b) lp[nl++] = room.bounceLpHz;
                lp[nl++] = 16000.0f / (1.0f + r / 20.0f);                 // air
                // the mic: a cardioid, aimed at the cabinet
                const float cosM = -dot (v, micAxis[m]) / r;
                g *= std::max (0.05f, 0.5f + 0.5f * cosM);
                auto& dst = m == 0 ? out.left : out.right;
                const double delay = (double) r / 343.0 * fs;
                if (beam < 0.0f)
                {   // shadowed: two poles at the given frequency, no spill
                    lp[nl] = -beam; lp[nl + 1] = -beam;
                    addPath (dst, delay, g, lp, nl + 2, fs, scratch);
                }
                else
                {
                    addPath (dst, delay, g * kSpill, lp, nl, fs, scratch);
                    lp[nl] = beam;
                    addPath (dst, delay, g * (1.0f - kSpill), lp, nl + 1, fs, scratch);
                }
                ++out.reflections;
            }
        }
    }

    // Tail: decaying noise from the mixing time on. Reverberant energy for a source whose
    // direct sound is 1/r: 16 pi (1 - a) / (S a) (diffuse field), times the cardioid's 1/3,
    // times what the cab sends into the room off its main axis (about half its on-axis power).
    {
        const float Sw = 2.0f * (room.w * room.h + room.d * room.h) + room.w * room.d;
        const float Sf = room.w * room.d;
        const float a = (Sw * (1.0f - room.wallReflect * room.wallReflect) + Sf * (1.0f - room.floorReflect * room.floorReflect)) / S;
        const float Erev = 16.0f * (float) kPi * (1.0f - a) / (S * a) / 3.0f * 0.5f;
        const float kLo = 13.8f / out.rt60, kHi = 13.8f / (out.rt60 * room.hfDecayRatio);
        std::mt19937 rng (seed);
        std::normal_distribution<float> nd (0.0f, 1.0f);
        const float split = std::exp (-2.0f * (float) kPi * 1500.0f / (float) fs);    // low / high band split
        const float power = std::exp (-2.0f * (float) kPi * beamHz (0.9f, c.beamRadius) / (float) fs);   // the cab's darker power response
        const size_t t0 = (size_t) (out.mixingTime * 0.6f * fs), t1 = (size_t) (out.mixingTime * fs);
        for (int m = 0; m < 2; ++m)
        {
            auto& ir = m == 0 ? out.left : out.right;
            float lo = 0.0f, pw = 0.0f;
            for (size_t i = t0; i < irLen; ++i)
            {
                const float t = (float) i / (float) fs;
                const float wn = nd (rng);
                pw = (1.0f - power) * wn + power * pw;                       // noise through the power response
                const float src = 0.7f * pw + 0.3f * wn;                       // with the cone's top-end spill
                lo = (1.0f - split) * src + split * lo;
                const float hi = src - lo;
                const float envLo = std::sqrt (Erev * kLo * std::exp (-kLo * t) / (float) fs);
                const float envHi = std::sqrt (Erev * kHi * std::exp (-kHi * t) / (float) fs);
                float fade = i >= t1 ? 1.0f : (float) (i - t0) / (float) std::max<size_t> (1, t1 - t0);
                const size_t fl = (size_t) (0.05 * fs);                   // end cleanly
                if (irLen - i < fl) fade *= (float) (irLen - i) / (float) fl;
                // white noise through the low-passes has less power than 1: make it up (about x2 for the split pair)
                ir[i] += fade * 1.6f * (lo * envLo + hi * envHi);
            }
        }
    }

    // The room hears the cabinet from a distance: no close-mic proximity bass.
    for (auto* ch : { &out.left, &out.right })
    {
        Biquad shelf; shelf.setup (Biquad::Type::LowShelf, fs, 180.0, 0.0, -4.0);
        for (auto& s : *ch) s = shelf.process (s);
    }
    return out;
}

} // namespace amp
