#include "PluginEditor.h"
#include "BinaryData.h"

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
    setColour (TextButton::buttonColourId, Colour (0xff29282c));
    setColour (TextButton::buttonOnColourId, Colour (0xffe8e6e1));
    setColour (TextButton::textColourOffId, col::ink);
    setColour (TextButton::textColourOnId, Colour (0xff111111));
    setColour (ComboBox::outlineColourId, Colour (0xff47454b));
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
        // Knurled black skirt + spun-metal cap, lit from the top left.
        const Colour ink ((uint32) (int64) s.getProperties().getWithDefault ("ink", (int64) 0xff151515));
        const Colour capCol ((uint32) (int64) s.getProperties().getWithDefault ("cap", (int64) 0xffd9dadd));
        const float R = d * 0.5f * 0.80f;          // leave room for the scale dots
        const float light = -MathConstants<float>::pi * 0.75f;

        // scale dots 0..10
        for (int i = 0; i <= 10; ++i)
        {
            const float a = start + (float) i / 10.0f * (end - start);
            const float rr = d * 0.5f - 3.0f;
            const float dot = (i % 5 == 0) ? 2.6f : 1.7f;
            g.setColour (ink.withAlpha (0.85f));
            g.fillEllipse (c.x + std::sin (a) * rr - dot, c.y - std::cos (a) * rr - dot, dot * 2, dot * 2);
        }

        // skirt outline with fine knurling (36 ribs)
        Path skirt;
        constexpr int ribs = 36, steps = 360;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = (float) i / steps * MathConstants<float>::twoPi;
            const float r = R * (0.985f + 0.015f * std::cos (t * ribs));
            const float x = c.x + std::sin (t) * r, y = c.y - std::cos (t) * r;
            if (i == 0) skirt.startNewSubPath (x, y); else skirt.lineTo (x, y);
        }
        skirt.closeSubPath();
        DropShadow (Colours::black.withAlpha (0.55f), (int) (R * 0.22f), { (int) (R * 0.05f), (int) (R * 0.12f) }).drawForPath (g, skirt);
        g.setGradientFill (ColourGradient (Colour (0xff3d3d41), c.x - R * 0.5f, c.y - R, Colour (0xff09090a), c.x + R * 0.4f, c.y + R, false));
        g.fillPath (skirt);
        if (ink.getPerceivedBrightness() > 0.5f) // dark panel: a faint rim keeps the knob readable
        {
            g.setColour (Colours::white.withAlpha (0.22f));
            g.strokePath (skirt, PathStrokeType (1.2f));
        }

        // rib shading: faces toward the light catch it
        for (int i = 0; i < ribs; ++i)
        {
            const float a = (float) i / ribs * MathConstants<float>::twoPi + ang;
            const float lit = std::cos (a - light);
            const Colour col = lit > 0 ? Colours::white.withAlpha (0.05f + 0.13f * lit)
                                       : Colours::black.withAlpha (0.25f * -lit);
            g.setColour (col);
            g.drawLine (c.x + std::sin (a) * R * 0.80f, c.y - std::cos (a) * R * 0.80f,
                        c.x + std::sin (a) * R * 0.98f, c.y - std::cos (a) * R * 0.98f, R * 0.035f);
        }

        // flat top of the skirt
        const auto top = Rectangle<float> (R * 1.62f, R * 1.62f).withCentre (c);
        g.setGradientFill (ColourGradient (Colour (0xff2c2c30), c.x, top.getY(), Colour (0xff0e0e10), c.x, top.getBottom(), false));
        g.fillEllipse (top);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawEllipse (top.reduced (0.5f), 1.0f);

        // white index line on the skirt
        {
            Path pl; pl.addRoundedRectangle (-R * 0.035f, -R * 0.97f, R * 0.07f, R * 0.30f, R * 0.035f);
            g.setColour (Colours::black.withAlpha (0.4f));
            g.fillPath (pl, AffineTransform::rotation (ang).translated (c.x + 0.6f, c.y + 1.0f));
            g.setColour (Colour (0xfff4f2ec));
            g.fillPath (pl, AffineTransform::rotation (ang).translated (c));
        }

        // spun-metal cap
        const float cr = R * 0.60f;
        const auto cap = Rectangle<float> (cr * 2, cr * 2).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (cap.translated (0, cr * 0.05f).expanded (cr * 0.03f));
        g.setGradientFill (ColourGradient (capCol.brighter (0.55f), cap.getX(), cap.getY(),
                                           capCol.darker (0.55f), cap.getRight(), cap.getBottom(), false));
        g.fillEllipse (cap);
        for (int i = 1; i < 16; ++i) // concentric turning marks
        {
            const float rr = cr * (float) i / 16.0f;
            g.setColour ((i % 2 ? Colours::white : Colours::black).withAlpha (0.045f));
            g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, cr / 16.0f);
        }
        // soft specular highlight + bevel
        {
            ColourGradient hl (Colours::white.withAlpha (0.55f), c.x - cr * 0.35f, c.y - cr * 0.45f,
                               Colours::white.withAlpha (0.0f), c.x + cr * 0.1f, c.y + cr * 0.15f, true);
            g.setGradientFill (hl);
            g.fillEllipse (cap.reduced (cr * 0.06f));
        }
        g.setColour (Colours::white.withAlpha (0.45f));
        g.drawEllipse (cap.reduced (1.0f), 1.0f);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.drawEllipse (cap.expanded (0.5f), 1.0f);

        // engraved line on the cap
        Path el; el.addRoundedRectangle (-1.1f, -cr * 0.92f, 2.2f, cr * 0.45f, 1.1f);
        g.setColour (Colours::black.withAlpha (0.6f));
        g.fillPath (el, AffineTransform::rotation (ang).translated (c));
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
    title = info.name; subtitle = info.description; theme = info.theme;
    const Colour ink (theme.faceInk);

    // Bypass: passes the dry input straight to the output.
    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (TextButton::buttonColourId, Colour (0xff1d1c20));
    bypassBtn.setColour (TextButton::buttonOnColourId, col::lamp);
    bypassBtn.setColour (TextButton::textColourOffId, Colour (0xffd8d6d0));
    bypassBtn.setColour (TextButton::textColourOnId, Colours::white);
    addAndMakeVisible (bypassBtn);
    bypassAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "bypass", bypassBtn);

    for (auto& s : info.specs)
    {
        const String pid = SkunkProcessor::paramId (info.id, s.id);
        auto* param = p.apvts.getParameter (pid);
        if (param == nullptr) continue;

        auto label = std::make_unique<Label> (String(), String (s.name));
        label->setFont (uiFont (12.5f));
        label->setColour (Label::textColourId, ink);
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
            k.slider->setColour (Slider::textBoxTextColourId, ink.withAlpha (0.85f));
            k.slider->getProperties().set ("cap", (int64) theme.knobCap);
            k.slider->getProperties().set ("ink", (int64) theme.faceInk);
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
    bypassAtt.reset();
    for (auto& k : knobs) k.attach.reset(); // detach before sliders die
}

