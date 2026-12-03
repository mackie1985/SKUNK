#pragma once
// MIDI footswitch control for the standalone app.
//
//   Program Change n      -> load the n-th preset (presets in name order, n = 0 is the first)
//   CC (learnable)        -> next / previous preset, STOMP slot 1-4 on/off, tuner page,
//                            Black Wah pedal position (an expression pedal, 0-127)
//
// All MIDI inputs are opened (and re-scanned every 2 s, so a controller can be plugged in
// later). Messages are queued from the MIDI thread and handled on the message thread.
// The CC assignments are saved in MidiSettings.xml in SKUNK's data folder.
// The plug-in versions don't use this: the DAW handles MIDI there.
#include <juce_audio_devices/juce_audio_devices.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>

class SkunkProcessor;

class MidiControl : private juce::MidiInputCallback, private juce::Timer
{
public:
    enum Action { PresetNext, PresetPrev, Slot1, Slot2, Slot3, Slot4, Tuner, WahPedal, NumActions };
    static bool isContinuous (int a) { return a == WahPedal; }
    static juce::String actionName (int a);

    explicit MidiControl (SkunkProcessor&);
    ~MidiControl() override;

    // CC number for an action, or -1.
    int getCC (int action) const { return cc[action]; }
    void setCC (int action, int number);           // -1 clears; a CC is used by one action only
    void startLearning (int action) { learning = action; }
    void stopLearning() { learning = -1; }
    int learningAction() const { return learning; }

    // Footswitches that send 127 on press / 0 on release (momentary) act on the press;
    // ones that alternate 127 / 0 on each press (toggle) act on every message.
    bool isToggleMode() const { return toggleMode; }
    void setToggleMode (bool t) { toggleMode = t; save(); }

    juce::StringArray connectedDevices() const { return deviceNames; }
    juce::String lastMessage() const { return lastText; }

    // Incremented each time the tuner footswitch is pressed (the editor shows / hides the tuner).
    std::atomic<int> tunerPresses { 0 };

    // For tests: handle a message as if it came from a MIDI input.
    void handleForTest (const juce::MidiMessage& m) { handle (m); }

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    void timerCallback() override;
    void handle (const juce::MidiMessage&);
    void run (int action, int value);
    void loadPresetAt (int index);
    void stepPreset (int delta);
    void rescanDevices();
    void load();
    void save() const;

    SkunkProcessor& proc;
    int cc[NumActions] {};
    int learning = -1;
    bool toggleMode = false;
    int lastValue[128] {};
    juce::String lastText;

    std::vector<std::unique_ptr<juce::MidiInput>> inputs;
    juce::StringArray deviceNames;
    int scanTick = 0;

    // MIDI thread -> message thread
    static constexpr int kQueue = 256;
    juce::AbstractFifo fifo { kQueue };
    juce::uint32 queue[kQueue] {};                 // status | data1 << 8 | data2 << 16
};
