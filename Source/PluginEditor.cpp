#include "PluginEditor.h"

using namespace juce;

namespace col
{
    const Colour bg      { 0xff111012 };
    const Colour panel   { 0xff1b1a1d };
    const Colour line    { 0xff2d2c2f };
    const Colour ink     { 0xffecebe8 };
    const Colour mute    { 0xffa9a7a2 };
    const Colour lamp    { 0xffff3b2f };
    const Colour faceInk { 0xff151515 };
}

static Font uiFont (float h, bool bold = true) { return Font (FontOptions (h, bold ? Font::bold : Font::plain)); }

//==============================================================================
AmpLookAndFeel::AmpLookAndFeel()
{
    setColour (ComboBox::backgroundColourId, Colour (0xff29282c));
    setColour (ComboBox::textColourId, col::ink);
    setColour (ComboBox::outlineColourId, Colour (0xff47454b));
    setColour (ComboBox::arrowColourId, col::mute);
    setColour (PopupMenu::backgroundColourId, Colour (0xff222125));
    setColour (PopupMenu::textColourId, col::ink);
    setColour (PopupMenu::highlightedBackgroundColourId, col::lamp.withAlpha (0.8f));
    setColour (Label::textColourId, col::ink);
    setColour (Slider::textBoxTextColourId, col::mute);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
}

void AmpLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                       float start, float end, Slider& s)
{
    const auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
    const float d = jmin (r.getWidth(), r.getHeight());
    const auto k = r.withSizeKeepingCentre (d, d);
    const float ang = start + pos * (end - start);
    const auto c = k.getCentre();

    if (s.getProperties()["style"] == "amp")
    {
        // drop shadow
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (k.translated (0, 3.0f));
        // black skirt
        g.setGradientFill (ColourGradient (Colour (0xff4a4a4d), c.x, k.getY(), Colour (0xff0d0d0e), c.x, k.getBottom(), false));
        g.fillEllipse (k);
        // silver cap
        const auto cap = k.reduced (d * 0.18f);
        g.setGradientFill (ColourGradient (Colour (0xfffafafa), cap.getX() + cap.getWidth() * 0.4f, cap.getY(),
                                           Colour (0xff6d6f73), cap.getRight(), cap.getBottom(), true));
        g.fillEllipse (cap);
        // pointer
        Path p; p.addRoundedRectangle (-1.5f, -d * 0.47f, 3.0f, d * 0.22f, 1.5f);
        g.setColour (Colours::white);
        g.fillPath (p, AffineTransform::rotation (ang).translated (c));
    }
    else
    {
        const float rad = d * 0.5f - 3.0f;
        Path track; track.addCentredArc (c.x, c.y, rad, rad, 0, start, end, true);
        g.setColour (Colour (0xff2d2c31)); g.strokePath (track, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        Path val; val.addCentredArc (c.x, c.y, rad, rad, 0, start, ang, true);
        g.setColour (col::lamp); g.strokePath (val, PathStrokeType (4.0f, PathStrokeType::curved, PathStrokeType::rounded));
        const auto body = k.reduced (9.0f);
        g.setGradientFill (ColourGradient (Colour (0xff3b3a40), c.x, body.getY(), Colour (0xff17161a), c.x, body.getBottom(), false));
        g.fillEllipse (body);
        Path p; p.addRoundedRectangle (-1.25f, -body.getHeight() * 0.5f + 3.0f, 2.5f, body.getHeight() * 0.28f, 1.2f);
        g.setColour (col::ink); g.fillPath (p, AffineTransform::rotation (ang).translated (c));
    }
}

void AmpLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (box.findColour (ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 7.0f);
    g.setColour (box.findColour (ComboBox::outlineColourId));    g.drawRoundedRectangle (r, 7.0f, 1.0f);
    Path a; const float ax = (float) w - 18.0f, ay = (float) h * 0.5f;
    a.addTriangle (ax - 5, ay - 2.5f, ax + 5, ay - 2.5f, ax, ay + 3.5f);
    g.setColour (col::mute); g.fillPath (a);
}

void AmpLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? Colour (0xffe8e6e1) : Colour (over ? 0xff34333a : 0xff29282c));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (Colour (0xff47454b)); g.drawRoundedRectangle (r, 7.0f, 1.0f);
    g.setColour (on ? Colour (0xff111111) : col::ink);
    g.setFont (uiFont (14.0f));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