void AmpPanel::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const Colour tolexTop (theme.tolexTop), tolexBot (theme.tolexBottom);
    const bool darkTolex = tolexTop.getPerceivedBrightness() < 0.5f;
    // covering
    g.setGradientFill (ColourGradient (tolexTop, 0, b.getY(), tolexBot, 0, b.getBottom(), false));
    g.fillRoundedRectangle (b, 14.0f);
    g.setColour (darkTolex ? Colours::white.withAlpha (0.035f) : Colours::black.withAlpha (0.06f));
    for (float x = -b.getHeight(); x < b.getWidth(); x += 4.0f)
        g.drawLine (x, b.getBottom(), x + b.getHeight(), b.getY(), 1.0f);
    g.setColour (Colour (theme.piping)); g.drawRoundedRectangle (b.reduced (1.0f), 14.0f, 1.5f);

    // name plate
    const Colour plate (theme.plateInk);
    g.setColour (plate);
    g.setFont (uiFont (26.0f));
    g.drawText (title, 26, 12, 400, 32, Justification::centredLeft);
    g.setColour (plate.withAlpha (0.75f));
    g.setFont (uiFont (13.0f, false));
    g.drawText (subtitle, 26, 40, 560, 18, Justification::centredLeft);

    // brushed metal face
    auto f = face.toFloat();
    const Colour faceTop (theme.faceTop), faceBot (theme.faceBottom);
    g.setGradientFill (ColourGradient (faceTop, 0, f.getY(), faceBot, 0, f.getBottom(), false));
    g.fillRoundedRectangle (f, 8.0f);
    g.setColour (Colours::black.withAlpha (0.05f));
    for (float x = f.getX(); x < f.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, f.getY(), f.getBottom());
    g.setColour (faceBot.darker (0.6f)); g.drawRoundedRectangle (f, 8.0f, 2.0f);
    if (! switches.empty())
    {
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawHorizontalLine (face.getBottom() - 62, f.getX() + 14, f.getRight() - 14);
    }
}

