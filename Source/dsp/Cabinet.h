#pragma once
// Speaker cabinet voicings (EQ bands), shared by every amp model. The built-in speaker cabinets
// are played as impulse responses built on these voicings (see CabinetIR.h); Line Out uses the
// bands directly.
// Add new cabinet voicings to cabinetNames() and Cabinet::configure().
// Cab::CustomIR is a pass-through; the plugin applies the loaded IR.
#include "Filters.h"
#include <vector>
#include <string>
#include <cmath>

namespace amp {

// Cabinet choices, in menu order: speakers small to large, then a loaded IR,
// then no cabinet. The index is what the "cab" parameter stores.
namespace Cab
{
    constexpr int Open1x12 = 0, Open1x12Tweed = 1, Combo1x12 = 2, Open2x12 = 3, Open2x12Clean = 4, Closed2x12 = 5,
                  Closed4x12 = 6, Closed4x12Vintage = 7, Closed4x12T75 = 8, Closed4x12Birch = 9,
                  Bass8x10 = 10, Bass4x12 = 11, Bass4x10Horn = 12, Bass1x15 = 13, Bass1x18 = 14, CustomIR = 15, LineOut = 16;
    constexpr int NumSpeakerCabs = 15;  // the speaker cabinets come first (0 .. 14)
}

inline const std::vector<std::string>& cabinetNames()
{
    static const std::vector<std::string> names { "1x12 Open Back", "1x12 Open Back (Tweed)", "1x12 Combo (Californian)",
                                                   "2x12 Open Back (Alnico)", "2x12 Open Back (Clean)", "2x12 Closed Back (British)",
                                                   "4x12 Closed Back (Vintage)", "4x12 Closed Back (Old Green)", "4x12 Closed Back (Standard)",
                                                   "4x12 Closed Back (Birch)", "8x10 Bass",
                                                   "4x12 Bass (British)", "4x10 Bass + Horn", "1x15 Bass (Vintage)", "1x18 Bass (British)",
                                                   "Custom IR", "Line Out (No Cab)" };
    return names;
}

class Cabinet
{
public:
    Cabinet() { bands.reserve (16); } // no reallocation on the audio thread
    void prepare (double fs) { sampleRate = fs; configure(); reset(); }
    void reset() { for (auto& b : bands) b.reset(); }

    void setType (int t)
    {
        if (t != type) { type = t; configure(); }
    }

