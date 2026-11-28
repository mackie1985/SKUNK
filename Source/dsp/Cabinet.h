#pragma once
// Speaker cabinet stage, shared by every amp model.
// Add new cabinet voicings to cabinetNames() and Cabinet::configure().
// Index 2 ("Custom IR") is a pass-through; the plugin applies the loaded IR.
#include "Filters.h"
#include <vector>
#include <string>
#include <cmath>

namespace amp {

inline const std::vector<std::string>& cabinetNames()
{
    static const std::vector<std::string> names { "4x12 Closed Back", "Line Out (No Cab)", "Custom IR",
                                                   "1x12 Open Back", "2x12 Open Back (Alnico)" };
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

    // Energy of the built-in 4x12 impulse response at the current rate
    // (used to level-match loaded IRs).
    static float referenceEnergy (double fs)
    {
        Cabinet c; c.prepare (fs); c.setType (0);
        double e = 0;
        for (int i = 0; i < (int) fs; ++i) { const float y = c.process (i == 0 ? 1.0f : 0.0f); e += (double) y * y; }
        return (float) std::sqrt (e);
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
            case 0: // 4x12 closed back (same voicing as the browser prototype)
                add (T::HighPass, 78, 0.8);
                add (T::Peaking, 115, 1.4, 3.0);
                add (T::Peaking, 480, 1.0, -3.0);
                add (T::Peaking, 2600, 1.3, 4.5);
                add (T::LowPass, 4800, 0.7);
                add (T::LowPass, 6200, 0.5);
                outGain = 1.0f;
                break;
            case 3: // 1x12 open back (blackface combo, ceramic 12")
                add (T::HighPass, 70, 0.7);
                add (T::Peaking, 125, 1.2, 2.0);
                add (T::Peaking, 600, 0.9, -2.5);
                add (T::Peaking, 2400, 1.1, 3.5);
                add (T::Peaking, 4300, 1.6, 2.0);
                add (T::LowPass, 5600, 0.7);
                add (T::LowPass, 7500, 0.5);
                outGain = 0.965f; // level-matched to the 4x12
                break;
            case 4: // 2x12 open back, alnico "blue" speakers (chime)
                add (T::HighPass, 85, 0.8);
                add (T::Peaking, 110, 1.3, 1.5);
                add (T::Peaking, 420, 1.0, -2.5);
                add (T::Peaking, 2900, 1.2, 5.0);
                add (T::LowPass, 5200, 0.7);
                add (T::LowPass, 6800, 0.5);
                outGain = 0.933f; // level-matched to the 4x12
                break;
            case 1: // line out
                add (T::LowPass, 9000, 0.7);
                outGain = 0.5f;
                break;
            default: // pass-through: the processor convolves with a loaded IR
                outGain = 1.0f;
                break;
        }
    }

    double sampleRate = 48000;
    int type = 0;
    float outGain = 1.0f;
    std::vector<Biquad> bands;
};

} // namespace amp