void AmpPanel::resized()
{
    auto b = getLocalBounds();
    bypassBtn.setBounds (b.getRight() - 128, 16, 108, 32);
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
            const int kw = switches.empty() ? 140 : 112, kh = switches.empty() ? 160 : 128;
            knobs[(size_t) i].slider->setBounds (cell.withSizeKeepingCentre (jmin (w, kw), jmin (cell.getHeight(), kh)));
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
TunerView::TunerView (SkunkProcessor& p) : proc (p)
{
    for (auto* b : { &minus, &plus }) addAndMakeVisible (*b);
    addAndMakeVisible (muteBtn);
    muteBtn.setToggleState (true, dontSendNotification);
    muteBtn.onClick = [this] { proc.tunerMute.store (isVisible() && muteBtn.getToggleState()); };
    minus.onClick = [this] { a4 = jmax (420.0f, a4 - 1.0f); repaint(); };
    plus.onClick  = [this] { a4 = jmin (460.0f, a4 + 1.0f); repaint(); };
    buf.resize (4096);
}

void TunerView::update()
{
    proc.readTunerSamples (buf.data(), (int) buf.size());
    const auto r = detector.detect (buf.data(), (int) buf.size(), proc.getTunerRate());
    if (r.hz > 0.0f && r.clarity > 0.75f)
    {
        std::string n; int oct; float c;
        amp::PitchDetector::noteFor (r.hz, a4, n, oct, c);
        const bool same = (n == note && oct == octave && silentFrames < 4);
        cents = same ? cents + 0.45f * (c - cents) : c; // smooth the needle
        note = n; octave = oct; hz = r.hz;
        silentFrames = 0;
    }
    else
        ++silentFrames;
    repaint();
}

void TunerView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Colour (0xf2121114)); g.fillRoundedRectangle (b, 14.0f);
    g.setColour (col::line); g.drawRoundedRectangle (b.reduced (0.5f), 14.0f, 1.0f);

    g.setColour (col::mute); g.setFont (uiFont (15.0f));
    g.drawText ("TUNER", 24, 16, 200, 24, Justification::centredLeft);

    const bool active = silentFrames < 8; // hold the last note briefly
    const float ac = std::abs (cents);
    const Colour state = ac <= 3.0f ? Colour (0xff5bd66b) : (ac <= 15.0f ? Colour (0xfff2c94b) : col::lamp);

    // note name
    const float top = jmax (40.0f, b.getHeight() * 0.5f - 170.0f);
    auto noteArea = Rectangle<float> (b.getCentreX() - 160, top, 320, 110);
    g.setColour (active ? (ac <= 3.0f ? state : col::ink) : col::ink.withAlpha (0.25f));
    g.setFont (uiFont (96.0f));
    const String nm = active ? String (note) : String ("-");
    g.drawText (nm, noteArea, Justification::centred);
    if (active)
    {
        g.setFont (uiFont (26.0f));
        g.setColour (col::mute);
        const float w = GlyphArrangement::getStringWidth (uiFont (96.0f), nm);
        g.drawText (String (octave), noteArea.getCentreX() + w * 0.5f + 4, noteArea.getBottom() - 46, 40, 30, Justification::centredLeft);
    }

    // cents scale
    auto sc = Rectangle<float> (b.getWidth() * 0.12f, top + 140, b.getWidth() * 0.76f, 60);
    const float cx = sc.getCentreX();
    auto xFor = [&] (float c) { return cx + c / 50.0f * sc.getWidth() * 0.5f; };
    g.setColour (Colour (0xff5bd66b).withAlpha (0.18f));
    g.fillRoundedRectangle (Rectangle<float> (xFor (-3), sc.getY(), xFor (3) - xFor (-3), sc.getHeight()), 4.0f);
    for (int c = -50; c <= 50; c += 5)
    {
        const bool major = c % 25 == 0;
        g.setColour (col::mute.withAlpha (major ? 0.9f : 0.45f));
        const float x = xFor ((float) c), h = major ? 22.0f : (c % 10 == 0 ? 14.0f : 8.0f);
        g.fillRect (x - 1.0f, sc.getCentreY() - h * 0.5f, 2.0f, h);
    }
    g.setFont (uiFont (13.0f, false)); g.setColour (col::mute);
    g.drawText ("-50", (int) xFor (-50) - 20, (int) sc.getBottom() + 4, 40, 16, Justification::centred);
    g.drawText ("0",   (int) xFor (0) - 20,   (int) sc.getBottom() + 4, 40, 16, Justification::centred);
    g.drawText ("+50", (int) xFor (50) - 20,  (int) sc.getBottom() + 4, 40, 16, Justification::centred);
    if (active)
    {
        const float x = xFor (jlimit (-50.0f, 50.0f, cents));
        g.setColour (state);
        g.fillRoundedRectangle (x - 3.0f, sc.getY() - 6, 6.0f, sc.getHeight() + 12, 3.0f);
        Path tri; tri.addTriangle (x - 9, sc.getY() - 16, x + 9, sc.getY() - 16, x, sc.getY() - 6);
        g.fillPath (tri);
    }

    // readout
    g.setFont (uiFont (16.0f, false)); g.setColour (col::ink.withAlpha (active ? 0.9f : 0.4f));
    const String read = active ? (String (cents >= 0 ? "+" : "") + String (cents, 1) + " cents    " + String (hz, 2) + " Hz")
                               : String ("Play a single string");
    g.drawText (read, Rectangle<float> (0, sc.getBottom() + 26, b.getWidth(), 24), Justification::centred);

    g.setFont (uiFont (14.0f)); g.setColour (col::ink);
    g.drawText ("A4 = " + String ((int) a4) + " Hz", refArea, Justification::centred);
}