//==============================================================================
SegmentedChoice::SegmentedChoice (RangedAudioParameter& p, StringArray it) : items (std::move (it))
{
    attachment = std::make_unique<ParameterAttachment> (p, [this] (float v) { index = roundToInt (v); repaint(); }, nullptr);
    attachment->sendInitialUpdate();
}

void SegmentedChoice::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colour (0xff2b2b2e)); g.fillRoundedRectangle (r, 7.0f);
    const float w = r.getWidth() / (float) items.size();
    for (int i = 0; i < items.size(); ++i)
    {
        auto seg = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight());
        if (i == index)
        {
            g.setColour (Colour (0xff111111)); g.fillRect (seg.reduced (0, 1.0f));
            g.setColour (col::lamp); g.fillRect (seg.removeFromBottom (3.0f).reduced (1.0f, 0));
        }
        if (i > 0) { g.setColour (Colour (0xff444444)); g.drawVerticalLine (roundToInt (r.getX() + w * (float) i), r.getY(), r.getBottom()); }
        g.setColour (i == index ? Colours::white : Colour (0xffbdbdbd));
        g.setFont (uiFont (13.5f));
        g.drawText (items[i], Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()), Justification::centred);
    }
    g.setColour (Colour (0xff444444)); g.drawRoundedRectangle (r, 7.0f, 1.0f);
}

void SegmentedChoice::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, items.size() - 1, (int) ((float) e.x / (float) getWidth() * (float) items.size()));
    attachment->setValueAsCompleteGesture ((float) i);
}

//==============================================================================
AmpPanel::AmpPanel (SkunkProcessor& p, int ampIndex)
{
    const auto& info = p.getAmpInfo()[(size_t) ampIndex];
    title = info.name; subtitle = info.description;

    for (auto& s : info.specs)
    {
        const String pid = SkunkProcessor::paramId (info.id, s.id);
        auto* param = p.apvts.getParameter (pid);
        if (param == nullptr) continue;

        auto label = std::make_unique<Label> (String(), String (s.name));
        label->setFont (uiFont (12.5f));
        label->setColour (Label::textColourId, col::faceInk);
        label->setJustificationType (Justification::centredBottom);
        addAndMakeVisible (*label);

        if (s.isChoice())
        {
            StringArray ch; for (auto& c : s.choices) ch.add (c);
            Switch sw; sw.label = std::move (label);
            sw.seg = std::make_unique<SegmentedChoice> (*param, ch);
            addAndMakeVisible (*sw.seg);
            switches.push_back (std::move (sw));
        }
        else
        {
            Knob k; k.label = std::move (label);
            k.slider = std::make_unique<Slider> (Slider::RotaryVerticalDrag, Slider::TextBoxBelow);
            k.slider->getProperties().set ("style", "amp");
            k.slider->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            k.slider->setTextBoxStyle (Slider::TextBoxBelow, true, 50, 18);
            k.slider->setColour (Slider::textBoxTextColourId, Colour (0xff2a2a2a));
            k.slider->setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            k.slider->setNumDecimalPlacesToDisplay (1);
            addAndMakeVisible (*k.slider);
            k.attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, pid, *k.slider);
            knobs.push_back (std::move (k));
        }
    }
}

AmpPanel::~AmpPanel()
{
    for (auto& k : knobs) k.attach.reset(); // detach before sliders die
}