    inline float process (float x) noexcept
    {
        for (auto& b : bands) x = b.process (x);
        return x * outGain;
    }

private:
    void configure()
    {
        using T = Biquad::Type;
        bands.clear();
        auto add = [this] (T t, double f, double q, double g = 0.0)
        {
            Biquad b; b.setup (t, sampleRate, f, q, g); bands.push_back (b);
        };

        switch (type)
        {
            case Cab::Closed2x12: // closed-back 2x12 with 60 W "Vintage 30" style speakers: tight lows,
                add (T::HighPass, 82, 0.8);      // a forward upper-mid bite around 3 kHz, steep fizz roll-off
                add (T::Peaking, 125, 1.3, 2.5);
                add (T::Peaking, 420, 1.0, -2.0);
                add (T::Peaking, 1600, 1.1, 2.0);
                add (T::Peaking, 2900, 1.3, 5.0);
                add (T::Peaking, 4000, 1.5, 1.5);
                add (T::LowPass, 5000, 0.7);
                add (T::LowPass, 6400, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Closed4x12: // 60 W "Vintage 30" style 12"s (SKUNK's reference 4x12, the browser prototype's voicing)
                add (T::HighPass, 78, 0.8);
                add (T::Peaking, 115, 1.4, 3.0);
                add (T::Peaking, 480, 1.0, -3.0);
                add (T::Peaking, 2600, 1.3, 4.5);
                add (T::LowPass, 4800, 0.7);
                add (T::LowPass, 6200, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Closed4x12Vintage: // late-60s 4x12 with 25 W ceramic "green" speakers: warm, woody
                add (T::HighPass, 75, 0.8);   // mids, a gentler presence peak and an earlier, softer top
                add (T::Peaking, 110, 1.2, 2.5);
                add (T::Peaking, 450, 0.9, -1.5);
                add (T::Peaking, 1500, 1.0, 2.5);
                add (T::Peaking, 2800, 1.4, 2.0);
                add (T::LowPass, 4300, 0.7);
                add (T::LowPass, 5600, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Open1x12: // blackface combo, ceramic 12"
                add (T::HighPass, 70, 0.7);
                add (T::Peaking, 125, 1.2, 2.0);
                add (T::Peaking, 600, 0.9, -2.5);
                add (T::Peaking, 2400, 1.1, 3.5);
                add (T::Peaking, 4300, 1.6, 2.0);
                add (T::LowPass, 5600, 0.7);
                add (T::LowPass, 7500, 0.5);
                outGain = 0.965f; // level-matched to the 4x12
                break;
            case Cab::Open1x12Tweed: // late-50s tweed combo: a 15 W alnico 12" in a small open pine box. Lean,
                add (T::HighPass, 90, 0.7);      // loose lows, a big soft mid hump, an early and smooth top
                add (T::Peaking, 140, 1.2, 1.0);
                add (T::Peaking, 500, 1.0, -1.0);
                add (T::Peaking, 1300, 0.9, 3.0);
                add (T::Peaking, 2600, 1.2, 2.0);
                add (T::LowPass, 4600, 0.7);
                add (T::LowPass, 6000, 0.5);
                outGain = 0.95f;
                break;
            case Cab::Combo1x12: // mid-80s Californian 1x12 combo with a 200 W hi-fi style 12": flat and
                add (T::HighPass, 75, 0.75);     // extended, tight punchy lows, a clean presence lift, very little
                add (T::Peaking, 110, 1.2, 2.0); // break-up colour
                add (T::Peaking, 600, 1.0, -1.0);
                add (T::Peaking, 2200, 1.1, 1.5);
                add (T::Peaking, 4500, 1.5, 2.5);
                add (T::LowPass, 7000, 0.7);
                add (T::LowPass, 9000, 0.5);
                outGain = 0.95f;
                break;
            case Cab::Closed4x12T75: // late-80s rack-rig 4x12 with 75 W ceramic 12"s: scooped low mids, tight
                add (T::HighPass, 80, 0.8);       // bass and a sharp, bright upper peak around 4 kHz
                add (T::Peaking, 110, 1.4, 3.0);
                add (T::Peaking, 750, 1.0, -3.5);
                add (T::Peaking, 2300, 1.2, 2.0);
                add (T::Peaking, 4300, 1.6, 4.5);
                add (T::LowPass, 5800, 0.7);
                add (T::LowPass, 7200, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Closed4x12Birch: // 2000s British 4x12 in thick birch ply with 60 W "Vintage 30" style
                add (T::HighPass, 72, 0.8);       // speakers: deep, solid lows, a strong upper-mid push near 2.8 kHz,
                add (T::Peaking, 105, 1.2, 3.5);  // a stiff box that rings less
                add (T::Peaking, 450, 1.0, -2.0);
                add (T::Peaking, 1500, 1.1, 1.5);
                add (T::Peaking, 2800, 1.2, 5.0);
                add (T::LowPass, 4900, 0.7);
                add (T::LowPass, 6200, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Open2x12: // alnico "blue" speakers (chime)
                add (T::HighPass, 85, 0.8);
                add (T::Peaking, 110, 1.3, 1.5);
                add (T::Peaking, 420, 1.0, -2.5);
                add (T::Peaking, 2900, 1.2, 5.0);
                add (T::LowPass, 5200, 0.7);
                add (T::LowPass, 6800, 0.5);
                outGain = 0.933f; // level-matched to the 4x12
                break;
            case Cab::Open2x12Clean: // wide, flat, hi-fi 12"s for solid-state clean combos
                add (T::HighPass, 65, 0.7);
                add (T::Peaking, 100, 1.0, 1.0);
                add (T::Peaking, 500, 0.9, -1.5);
                add (T::Peaking, 3000, 1.0, 2.0);
                add (T::Peaking, 5200, 1.4, 2.0);
                add (T::LowPass, 7200, 0.7);
                add (T::LowPass, 9500, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Bass8x10: // sealed 8x10 bass cabinet: deep, punchy lows, low-mid growl, no tweeter
                add (T::HighPass, 38, 0.6);
                add (T::Peaking, 70, 1.1, 3.5);
                add (T::Peaking, 380, 0.9, -3.0);
                add (T::Peaking, 1100, 1.0, 2.0);
                add (T::Peaking, 2600, 1.4, 2.5);
                add (T::LowPass, 4200, 0.7);
                add (T::LowPass, 5200, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Bass4x12: // British 4x12 bass cabinet (heavy-duty 12"s, sealed): deep, round lows,
                add (T::HighPass, 45, 0.7);    // smooth mids and an early, soft top (the Super 92's partner)
                add (T::Peaking, 80, 1.0, 3.0);
                add (T::Peaking, 400, 0.9, -2.0);
                add (T::Peaking, 1200, 1.0, 1.5);
                add (T::Peaking, 2500, 1.3, 2.0);
                add (T::LowPass, 3800, 0.7);
                add (T::LowPass, 5000, 0.5);
                outGain = 1.0f;
                break;
            case Cab::Bass4x10Horn: // ported 4x10 with a horn tweeter: tight, punchy low mids and a
                add (T::HighPass, 42, 0.7);    // bright, hi-fi top (the Bass 800's partner)
                add (T::Peaking, 90, 1.0, 2.5);
                add (T::Peaking, 350, 1.0, -2.5);
                add (T::Peaking, 1000, 1.1, 2.0);
                add (T::Peaking, 3000, 1.2, 1.5);
                add (T::Peaking, 6500, 1.0, 3.0);
                add (T::LowPass, 10000, 0.7);
                outGain = 1.0f;
                break;
            case Cab::Bass1x15: // vintage sealed 1x15 (the classic flip-top combo's cab): round, warm
                add (T::HighPass, 45, 0.8);    // thump, a little low-mid honk and almost no top
                add (T::Peaking, 85, 1.0, 3.5);
                add (T::Peaking, 250, 0.9, 1.0);
                add (T::Peaking, 700, 1.0, -1.5);
                add (T::Peaking, 1500, 1.1, 1.5);
                add (T::LowPass, 2800, 0.7);
                add (T::LowPass, 3800, 0.5);
                outGain = 2.25f;  // level-matched to the 8x10 (measured): a single small-box speaker
                break;
            case Cab::Bass1x18: // British ported 1x18: the deepest lows of all, lean low mids,
                add (T::HighPass, 32, 0.7);    // a smooth, early top (pairs well with a 4x10 or 4x12 on top)
                add (T::Peaking, 55, 0.9, 4.0);
                add (T::Peaking, 300, 0.9, -2.5);
                add (T::Peaking, 1000, 1.0, 1.0);
                add (T::LowPass, 2400, 0.7);
                add (T::LowPass, 3300, 0.5);
                outGain = 2.6f;   // level-matched to the 8x10 (measured)
                break;
            case Cab::LineOut:
                add (T::LowPass, 9000, 0.7);
                outGain = 0.5f;
                break;
            default: // Cab::CustomIR - pass-through: the processor convolves with the loaded IR
                outGain = 1.0f;
                break;
        }
    }

    double sampleRate = 48000;
    int type = Cab::Closed4x12;
    float outGain = 1.0f;
    std::vector<Biquad> bands;
};

} // namespace amp