void TunerView::resized()
{
    auto row = getLocalBounds().removeFromBottom (56).reduced (24, 12);
    muteBtn.setBounds (row.removeFromRight (140));
    minus.setBounds (row.getX(), row.getY(), 36, row.getHeight());
    refArea = { row.getX() + 40, row.getY(), 120, row.getHeight() };
    plus.setBounds (row.getX() + 164, row.getY(), 36, row.getHeight());
}

//==============================================================================
SkunkEditor::SkunkEditor (SkunkProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    for (auto& a : proc.getAmpInfo()) ampBox.addItem (a.name, ampBox.getNumItems() + 1);
    addAndMakeVisible (ampBox);
    ampAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "amp", ampBox);

    presetBox.setTextWhenNothingSelected ("No preset");
    presetBox.setTextWhenNoChoicesAvailable ("No saved presets");
    presetBox.onChange = [this]
    {
        const auto name = presetBox.getText();
        if (presetBox.getSelectedId() > 0 && name != proc.getCurrentPresetName())
            proc.loadPreset (name);
    };
    addAndMakeVisible (presetBox);
    saveBtn.onClick = [this] { savePresetDialog(); };
    deleteBtn.onClick = [this] { deletePresetDialog(); };
    addAndMakeVisible (saveBtn);
    addAndMakeVisible (deleteBtn);
    refreshPresetList();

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
    setupKnob (gateKnob, gateLbl, "Noise Gate");
    setupKnob (outKnob, outLbl, "Output");
    cabLbl.setText ("Cabinet", dontSendNotification);
    cabLbl.setFont (uiFont (14.0f)); cabLbl.setColour (Label::textColourId, col::mute);
    addAndMakeVisible (cabLbl);
    inAtt   = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "input", inKnob);
    gateAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "gate", gateKnob);
    outAtt  = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outKnob);
    addAndMakeVisible (limBtn);
    limAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "limiter", limBtn);

    irBtn.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> ("Load a cabinet impulse response", File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this] (const FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile() && proc.loadImpulseResponse (fc.getResult()))
                                      repaint (irNameArea);
                              });
    };
    addAndMakeVisible (irBtn);

    // Page switch: AMP / TUNER
    for (auto* t : { &ampTab, &tunerTab })
    {
        t->setClickingTogglesState (true);
        t->setRadioGroupId (1001);
        addAndMakeVisible (*t);
    }
    ampTab.setConnectedEdges (Button::ConnectedOnRight);
    tunerTab.setConnectedEdges (Button::ConnectedOnLeft);
    ampTab.setToggleState (true, dontSendNotification);
    ampTab.onClick   = [this] { if (ampTab.getToggleState())   showTuner (false); };
    tunerTab.onClick = [this] { if (tunerTab.getToggleState()) showTuner (true); };
    tuner = std::make_unique<TunerView> (proc);
    addChildComponent (*tuner);

    setSize (1100, 540);
    rebuildAmp();
    startTimerHz (30);
}

