#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

// Knob / combo styling: "amp" knobs are black with a silver cap (on the amp
// face), "rack" knobs are dark with a red value arc (global section).
class AmpLookAndFeel : public juce::LookAndFeel_V4
{
public:
    AmpLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
};

// Segmented switch bound to a choice parameter.
class SegmentedChoice : public juce::Component
{
public:
    SegmentedChoice (juce::RangedAudioParameter& p, juce::StringArray items);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int preferredWidth() const { return items.size() * 104; }
private:
    juce::StringArray items;
    int index = 0;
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
    void setLampLevel (float v) { lamp = v; repaint (lampArea); }
private:
    struct Knob
    {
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
    std::vector<Knob> knobs;
    std::vector<Switch> switches;
    juce::Rectangle<int> face, lampArea;
    float lamp = 0.0f;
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

    SkunkProcessor& proc;
    AmpLookAndFeel lnf;
    int shownAmp = -1;

    juce::ComboBox ampBox, presetBox, cabBox;
    std::unique_ptr<AmpPanel> panel;

    juce::Slider inKnob, gateKnob, outKnob;
    juce::Label inLbl, gateLbl, outLbl, cabLbl;
    juce::ToggleButton limBtn { "Limiter" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ampAtt, cabAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> inAtt, gateAtt, outAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> limAtt;

    float mIn = 0, mOut = 0;
    juce::Rectangle<int> rack, meterArea;
};
