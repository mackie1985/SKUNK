#pragma once
// Base interface every amp model implements. JUCE-free, so models can be
// unit-tested and rendered offline (see tests/render_test.cpp).
//
// To add an amp:
//   1. Create Source/amps/YourAmp.h/.cpp deriving from AmpModel.
//   2. Register it in AmpRegistry.cpp (append to the end of the list!).
//   3. Add the .cpp to AMP_SOURCES in CMakeLists.txt.
// Parameters, host automation and the editor UI are generated automatically
// from params(); panel colours from theme().
#include <string>
#include <vector>
#include <memory>
#include <cstdint>
#include "../dsp/Cabinet.h"

namespace amp {

struct ParamSpec
{
    std::string id;                    // stable, never rename once released
    std::string name;                  // shown on the panel
    float minValue = 0.0f, maxValue = 10.0f, defaultValue = 5.0f;
    std::vector<std::string> choices;  // non-empty => switch / selector

    bool isChoice() const { return ! choices.empty(); }

    static ParamSpec knob (std::string id, std::string name, float def, float mn = 0.0f, float mx = 10.0f)
    {
        ParamSpec p; p.id = std::move (id); p.name = std::move (name);
        p.minValue = mn; p.maxValue = mx; p.defaultValue = def; return p;
    }
    static ParamSpec choice (std::string id, std::string name, std::vector<std::string> c, int def)
    {
        ParamSpec p; p.id = std::move (id); p.name = std::move (name);
        p.choices = std::move (c); p.minValue = 0.0f;
        p.maxValue = (float) p.choices.size() - 1.0f; p.defaultValue = (float) def; return p;
    }
};

// Colours for the amp's panel in the editor (0xAARRGGBB).
// Knob family drawn on the panel (follows the hardware the amp is modelled on).
enum class KnobStyle
{
    GoldCap,      // black knurled skirt with spun-metal cap (Marshall style; cap colour from knobCap)
    Skirted,      // black skirt printed 1-10, silver centre disc, read at 12 o'clock (blackface style)
    ChickenHead,  // pointer knob (colour from knobCap)
    Fluted,       // black fluted knob with a flat coloured insert (knobCap)
    RibbedSilver  // black ribbed cylinder with a brushed silver top
};

struct PanelTheme
{
    uint32_t tolexTop = 0xffc9cbcf, tolexBottom = 0xffa4a7ab; // covering
    uint32_t faceTop  = 0xfff1f2f3, faceBottom  = 0xffe3e4e6; // control panel
    uint32_t faceInk  = 0xff151515;                           // labels on the panel
    uint32_t plateInk = 0xff1a1a1c;                           // name on the covering
    uint32_t knobCap  = 0xffd9dadd;                           // knob cap colour
    uint32_t piping   = 0x80ffffff;                           // edge highlight
    KnobStyle knob    = KnobStyle::GoldCap;
};

class AmpModel
{
public:
    virtual ~AmpModel() = default;

    virtual std::string id() const = 0;           // e.g. "jubilee" (used as param prefix)
    virtual std::string name() const = 0;         // e.g. "Silver 25/55"
    virtual std::string description() const = 0; // one line for the UI
    virtual std::vector<ParamSpec> params() const = 0;
    virtual PanelTheme theme() const { return {}; }
    // Cabinet (index into cabinetNames()) selected when the user picks this amp.
    virtual int preferredCabinet() const { return Cab::Closed4x12; }

    // fs is the *oversampled* rate the model runs at.
    virtual void prepare (double fs, int maxBlockSize) = 0;
    virtual void reset() = 0;

    // Called once per block before process(), index matches params().
    virtual void setParam (int index, float value) = 0;

    // In-place mono processing. Input ~ guitar DI level (peaks around 0.3-0.5).
    virtual void process (float* samples, int numSamples) noexcept = 0;

    // Stereo amps (e.g. a stereo chorus combo) return true and implement
    // processStereo(): both buffers arrive holding the same mono input and
    // leave as the left / right outputs. Mono amps ignore this.
    virtual bool isStereo() const { return false; }
    virtual void processStereo (float* left, float* right, int numSamples) noexcept
    {
        process (left, numSamples);
        for (int i = 0; i < numSamples; ++i) right[i] = left[i];
    }
};

using AmpFactory = std::unique_ptr<AmpModel> (*)();

} // namespace amp
