#pragma once
// Microphone placement on the built-in speaker cabinets.
//
// The cabinet voicings already sound like a dynamic mic close to the speaker,
// a little off the dust cap. That is the reference: a Dynamic mic at position 0.3,
// distance 0.1 changes nothing. Other settings are expressed as tone changes
// relative to it:
//   position  0 = centre of the dust cap (brightest) ... 1 = edge of the cone (darkest, warmer)
//   distance  0 = touching the grille (proximity bass) ... 1 = about 30 cm back (less bass, softer top)
//   type      Dynamic (57-style, the reference), Ribbon (121-style: smooth top, full lows), Condenser (87-style: flat, full lows, airy top)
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

        // Mic type, relative to the dynamic reference. The cabinets are voiced as a close-miked
        // 57-style dynamic (presence peak around 6 kHz, bass rolling off below ~200 Hz, steep top
        // above 10 kHz); the other two are its difference to their published response shapes:
        //   Condenser: an 87-style large-diaphragm cardioid, flat mids with a gentle, wide lift up
        //              top: full lows, no 6 kHz peak, open air above 10 kHz.
        //   Ribbon:    a 121-style figure-8 ribbon, flat from the lows to ~8 kHz then a smooth
        //              roll-off: no presence peak, full lows, a stronger proximity effect up close.
        // (Fitted to those shapes from 40 Hz to 15 kHz, within about 1 dB.)
        double loF = 100.0, loDb = 0.0, pkF = 6000.0, pkQ = 1.0, pkDb = 0.0, pk2F = 4000.0, pk2Q = 1.0, pk2Db = 0.0, hiF = 14000.0, hiDb = 0.0;
        if (s.type == MicType::Condenser) { loF = 90.0; loDb = 5.8; pkF = 6280.0; pkQ = 3.0; pkDb = -3.4; pk2F = 4000.0; pk2Q = 0.84; pk2Db = -2.5; hiDb = 10.0; }
        if (s.type == MicType::Ribbon)    { loF = 63.0; loDb = 8.5; pkF = 7080.0; pkQ = 0.51; pkDb = -5.6; pk2F = 3580.0; pk2Q = 3.0; pk2Db = 0.7; hiDb = 8.2; }
        const double prox = s.type == MicType::Ribbon ? 1.6 : 1.0;   // figure-8: more bass tip-up close in

        bands[0].setup (T::LowShelf,  sampleRate, 180.0,  0.0, proxDb * (proxDb > 0.0 ? prox : 1.0));
        bands[1].setup (T::Peaking,   sampleRate, 300.0,  0.8, bodyDb);
        bands[2].setup (T::Peaking,   sampleRate, 4500.0, 1.2, presDb);
        bands[3].setup (T::HighShelf, sampleRate, 3500.0, 0.0, shelfDb);
        bands[4].setup (T::HighShelf, sampleRate, 7000.0, 0.0, airDb);
        bands[5].setup (T::HighShelf, sampleRate, hiF,    0.0, hiDb);
        bands[6].setup (T::Peaking,   sampleRate, pkF,    pkQ, pkDb);
        bands[8].setup (T::Peaking,   sampleRate, pk2F,   pk2Q, pk2Db);
        bands[9].setup (T::LowShelf,  sampleRate, loF,    0.0, loDb);
        bands[7].setup (T::LowPass,   sampleRate, lpHz,   -3.0);      // Q in dB: -3 = Butterworth
        useLowPass = lpHz < 19000.0;

        // Level trim: moving the mic mostly changes the tone, not the volume. About 80 % of
        // the measured level change is made up (the cap is a bit louder, the edge and a
        // ribbon a bit quieter), so it still feels natural. Exactly 0 dB at the reference.
        const double typeLevelDb = s.type == MicType::Ribbon ? -1.3 : s.type == MicType::Condenser ? -0.9 : 0.0;
        const double levelDb = 2.3 * toCap - 2.7 * toEdge + typeLevelDb - 0.4 * further;
        trim = (float) std::pow (10.0, -0.8 * levelDb / 20.0);
    }

    inline float process (float x) noexcept
    {
        for (int i = 0; i < 7; ++i) x = bands[(size_t) i].process (x);
        x = bands[8].process (x);
        x = bands[9].process (x);
        return (useLowPass ? bands[7].process (x) : x) * trim;
    }

private:
    double sampleRate = 48000;
    MicSettings settings;
    Biquad bands[10];
    bool useLowPass = false;
    float trim = 1.0f;
};

} // namespace amp
