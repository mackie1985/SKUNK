#pragma once
#include <array>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "amps/AmpRegistry.h"
#include "dsp/Cabinet.h"
#include "dsp/CabinetIR.h"
#include "dsp/RoomModel.h"
#include "dsp/SpeakerLoad.h"
#include "dsp/Mic.h"
#include "dsp/Pedals.h"
#include "dsp/Dynamics.h"
#include "MidiControl.h"
namespace amp { class NamModel; }

// Stomp box definitions shared by the processor (parameters) and the editor (STOMP page).
struct PedalKnobDef { const char* id; const char* label; float def; };
struct PedalDef { const char* id; const char* name; std::vector<PedalKnobDef> knobs; };
inline const std::vector<PedalDef>& pedalDefs()
{
    // Pedal type t (1..30, amp::PedalType) is pedalDefs()[t - 1]; knobs map to slotN.k1..k8.
    static const std::vector<PedalDef> defs {
        { "comp", "Squeeze",    { { "output", "Output", 5.0f }, { "sens", "Sensitivity", 5.0f } } },
        { "fuzz", "Round Fuzz", { { "volume", "Volume", 5.0f }, { "fuzz", "Fuzz", 6.0f } } },
        { "od",   "Green 808",  { { "drive", "Drive", 5.0f }, { "tone", "Tone", 5.0f }, { "level", "Level", 5.0f } } },
        { "boost", "Silver Boost", { { "boost", "Boost", 3.0f } } },
        { "ds",   "Orange One", { { "level", "Level", 5.0f }, { "tone", "Tone", 5.0f }, { "dist", "Dist", 5.0f } } },
        { "fet",  "FET 76",     { { "input", "Input", 5.0f }, { "output", "Output", 5.0f }, { "attack", "Attack", 5.0f }, { "release", "Release", 5.0f } } },
        { "klon", "Gold Horse", { { "gain", "Gain", 4.0f }, { "treble", "Treble", 5.0f }, { "output", "Output", 5.0f } } },
        { "muff", "Big Pi",     { { "volume", "Volume", 5.0f }, { "tone", "Tone", 5.0f }, { "sustain", "Sustain", 6.0f } } },
        { "delay", "Pink Echo", { { "rate", "Repeat Rate", 5.0f }, { "echo", "Echo", 4.0f }, { "intensity", "Intensity", 3.0f } } },
        { "geq",  "White Seven", { { "b100", "100", 5.0f }, { "b200", "200", 5.0f }, { "b400", "400", 5.0f }, { "b800", "800", 5.0f },
                                   { "b1k6", "1.6k", 5.0f }, { "b3k2", "3.2k", 5.0f }, { "b6k4", "6.4k", 5.0f }, { "level", "Level", 5.0f } } },
        { "wah",  "Black Wah",  { { "pedal", "Pedal", 5.0f }, { "auto", "Auto", 0.0f } } },
        { "oct",  "Blue Octave", { { "oct2", "Oct 2", 0.0f }, { "direct", "Direct Level", 5.0f }, { "oct1", "Oct 1", 5.0f } } },
        { "chorus", "Aqua Chorus", { { "rate", "Rate", 4.0f }, { "depth", "Depth", 5.0f } } },
        { "flanger", "Purple Flange", { { "manual", "Manual", 5.0f }, { "depth", "Depth", 5.0f }, { "rate", "Rate", 3.0f }, { "res", "Res", 5.0f } } },
        { "phaser", "Orange Phase", { { "speed", "Speed", 3.0f } } },
        { "vibe",  "Swirl Vibe",  { { "speed", "Speed", 4.0f }, { "intensity", "Intensity", 6.0f }, { "volume", "Volume", 5.0f }, { "mode", "Mode", 0.0f } } },
        { "envf",  "Chrome Filter", { { "mode", "Mode", 5.0f }, { "peak", "Peak", 6.0f }, { "gain", "Gain", 5.0f },
                                     { "range", "Range", 0.0f }, { "drive", "Drive", 10.0f } } },   // Range: 0 low / 10 high; Drive: 0 down / 10 up
        { "ns",    "White Hush", { { "threshold", "Threshold", 4.0f }, { "decay", "Decay", 5.0f } } },
        { "sd1",   "Yellow One", { { "level", "Level", 5.0f }, { "tone", "Tone", 5.0f }, { "drive", "Drive", 5.0f } } },
        { "bd2",   "Blue Drive", { { "level", "Level", 5.0f }, { "tone", "Tone", 5.0f }, { "gain", "Gain", 5.0f } } },
        { "rat",   "Rodent", { { "distortion", "Distortion", 5.0f }, { "filter", "Filter", 4.0f }, { "volume", "Volume", 5.0f } } },
        { "hm2",   "Heavy Two", { { "level", "Level", 5.0f }, { "low", "Low", 5.0f }, { "high", "High", 5.0f }, { "dist", "Dist", 6.0f } } },
        { "bassdi", "Steel Bass", { { "level", "Level", 5.0f }, { "blend", "Blend", 10.0f }, { "treble", "Treble", 5.0f },
                                    { "bass", "Bass", 5.0f }, { "drive", "Drive", 4.0f }, { "presence", "Presence", 5.0f } } },
        { "b7k",   "Dark 7", { { "level", "Level", 5.0f }, { "blend", "Blend", 5.0f }, { "drive", "Drive", 5.0f }, { "bass", "Bass", 5.0f },
                               { "lomid", "Lo Mids", 5.0f }, { "himid", "Hi Mids", 5.0f }, { "treble", "Treble", 5.0f }, { "grunt", "Grunt", 5.0f } } },
        { "od250", "Grey 250", { { "level", "Level", 5.0f }, { "gain", "Gain", 4.0f } } },
        { "treble", "Copper Treble", { { "boost", "Boost", 6.0f } } },
        { "flanger117", "Night Flange", { { "manual", "Manual", 5.0f }, { "width", "Width", 5.0f }, { "speed", "Speed", 3.0f }, { "regen", "Regen", 5.0f } } },
        { "carbon", "Moss Echo", { { "regen", "Regen", 4.0f }, { "mix", "Mix", 4.0f }, { "delay", "Delay", 5.0f }, { "mod", "Mod", 0.0f } } },
        { "harmony", "Ivory Harmony", { { "key", "Key", 0.0f }, { "scale", "Scale", 0.0f }, { "voice1", "Voice 1", 6.0f }, { "voice2", "Voice 2", 8.0f }, { "mix", "Mix", 6.0f } } },
        { "trem", "Mint Trem", { { "rate", "Rate", 5.0f }, { "wave", "Wave", 3.0f }, { "depth", "Depth", 6.0f } } },
    };
    return defs;
}