SkunkEditor::~SkunkEditor()
{
    stopTimer();
    proc.tunerMute.store (false);
    panel.reset();
    setLookAndFeel (nullptr);
}

void SkunkEditor::rebuildAmp()
{
    shownAmp = jlimit (0, (int) proc.getAmpInfo().size() - 1, (int) proc.apvts.getRawParameterValue ("amp")->load());
    panel = std::make_unique<AmpPanel> (proc, shownAmp);
    addAndMakeVisible (*panel);

    resized();
    if (tuner != nullptr && tuner->isVisible())
    {
        panel->setVisible (false);
        tuner->toFront (false);
    }
}

void SkunkEditor::refreshPresetList()
{
    presetBox.clear (dontSendNotification);
    const auto names = proc.getPresetNames();
    for (int i = 0; i < names.size(); ++i) presetBox.addItem (names[i], i + 1);
    const int idx = names.indexOf (proc.getCurrentPresetName());
    presetBox.setSelectedId (idx >= 0 ? idx + 1 : 0, dontSendNotification);
    deleteBtn.setEnabled (idx >= 0);
}

void SkunkEditor::savePresetDialog()
{
    auto* w = new AlertWindow ("Save preset", "Name for this setting:", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.getCurrentPresetName().isNotEmpty() ? proc.getCurrentPresetName() : String ("My Sound"));
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int result)
    {
        if (result == 1 && proc.savePreset (w->getTextEditorContents ("name")))
            refreshPresetList();
    }), true);
}

void SkunkEditor::deletePresetDialog()
{
    const auto name = proc.getCurrentPresetName();
    if (name.isEmpty()) return;
    AlertWindow::showAsync (MessageBoxOptions()
                                .withIconType (MessageBoxIconType::NoIcon)
                                .withTitle ("Delete preset")
                                .withMessage ("Delete \"" + name + "\"?")
                                .withButton ("Delete", 1)
                                .withButton ("Cancel", 0)
                                .withAssociatedComponent (this),
                            [this, name] (int result)
                            {
                                if (result == 1 && proc.deletePreset (name))
                                    refreshPresetList();
                            });
}

void SkunkEditor::setRackVisible (bool v)
{
    for (Component* c : { (Component*) &inKnob, (Component*) &gateKnob, (Component*) &outKnob,
                          (Component*) &inLbl, (Component*) &gateLbl, (Component*) &outLbl, (Component*) &cabLbl,
                          (Component*) &cabBox, (Component*) &irBtn, (Component*) &limBtn })
        c->setVisible (v);
}

