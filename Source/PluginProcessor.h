#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "amps/AmpRegistry.h"
#include "dsp/Cabinet.h"
#include "dsp/Dynamics.h"

class SkunkProcessor : public juce::AudioProcessor
{
public:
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
    double getTailLengthSeconds() const override { return 0.0; }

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
        std::vector<amp::AmpPreset> presets;
    };
    const std::vector<AmpInfo>& getAmpInfo() const { return ampInfo; }
    static juce::String paramId (const juce::String& ampId, const std::string& p) { return ampId + "." + juce::String (p); }

    void applyPreset (int ampIndex, int presetIndex); // message thread

    juce::AudioProcessorValueTreeState apvts;

    // Level meters for the UI (peak, linear).
    std::atomic<float> meterIn { 0.0f }, meterOut { 0.0f };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void processChunk (float* mono, int n);

    struct Slot
    {
        std::unique_ptr<amp::AmpModel> model;
        std::vector<std::atomic<float>*> values;
    };
    std::vector<Slot> slots;
    std::vector<AmpInfo> ampInfo;

    std::unique_ptr<juce::dsp::Oversampling<float>> oversampler;
    static constexpr int osFactorLog2 = 2; // 4x
    juce::AudioBuffer<float> monoBuf, fadeBuf;
    int maxChunk = 512;
    double osRate = 192000.0;

    int current = 0, previous = -1, fadePos = 0, fadeLen = 1;

    amp::NoiseGate gate;
    amp::Cabinet cab;
    amp::Compressor limiter;
    juce::SmoothedValue<float> inGain, outGain;

    std::atomic<float>* pAmp = nullptr;
    std::atomic<float>* pIn = nullptr;
    std::atomic<float>* pGate = nullptr;
    std::atomic<float>* pOut = nullptr;
    std::atomic<float>* pCab = nullptr;
    std::atomic<float>* pLim = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SkunkProcessor)
};
