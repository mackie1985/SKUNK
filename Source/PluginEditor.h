#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "Lang.h"
#include "dsp/PitchDetector.h"
#include "UpdateCheck.h"

// Knob / combo styling: "amp" knobs are black with a silver cap (on the amp
// face), "rack" knobs are dark with a red value arc (global section).
class AmpLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AmpLookAndFeel();
    int getSliderThumbRadius (juce::Slider& s) override
    {   // the mic pan slider uses its full width (its thumb is drawn narrow)
        return s.getProperties()["style"] == "pan" ? 6 : LookAndFeel_V4::getSliderThumbRadius (s);
    }
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
};

// Segmented switch bound to a choice parameter.
class SegmentedChoice : public juce::Component
{
public:
    // toggle = true: an OFF / ON parameter drawn as one bat toggle switch (up = on).
    SegmentedChoice (juce::RangedAudioParameter& p, juce::StringArray items, bool toggle = false);
    // Draw the toggle as a small white rocker with its name beside it (in a knob row).
    void setRocker (juce::String name, juce::Colour ink) { rockerName = std::move (name); rockerInk = ink; repaint(); }
    juce::String getRockerName() const { return rockerName; }
    // Draw the toggle as a black push button with its name above it (latching: in = on).
    void setPushButton (juce::String name, juce::Colour ink) { rockerName = std::move (name); rockerInk = ink; push = true; repaint(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int preferredWidth() const { return toggle ? 64 : items.size() * 104; }
    bool isToggle() const { return toggle; }
private:
    juce::StringArray items;
    int index = 0;
    bool toggle = false;
    juce::String rockerName;
    juce::Colour rockerInk { 0xffeeeeee };
    bool push = false;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

// The amp head: built from the current model's ParamSpecs.
class AmpPanel : public juce::Component
{
public:
    AmpPanel (SkunkProcessor&, int ampIndex);
    ~AmpPanel() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    // NAM Capture: "LOAD MODEL..." button and the loaded model's name
    bool isNamPanel() const { return namBtn != nullptr; }
    std::function<void()> onLoadNam;
    void setNamText (const juce::String& t) { if (t != namText) { namText = t; repaint(); } }
    void setNamPaused (bool b) { if (b != namPaused) { namPaused = b; repaint(); } }
private:
    std::unique_ptr<juce::TextButton> namBtn;
    juce::String namText;
    bool namPaused = false;
    juce::Rectangle<int> namArea;
    struct Knob // one cell of the knob row: a knob, or a stack of small rocker switches
    {
        bool centre = false; // flat at 12 o'clock (arrows under the label)
        bool fader = false;  // drawn as a vertical slider
        std::vector<std::unique_ptr<SegmentedChoice>> rockers;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    struct Switch
    {
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<SegmentedChoice> seg;
    };
    juce::String title, subtitle;
    amp::PanelTheme theme;
    std::vector<Knob> knobs;
    std::vector<Switch> switches;
    std::vector<juce::Rectangle<int>> cells;   // knob-row cells (for printed sections)
    juce::Rectangle<int> face;
    juce::TextButton bypassBtn { "BYPASS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAtt;
};

// STOMP page: the stomp boxes in front of the amp.
// A small rocker switch on a pedal face (Uni-Vibe CHORUS / VIBRATO, Mu-Tron RANGE / DRIVE /
// POWER). Click toggles the parameter between its two ends; the pressed-in side is darker.
class PedalRocker : public juce::Component
{
public:
    PedalRocker (juce::RangedAudioParameter&, juce::Colour cap);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isRight() const { return value >= 0.5f; }
private:
    std::unique_ptr<juce::ParameterAttachment> att;
    juce::RangedAudioParameter& param;
    juce::Colour cap;
    float value = 0.0f;   // normalised
};

class Footswitch : public juce::Component
{
public:
    explicit Footswitch (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    bool isOn() const { return on; }
    std::function<void()> onChange;
    // BOSS compact style: the whole lower half is a hinged treadle with a rubber pad.
    void setTreadle (juce::Colour bodyColour) { treadle = true; treadleColour = bodyColour; repaint(); }
    // Ibanez TS style: a wide rectangular switch plate.
    void setPlate() { plate = true; repaint(); }
    // Invisible click area (the wah's toe: press it to switch on / off).
    void setHidden() { hidden = true; repaint(); }
private:
    std::unique_ptr<juce::ParameterAttachment> att;
    bool on = false;
    bool treadle = false, plate = false, hidden = false;
    juce::Colour treadleColour;
};

// FET 76 push buttons stacked like the hardware, bound to a choice parameter.
// Ratio: 4 / 8 / 12 / 20 and ALL below, which lights every button (all buttons in).
// Meter: GR / +4 / +8.
class StackButtons : public juce::Component
{
public:
    StackButtons (juce::RangedAudioParameter&, juce::StringArray labels, bool lastLightsAll);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int getIndex() const { return index; }
private:
    juce::StringArray labels;
    bool allMode = false;
    int index = 0;
    std::unique_ptr<juce::ParameterAttachment> att;
    juce::Rectangle<float> buttonRect (int i) const;
};

// FET 76 VU meter: reads gain reduction (rests at 0 VU, swings left) or the output level.
class VuMeter : public juce::Component
{
public:
    void setReading (float vu);   // VU dB, -20 .. +3
    void paint (juce::Graphics&) override;
private:
    float shown = 0.0f;
};

// One slot on the board: empty ("+ ADD PEDAL") or a pedal with knobs, footswitch and
// move-left / move-right / remove buttons.
// A click area with no look of its own (the pedal face paints the button), e.g. the analog delay's MOD button.
struct ClickPad : public juce::Component
{
    std::function<void()> onClick;
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) onClick(); }
};

class SlotView : public juce::Component, public juce::DragAndDropTarget, private juce::Timer
{
public:
    SlotView (SkunkProcessor&, int slotIndex);
    ~SlotView() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    std::function<void (int from, int to)> onMove;
    bool isEmpty() const { return type <= 0; }
    // drag a pedal by its body onto another slot to swap the two
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    bool isInterestedInDragSource (const SourceDetails&) override;
    void itemDragEnter (const SourceDetails&) override;
    void itemDragMove (const SourceDetails&) override;
    void itemDragExit (const SourceDetails&) override;
    void itemDropped (const SourceDetails&) override;
private:
    bool dropHover = false, dragStarted = false;
    struct Knob { std::unique_ptr<juce::Slider> s; juce::String label; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    SkunkProcessor& proc;
    int slot, type = 0;
    juce::String pre;
    std::unique_ptr<juce::ParameterAttachment> typeAtt;
    std::vector<Knob> knobs;
    std::vector<std::unique_ptr<PedalRocker>> rockers;   // Uni-Vibe / Mu-Tron switches (pedalDefs order)
    std::unique_ptr<Footswitch> foot;
    std::unique_ptr<ClickPad> modBtn;      // Moss Echo: MOD on / off (k4 0 or 10)
    juce::Rectangle<float> modLed, ratStrip, ratLogo;
    std::unique_ptr<SegmentedChoice> mode; // Silver Boost normal / bright
    std::unique_ptr<StackButtons> ratio, meterSel; // FET 76
    std::unique_ptr<VuMeter> meter;                // FET 76
    void timerCallback() override;
    void paintFet (juce::Graphics&);
    void paintBoss (juce::Graphics&);   // BOSS compact (Orange One, Pink Echo)
    void paintKlon (juce::Graphics&);
    void paintMuff (juce::Graphics&);
    void paintMxr (juce::Graphics&);
    void paintRat (juce::Graphics&);
    void paintTs (juce::Graphics&);
    void paintEp (juce::Graphics&);
    void paintFuzzFace (juce::Graphics&);
    void paintWah (juce::Graphics&);
    void paintVibe (juce::Graphics&);
    void paintMutron (juce::Graphics&);
    void paintGeq (juce::Graphics&);    // the White Seven's slider panel (on a BOSS body)
    bool isBoss() const;
    bool isMxr() const { return type == amp::PedalType::Comp || type == amp::PedalType::Phaser
                              || type == amp::PedalType::Flanger117 || type == amp::PedalType::CarbonDelay; }
    float plateY = 0.0f, tsBoxY = 0.0f, mxrLogoY = 0.0f, bossStepY = 0.0f, epNameY = 0.0f;
    juce::Rectangle<float> treadle, geqArea, panelArea;
    int bossCentreKnob = 0;
    juce::TextButton addBtn { skunk::tr ("+  ADD PEDAL") }, removeBtn { "x" };
    // top-left "3  Rodent v": click to change the pedal or remove it
    struct NameButton : juce::Button
    {
        NameButton() : juce::Button ("pedal") {}
        juce::String number, name;
        void paintButton (juce::Graphics&, bool over, bool down) override;
    } nameBtn;
    juce::Rectangle<float> shell, led;
    void rebuild();
    void choosePedal (juce::Component* target);
    void setParam (const juce::String& id, float value);
};

class StompView : public juce::Component, public juce::DragAndDropContainer, private juce::Timer
{
public:
    explicit StompView (SkunkProcessor&);
    ~StompView() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    int getShownSlots() const { return shown; }
    void addSlots();       // +4 (up to amp::PedalBoard::kSlots), scrolls to them
    void removeSlots();    // -4, only when the last four are empty
    void scrollToSlot (int i);
private:
    // The row of slots inside the scrolling view; draws the arrows between them.
    struct Strip : juce::Component
    {
        std::vector<SlotView*> views;
        int shown = 4;
        void paint (juce::Graphics&) override;
    } strip;
    juce::Viewport view;
    juce::TextButton addSlotsBtn { skunk::tr ("+ 4 SLOTS") }, removeSlotsBtn { skunk::tr ("- 4 SLOTS") };
    SkunkProcessor& proc;
    std::vector<std::unique_ptr<SlotView>> slots;
    int shown = 4;
    void swapSlots (int a, int b);
    int neededSlots() const;          // enough groups of 4 to show every pedal on the board
    void setShown (int n, bool save);
    void layoutStrip();
    void timerCallback() override;
};

// Front view of a speaker with the two mics; drag a mic to move it across the cone.
class SpeakerView : public juce::Component
{
public:
    explicit SpeakerView (SkunkProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void setActive (bool a) { if (a != active) { active = a; repaint(); } }
    void refreshIfChanged();        // distance / blend move the markers; repaint only when they change
    std::function<void (int)> onSelect; // tells the page which mic is selected
    int getSelected() const { return selected; }
    void select (int m) { if (m != selected) { selected = m; repaint(); if (onSelect) onSelect (m); } }
private:
    SkunkProcessor& proc;
    std::unique_ptr<juce::ParameterAttachment> posA, posB;
    float pA = 0.3f, pB = 0.6f;
    float seen[5] { -1, -1, -1 };
    int dragging = -1, selected = 0;
    juce::Rectangle<float> presetButton (int i) const; // CAP / CONE / EDGE
    static constexpr float presetPos[3] { 0.0f, 0.55f, 1.0f };
    bool active = true;
    juce::Point<float> centre() const;
    float radius() const;
    juce::Point<float> micPoint (int mic) const;
    float xToPosition (float x) const;
};

// CAB page: a front view of the whole selected cabinet, styled after the cabinets each one is
// modelled on (covering, grille cloth, piping, speaker layout; no makers' logos), with the miked
// speaker highlighted.
class CabArt : public juce::Component
{
public:
    void paint (juce::Graphics&) override;
    void setCab (int c) { if (c != cab) { cab = c; repaint(); } }
    void setShowName (bool s) { if (s != showName) { showName = s; repaint(); } }   // off in the room view
private:
    int cab = -1;
    bool showName = true;
};

// CAB page, ROOM view: the room seen from the front and a little from above, with the
// cabinet (its front, as on the SPEAKER view) standing on the floor and the stereo room mics
// on their stand. Drag either to move it; the room IR follows (room.cabx / caby / micx / micy).
class RoomView : public juce::Component
{
public:
    explicit RoomView (SkunkProcessor&);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;   // the mics, when they stand in front of the cab
    void resized() override { layoutArt(); }
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void refreshIfChanged();   // ~30x per second while visible
private:
    static constexpr float kObjectScale = 2.2f;   // the cab and the mic stand, against the room
    SkunkProcessor& proc;
    CabArt art;
    float seen[8] { -1, -1, -1, -1, -1, -1, -1, -1 };
    int dragging = -1;                       // 0 = the cabinet, 1 = the room mics
    float grabDu = 0.0f, grabDv = 0.0f;      // where on the item it was grabbed (floor units)
    int hover = -1;
    // floor geometry: u 0..1 across (left to right wall), v 0..1 from the back wall to the front
    juce::Rectangle<float> roomArea() const;
    juce::Point<float> floorPoint (float u, float v) const;
    float pixelsPerMetre (float v) const;
    void floorFrom (juce::Point<float> p, float& u, float& v) const;
    void itemUV (int item, float& u, float& v) const;
    int hitTest (juce::Point<float> p) const;
    juce::Rectangle<float> cabBounds() const;
    juce::Point<float> micsPoint() const;
    void layoutArt();
    void drawMics (juce::Graphics&) const;
    bool micsInFront() const { float cu, cv, mu, mv; itemUV (0, cu, cv); itemUV (1, mu, mv); return mv > cv; }
    void setNorm (const char* id, float v);
};

// CAB page: mic placement on the built-in cabinets.
class CabView : public juce::Component
{
public:
    explicit CabView (SkunkProcessor&);
    ~CabView() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void update(); // ~30x per second while visible
    void mouseDown (const juce::MouseEvent&) override; // clicking a mic's panel selects that mic
private:
    struct MicColumn
    {
        juce::Label title, typeLbl, posLbl, distLbl, panLbl, panL, panR;
        std::unique_ptr<SegmentedChoice> type;
        juce::Slider pos, dist, pan;
        juce::TextButton phase { juce::String::fromUTF8 ("\xc3\x98") };   // the usual polarity sign
        juce::TextButton onOff { "ON" };
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> posAtt, distAtt, panAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> phaseAtt, onAtt;
        juce::Rectangle<int> area;
    };
    SkunkProcessor& proc;
    CabArt art;
    SpeakerView speaker;
    RoomView room;
    juce::TextButton roomTab { "ROOM" }, speakerTab { "SPEAKER" };   // what the left side shows
    juce::ComboBox roomBox;                                        // which room
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roomBoxAtt;
    bool showingRoom = false, roomOnShown = false;
    void showRoom (bool r);
    MicColumn mic[2];
    juce::Slider blend;
    juce::Label blendLbl, blendHint;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> blendAtt;
    juce::Rectangle<int> blendArea;
    // ROOM: the room mics on / off and their level (under BLEND)
    juce::Label roomLbl;
    juce::TextButton roomOn { "ON" };
    juce::Slider roomLevel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> roomOnAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> roomLevelAtt;
    juce::Rectangle<int> roomArea;
    bool active = true;
    bool micOnShown[2] { true, true };
    void setupColumn (MicColumn&, const juce::String& prefix, const juce::String& title);
};

// Chromatic tuner shown over the amp panel.
class TunerView : public juce::Component
{
public:
    explicit TunerView (SkunkProcessor&);
    void update();                  // call ~15x per second while visible
    void paint (juce::Graphics&) override;
    void resized() override;
    bool muteWanted() const { return muteBtn.getToggleState(); }
private:
    SkunkProcessor& proc;
    amp::PitchDetector detector;
    std::vector<float> buf;
    float a4 = 440.0f, cents = 0.0f, hz = 0.0f;
    std::string note; int octave = 0;
    int silentFrames = 100;
    juce::TextButton minus { "-" }, plus { "+" };
    juce::ToggleButton muteBtn { skunk::tr ("Mute output") };
    juce::Rectangle<int> refArea;
};

// MIDI footswitch settings (standalone): learn a CC for each action.
class MidiSettingsView : public juce::Component, private juce::Timer
{
public:
    explicit MidiSettingsView (MidiControl&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refresh();
    MidiControl& midi;
    struct Row { juce::Label name, assigned; juce::TextButton learn { skunk::tr ("Learn") }, clear { skunk::tr ("Clear") }; };
    std::vector<std::unique_ptr<Row>> rows;
    juce::ToggleButton toggleMode { skunk::tr ("My footswitch alternates 127 / 0 (toggle type)") };
    juce::Label info, devices, last;
};


// "SKUNK vX is available" strip shown over the bottom of the page when a newer release exists.
class UpdateBanner : public juce::Component
{
public:
    UpdateBanner();
    void show (const juce::String& tag);
    void paint (juce::Graphics&) override;
    void resized() override;
    std::function<void()> onSkip;
private:
    juce::String tag;
    juce::TextButton download { skunk::tr ("Download") }, later { skunk::tr ("Later") }, skip { skunk::tr ("Skip this version") };
};

class SkunkEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SkunkEditor (SkunkProcessor&);
    ~SkunkEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void rebuildAmp();

    // The UI is laid out at kBaseW x kBaseH and scaled to the window (drag the corner).
    static constexpr int kBaseW = 1100, kBaseH = 540;
    float uiScale() const { return (float) getWidth() / (float) kBaseW; }
    juce::Rectangle<int> toWindow (juce::Rectangle<int> r) const { return r.toFloat().transformedBy (juce::AffineTransform::scale (uiScale())).getSmallestIntegerContainer(); }
    juce::Point<int> toBase (juce::Point<float> p) const { return (p / uiScale()).toInt(); }
    static float loadSavedScale();
    static void saveScale (float);

    SkunkProcessor& proc;
    AmpLookAndFeel lnf;
    juce::Image logo;
    juce::Rectangle<int> logoArea;
    void showAbout();
    std::unique_ptr<skunk::UpdateCheck> updates;
    UpdateBanner updateBanner;
    juce::String updateTag;
    int shownAmp = -1;
    int seenStateLoads = 0;

    juce::ComboBox ampBox, presetBox, cabBox;
    juce::TextButton stompTab { "STOMP" }, ampTab { "AMP" }, cabTab { "CAB" }, tunerTab { "TUNER" }, irBtn { skunk::tr ("Load IR...") };
    juce::TextButton saveBtn { skunk::tr ("Save") }, deleteBtn { skunk::tr ("Delete") };
    juce::TextButton midiBtn { "MIDI" };   // standalone only
    // Settings (gear): quality, update check, about.
    struct GearButton : juce::Button
    {
        GearButton() : juce::Button ("Settings") {}
        void paintButton (juce::Graphics&, bool over, bool down) override;
    } settingsBtn;
    void showSettingsMenu();
    void showMidiSettings();
    int seenTunerPresses = 0, pageBeforeTuner = 1;
    void selectPage (int);
    void refreshPresetList();
    void savePresetDialog();
    void deletePresetDialog();
    void setRackVisible (bool);
    std::unique_ptr<juce::FileChooser> chooser;
    std::unique_ptr<TunerView> tuner;
    int tick = 0;
    juce::Rectangle<int> irNameArea, gateLed;
    float gateShown = -1.0f;
    enum Page { pageStomp, pageAmp, pageCab, pageTuner };
    std::unique_ptr<StompView> stompView;
    int page = pageAmp;
    void showPage (int);
    std::unique_ptr<CabView> cabView;
    std::unique_ptr<AmpPanel> panel;

    juce::Slider inKnob, gateKnob, outKnob;
    juce::Label inLbl, gateLbl, outLbl, cabLbl;
    juce::TextButton autoBtn;           // Auto Gain: learn / re-learn / off
    void autoGainClicked();
    void updateAutoGainButton();
    juce::uint32 autoFailUntil = 0;
    juce::ToggleButton limBtn { "Limiter" };
    juce::ToggleButton dualBtn { "Dual Mono" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampAtt, cabAtt;
    std::unique_ptr<juce::ParameterAttachment> ampParamAtt;   // amp menu is sorted by family, so it maps by item ID, not position
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAtt, gateAtt, outAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limAtt, dualAtt;

    float mIn = 0, mOut = 0, cpu = 0;
    juce::uint32 clipInUntil = 0, clipOutUntil = 0; // clip LEDs stay lit until this time (ms)
    void mouseDown (const juce::MouseEvent&) override; // click the meters to clear the clip LEDs
    void mouseMove (const juce::MouseEvent&) override; // hand cursor over the logo (About)
    juce::Rectangle<int> rack, meterArea;
};
