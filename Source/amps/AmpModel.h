#pragma once
// Base interface every amp model implements. JUCE-free, so models can be
// unit-tested and rendered offline (see tests/render_test.cpp).
//
// To add an amp:
//   1. Create Source/amps/YourAmp.h/.cpp deriving from AmpModel.
//   2. Register it in AmpRegistry.cpp. The list index is saved in presets: append it, or if
//      it is inserted, bump kStateLayout and add a migration (PluginProcessor.cpp).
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
    bool toggle = false;               // OFF / ON choice drawn as a single toggle switch
    bool centreDetent = false;         // flat / unity at 12 o'clock: marked with small arrows
    bool inlineSwitch = false;         // toggle drawn as a small rocker in the knob row (consecutive ones stack)
    bool rotary = false;               // selector drawn as a stepped rotary knob instead of buttons
    bool fader = false;                // knob drawn as a vertical slider (graphic EQ bands)

    ParamSpec centred() const { ParamSpec c = *this; c.centreDetent = true; return c; }
    ParamSpec inKnobRow() const { ParamSpec c = *this; c.inlineSwitch = true; return c; }
    ParamSpec asRotary() const { ParamSpec c = *this; c.rotary = true; return c; }
    ParamSpec asFader() const { ParamSpec c = *this; c.fader = true; return c; }

    bool isChoice() const { return ! choices.empty(); }

    static ParamSpec knob (std::string id, std::string name, float def, float mn = 0.0f, float mx = 10.0f)
    {
        ParamSpec p; p.id = std::move (id); p.name = std::move (name);
        p.minValue = mn; p.maxValue = mx; p.defaultValue = def; return p;
    }
    static ParamSpec toggleSwitch (std::string id, std::string name, bool def)
    {
        ParamSpec p = choice (std::move (id), std::move (name), { "OFF", "ON" }, def ? 1 : 0);
        p.toggle = true; return p;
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
    RibbedSilver, // black ribbed cylinder with a brushed silver top
    SmoothBlack,  // smooth glossy black knob with a white index line (1176 style; FET 76 pedal)
    PointerBlack, // black teardrop pointer knob with a white line, fine dash scale (rack preamp style)
    ClearAcrylic, // clear acrylic knob with a white line (EP Booster style)
    NumberedGrey, // light grey knob with a black pointer, printed 0-10 numbers around it (Californian high-gain heads)
    LedKey        // MIDI rack preamp: a red LED readout over a square key (drag it to set the value)
};

// A printed section on the control panel spanning knob-row cells first..last
// (a cell is a knob, or a stack of inline rockers).
struct PanelGroup
{
    int first = 0, last = 0;
    std::string label;
    uint32_t fill = 0;   // non-zero: section painted in this colour
    uint32_t ink  = 0;   // non-zero: label / knob ink inside the section
};

enum class GroupStyle
{
    Outline,  // rounded printed outlines, knob names on the top line, section name in the bottom line (British class A)
    Header    // section name on a rule across the top, thin dividers between the knobs (Japanese stereo combo)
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
    bool diamondPlate = false;   // chrome diamond-plate strip behind the name (American high-gain heads)
    uint32_t stripe   = 0;       // non-zero: coloured band across the top of the face, behind the knob labels
    uint32_t stripeInk = 0xffffffff; // knob label colour on that band
    bool chromeTrim   = false;   // thin chrome frame around the control panel
    bool rackEars     = false;   // rack unit: ears with handles and mounting slots, controls framed by a printed outline
    int numberedScale = 0;       // GoldCap knobs: printed numbers instead of dots. 1 = JCM800 style, 2 = plexi style (small knob, wide light scale)
    bool labelsBelow  = false;   // knob names under the knobs, value shown only while dragging (blackface)
    bool meshGrille   = false;   // expanded-metal grille across the top (Californian heads)
    bool hexGrille    = false;   // black honeycomb grille, grilleLogo showing through its holes (early-90s US high gain)
    const char* grilleLogo = "";
    bool pushButtons  = false;   // inline switches drawn as square black push buttons side by side (80s bass heads)
    std::vector<PanelGroup> groups;
    GroupStyle groupStyle = GroupStyle::Outline;
};

// Which group of the amp menu an amp belongs to.
enum class AmpFamily { Guitar = 0, Bass = 1, Capture = 2 };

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
    virtual AmpFamily family() const { return AmpFamily::Guitar; }   // heading in the amp menu
    // Year of the amp it is modelled on: the amp menu lists each family by era (which also runs
    // from clean to high gain) while the list index, saved in presets, never changes.
    virtual int year() const { return 0; }
    // How stiffly the power amp holds its output against the speaker's impedance swings:
    // nominal load / output impedance. Low = little or no negative feedback (the speaker's
    // resonance and treble rise come through), high = solid state. 0 = no power amp (DI,
    // captures): the speaker interaction is skipped.
    virtual float outputDamping() const { return 0.0f; }

    // The speaker the amp is playing into (Cab::...), set by the processor every block; amps
    // with a SpeakerDrive use it to push that speaker type (Line Out = no speaker).
    void setSpeaker (int cab) noexcept { speakerCab = cab; }
    // True when the amp drives the speaker's impedance itself (SpeakerDrive::loadIn before its
    // power tubes); the processor then leaves out its fixed SpeakerLoad filter.
    bool drivesSpeakerLoad() const noexcept { return speakerLoadInside; }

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

protected:
    int speakerCab = Cab::Closed4x12;
    bool speakerLoadInside = false;   // set by amps with a coupled SpeakerDrive
};

using AmpFactory = std::unique_ptr<AmpModel> (*)();

} // namespace amp