class SkunkProcessor : public juce::AudioProcessor, private juce::AsyncUpdater, private juce::Timer
{
public:
    static constexpr int kPedalKnobs = 8; // knobs per stomp slot (slotN.k1..k8; only the White Seven uses 5-8)
    SkunkProcessor();
    ~SkunkProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override   // the room mics ring on after the input stops
    { return pRoomOn != nullptr && pRoomOn->load() >= 0.5f ? (double) roomTail.load() : 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Amp registry info (read-only, safe from the UI thread).
    struct AmpInfo
    {
        juce::String id, name, description;
        std::vector<amp::ParamSpec> specs;
        amp::PanelTheme theme;
        int preferredCabinet = 0;
        int family = 0;
        int year = 0;     // menu order within the family   // amp::AmpFamily: the amp menu groups guitar amps, bass amps and captures
    };
    const std::vector<AmpInfo>& getAmpInfo() const { return ampInfo; }
    static juce::String paramId (const juce::String& ampId, const std::string& p) { return ampId + "." + juce::String (p); }

    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorValueTreeState apvts;

    // ---- User presets (message thread) ----
    // Stored as XML in <user data>/SKUNK/Presets/<name>.skunkpreset.
    // A new SKUNK window / plugin instance opens the preset that was loaded or
    // saved last (or the defaults if there is none).
    static juce::File getDataFolder();

    // Quality: how much the amp and pedals are oversampled. 2 = High (4x, the default),
    // 1 = Eco (2x, about half the CPU). A user setting shared by every SKUNK instance
    // (Settings.xml); changing it re-prepares this instance (latency changes too).
    static int loadQuality();
    static void saveQuality (int log2);
    void setQuality (int log2, bool persist = true);
    int getQuality() const { return osFactorLog2; }
    static juce::File getPresetFolder() { return getDataFolder().getChildFile ("Presets"); }
    juce::StringArray getPresetNames() const;
    bool savePreset (const juce::String& name);
    bool loadPreset (const juce::String& name);
    bool deletePreset (const juce::String& name);
    juce::String getCurrentPresetName() const { return apvts.state.getProperty ("presetName").toString(); }

    // ---- Custom cabinet IR (message thread) ----
    bool loadImpulseResponse (const juce::File& file);  // also selects "Custom IR"
    // From the file's bytes (e.g. the copy embedded in a session). source only names it.
    bool loadImpulseResponseData (const juce::MemoryBlock& data, const juce::File& source, bool selectCab);
    juce::String getIRName() const { return irName; }
    bool hasIR() const { return irLoaded.load(); }
    int getRoomCab() const;   // the cab standing in the room (a loaded IR or Line Out count as the 4x12)

    // NAM Capture amp: load a .nam model (message thread). Returns an error text, empty on success.
    // Picks Line Out when the capture includes a cabinet, the 4x12 when it doesn't.
    juce::String loadNamModel (const juce::File& file, bool chooseCabinet = true);
    // From the .nam file's text (e.g. the copy embedded in a session). source only names it.
    juce::String loadNamFromText (const juce::String& json, const juce::File& source, bool chooseCabinet);
    juce::String getNamName() const { return namName; }
    // True while the NAM capture is paused because the audio thread could not keep up
    // (buffer too small for this CPU). It retries on its own; a new buffer size, sample rate or
    // model starts over at once.
    bool isNamPaused() const { return namPaused.load(); }
    bool isNamShared() const;   // tests only: Dual Mono runs one capture for both sides at the moment
    std::atomic<double> namGuardExtraLoad { 0.0 };   // tests only: pretend the audio thread is this much busier
    bool hasNamSupport() const;

    // ---- Tuner ----
    // Copies the most recent n samples of the (decimated) input into dest.
    void readTunerSamples (float* dest, int n) const;
    // MIDI footswitch control (standalone app only; nullptr in the plug-ins).
    MidiControl* getMidiControl() const { return midiControl.get(); }
    // Gain reduction (dB) / output level (RMS dBFS) of a FET 76 in stomp slot i, for its meter.
    float getSlotOutputDb (int i) const { return juce::isPositiveAndBelow (i, amp::PedalBoard::kSlots) ? slotOut[i].load (std::memory_order_relaxed) : -120.0f; }
    float getSlotGainReduction (int i) const { return juce::isPositiveAndBelow (i, amp::PedalBoard::kSlots) ? slotGr[i].load (std::memory_order_relaxed) : 0.0f; }
    double getTunerRate() const { return tunerRate.load(); }
    static constexpr int tunerBufferSize = 8192;
    std::atomic<bool> tunerMute { false };

    // Level meters for the UI (peak, linear).
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f };
    std::atomic<float> cpuLoad { 0.0f };   // processing time / real time of the block (1 = 100 %), smoothed
    double cpuLoadAvg = 0.0;
    // Noise gate state for the LED: -1 = gate off, otherwise gain 0 (closed) .. 1 (open).
    std::atomic<float> gateState { -1.0f };
    // Set by the audio thread when a sample reaches full scale; the UI clears them.
    std::atomic<bool> clipIn { false }, clipOut { false };
    static constexpr float kClipLevel = 0.989f; // about -0.1 dBFS
    // Incremented whenever a preset / session is applied (lets the UI tell those
    // apart from the user picking another amp).
    std::atomic<int> stateLoads { 0 };

