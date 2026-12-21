#pragma once
// The power amp driving a real speaker.
//
// A speaker's impedance is not flat: it rises to a few times its nominal value at the cone's
// resonance (around 60-110 Hz) and climbs again in the treble as the voice coil's inductance
// takes over. An amp with a stiff output (lots of negative feedback, or solid state) holds
// its voltage regardless; one with a soft output (little or no feedback, e.g. EL84 class A)
// lets the voltage rise wherever the impedance does, so the low end thumps and the top end
// opens up. That is the voltage divider  Z / (Z + Zout), normalised to the nominal load so
// the mids (and the amp's voicing) stay where they were.
//
// dampingFactor = nominal load / amp output impedance (0 = not a speaker amp: no effect).
#include "Filters.h"
#include "Cabinet.h"
#include <cmath>
#include <algorithm>

namespace amp {

struct SpeakerImpedance
{
    float resHz, resRatio, resQ;   // cone resonance: frequency, |Z| / nominal at the peak, sharpness
    float hfRatio;                 // |Z| / nominal around 5 kHz (voice-coil inductance)
};

inline SpeakerImpedance speakerImpedanceFor (int cab)
{
    switch (cab)
    {
        case Cab::Open1x12:      return {  85.0f, 5.0f, 4.0f, 2.8f };   // ceramic 12" in an open combo
        case Cab::Open2x12:      return {  80.0f, 4.5f, 4.0f, 3.0f };   // alnico 12"s
        case Cab::Open1x12Tweed: return {  90.0f, 5.5f, 4.5f, 3.0f };   // light alnico 12" in a small open box
        case Cab::Combo1x12:     return {  80.0f, 4.0f, 3.5f, 2.2f };   // heavy hi-fi 12", well damped
        case Cab::Closed4x12T75: return {  90.0f, 4.5f, 3.0f, 2.6f };
        case Cab::Closed4x12Birch: return { 95.0f, 4.5f, 3.0f, 2.5f };
        case Cab::Open2x12Clean: return {  75.0f, 4.0f, 3.5f, 2.5f };
        case Cab::Bass8x10:      return {  60.0f, 3.5f, 2.5f, 2.0f };   // eight 10"s in a sealed box
        case Cab::Bass4x12:      return {  75.0f, 4.0f, 3.0f, 2.3f };   // sealed 4x12 bass cab
        case Cab::Bass4x10Horn:  return {  65.0f, 3.5f, 2.5f, 1.8f };
        case Cab::Bass1x15:      return {  70.0f, 4.5f, 3.5f, 2.6f };   // sealed 1x15
        case Cab::Bass1x18:      return {  45.0f, 4.0f, 3.0f, 2.8f };   // ported 1x18, low resonance   // ported 4x10, crossover to the horn
        case Cab::Closed2x12:    return { 100.0f, 4.5f, 3.0f, 2.5f };   // sealed 2x12, 60 W cones
        case Cab::Closed4x12:
        case Cab::Closed4x12Vintage: return { 95.0f, 4.5f, 3.0f, 2.4f };   // sealed 4x12, lighter vintage cones
        default:                 return { 105.0f, 4.0f, 3.0f, 2.5f };   // sealed 4x12 (also used with loaded IRs)
    }
}

inline bool speakerLoadEnabled = true;   // for before/after comparisons only (demo renderer)

class SpeakerLoad
{
public:
    void prepare (double fs) { sampleRate = fs; configured = false; active = false; reset(); }
    void reset() { res.reset(); hf.reset(); }

    // Returns false when there is nothing to do (no speaker amp, or no speaker).
    bool configure (float dampingFactor, int cab)
    {
        if (configured && dampingFactor == df && cab == cabType) return active;
        const bool wasActive = active;
        configured = true; df = dampingFactor; cabType = cab;
        active = dampingFactor > 0.0f && speakerLoadEnabled;
        if (! active) return false;
        const auto z = speakerImpedanceFor (cab);
        const float zo = 1.0f / dampingFactor;                                   // in units of the nominal load
        auto gainDb = [zo] (float zRatio)
        {
            const float g = (zRatio / (zRatio + zo)) / (1.0f / (1.0f + zo));
            return 20.0f * std::log10 (g);
        };
        using T = Biquad::Type;
        res.setup (T::Peaking,   sampleRate, z.resHz, z.resQ, gainDb (z.resRatio));
        hf.setup  (T::HighShelf, sampleRate, 3000.0,  0.5,    gainDb (z.hfRatio));
        // Keep the overall loudness (and so every saved preset's level) where it was: the
        // thump and the sparkle come up, the rest comes down by the same overall amount.
        double p = 0.0, w = 0.0;
        for (double hz = 80.0; hz < 6000.0; hz *= 1.05)   // equal weight per octave
        {
            const double m = res.magnitudeAt (hz) * hf.magnitudeAt (hz);
            p += m * m; w += 1.0;
        }
        trim = (float) (1.0 / std::sqrt (p / w));
        if (! wasActive)
        {   // switched on: start clean, at the new level
            reset();
            trimNow = trim; trimLeft = 0;
        }
        else
        {   // another amp or cabinet while playing (e.g. a scene switch): keep the filters running
            // with the new curve and glide to the new level over 10 ms, so the change doesn't click
            trimLeft = std::max (1, (int) (0.01 * sampleRate));
            trimStep = (trim - trimNow) / (float) trimLeft;
        }
        return true;
    }

    inline float process (float x) noexcept
    {
        if (trimLeft > 0) { trimNow = --trimLeft == 0 ? trim : trimNow + trimStep; }
        return hf.process (res.process (x)) * trimNow;
    }

private:
    double sampleRate = 48000;
    bool configured = false, active = false;
    float df = -1.0f, trim = 1.0f, trimNow = 1.0f, trimStep = 0.0f;
    int trimLeft = 0;
    int cabType = -1;
    Biquad res, hf;
};

} // namespace amp