void AmpPanel::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    // silver tolex
    g.setGradientFill (ColourGradient (Colour (0xffc9cbcf), 0, b.getY(), Colour (0xffa4a7ab), 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 14.0f);
    g.setColour (Colours::black.withAlpha (0.06f));
    for (float x = -b.getHeight(); x < b.getWidth(); x += 4.0f)
        g.drawLine (x, b.getBottom(), x + b.getHeight(), b.getY(), 1.0f);
    g.setColour (Colours::white.withAlpha (0.5f)); g.drawRoundedRectangle (b.reduced (1.0f), 14.0f, 1.5f);

    // name plate
    g.setColour (Colour (0xff1a1a1c));
    g.setFont (uiFont (26.0f));
    g.drawText (title, 26, 12, 400, 32, Justification::centredLeft);
    g.setColour (Colour (0xff333333));
    g.setFont (uiFont (13.0f, false));
    g.drawText (subtitle, 26, 40, 520, 18, Justification::centredLeft);

    // pilot lamp
    auto L = lampArea.toFloat();
    if (lamp > 0.001f)
    {
        g.setColour (col::lamp.withAlpha (0.35f * jmin (1.0f, lamp * 4.0f + 0.4f)));
        g.fillEllipse (L.expanded (7.0f));
    }
    g.setColour (lamp > 0.001f ? col::lamp : Colour (0xff5a1512));
    g.fillEllipse (L);
    g.setColour (Colour (0xff222222)); g.setFont (uiFont (12.0f));
    g.drawText ("ON", lampArea.getRight() + 6, lampArea.getY(), 30, lampArea.getHeight(), Justification::centredLeft);

    // brushed chrome face
    auto f = face.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xfff1f2f3), 0, f.getY(), Colour (0xffe3e4e6), 0, f.getBottom(), false));
    g.fillRoundedRectangle (f, 8.0f);
    g.setColour (Colours::black.withAlpha (0.05f));
    for (float x = f.getX(); x < f.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, f.getY(), f.getBottom());
    g.setColour (Colour (0xff6e7176)); g.drawRoundedRectangle (f, 8.0f, 2.0f);
    if (! switches.empty())
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawHorizontalLine (face.getBottom() - 62, f.getX() + 14, f.getRight() - 14);
    }
}

void AmpPanel::resized()
{
    auto b = getLocalBounds();
    lampArea = { b.getRight() - 64, 22, 16, 16 };
    face = b.reduced (16).withTrimmedTop (52);

    auto inner = face.reduced (14, 10);
    auto swRow = switches.empty() ? Rectangle<int>() : inner.removeFromBottom (52);
    const int nk = (int) knobs.size();
    if (nk > 0)
    {
        const int w = inner.getWidth() / nk;
        for (int i = 0; i < nk; ++i)
        {
            auto cell = inner.withX (inner.getX() + i * w).withWidth (w);
            knobs[(size_t) i].label->setBounds (cell.removeFromTop (30));
            knobs[(size_t) i].slider->setBounds (cell.withSizeKeepingCentre (jmin (w, 92), jmin (cell.getHeight(), 104)));
        }
    }
    int x = swRow.getX();
    for (auto& s : switches)
    {
        const int lw = 64;
        s.label->setJustificationType (Justification::centredRight);
        s.label->setBounds (x, swRow.getY() + 12, lw, 30);
        x += lw + 8;
        const int w = s.seg->preferredWidth();
        s.seg->setBounds (x, swRow.getY() + 10, w, 34);
        x += w + 20;
    }
}

//==============================================================================
SkunkEditor::SkunkEditor (SkunkProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);

    for (auto& a : proc.getAmpInfo()) ampBox.addItem (a.name, ampBox.getNumItems() + 1);
    addAndMakeVisible (ampBox);
    ampAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "amp", ampBox);

    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this]
    {
        if (const int id = presetBox.getSelectedId(); id > 0)
            proc.applyPreset (shownAmp, id - 1);
    };
    addAndMakeVisible (presetBox);

    for (auto& c : amp::cabinetNames()) cabBox.addItem (String (c), cabBox.getNumItems() + 1);
    addAndMakeVisible (cabBox);
    cabAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "cab", cabBox);

    auto setupKnob = [this] (Slider& s, Label& l, const String& text)
    {
        s.setSliderStyle (Slider::RotaryVerticalDrag);
        s.setTextBoxStyle (Slider::TextBoxRight, true, 72, 20);
        s.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        s.setColour (Slider::textBoxTextColourId, col::ink);
        s.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible (s);
        l.setText (text, dontSendNotification);
        l.setFont (uiFont (14.0f));
        l.setColour (Label::textColourId, col::mute);
        addAndMakeVisible (l);
    };
    setupKnob (inKnob, inLbl, "Input");
    setupKnob (gateKnob, gateLbl, "Gate");
    setupKnob (outKnob, outLbl, "Output");
    cabLbl.setText ("Cabinet", dontSendNotification);
    cabLbl.setFont (uiFont (14.0f)); cabLbl.setColour (Label::textColourId, col::mute);
    addAndMakeVisible (cabLbl);
    inAtt   = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "input", inKnob);
    gateAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "gate", gateKnob);
    outAtt  = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outKnob);
    addAndMakeVisible (limBtn);
    limAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "limiter", limBtn);

    setSize (980, 520);
    rebuildAmp();
    startTimerHz (30);
}