    // ---- Auto Gain: input level calibration ----
    // Learning listens to a few seconds of playing and picks the input gain that puts the
    // DI peaks at the level the amps are calibrated for (kAutoGainTargetDb). The result is
    // added on top of the Input knob (which stays a trim), saved with the session (not with
    // presets: it depends on the guitar and interface, not the sound) and remembered as the
    // default for new instances. Off = exactly the old behaviour.
    enum AutoGainState { agOff = 0, agLearning = 1, agOn = 2 };
    static constexpr float kAutoGainTargetDb = -12.0f;  // see Pedals.h: DI peaking ~-12 dBFS
    void startAutoGainLearn();      // message thread
    void cancelAutoGainLearn();
    void setAutoGainOff();
    int   getAutoGainState() const { return agState.load(); }
    float getAutoGainDb() const    { return agDb.load(); }
    float getAutoGainProgress() const { return agProgress.load(); } // 0..1 while learning
    bool  consumeAutoGainFailed()  { return agFailed.exchange (false); }
    float effectiveInputDb() const;

private:
    void handleAsyncUpdate() override;   // saves the learned value as the default
    void timerCallback() override;       // rebuilds the room IR when the room, the positions or the cab change
    void autoGainWindow (float windowPeak); // audio thread, once per 10 ms window
    std::atomic<int> agState { agOff }, agPrevState { agOff };
    std::atomic<float> agDb { 0.0f }, agProgress { 0.0f };
    std::atomic<bool> agFailed { false }, agRestart { false };
    std::array<float, 1600> agPeaks {};
    int agCount = 0, agWindows = 0, agWinLen = 480, agWinPos = 0;
    float agWinPeak = 0.0f;
    static void loadAutoGainDefault (bool& on, float& db);
    static void saveAutoGainDefault (bool on, float db);

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyStateXml (const juce::XmlElement&, bool keepBypass);
    static constexpr int kStateLayout = 10; // bump (with a migration) if menu orders change
    void rememberLastPreset (const juce::String& name);
    static juce::File lastPresetFile() { return getDataFolder().getChildFile ("LastPreset.txt"); }
    juce::uint32 createdAt = 0;
    void processChunk (float* left, float* right, int n, bool dual);