void SkunkEditor::showTuner (bool on)
{
    tuner->setVisible (on);
    if (panel) panel->setVisible (! on);   // the rack (input, gate, cab, meters) stays
    if (on) tuner->toFront (false);
    proc.tunerMute.store (on && tuner->muteWanted());
    resized();
    repaint();
}

void SkunkEditor::timerCallback()
{
    const int a = (int) proc.apvts.getRawParameterValue ("amp")->load();
    if (a != shownAmp)
    {
        // The user (or automation) picked another amp: switch to that amp's own
        // cabinet, unless a custom IR is in use. Preset/session loads keep theirs.
        const int loads = proc.stateLoads.load();
        const bool userChange = shownAmp >= 0 && loads == seenStateLoads;
        seenStateLoads = loads;
        rebuildAmp();
        if (userChange)
            if (auto* cabP = proc.apvts.getParameter ("cab"))
                if ((int) proc.apvts.getRawParameterValue ("cab")->load() != amp::Cab::CustomIR)
                {
                    cabP->beginChangeGesture();
                    cabP->setValueNotifyingHost (cabP->convertTo0to1 ((float) proc.getAmpInfo()[(size_t) shownAmp].preferredCabinet));
                    cabP->endChangeGesture();
                }
    }
    seenStateLoads = proc.stateLoads.load();
    mIn  = proc.meterIn.load();
    mOut = proc.meterOut.load();
    const auto now = Time::getMillisecondCounter();
    if (proc.clipIn.exchange (false))  clipInUntil  = now + 2000;  // hold for 2 s after the last clip
    if (proc.clipOut.exchange (false)) clipOutUntil = now + 2000;
    if (presetBox.getText() != proc.getCurrentPresetName() && ! presetBox.isPopupActive())
        refreshPresetList(); // e.g. host restored a session
    repaint (meterArea);
    if (tuner->isVisible() && (++tick % 2) == 0) tuner->update();
    repaint (irNameArea);
    const float gs = proc.gateState.load();
    // fast attack, slower release so short closes stay visible
    gateShown = gs < 0.0f ? -1.0f : (gateShown < 0.0f ? gs : (gs < gateShown ? gs : gateShown + 0.25f * (gs - gateShown)));
    repaint (gateLed.expanded (8));
}

void SkunkEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);
    g.setGradientFill (ColourGradient (Colour (0xff2a2830), (float) getWidth() * 0.5f, 0, col::bg, (float) getWidth() * 0.5f, (float) getHeight() * 0.7f, true));
    g.fillRect (getLocalBounds());

    if (logo.isValid())
    {
        const float h = 36.0f, w = h * (float) logo.getWidth() / (float) logo.getHeight();
        g.drawImage (logo, { 18.0f, 11.0f, w, h }, RectanglePlacement::xLeft | RectanglePlacement::yMid);
    }

    {
    g.setColour (col::panel); g.fillRoundedRectangle (rack.toFloat(), 12.0f);
    g.setColour (col::line);  g.drawRoundedRectangle (rack.toFloat().reduced (0.5f), 12.0f, 1.0f);

    // loaded IR name next to the Cabinet label
    g.setFont (uiFont (12.5f, false));
    g.setColour (proc.hasIR() ? col::ink.withAlpha (0.8f) : col::mute.withAlpha (0.6f));
    g.drawFittedText (proc.hasIR() ? proc.getIRName() : String ("no IR loaded"), irNameArea, Justification::centredRight, 1);

    // Noise gate LED: dark = gate off, green = open (signal passing), red = closed (muting)
    {
        auto L = gateLed.toFloat();
        Colour c (0xff2b2a2e);
        if (gateShown >= 0.0f)
            c = Colour (0xffff3b2f).interpolatedWith (Colour (0xff5bd66b), jlimit (0.0f, 1.0f, gateShown));
        if (gateShown >= 0.0f)
        {
            g.setColour (c.withAlpha (0.35f));
            g.fillEllipse (L.expanded (4.0f));
        }
        g.setColour (c);
        g.fillEllipse (L);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (L, 1.0f);
    }
    }

    // meters (always visible, also on the tuner page)
    auto m = meterArea.toFloat();
    const auto now = Time::getMillisecondCounter();
    auto drawMeter = [&g] (Rectangle<float> r, float v, const String& name, bool clipped)
    {
        g.setColour (col::mute); g.setFont (uiFont (12.0f, false));
        g.drawText (name, r.removeFromLeft (30), Justification::centredLeft);
        // clip LED at the right end: red when the signal hit full scale
        auto led = r.removeFromRight (r.getHeight()).reduced (1.0f);
        r.removeFromRight (6.0f);
        if (clipped)
        {
            g.setColour (col::lamp.withAlpha (0.35f));
            g.fillEllipse (led.expanded (3.0f));
        }
        g.setColour (clipped ? col::lamp : Colour (0xff3a2a2a));
        g.fillEllipse (led);
        g.setColour (Colours::black.withAlpha (0.5f));
        g.drawEllipse (led, 1.0f);

        g.setColour (Colour (0xff242327)); g.fillRoundedRectangle (r, 4.0f);
        const float db = Decibels::gainToDecibels (v, -60.0f);
        const float w = jlimit (0.0f, 1.0f, (db + 48.0f) / 48.0f);
        g.setGradientFill (ColourGradient (Colour (0xff6fd36f), r.getX(), 0, col::lamp, r.getRight(), 0, false));
        g.fillRoundedRectangle (r.withWidth (r.getWidth() * w), 4.0f);
    };
    drawMeter (m.removeFromTop (m.getHeight() * 0.5f).reduced (0, 3), mIn, "IN", now < clipInUntil);
    auto outBar = m.reduced (0, 3);
    drawMeter (outBar, mOut, "OUT", now < clipOutUntil);
    outBar.removeFromRight (outBar.getHeight() + 6.0f);
    if (proc.tunerMute.load())
    {
        g.setColour (Colours::white); g.setFont (uiFont (11.0f));
        g.drawText ("MUTED", outBar.withTrimmedLeft (30), Justification::centred);
    }
}

void SkunkEditor::mouseDown (const MouseEvent& e)
{
    if (meterArea.contains (e.getPosition())) { clipInUntil = clipOutUntil = 0; repaint (meterArea); }
}

void SkunkEditor::resized()
{
    auto b = getLocalBounds().reduced (16, 0);
    auto top = b.removeFromTop (58).reduced (0, 12);
    top.removeFromLeft (140);
    ampBox.setBounds (top.removeFromLeft (200));
    top.removeFromLeft (16);
    presetBox.setBounds (top.removeFromLeft (200));
    top.removeFromLeft (6);
    saveBtn.setBounds (top.removeFromLeft (62));
    top.removeFromLeft (6);
    deleteBtn.setBounds (top.removeFromLeft (70));
    tunerTab.setBounds (top.removeFromRight (84));
    ampTab.setBounds (top.removeFromRight (70));

    rack = b.removeFromBottom (120).reduced (0, 12);
    b.removeFromBottom (4);
    if (panel) panel->setBounds (b);
    if (tuner) tuner->setBounds (b);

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
    auto cabCell = r.removeFromLeft (300);
    auto cabTop = cabCell.removeFromTop (22);
    cabLbl.setBounds (cabTop.removeFromLeft (80));
    irNameArea = cabTop;
    auto cabRow = cabCell.withSizeKeepingCentre (cabCell.getWidth(), 36);
    irBtn.setBounds (cabRow.removeFromRight (96));
    cabRow.removeFromRight (8);
    cabBox.setBounds (cabRow);
    r.removeFromLeft (16);
    limBtn.setBounds (r.removeFromLeft (96).withSizeKeepingCentre (96, 36).translated (0, 11));
    r.removeFromLeft (24);
    meterArea = r.withTrimmedTop (16);

    // LED right after the "Noise Gate" label text
    const int tw = (int) GlyphArrangement::getStringWidth (gateLbl.getFont(), gateLbl.getText());
    gateLed = { gateLbl.getX() + tw + 12, gateLbl.getY() + 6, 11, 11 };
}
