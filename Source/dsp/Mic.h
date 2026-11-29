#pragma once
// Microphone placement on the built-in speaker cabinets.
//
// The cabinet voicings already sound like a dynamic mic close to the speaker,
// a little off the dust cap. That is the reference: a Dynamic mic at position 0.3,
// distance 0.1 changes nothing. Other settings are expressed as tone changes
// relative to it:
//   position  0 = centre of the dust cap (brightest) ... 1 = edge of the cone (darkest, warmer)
//   distance  0 = touching the grille (proximity bass) ... 1 = about 30 cm back (less bass, softer top)
//   type      Dynamic (reference), Ribbon (dark, smooth, full low-mids), Condenser (full lows, flat mids, airy top)
#include "Filters.h"
#include <cmath>
#include <algorithm>

namespace amp {

namespace MicType { constexpr int Dynamic = 0, Ribbon = 1, Condenser = 2; }

struct MicSettings
{
    int type = MicType::Dynamic;
    float position = 0.3f;
    float distance = 0.1f;

    static constexpr float kRefPosition = 0.3f, kRefDistance = 0.1f;
    bool isReference() const
    {
        return type == MicType::Dynamic && std::abs (position - kRefPosition) < 1e-4f
                                        && std::abs (distance - kRefDistance) < 1e-4f;
    }
    bool operator== (const MicSettings& o) const { return type == o.type && position == o.position && distance == o.distance; }
    bool operator!= (const MicSettings& o) const { return ! (*this == o); }

    // Distance in centimetres and a plain-language name for the position (for the UI).
    static float distanceCm (float d) { return 1.0f + 29.0f * d; }
    static const char* positionName (float p)
    {
        return p < 0.12f ? "Centre of cap" : p < 0.4f ? "Cap edge" : p < 0.75f ? "Cone" : "Cone edge";
    }
};

class MicFilter
{
public:
    void prepare (double fs) { sampleRate = fs; configure (settings, true); reset(); }
    void reset() { for (auto& b : bands) b.reset(); }

    void configure (const MicSettings& s, bool force = false)
    {
        if (! force && s == settings) return;
        settings = s;
        using T = Biquad::Type;
        const double p = s.position, d = s.distance;
        const double pr = MicSettings::kRefPosition, dr = MicSettings::kRefDistance;

        // Position: on-axis at the cap is brighter, towards the cone edge darker and warmer.
        const double toCap  = p < pr ? (pr - p) / pr : 0.0;          // 0..1
        const double toEdge = p > pr ? (p - pr) / (1.0 - pr) : 0.0;  // 0..1
        const double presDb  = 2.0 * toCap - 3.0 * toEdge;            // 4.5 kHz "bite"
        const double shelfDb = 3.5 * toCap - 6.0 * toEdge;            // 3.5 kHz and up
        const double bodyDb  = 1.5 * toEdge;                          // 300 Hz warmth off-axis
        double lpHz = toEdge > 0.0 ? 18000.0 * std::pow (5000.0 / 18000.0, toEdge) : 20000.0;

        // Distance: proximity effect up close, thinner and softer further back.
        const double closer  = d < dr ? (dr - d) / dr : 0.0;
        const double further = d > dr ? (d - dr) / (1.0 - dr) : 0.0;
        const double proxDb  = 2.5 * closer - 5.0 * further;          // 180 Hz shelf
        const double airDb   = -3.0 * further;                        // 7 kHz shelf

        // Mic type, relative to the dynamic reference.
        double typeHiF = 3000.0, typeHiDb = 0.0, typeLoF = 250.0, typeLoDb = 0.0, typeMidDb = 0.0;
        if (s.type == MicType::Ribbon)    { typeHiF = 2500.0; typeHiDb = -3.5; typeLoF = 250.0; typeLoDb = 1.5; lpHz = std::min (lpHz, 9000.0); }
        // Condenser vs dynamic: fuller, extended lows (no dynamic bass roll-off), no forward
        // 1.8 kHz / 4.5 kHz "57" bumps, and an open, airy top above 5 kHz.
        if (s.type == MicType::Condenser) { typeHiF = 5000.0; typeHiDb = 6.0;  typeLoF = 110.0; typeLoDb = 3.0; typeMidDb = -2.0; }
        const double typePresDb = s.type == MicType::Condenser ? -3.0 : s.type == MicType::Ribbon ? -3.5 : 0.0; // no dynamic-style presence peak

        bands[0].setup (T::LowShelf,  sampleRate, 180.0,  0.0, proxDb);
        bands[1].setup (T::Peaking,   sampleRate, 300.0,  0.8, bodyDb);
        bands[2].setup (T::Peaking,   sampleRate, 4500.0, 1.2, presDb + typePresDb);
        bands[3].setup (T::HighShelf, sampleRate, 3500.0, 0.0, shelfDb);
        bands[4].setup (T::HighShelf, sampleRate, 7000.0, 0.0, airDb);
        bands[5].setup (T::HighShelf, sampleRate, typeHiF, 0.0, typeHiDb);
        bands[6].setup (T::Peaking,   sampleRate, typeLoF, s.type == MicType::Condenser ? 0.7 : 0.9, typeLoDb);
        bands[8].setup (T::Peaking,   sampleRate, 1800.0, 1.0, typeMidDb);
        bands[7].setup (T::LowPass,   sampleRate, lpHz,   -3.0);      // Q in dB: -3 = Butterworth
        useLowPass = lpHz < 19000.0;

        // Level trim: moving the mic mostly changes the tone, not the volume. About 80 % of
        // the measured level change is made up (the cap is a bit louder, the edge and a
        // ribbon a bit quieter), so it still feels natural. Exactly 0 dB at the reference.
        const double typeLevelDb = s.type == MicType::Ribbon ? -2.9 : s.type == MicType::Condenser ? -1.1 : 0.0;
        const double levelDb = 2.3 * toCap - 2.7 * toEdge + typeLevelDb - 0.4 * further;
        trim = (float) std::pow (10.0, -0.8 * levelDb / 20.0);
    }

    inline float process (float x) noexcept
    {
        for (int i = 0; i < 7; ++i) x = bands[(size_t) i].process (x);
        x = bands[8].process (x);
        return (useLowPass ? bands[7].process (x) : x) * trim;
    }

private:
    double sampleRate = 48000;
    MicSettings settings;
    Biquad bands[9];
    bool useLowPass = false;
    float trim = 1.0f;
};

} // namespace amp