    struct Slot
    {
        std::unique_ptr<amp::AmpModel> model;
        std::vector<std::atomic<float>*> values;
        bool fullRig = false; // NAM Capture: Line Out skips the line-out filter (captures carry their own cab)
    };
    std::vector<Slot> slots;
    std::vector<std::unique_ptr<amp::AmpModel>> modelsR;   // Dual Mono: the right side's amps (same order)
    std::atomic<float>* pDual = nullptr;
    static BusesProperties makeBuses();
   #if SKUNK_WITH_NAM
    amp::NamModel* namRight() const;
   #endif
    bool dualWasOn = false;
    std::vector<AmpInfo> ampInfo;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    int osFactorLog2 = loadQuality(); // 2 = 4x, 1 = 2x
    int lastBlockSize = 0;            // 0 until the host has prepared us
    juce::AudioBuffer<float> workBuf, fadeBuf;
    int maxChunk = 512;
    double hostRate = 48000.0, osRate = 192000.0;

    int current = 0, previous = -1, fadePos = 0, fadeLen = 1;

    juce::dsp::Convolution convolution { juce::dsp::Convolution::NonUniform { 256 } };
    std::atomic<bool> irLoaded { false };
    juce::File irFile;
    juce::String namName, loadedNamPath;
    // Sessions carry a copy of the loaded NAM model and custom IR, so a project still opens
    // with the same sound when the files were moved, deleted or are on another computer.
    // Presets keep only the paths. (message thread)
    juce::String namJson, irName;
    juce::MemoryBlock irData;
    juce::String pendingNam;      // embedded copies from setStateInformation, used by applyStateXml
    juce::MemoryBlock pendingIr;
    bool hasPendingNam = false, hasPendingIr = false;
    static constexpr size_t kMaxEmbedBytes = 32u * 1024u * 1024u;
    std::atomic<bool> namPaused { false };
    double namLoadAvg = 0.0;     // smoothed audio-thread load (time used / time available)
    int namLoadBlocks = 0, namLateRun = 0;   // blocks measured / consecutive late blocks
    juce::int64 namPausedSamples = 0, namStableSamples = 0;   // time paused / running since the last retry
    double namRetrySeconds = 2.0;                             // wait before the next retry (doubles, up to 30 s)
    bool namRetried = false;                                  // running on a retry that hasn't held for 10 s yet
    static constexpr double kNamFirstRetry = 2.0, kNamMaxRetry = 30.0, kNamStableSeconds = 10.0;
    void resetNamGuard();
    void updateNamGuard (juce::int64 startTicks, int numSamples);
    amp::AmpModel* findAmp (const juce::String& id) const;
    float irGain = 1.0f;