SkunkEditor::~SkunkEditor()
{
    stopTimer();
    panel.reset();
    setLookAndFeel (nullptr);
}

void SkunkEditor::rebuildAmp()
{
    shownAmp = jlimit (0, (int) proc.getAmpInfo().size() - 1, (int) proc.apvts.getRawParameterValue ("amp")->load());
    panel = std::make_unique<AmpPanel> (proc, shownAmp);
    addAndMakeVisible (*panel);

    presetBox.clear (dontSendNotification);
    const auto& pr = proc.getAmpInfo()[(size_t) shownAmp].presets;
    for (size_t i = 0; i < pr.size(); ++i) presetBox.addItem (String (pr[i].name), (int) i + 1);
    presetBox.setEnabled (! pr.empty());
    resized();
}

void SkunkEditor::timerCallback()
{
    const int a = (int) proc.apvts.getRawParameterValue ("amp")->load();
    if (a != shownAmp) rebuildAmp();
    mIn  = proc.meterIn.load();
    mOut = proc.meterOut.load();
    if (panel) panel->setLampLevel (mOut);
    repaint (meterArea);
}

void SkunkEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);
    g.setGradientFill (ColourGradient (Colour (0xff2a2830), (float) getWidth() * 0.5f, 0, col::bg, (float) getWidth() * 0.5f, (float) getHeight() * 0.7f, true));
    g.fillRect (getLocalBounds());

    g.setColour (col::ink); g.setFont (uiFont (24.0f));
    g.drawText ("SKUNK", 20, 14, 160, 30, Justification::centredLeft);

    g.setColour (col::panel); g.fillRoundedRectangle (rack.toFloat(), 12.0f);
    g.setColour (col::line);  g.drawRoundedRectangle (rack.toFloat().reduced (0.5f), 12.0f, 1.0f);

    // meters
    auto m = meterArea.toFloat();
    auto drawMeter = [&g] (Rectangle<float> r, float v, const String& name)
    {
        g.setColour (col::mute); g.setFont (uiFont (12.0f, false));
        g.drawText (name, r.removeFromLeft (30), Justification::centredLeft);
        g.setColour (Colour (0xff242327)); g.fillRoundedRectangle (r, 4.0f);
        const float db = Decibels::gainToDecibels (v, -60.0f);
        const float w = jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        g.setGradientFill (ColourGradient (Colour (0xff6fd36f), r.getX(), 0, col::lamp, r.getRight(), 0, false));
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * w), 4.0f);
    };
    drawMeter (m.removeFromTop (m.getHeight() * 0.5f).reduced (0, 5), mIn, "IN");
    drawMeter (m.reduced (0, 5), mOut, "OUT");
}

void SkunkEditor::resized()
{
    auto b = getLocalBounds().reduced (16, 0);
    auto top = b.removeFromTop (58).reduced (0, 12);
    top.removeFromLeft (170);
    ampBox.setBounds (top.removeFromLeft (240));
    top.removeFromLeft (10);
    presetBox.setBounds (top.removeFromLeft (190));

    rack = b.removeFromBottom (120).reduced (0, 12);
    b.removeFromBottom (4);
    if (panel) panel->setBounds (b);

    auto r = rack.reduced (16, 10);
    auto place = [&r] (Label& l, Component& c, int w)
    {
        auto cell = r.removeFromLeft (w);
        l.setBounds (cell.removeFromTop (22));
        c.setBounds (cell.removeFromLeft (130).reduced (0, 2));
        r.removeFromLeft (14);
    };
    place (inLbl, inKnob, 140);
    place (gateLbl, gateKnob, 140);
    place (outLbl, outKnob, 140);
    auto cabCell = r.removeFromLeft (200);
    cabLbl.setBounds (cabCell.removeFromTop (22));
    cabBox.setBounds (cabCell.withSizeKeepingCentre (cabCell.getWidth(), 36));
    r.removeFromLeft (14);
    limBtn.setBounds (r.removeFromLeft (96).withSizeKeepingCentre (96, 36).translated (0, 11));
    r.removeFromLeft (20);
    meterArea = r;
}