    std::unique_ptr<std::atomic<float>[]> tunerBuf { new std::atomic<float>[tunerBufferSize] };
    std::atomic<int> tunerWrite { 0 };
    std::atomic<double> tunerRate { 24000.0 };
    int tunerDecim = 2, tunerCount = 0;
    float tunerAcc = 0.0f;

    amp::NoiseGate gate, gateR;
    amp::Cabinet cabL, cabR;
    amp::SpeakerLoad speakerL, speakerR;   // power amp vs speaker impedance (before the cabinet)
    // Built-in speaker cabinets as impulse responses (one convolver per cabinet, generated in
    // prepareToPlay). Switching cabinets crossfades from the old one for cabFadeLen samples.
    std::array<std::unique_ptr<juce::dsp::Convolution>, amp::Cab::NumSpeakerCabs> cabConv;   // indexed by Cab:: (the speaker cabinets come first)
    juce::AudioBuffer<float> cabScratch;
    // Room mics: the cabinet placed in a room (RoomModel.h), mixed in after the cabinet and mics.
    // Off by default, so sessions and presets from before sound the same. The IR is rebuilt on
    // the message thread (timerCallback, or prepareToPlay) and JUCE's convolver crossfades to it.
    juce::dsp::Convolution roomConv { juce::dsp::Convolution::NonUniform { 512 } };
    juce::AudioBuffer<float> roomBuf;
    juce::SmoothedValue<float> roomGain;
    bool roomActive = false;
    juce::String roomKey;               // what the loaded room IR was built for
    std::atomic<float> roomTail { 0.0f };
    std::atomic<float>* pRoomOn = nullptr, * pRoomLevel = nullptr, * pRoomType = nullptr;
    std::atomic<float>* pRoomPos[4] {};  // cab x, cab y, mics x, mics y (0..1 across / into the room)
    void updateRoomIR (bool force);
    int activeCabIR = -1, prevCabIR = -1, cabFadeLeft = 0, cabFadeLen = 1;
    // The cabinet playing (audio thread), and the short dip for a change to or from Line Out /
    // Custom IR: 1 = going down on the old cabinet, 2 = coming up on the new one.
    int cabUsed = -1, dipState = 0, dipLen = 240;
    float dipGain = 1.0f;
    int wantedCab() const;
    bool cabDipNeeded() const;
    // Mic placement on the built-in cabinets: mic A and mic B per channel, blended.
    amp::MicFilter micAL, micAR, micBL, micBR;
    float micBlendNow = 0.0f;
    float micGainNow[4] { 1.0f, 1.0f, 0.0f, 0.0f };
    void micTargets (float blend, float* out) const;   // mic A to L / R, mic B to L / R (blend, on, polarity, pan)
    // Stomp boxes in front of the amp (STOMP page), run at the oversampled rate.
    amp::PedalBoard board, boardR;
    void pushPedals();
    struct SlotParams { std::atomic<float>* type = nullptr; std::atomic<float>* on = nullptr; std::atomic<float>* k[kPedalKnobs] {}; std::atomic<float>* ratio = nullptr; };
    SlotParams slotParams[amp::PedalBoard::kSlots];
    std::unique_ptr<MidiControl> midiControl;
    std::atomic<float> slotGr[amp::PedalBoard::kSlots] {};
    std::atomic<float> slotOut[amp::PedalBoard::kSlots] {};
    std::atomic<float>* pBright = nullptr; // Silver Boost "Bright" switch (shared)
    std::atomic<float>* pMicA[3] {}; // type, position, distance
    std::atomic<float>* pMicB[3] {};
    std::atomic<float>* pMicBlend = nullptr;
    std::atomic<float>* pMicPan[2] {}, * pMicPhase[2] {}, * pMicOn[2] {};   // per mic: pan -100..100, polarity, on
    amp::Compressor limiter;
    juce::SmoothedValue<float> inGain, outGain;

    std::atomic<float>* pAmp = nullptr;
    std::atomic<float>* pIn = nullptr;
    std::atomic<float>* pGate = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pCab = nullptr;
    std::atomic<float>* pLim = nullptr;
    std::atomic<float>* pBypass = nullptr;

    // bypass: latency-aligned dry signal, crossfaded
    juce::SmoothedValue<float> bypassMix;
    juce::AudioBuffer<float> dryBuf;
    std::vector<float> dryDelay, dryDelayR;
    int dryPos = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkunkProcessor)
};
