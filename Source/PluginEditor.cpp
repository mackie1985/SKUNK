#include "PluginEditor.h"
#include <tuple>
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

namespace
{
// Scale dots 0..10 printed on the panel around a knob.
void drawPanelScale (Graphics& g, Point<float> c, float d, float start, float end, Colour ink)
{
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (float) i / 10.0f * (end - start);
        const float rr = d * 0.5f - 3.0f;
        const float dot = (i % 5 == 0) ? 2.6f : 1.7f;
        g.setColour (ink.withAlpha (0.85f));
        g.fillEllipse (c.x + std::sin (a) * rr - dot, c.y - std::cos (a) * rr - dot, dot * 2, dot * 2);
    }
}

Path ribbedCircle (Point<float> c, float R, int ribs, float depth)
{
    Path p;
    constexpr int steps = 480;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / steps * MathConstants<float>::twoPi;
        const float r = R * (1.0f - depth * 0.5f + depth * 0.5f * std::cos (t * (float) ribs));
        const float x = c.x + std::sin (t) * r, y = c.y - std::cos (t) * r;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    p.closeSubPath();
    return p;
}

void brushedDisc (Graphics& g, Rectangle<float> r, Colour base)
{
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    g.setGradientFill (ColourGradient (base.brighter (0.5f), r.getX(), r.getY(), base.darker (0.45f), r.getRight(), r.getBottom(), false));
    g.fillEllipse (r);
    for (int i = 1; i < 14; ++i)
    {
        const float rr = rad * (float) i / 14.0f;
        g.setColour ((i % 2 ? Colours::white : Colours::black).withAlpha (0.05f));
        g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, rad / 14.0f);
    }
    // radial sheen of brushed metal
    ColourGradient sh (Colours::white.withAlpha (0.45f), c.x - rad * 0.3f, c.y - rad * 0.4f,
                       Colours::white.withAlpha (0.0f), c.x + rad * 0.2f, c.y + rad * 0.2f, true);
    g.setGradientFill (sh); g.fillEllipse (r.reduced (rad * 0.05f));
    g.setColour (Colours::black.withAlpha (0.45f)); g.drawEllipse (r.expanded (0.5f), 1.0f);
}

void shadowFor (Graphics& g, const Path& p, float R)
{
    DropShadow (Colours::black.withAlpha (0.55f), (int) (R * 0.22f), { (int) (R * 0.05f), (int) (R * 0.12f) }).drawForPath (g, p);
}

// Black skirt stamped 1-10 that turns with the knob; the number at 12 o'clock is the value.
void drawSkirted (Graphics& g, Point<float> c, float d, float pos, float start, float end, Colour ink)
{
    const float R = d * 0.5f * 0.94f;
    const float sweep = end - start;
    const float rot = pos * sweep;

    // small reference mark on the panel at 12 o'clock
    {
        Path tri; tri.addTriangle (c.x - 3.2f, c.y - d * 0.5f - 0.5f, c.x + 3.2f, c.y - d * 0.5f - 0.5f, c.x, c.y - R - 1.0f);
        g.setColour (ink.withAlpha (0.85f)); g.fillPath (tri);
    }

    Path skirt; skirt.addEllipse (Rectangle<float> (R * 2, R * 2).withCentre (c));
    shadowFor (g, skirt, R);
    g.setGradientFill (ColourGradient (Colour (0xff35353a), c.x - R * 0.5f, c.y - R, Colour (0xff050506), c.x + R * 0.4f, c.y + R, false));
    g.fillPath (skirt);
    g.setColour (Colours::white.withAlpha (0.18f)); g.strokePath (skirt, PathStrokeType (1.0f));

    // stamped numbers
    g.setFont (FontOptions (R * 0.25f, Font::bold));
    for (int n = 1; n <= 10; ++n)
    {
        const float a = rot - (float) n / 10.0f * sweep; // number n sits at 12 o'clock when the value is n
        const float rr = R * 0.82f;
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::rotation (a).translated (c.x, c.y));
        g.setColour (Colour (0xfff2efe6));
        g.drawText (String (n), Rectangle<float> (-R * 0.3f, -rr - R * 0.13f, R * 0.6f, R * 0.26f), Justification::centred, false);
        juce::ignoreUnused (rr);
    }

    // raised body with ribbed grip
    const float br = R * 0.62f;
    Path body = ribbedCircle (c, br, 24, 0.03f);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillPath (body, AffineTransform::translation (0, br * 0.06f));
    g.setGradientFill (ColourGradient (Colour (0xff2e2e33), c.x - br, c.y - br, Colour (0xff070708), c.x + br, c.y + br, false));
    g.fillPath (body);
    g.setColour (Colours::white.withAlpha (0.12f)); g.strokePath (body, PathStrokeType (1.0f));

    // silver centre disc
    brushedDisc (g, Rectangle<float> (br * 1.3f, br * 1.3f).withCentre (c), Colour (0xffc4c7cc));
}

// Pointer ("chicken head") knob.
void drawChickenHead (Graphics& g, Point<float> c, float d, float ang, float start, float end, Colour ink, Colour body)
{
    drawPanelScale (g, c, d, start, end, ink);
    const float R = d * 0.5f * 0.80f;

    // round base
    const float baseR = R * 0.50f;
    Path base; base.addEllipse (Rectangle<float> (baseR * 2, baseR * 2).withCentre (c));
    shadowFor (g, base, R);
    g.setGradientFill (ColourGradient (body.darker (0.15f), c.x - baseR, c.y - baseR, body.darker (0.65f), c.x + baseR, c.y + baseR, false));
    g.fillPath (base);
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (base, PathStrokeType (1.0f));

    // the "head": long tapered pointer with a short rounded tail
    Path head;
    const float w = R * 0.30f;
    head.startNewSubPath (0, -R * 1.02f);
    head.cubicTo (w * 0.35f, -R * 0.95f, w, -R * 0.35f, w * 1.05f, 0);
    head.cubicTo (w * 1.1f, R * 0.32f, w * 0.7f, R * 0.62f, 0, R * 0.64f);
    head.cubicTo (-w * 0.7f, R * 0.62f, -w * 1.1f, R * 0.32f, -w * 1.05f, 0);
    head.cubicTo (-w, -R * 0.35f, -w * 0.35f, -R * 0.95f, 0, -R * 1.02f);
    head.closeSubPath();
    const auto xf = AffineTransform::rotation (ang).translated (c);
    Path h = head; h.applyTransform (xf);
    shadowFor (g, h, R * 0.8f);
    g.setGradientFill (ColourGradient (body.brighter (0.25f), c.x - R * 0.6f, c.y - R * 0.8f, body.darker (0.35f), c.x + R * 0.5f, c.y + R * 0.7f, false));
    g.fillPath (h);
    // ridge highlight along the spine
    {
        Path ridge; ridge.startNewSubPath (0, -R * 0.92f); ridge.lineTo (0, R * 0.5f);
        ridge.applyTransform (xf);
        g.setColour (Colours::white.withAlpha (0.35f)); g.strokePath (ridge, PathStrokeType (R * 0.05f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (h, PathStrokeType (1.0f));
    // engraved index line toward the tip
    Path line; line.addRoundedRectangle (-1.0f, -R * 0.95f, 2.0f, R * 0.40f, 1.0f);
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillPath (line, xf);
}

// Black fluted knob with a flat coloured insert and a white index line on the flutes.
void drawFluted (Graphics& g, Point<float> c, float d, float ang, float start, float end, Colour ink, Colour insert)
{
    drawPanelScale (g, c, d, start, end, ink);
    const float R = d * 0.5f * 0.74f;
    const float light = -MathConstants<float>::pi * 0.75f;

    Path body = ribbedCircle (c, R, 30, 0.045f);
    shadowFor (g, body, R);
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3f), c.x - R * 0.5f, c.y - R, Colour (0xff060607), c.x + R * 0.4f, c.y + R, false));
    g.fillPath (body);
    g.setColour (Colours::white.withAlpha (0.20f)); g.strokePath (body, PathStrokeType (1.0f));
    for (int i = 0; i < 30; ++i)
    {
        const float a = (float) i / 30.0f * MathConstants<float>::twoPi + ang;
        const float lit = std::cos (a - light);
        g.setColour (lit > 0 ? Colours::white.withAlpha (0.04f + 0.12f * lit) : Colours::black.withAlpha (0.3f * -lit));
        g.drawLine (c.x + std::sin (a) * R * 0.72f, c.y - std::cos (a) * R * 0.72f,
                    c.x + std::sin (a) * R * 0.92f, c.y - std::cos (a) * R * 0.92f, R * 0.05f);
    }
    // white line down the side
    Path pl; pl.addRoundedRectangle (-R * 0.04f, -R * 0.98f, R * 0.08f, R * 0.32f, R * 0.04f);
    g.setColour (Colour (0xfff4f2ec)); g.fillPath (pl, AffineTransform::rotation (ang).translated (c));

    // flat phenolic insert
    const float ir = R * 0.62f;
    const auto ins = Rectangle<float> (ir * 2, ir * 2).withCentre (c);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (ins.expanded (1.5f));
    g.setGradientFill (ColourGradient (insert.brighter (0.25f), ins.getX(), ins.getY(), insert.darker (0.35f), ins.getRight(), ins.getBottom(), false));
    g.fillEllipse (ins);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawEllipse (ins.reduced (0.8f), 1.0f);
}

// Smooth glossy black knob with a white index line (1176 style).
void drawSmoothBlack (Graphics& g, Point<float> c, float d, float ang, float start, float end, Colour ink, int steps = 0)
{
    // printed tick scale on the panel (a stepped selector shows one major tick per position)
    const int n = steps > 1 ? steps - 1 : 10;
    for (int i = 0; i <= n; ++i)
    {
        const float a = start + (float) i / (float) n * (end - start);
        const bool major = steps > 1 || i % 5 == 0;
        const float r1 = d * 0.5f - 1.0f, r0 = r1 - (major ? d * 0.12f : d * 0.07f);
        g.setColour (ink.withAlpha (0.9f));
        g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, major ? 1.4f : 1.0f);
    }
    const float R = d * 0.5f * 0.72f;
    const auto body = Rectangle<float> (R * 2, R * 2).withCentre (c);
    Path circ; circ.addEllipse (body);
    shadowFor (g, circ, R);
    g.setGradientFill (ColourGradient (Colour (0xff2e2f33), c.x - R * 0.4f, c.y - R * 0.9f, Colour (0xff050506), c.x + R * 0.5f, c.y + R, true));
    g.fillEllipse (body);
    g.setColour (Colours::white.withAlpha (0.16f)); g.drawEllipse (body.reduced (0.6f), 1.0f);
    // soft gloss highlight, upper left
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.28f), c.x - R * 0.35f, c.y - R * 0.55f,
                                       Colours::white.withAlpha (0.0f), c.x - R * 0.35f, c.y - R * 0.05f, false));
    g.fillEllipse (Rectangle<float> (R * 1.1f, R * 0.62f).withCentre ({ c.x - R * 0.22f, c.y - R * 0.45f }));
    // white index line
    Path pl; pl.addRoundedRectangle (-R * 0.06f, -R * 0.94f, R * 0.12f, R * 0.5f, R * 0.06f);
    g.setColour (Colour (0xfff2f2ee)); g.fillPath (pl, AffineTransform::rotation (ang).translated (c));
}

// Black teardrop pointer knob with a white index line; fine dash scale with a triangle at
// the minimum (rack preamp style).
void drawPointerBlack (Graphics& g, Point<float> c, float d, float ang, float start, float end, Colour ink)
{
    const float r1 = d * 0.5f - 1.0f, r0 = r1 - d * 0.06f;
    for (int i = 0; i <= 20; ++i)
    {
        const float a = start + (float) i / 20.0f * (end - start);
        g.setColour (ink.withAlpha (0.75f));
        g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.0f);
    }
    {   // minimum marker
        const float a = start - 0.16f, rt = r1 - d * 0.02f;
        Path tri; tri.addTriangle (0.0f, -d * 0.05f, -d * 0.04f, d * 0.035f, d * 0.04f, d * 0.035f);
        g.setColour (ink);
        g.fillPath (tri, AffineTransform::rotation (a + MathConstants<float>::pi).translated (c.x + std::sin (a) * rt, c.y - std::cos (a) * rt));
    }
    const float R = d * 0.5f * 0.78f;
    Path body;
    constexpr int steps = 120;
    for (int i = 0; i <= steps; ++i)
    {
        const float t = (float) i / steps * MathConstants<float>::twoPi;
        const float cf = std::cos (t);
        const float r = R * (0.70f + 0.30f * std::pow (jmax (0.0f, cf), 4.0f));   // round body with a pointed nose
        const float x = std::sin (t) * r, y = -std::cos (t) * r;
        if (i == 0) body.startNewSubPath (x, y); else body.lineTo (x, y);
    }
    body.closeSubPath();
    body.applyTransform (AffineTransform::rotation (ang).translated (c));
    shadowFor (g, body, R);
    g.setGradientFill (ColourGradient (Colour (0xff35363a), c.x - R * 0.5f, c.y - R * 0.8f, Colour (0xff060607), c.x + R * 0.4f, c.y + R * 0.8f, false));
    g.fillPath (body);
    g.setColour (Colours::white.withAlpha (0.14f)); g.strokePath (body, PathStrokeType (1.0f));
    // slightly domed top
    const auto top = Rectangle<float> (R * 1.1f, R * 1.1f).withCentre (c);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.10f), c.x, top.getY(), Colours::black.withAlpha (0.15f), c.x, top.getBottom(), false));
    g.fillEllipse (top);
    // white index line along the nose
    Path pl; pl.addRoundedRectangle (-R * 0.035f, -R * 0.98f, R * 0.07f, R * 0.52f, R * 0.035f);
    g.setColour (Colour (0xfff2f2ee)); g.fillPath (pl, AffineTransform::rotation (ang).translated (c));
}

// Black ribbed cylinder with a brushed silver top and a black index line.
void drawRibbedSilver (Graphics& g, Point<float> c, float d, float ang, float start, float end, Colour ink)
{
    drawPanelScale (g, c, d, start, end, ink);
    const float R = d * 0.5f * 0.76f;
    Path body = ribbedCircle (c, R, 48, 0.035f);
    shadowFor (g, body, R);
    g.setGradientFill (ColourGradient (Colour (0xff3a3a3e), c.x - R * 0.5f, c.y - R, Colour (0xff070708), c.x + R * 0.4f, c.y + R, false));
    g.fillPath (body);
    g.setColour (Colours::white.withAlpha (0.22f)); g.strokePath (body, PathStrokeType (1.0f));

    const float tr = R * 0.80f;
    brushedDisc (g, Rectangle<float> (tr * 2, tr * 2).withCentre (c), Colour (0xffbfc3c9));
    Path el; el.addRoundedRectangle (-R * 0.035f, -tr * 0.95f, R * 0.07f, tr * 0.55f, R * 0.035f);
    g.setColour (Colour (0xff111113)); g.fillPath (el, AffineTransform::rotation (ang).translated (c));
}
} // namespace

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
        switch ((int) s.getProperties().getWithDefault ("kstyle", 0))
        {
            case (int) amp::KnobStyle::Skirted:      drawSkirted (g, c, d, pos, start, end, ink); return;
            case (int) amp::KnobStyle::ChickenHead:  drawChickenHead (g, c, d, ang, start, end, ink, capCol); return;
            case (int) amp::KnobStyle::Fluted:       drawFluted (g, c, d, ang, start, end, ink, capCol); return;
            case (int) amp::KnobStyle::RibbedSilver: drawRibbedSilver (g, c, d, ang, start, end, ink); return;
            case (int) amp::KnobStyle::SmoothBlack:  drawSmoothBlack (g, c, d, ang, start, end, ink, (int) s.getProperties().getWithDefault ("steps", 0)); return;
            case (int) amp::KnobStyle::PointerBlack: drawPointerBlack (g, c, d, ang, start, end, ink); return;
            default: break;
        }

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
SegmentedChoice::SegmentedChoice (RangedAudioParameter& p, StringArray it, bool isToggle) : items (std::move (it)), toggle (isToggle)
{
    if (toggle) setMouseCursor (MouseCursor::PointingHandCursor);
    attachment = std::make_unique<ParameterAttachment> (p, [this] (float v) { index = roundToInt (v); repaint(); }, nullptr);
    attachment->sendInitialUpdate();
}

void SegmentedChoice::paint (Graphics& g)
{
    if (toggle && rockerName.isNotEmpty())
    {
        // small white rocker switch (pressed at the top when on) with its name beside it
        auto r = getLocalBounds().toFloat();
        const bool on = index > 0;
        auto sw = Rectangle<float> (13.0f, jmin (20.0f, r.getHeight() - 2.0f)).withCentre ({ r.getX() + 9.0f, r.getCentreY() });
        g.setColour (Colours::black); g.fillRoundedRectangle (sw.expanded (2.0f), 2.5f);       // bezel
        auto upper = sw.withHeight (sw.getHeight() * 0.5f), lower = sw.withTrimmedTop (sw.getHeight() * 0.5f);
        g.setGradientFill (ColourGradient (Colour (0xfff4f2ea), sw.getX(), sw.getY(), Colour (0xffc9c6bb), sw.getX(), sw.getBottom(), false));
        g.fillRoundedRectangle (sw, 1.5f);
        g.setColour (Colours::black.withAlpha (0.28f));                                         // the pressed half is in shadow
        g.fillRect (on ? upper : lower);
        g.setColour (Colours::white.withAlpha (0.7f));
        g.drawHorizontalLine ((int) (on ? lower.getY() : upper.getY()) + 1, sw.getX() + 1.0f, sw.getRight() - 1.0f);
        g.setColour (rockerInk); g.setFont (uiFont (11.0f));
        g.drawText (rockerName, Rectangle<float> (r.getX() + 22.0f, r.getY(), r.getWidth() - 22.0f, r.getHeight()), Justification::centredLeft);
        return;
    }
    if (toggle)
    {
        // chrome bat toggle on a hex nut, "ON" lamp text beside it
        auto r = getLocalBounds().toFloat();
        const bool on = index > 0;
        const Point<float> c (r.getX() + 18.0f, r.getCentreY());
        auto nut = Rectangle<float> (18, 18).withCentre (c);
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (nut.translated (1.0f, 1.5f));
        g.setGradientFill (ColourGradient (Colour (0xfff2f3f5), nut.getX(), nut.getY(), Colour (0xff6f7378), nut.getRight(), nut.getBottom(), false));
        g.fillEllipse (nut);
        g.setColour (Colours::black.withAlpha (0.45f)); g.drawEllipse (nut, 1.0f);
        const Point<float> tip (c.x, c.y + (on ? -15.0f : 15.0f));
        Path lever; lever.startNewSubPath (c); lever.lineTo (tip);
        g.setColour (Colours::black.withAlpha (0.3f));
        g.strokePath (lever, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (1.0f, 1.5f));
        g.setGradientFill (ColourGradient (Colour (0xffffffff), c.x - 3.0f, 0, Colour (0xff8d9196), c.x + 3.0f, 0, false));
        g.strokePath (lever, PathStrokeType (5.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colour (0xffe9eaec)); g.fillEllipse (Rectangle<float> (7, 7).withCentre (tip));
        g.setFont (uiFont (13.0f));
        g.setColour (on ? col::lamp : Colour (0x80000000).withAlpha (0.45f));
        g.drawText ("ON", Rectangle<float> (r.getX() + 34.0f, r.getY(), r.getWidth() - 34.0f, r.getHeight()), Justification::centredLeft);
        return;
    }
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
    if (toggle) { attachment->setValueAsCompleteGesture (index > 0 ? 0.0f : 1.0f); return; }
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

        if (s.inlineSwitch) // small rocker in the knob row; consecutive ones share a cell
        {
            auto r = std::make_unique<SegmentedChoice> (*param, StringArray { "OFF", "ON" }, true);
            r->setRocker (String (s.name), ink);
            addAndMakeVisible (*r);
            if (knobs.empty() || knobs.back().slider != nullptr) knobs.push_back (Knob());
            knobs.back().rockers.push_back (std::move (r));
            continue;
        }

        auto label = std::make_unique<Label> (String(), String (s.name));
        label->setFont (uiFont (12.5f));
        label->setColour (Label::textColourId, ink);
        label->setJustificationType (Justification::centredBottom);
        addAndMakeVisible (*label);

        if (s.isChoice() && ! s.rotary)
        {
            StringArray ch; for (auto& c : s.choices) ch.add (c);
            Switch sw; sw.label = std::move (label);
            sw.seg = std::make_unique<SegmentedChoice> (*param, ch, s.toggle);
            addAndMakeVisible (*sw.seg);
            switches.push_back (std::move (sw));
        }
        else
        {
            Knob k; k.label = std::move (label);
            k.centre = s.centreDetent;
            if (theme.stripe != 0) k.label->setColour (Label::textColourId, Colour (theme.stripeInk));
            k.slider = std::make_unique<Slider> (Slider::RotaryVerticalDrag, Slider::TextBoxBelow);
            k.slider->getProperties().set ("style", "amp");
            k.slider->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            k.slider->setTextBoxStyle (Slider::TextBoxBelow, true, 50, 18);
            k.slider->setColour (Slider::textBoxTextColourId, ink.withAlpha (0.85f));
            k.slider->getProperties().set ("cap", (int64) theme.knobCap);
            k.slider->getProperties().set ("ink", (int64) theme.faceInk);
            k.slider->getProperties().set ("kstyle", (int) theme.knob);
            if (s.rotary) k.slider->getProperties().set ("steps", (int) s.choices.size()); // stepped selector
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

    if (theme.rackEars) // rack ears: mounting slots outside, black handles inside
    {
        for (bool left : { true, false })
        {
            auto ear = left ? b.reduced (4.0f).removeFromLeft (30.0f) : b.reduced (4.0f).removeFromRight (30.0f);
            for (float fy : { 0.15f, 0.85f })   // mounting slots
            {
                auto slot = Rectangle<float> (16.0f, 8.0f).withCentre ({ left ? ear.getX() + 11.0f : ear.getRight() - 11.0f, ear.getY() + ear.getHeight() * fy });
                g.setColour (Colour (0xff050506)); g.fillRoundedRectangle (slot, 4.0f);
                g.setColour (Colours::white.withAlpha (0.15f)); g.drawRoundedRectangle (slot.translated (0, 0.8f), 4.0f, 0.8f);
            }
            auto handle = Rectangle<float> (16.0f, ear.getHeight() * 0.42f).withCentre ({ left ? ear.getRight() - 6.0f : ear.getX() + 6.0f, ear.getCentreY() });
            g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (handle.translated (2.0f, 4.0f), 7.0f);
            g.setGradientFill (ColourGradient (Colour (0xff3a3b3e), handle.getX(), handle.getY(), Colour (0xff060607), handle.getRight(), handle.getBottom(), false));
            g.fillRoundedRectangle (handle, 7.0f);
            g.setColour (Colours::white.withAlpha (0.18f)); g.drawRoundedRectangle (handle.reduced (0.5f), 7.0f, 1.0f);
        }
    }

    if (theme.diamondPlate) // chrome diamond (tread) plate behind the name
    {
        auto plateR = b.reduced (6.0f).withHeight ((float) face.getY() - 12.0f);
        g.setGradientFill (ColourGradient (Colour (0xffe4e6e9), 0, plateR.getY(), Colour (0xff8e9298), 0, plateR.getBottom(), false));
        g.fillRoundedRectangle (plateR, 10.0f);
        g.saveState();
        g.reduceClipRegion (plateR.toNearestInt());
        const float sx = 22.0f, sy = 14.0f;
        int row = 0;
        for (float y = plateR.getY() + 4.0f; y < plateR.getBottom(); y += sy, ++row)
            for (float x = plateR.getX() + (row % 2 ? sx * 0.5f : 0.0f); x < plateR.getRight(); x += sx)
            {
                const bool flip = ((int) ((x - plateR.getX()) / (sx * 0.5f)) + row) % 2 == 0;
                Path d; d.addRoundedRectangle (-6.5f, -1.6f, 13.0f, 3.2f, 1.6f);
                const auto tf = AffineTransform::rotation (flip ? 0.6f : -0.6f).translated (x, y);
                g.setColour (Colours::black.withAlpha (0.28f)); g.fillPath (d, tf.translated (0.8f, 1.0f));
                g.setColour (Colours::white.withAlpha (0.75f)); g.fillPath (d, tf);
            }
        g.restoreState();
        g.setColour (Colours::black.withAlpha (0.5f)); g.drawRoundedRectangle (plateR, 10.0f, 1.2f);
    }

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
    if (theme.chromeTrim) // thin chrome frame around the control panel
    {
        g.setGradientFill (ColourGradient (Colour (0xfff2f3f5), f.getX(), f.getY(), Colour (0xff8a8e94), f.getX(), f.getBottom(), false));
        g.drawRoundedRectangle (f.reduced (1.0f), 8.0f, 2.5f);
    }
    if (theme.rackEars) // printed outline around the controls
    {
        g.setColour (Colour (theme.faceInk).withAlpha (0.85f));
        g.drawRoundedRectangle (f.reduced (8.0f), 12.0f, 1.6f);
    }
    for (auto& k : knobs) // flat at 12 o'clock: small left / right arrows under the label
        if (k.centre && k.label != nullptr)
        {
            const auto lb = k.label->getBounds().toFloat();
            const float cx = lb.getCentreX(), cy = lb.getBottom() + 5.0f;
            Path arrows;
            arrows.addTriangle (cx - 2.0f, cy - 4.0f, cx - 2.0f, cy + 4.0f, cx - 8.0f, cy);
            arrows.addTriangle (cx + 2.0f, cy - 4.0f, cx + 2.0f, cy + 4.0f, cx + 8.0f, cy);
            g.setColour (Colour (theme.faceInk)); g.fillPath (arrows);
        }
    if (theme.stripe != 0 && ! knobs.empty()) // coloured band behind the knob labels
    {
        auto band = f.reduced (2.0f, 0).withY (f.getY() + 12.0f).withHeight (34.0f);
        g.setColour (Colour (theme.stripe)); g.fillRect (band);
        g.setColour (Colour (theme.stripe).darker (0.4f));
        g.drawHorizontalLine ((int) band.getY(), band.getX(), band.getRight());
        g.drawHorizontalLine ((int) band.getBottom() - 1, band.getX(), band.getRight());
    }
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
    if (theme.rackEars) face = face.reduced (22, 0); // clear of the rack ears and handles

    auto inner = face.reduced (14, 10);
    auto swRow = switches.empty() ? Rectangle<int>() : inner.removeFromBottom (52);
    const int nk = (int) knobs.size();
    if (nk > 0)
    {
        const int w = inner.getWidth() / nk;
        for (int i = 0; i < nk; ++i)
        {
            auto cell = inner.withX (inner.getX() + i * w).withWidth (w);
            if (knobs[(size_t) i].slider == nullptr) // stacked rockers, centred on the knob row
            {
                auto& rk = knobs[(size_t) i].rockers;
                const int rh = 26, total = rh * (int) rk.size();
                int y = cell.getY() + 30 + (cell.getHeight() - 30 - 18 - total) / 2;
                for (auto& r : rk) { r->setBounds (cell.getX() + jmax (0, (w - 100) / 2), y, jmin (w, 100), rh - 4); y += rh; }
                continue;
            }
            knobs[(size_t) i].label->setBounds (cell.removeFromTop (30));
            const int kw = switches.empty() ? 140 : 112, kh = switches.empty() ? 160 : 128;
            knobs[(size_t) i].slider->setBounds (cell.withSizeKeepingCentre (jmin (w, kw), jmin (cell.getHeight(), kh)));
        }
    }
    int x = swRow.getX();
    // Shrink the switches evenly when they don't fit on one row (e.g. a 5-way selector).
    const int lw = 64;
    int fixed = 0, prefTotal = 0;
    for (auto& s : switches) { fixed += lw + 8 + 20; prefTotal += s.seg->preferredWidth(); }
    const float shrink = prefTotal > 0 ? jlimit (0.4f, 1.0f, (float) (swRow.getWidth() - fixed) / (float) prefTotal) : 1.0f;
    for (auto& s : switches)
    {
        s.label->setJustificationType (Justification::centredRight);
        s.label->setBounds (x, swRow.getY() + 12, lw, 30);
        x += lw + 8;
        const int w = roundToInt ((float) s.seg->preferredWidth() * shrink);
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
//==============================================================================
// STOMP page
namespace stompui
{
    struct Look { juce::uint32 body, ink; bool round; const char* kind; };
    // Order = pedalDefs() = signal order.
    const Look looks[] = {
        { 0xffc0262d, 0xfff5f1e8, false, "COMPRESSOR" },   // Squeeze
        { 0xff9aa1a8, 0xff151515, true,  "FUZZ" },         // Round Fuzz
        { 0xff2f8a4c, 0xfff1ecd8, false, "OVERDRIVE" },    // Green 808
        { 0xffbfc3c8, 0xff161616, false, "BOOST" },        // Silver Boost
        { 0xffee7a1c, 0xff141414, false, "DISTORTION" },   // Orange One
        { 0xff1c1d20, 0xffd8dadd, false, "FET COMPRESSOR" }, // FET 76
    };
}

Footswitch::Footswitch (RangedAudioParameter& p)
{
    att = std::make_unique<ParameterAttachment> (p, [this] (float v) { on = v > 0.5f; repaint(); if (onChange) onChange(); }, nullptr);
    att->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void Footswitch::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const float d = jmin (r.getWidth(), r.getHeight());
    auto c = r.withSizeKeepingCentre (d, d);
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (c.translated (1.5f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xffe9eaec), c.getX(), c.getY(), Colour (0xff6d7075), c.getRight(), c.getBottom(), false));
    g.fillEllipse (c);                                                        // nut
    auto cap = c.reduced (d * 0.17f);
    g.setGradientFill (ColourGradient (Colour (0xfff7f7f8), cap.getX(), cap.getY(), Colour (0xff8a8d92), cap.getRight(), cap.getBottom(), false));
    g.fillEllipse (cap);                                                      // button
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawEllipse (cap, 1.0f);
}

void Footswitch::mouseDown (const MouseEvent&) { att->setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

StackButtons::StackButtons (RangedAudioParameter& p, StringArray l, bool lastLightsAll)
    : labels (std::move (l)), allMode (lastLightsAll)
{
    att = std::make_unique<ParameterAttachment> (p, [this] (float v) { index = roundToInt (v); repaint(); }, nullptr);
    att->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Rectangle<float> StackButtons::buttonRect (int i) const
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const int n = labels.size();
    const float gap = 2.0f, extra = allMode ? 3.0f : 0.0f;          // ALL sits a little apart
    const float h = jmin (13.0f, (r.getHeight() - gap * (float) (n - 1) - extra) / (float) n);
    float y = r.getY() + (float) i * (h + gap) + ((allMode && i == n - 1) ? extra : 0.0f);
    return { r.getX(), y, r.getWidth(), h };
}

void StackButtons::paint (Graphics& g)
{
    const int n = labels.size();
    for (int i = 0; i < n; ++i)
    {
        auto b = buttonRect (i);
        const bool lit = i == index || (allMode && index == n - 1);
        g.setColour (Colours::black.withAlpha (0.6f)); g.fillRoundedRectangle (b.expanded (1.0f), 2.5f);  // bezel
        if (lit)
        {
            g.setGradientFill (ColourGradient (Colour (0xfffbfaf4), b.getX(), b.getY(), Colour (0xffd9d6cb), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b.reduced (0.5f), 2.0f);
        }
        else
        {
            g.setGradientFill (ColourGradient (Colour (0xff8d8f93), b.getX(), b.getY(), Colour (0xff5d5f63), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b.reduced (0.5f), 2.0f);
            g.setColour (Colours::white.withAlpha (0.35f)); g.drawHorizontalLine ((int) b.getY() + 1, b.getX() + 2, b.getRight() - 2);
        }
        g.setColour (lit ? Colour (0xff141414) : Colour (0xffe8e8e8));
        g.setFont (uiFont (jmin (9.5f, b.getHeight() * 0.8f)));
        g.drawText (labels[i], b, Justification::centred);
    }
}

void StackButtons::mouseDown (const MouseEvent& e)
{
    for (int i = 0; i < labels.size(); ++i)
        if (buttonRect (i).expanded (0.0f, 1.0f).contains (e.position)) { att->setValueAsCompleteGesture ((float) i); return; }
}

void VuMeter::setReading (float vu)
{
    // VU-like ballistics (about 300 ms) at the 30 Hz refresh rate
    const float target = jlimit (-22.0f, 3.5f, vu);
    const float next = shown + (target - shown) * 0.28f;
    if (std::abs (next - shown) > 0.01f) { shown = next; repaint(); }
}

void VuMeter::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // black bezel, cream face with a warm lamp glow
    g.setColour (Colour (0xff050506)); g.fillRoundedRectangle (r, 3.0f);
    auto face = r.reduced (3.0f);
    g.setGradientFill (ColourGradient (Colour (0xfffff3d2), face.getCentreX(), face.getBottom(), Colour (0xffe6d6ad), face.getCentreX(), face.getY(), true));
    g.fillRoundedRectangle (face, 2.0f);

    const Point<float> pivot (face.getCentreX(), face.getBottom() + face.getHeight() * 0.55f);
    const float rad = face.getHeight() * 1.22f;
    const float aMin = -0.80f, aMax = 0.80f;                     // -20 VU .. +3 VU
    // a VU scale is linear in voltage
    auto angFor = [&] (float vu)
    {
        const float lo = std::pow (10.0f, -20.0f / 20.0f), hi = std::pow (10.0f, 3.0f / 20.0f);
        const float t = (std::pow (10.0f, jlimit (-22.0f, 3.5f, vu) / 20.0f) - lo) / (hi - lo);
        return aMin + t * (aMax - aMin);
    };
    auto pt = [&] (float a, float rr) { return Point<float> (pivot.x + std::sin (a) * rr, pivot.y - std::cos (a) * rr); };

    g.saveState();
    g.reduceClipRegion (face.toNearestInt());
    Path arc; arc.addCentredArc (pivot.x, pivot.y, rad, rad, 0.0f, angFor (-20.0f), angFor (0.0f), true);
    g.setColour (Colour (0xff1b1b1b)); g.strokePath (arc, PathStrokeType (1.1f));
    Path red; red.addCentredArc (pivot.x, pivot.y, rad, rad, 0.0f, angFor (0.0f), angFor (3.0f), true);
    g.setColour (Colour (0xffc0261d)); g.strokePath (red, PathStrokeType (3.0f));
    g.setFont (uiFont (jmin (8.0f, face.getHeight() * 0.16f)));
    for (float vu : { -20.0f, -10.0f, -7.0f, -5.0f, -3.0f, -2.0f, -1.0f, 0.0f, 1.0f, 2.0f, 3.0f })
    {
        const float a = angFor (vu);
        const bool plus = vu > 0.0f;
        g.setColour (plus ? Colour (0xffc0261d) : Colour (0xff1b1b1b));
        g.drawLine (Line<float> (pt (a, rad), pt (a, rad + 5.0f)), 1.0f);
        if (vu != -2.0f && vu != 2.0f)
            g.drawText (String ((int) std::abs (vu)), Rectangle<float> (14, 10).withCentre (pt (a, rad + 10.5f)), Justification::centred);
    }
    g.setFont (uiFont (jmin (9.0f, face.getHeight() * 0.17f)));
    g.setColour (Colour (0xff3a3328));
    g.drawText ("VU", face.withTrimmedTop (face.getHeight() * 0.62f).withHeight (12.0f), Justification::centred);
    const float a = angFor (shown);
    g.setColour (Colours::black.withAlpha (0.18f));
    g.drawLine (Line<float> (pivot.translated (1.5f, 1.5f), pt (a, rad + 6.0f).translated (1.5f, 1.5f)), 1.4f);
    g.setColour (Colour (0xff111111));
    g.drawLine (Line<float> (pivot, pt (a, rad + 6.0f)), 1.2f);
    g.restoreState();
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.22f), face.getX(), face.getY(), Colours::white.withAlpha (0.0f), face.getX(), face.getCentreY(), false));
    g.fillRoundedRectangle (face.withHeight (face.getHeight() * 0.45f), 2.0f);
}

SlotView::SlotView (SkunkProcessor& p, int slotIndex) : proc (p), slot (slotIndex), pre ("slot" + String (slotIndex + 1))
{
    for (auto* b : { &addBtn, &leftBtn, &rightBtn, &removeBtn }) addChildComponent (*b);
    addBtn.onClick = [this] { choosePedal(); };
    leftBtn.onClick = [this] { if (onMove) onMove (slot, slot - 1); };
    rightBtn.onClick = [this] { if (onMove) onMove (slot, slot + 1); };
    removeBtn.onClick = [this] { setParam (pre + ".type", 0.0f); };
    leftBtn.setTooltip ("Move left (earlier in the chain)");
    rightBtn.setTooltip ("Move right (closer to the amp)");
    removeBtn.setTooltip ("Remove pedal");
    typeAtt = std::make_unique<ParameterAttachment> (*proc.apvts.getParameter (pre + ".type"),
                                                     [this] (float v) { const int t = roundToInt (v); if (t != type) { type = t; rebuild(); } }, nullptr);
    type = roundToInt (proc.apvts.getRawParameterValue (pre + ".type")->load());
    rebuild();
}

SlotView::~SlotView() { stopTimer(); }

void SlotView::timerCallback()
{
    if (meter == nullptr || meterSel == nullptr) return;
    // GR: needle at 0 VU, swinging left by the gain reduction. +4 / +8: output level, with
    // 0 VU at -18 / -14 dBFS RMS (+8 reads 4 dB lower, for hot signals).
    switch (meterSel->getIndex())
    {
        case 1:  meter->setReading (proc.getSlotOutputDb (slot) + 18.0f); break;
        case 2:  meter->setReading (proc.getSlotOutputDb (slot) + 14.0f); break;
        default: meter->setReading (-proc.getSlotGainReduction (slot)); break;
    }
}

void SlotView::setParam (const String& id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

void SlotView::choosePedal()
{
    // Grouped by kind; item ids are the pedal types (amp::PedalType), so presets are unaffected.
    PopupMenu m;
    const auto& defs = pedalDefs();
    auto add = [&] (int t) { m.addItem (t, String (defs[(size_t) t - 1].name) + "   (" + stompui::looks[t - 1].kind + ")"); };
    m.addSectionHeader ("COMPRESSOR");
    for (int t : { amp::PedalType::Comp, amp::PedalType::Fet }) add (t);
    m.addSectionHeader ("DRIVE");
    for (int t : { amp::PedalType::Boost, amp::PedalType::OD, amp::PedalType::Dist, amp::PedalType::Fuzz }) add (t);
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&addBtn), [this] (int t)
    {
        if (t <= 0) return;
        const auto& d = pedalDefs()[(size_t) t - 1];
        for (int k = 0; k < SkunkProcessor::kPedalKnobs; ++k)
            setParam (pre + ".k" + String (k + 1), k < (int) d.knobs.size() ? d.knobs[(size_t) k].def : 5.0f);
        setParam (pre + ".ratio", 0.0f);
        setParam (pre + ".meter", 0.0f);
        setParam (pre + ".on", 1.0f);
        setParam (pre + ".type", (float) t);
    });
}

void SlotView::rebuild()
{
    knobs.clear(); foot.reset(); mode.reset(); ratio.reset(); meterSel.reset(); meter.reset();
    stopTimer();
    const bool empty = type <= 0 || type > (int) pedalDefs().size();
    addBtn.setVisible (empty);
    leftBtn.setVisible (! empty && slot > 0);
    rightBtn.setVisible (! empty && slot < amp::PedalBoard::kSlots - 1);
    removeBtn.setVisible (! empty);
    if (! empty)
    {
        const auto& d = pedalDefs()[(size_t) type - 1];
        const auto& lk = stompui::looks[type - 1];
        for (int k = 0; k < (int) d.knobs.size(); ++k)
        {
            Knob kn;
            kn.s = std::make_unique<Slider> (Slider::RotaryVerticalDrag, Slider::NoTextBox);
            kn.s->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            kn.s->setPopupDisplayEnabled (true, true, nullptr);
            kn.s->getProperties().set ("style", "amp");
            kn.s->getProperties().set ("ink", (int64) lk.ink);
            kn.s->getProperties().set ("cap", (int64) 0xff2a2a2c);
            kn.s->getProperties().set ("kstyle", (int) (type == amp::PedalType::Fet ? amp::KnobStyle::SmoothBlack : amp::KnobStyle::Fluted));
            kn.label = d.knobs[(size_t) k].label;
            addAndMakeVisible (*kn.s);
            kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + ".k" + String (k + 1), *kn.s);
            knobs.push_back (std::move (kn));
        }
        if (type == amp::PedalType::Boost)
        {
            mode = std::make_unique<SegmentedChoice> (*proc.apvts.getParameter ("boost.bright"), StringArray { "NORMAL", "BRIGHT" });
            addAndMakeVisible (*mode);
        }
        if (type == amp::PedalType::Fet)
        {
            ratio = std::make_unique<StackButtons> (*proc.apvts.getParameter (pre + ".ratio"), StringArray { "4", "8", "12", "20", "ALL" }, true);
            addAndMakeVisible (*ratio);
            meterSel = std::make_unique<StackButtons> (*proc.apvts.getParameter (pre + ".meter"), StringArray { "GR", "+4", "+8" }, false);
            addAndMakeVisible (*meterSel);
            meter = std::make_unique<VuMeter>();
            addAndMakeVisible (*meter);
            startTimerHz (30);
        }
        foot = std::make_unique<Footswitch> (*proc.apvts.getParameter (pre + ".on"));
        foot->onChange = [this] { repaint(); };
        addAndMakeVisible (*foot);
    }
    resized();
    repaint();
}

void SlotView::paint (Graphics& g)
{
    if (type <= 0)
    {
        auto r = getLocalBounds().toFloat().reduced (8.0f, 4.0f);
        Path outline; outline.addRoundedRectangle (r, 14.0f);
        Path dashed; const float dash[] = { 7.0f, 6.0f };
        PathStrokeType (1.5f).createDashedStroke (dashed, outline, dash, 2);
        g.setColour (col::line.brighter (0.4f)); g.fillPath (dashed);
        g.setColour (col::mute); g.setFont (uiFont (12.0f, false));
        g.drawText ("SLOT " + String (slot + 1), r.withHeight (40.0f), Justification::centred);
        return;
    }
    if (type == amp::PedalType::Fet) { paintFet (g); return; }
    const auto& lk = stompui::looks[type - 1];
    const Colour body (lk.body), ink (lk.ink);
    const bool round = lk.round;
    g.setColour (Colours::black.withAlpha (0.5f));
    if (round) g.fillEllipse (shell.translated (3, 6)); else g.fillRoundedRectangle (shell.translated (3, 6), 14.0f);
    g.setGradientFill (ColourGradient (body.brighter (0.18f), shell.getX(), shell.getY(), body.darker (0.3f), shell.getRight(), shell.getBottom(), false));
    if (round) g.fillEllipse (shell); else g.fillRoundedRectangle (shell, 14.0f);
    g.setColour (Colours::white.withAlpha (0.22f));
    if (round) g.drawEllipse (shell.reduced (1.0f), 1.5f); else g.drawRoundedRectangle (shell.reduced (1.0f), 14.0f, 1.5f);

    const bool on = foot != nullptr && foot->isOn();
    if (on) { g.setColour (Colour (0x66ff2a1a)); g.fillEllipse (led.expanded (6)); }
    g.setColour (on ? Colour (0xffff3b2a) : Colour (0xff4a1612)); g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (led, 1.0f);

    g.setColour (ink); g.setFont (uiFont (11.0f));
    for (auto& k : knobs)
        g.drawText (k.label.toUpperCase(), k.s->getBounds().toFloat().withY ((float) k.s->getBottom() - 2.0f).withHeight (14.0f).expanded (14, 0), Justification::centred);

    auto nameArea = round ? shell.withTrimmedTop (shell.getHeight() * 0.42f).withHeight (42.0f)
                          : shell.withTrimmedTop (shell.getHeight() * 0.47f).withHeight (46.0f);
    g.setColour (ink); g.setFont (uiFont (21.0f));
    g.drawText (pedalDefs()[(size_t) type - 1].name, nameArea.removeFromTop (26.0f), Justification::centred);
    if (mode == nullptr) // the Silver Boost shows its NORMAL / BRIGHT switch here instead
    {
        g.setColour (ink.withAlpha (0.75f)); g.setFont (uiFont (10.5f, false));
        g.drawText (lk.kind, nameArea, Justification::centred);
    }
}

// FET 76: a 1176LN "blackface" front squeezed into a pedal: brushed black panel with rack
// screws, big INPUT / OUTPUT, small ATTACK / RELEASE, GR meter and ratio buttons.
void SlotView::paintFet (Graphics& g)
{
    const Colour silver (0xffd8dadd);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 10.0f);
    g.setGradientFill (ColourGradient (Colour (0xff222327), shell.getX(), shell.getY(), Colour (0xff0d0d0f), shell.getX(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 10.0f);
    g.saveState();
    g.reduceClipRegion (shell.toNearestInt());
    for (float y = shell.getY() + 1.0f; y < shell.getBottom(); y += 2.0f)        // brushed finish
    {
        g.setColour (Colours::white.withAlpha (((int) y % 6 == 0) ? 0.035f : 0.015f));
        g.drawHorizontalLine ((int) y, shell.getX(), shell.getRight());
    }
    g.restoreState();
    g.setColour (Colours::white.withAlpha (0.16f)); g.drawRoundedRectangle (shell.reduced (1.0f), 10.0f, 1.2f);

    // rack screws
    for (auto pt : { Point<float> (shell.getX() + 9, shell.getY() + 9), Point<float> (shell.getRight() - 9, shell.getY() + 9),
                     Point<float> (shell.getX() + 9, shell.getBottom() - 9), Point<float> (shell.getRight() - 9, shell.getBottom() - 9) })
    {
        auto sc = Rectangle<float> (8, 8).withCentre (pt);
        g.setGradientFill (ColourGradient (Colour (0xffe9eaec), sc.getX(), sc.getY(), Colour (0xff6c6f74), sc.getRight(), sc.getBottom(), false));
        g.fillEllipse (sc);
        g.setColour (Colour (0xff2a2a2c)); g.drawLine (sc.getX() + 1.5f, sc.getCentreY(), sc.getRight() - 1.5f, sc.getCentreY(), 1.0f);
    }

    // name plate
    auto head = Rectangle<float> (shell.getX() + 18, shell.getY() + 4, shell.getWidth() - 50, 22);
    g.setColour (silver); g.setFont (uiFont (15.0f));
    g.drawText ("FET 76", head, Justification::centredLeft);
    g.setFont (uiFont (7.5f, false)); g.setColour (silver.withAlpha (0.75f));
    g.drawText ("LIMITING AMPLIFIER", head.withTrimmedLeft (58.0f), Justification::centredLeft);

    // footswitch LED
    const bool on = foot != nullptr && foot->isOn();
    if (on) { g.setColour (Colour (0x66ff2a1a)); g.fillEllipse (led.expanded (5)); }
    g.setColour (on ? Colour (0xffff3b2a) : Colour (0xff4a1612)); g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (led, 1.0f);

    // knob labels (silver print)
    g.setColour (silver);
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const auto kb = knobs[i].s->getBounds().toFloat();
        g.setFont (uiFont (i < 2 ? 9.5f : 8.0f));
        g.drawText (knobs[i].label.toUpperCase(), kb.withY (kb.getBottom() - 4.0f).withHeight (12.0f).expanded (12, 0), Justification::centred);
    }
    g.setFont (uiFont (7.0f)); g.setColour (silver.withAlpha (0.8f));
    for (auto [c, txt] : { std::pair<Component*, const char*> { ratio.get(), "RATIO" }, std::pair<Component*, const char*> { meterSel.get(), "METER" } })
        if (c != nullptr)
            g.drawText (txt, c->getBounds().toFloat().withY ((float) c->getY() - 10.0f).withHeight (10.0f).expanded (6, 0), Justification::centred);
}

void SlotView::resized()
{
    auto full = getLocalBounds();
    // small move / remove buttons above the pedal
    auto top = full.removeFromTop (24).reduced (10, 0);
    removeBtn.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    rightBtn.setBounds (top.removeFromRight (28));
    top.removeFromRight (4);
    leftBtn.setBounds (top.removeFromRight (28));
    addBtn.setBounds (full.withSizeKeepingCentre (jmin (150, full.getWidth() - 20), 40));

    if (type <= 0) return;
    const bool round = stompui::looks[type - 1].round;
    auto b = full.toFloat().reduced (8.0f, 4.0f);
    if (round)
    {
        const float d = jmin (b.getWidth(), b.getHeight() * 0.86f);
        shell = Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + d * 0.5f + (b.getHeight() - d) * 0.3f });
    }
    else shell = b;
    const auto s = shell;
    led = Rectangle<float> (12, 12).withCentre ({ s.getCentreX(), s.getY() + (round ? s.getHeight() * 0.09f : 18.0f) });
    if (type == amp::PedalType::Fet)
    {
        led = Rectangle<float> (10, 10).withCentre ({ s.getRight() - 26.0f, s.getY() + 15.0f });
        const float w = s.getWidth();
        const float top = s.getY() + 38.0f, mh = 68.0f;
        const float bw = 26.0f, gap = 5.0f;
        if (meterSel) meterSel->setBounds (Rectangle<float> (s.getRight() - 12.0f - bw, top, bw, 3 * 13.0f + 2 * 2.0f + 2.0f).toNearestInt());
        if (ratio)    ratio->setBounds (Rectangle<float> (s.getRight() - 12.0f - 2 * bw - gap, top, bw, mh).toNearestInt());
        if (meter)    meter->setBounds (Rectangle<float> (s.getX() + 12.0f, top, w - 24.0f - 2 * bw - 2 * gap, mh).toNearestInt());
        const float rowY = top + mh + 42.0f;   // knob centres
        const float cx[] { 0.18f, 0.44f, 0.685f, 0.875f };
        for (int i = 0; i < (int) knobs.size() && i < 4; ++i)
        {
            const float kdi = i < 2 ? 62.0f : 40.0f;
            knobs[(size_t) i].s->setBounds (Rectangle<float> (kdi, kdi).withCentre ({ s.getX() + w * cx[i], rowY + (i < 2 ? 0.0f : -8.0f) }).toNearestInt());
        }
        if (foot) foot->setBounds (Rectangle<float> (50, 50).withCentre ({ s.getCentreX(), s.getBottom() - 36.0f }).toNearestInt());
        return;
    }
    const int n = (int) knobs.size();
    const float kd = round ? 46.0f : (n >= 3 ? 50.0f : 56.0f);
    const float rowY = round ? s.getY() + s.getHeight() * 0.16f : s.getY() + 30.0f;
    const float span = round ? s.getWidth() * 0.52f : s.getWidth() - 16.0f;
    for (int i = 0; i < n; ++i)
    {
        const float cx = s.getCentreX() - span * 0.5f + span * ((float) i + 0.5f) / (float) n;
        knobs[(size_t) i].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ cx, rowY + kd * 0.5f }).toNearestInt());
    }
    if (mode) mode->setBounds (Rectangle<float> (128, 24).withCentre ({ s.getCentreX(), s.getY() + s.getHeight() * 0.47f + 40.0f }).toNearestInt());
    if (foot)
    {
        const float fd = round ? 50.0f : 56.0f;
        foot->setBounds (Rectangle<float> (fd, fd).withCentre ({ s.getCentreX(), round ? s.getBottom() - s.getHeight() * 0.19f : s.getBottom() - 42.0f }).toNearestInt());
    }
}

StompView::StompView (SkunkProcessor& p) : proc (p)
{
    for (int i = 0; i < amp::PedalBoard::kSlots; ++i)
    {
        slots.push_back (std::make_unique<SlotView> (p, i));
        slots.back()->onMove = [this] (int a, int b) { swapSlots (a, b); };
        addAndMakeVisible (*slots.back());
    }
}

// Moving a pedal swaps everything in the two slots (type, footswitch, knobs).
void StompView::swapSlots (int a, int b)
{
    if (! isPositiveAndBelow (a, amp::PedalBoard::kSlots) || ! isPositiveAndBelow (b, amp::PedalBoard::kSlots)) return;
    const String pa = "slot" + String (a + 1), pb = "slot" + String (b + 1);
    for (auto suffix : { ".k1", ".k2", ".k3", ".k4", ".ratio", ".meter", ".on", ".type" })
    {
        auto* x = proc.apvts.getParameter (pa + suffix);
        auto* y = proc.apvts.getParameter (pb + suffix);
        const float vx = x->getValue(), vy = y->getValue();
        for (auto [prm, v] : { std::pair<RangedAudioParameter*, float> { x, vy }, std::pair<RangedAudioParameter*, float> { y, vx } })
        {
            prm->beginChangeGesture(); prm->setValueNotifyingHost (v); prm->endChangeGesture();
        }
    }
}

void StompView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (col::line);  g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    auto board = r.reduced (10.0f, 26.0f);
    g.setColour (Colour (0xff151416)); g.fillRoundedRectangle (board, 8.0f);
    g.setColour (Colours::white.withAlpha (0.025f));
    for (float y = board.getY() + 6; y < board.getBottom(); y += 6) g.drawHorizontalLine ((int) y, board.getX() + 6, board.getRight() - 6);
    g.setColour (col::mute); g.setFont (uiFont (11.5f));
    g.drawText ("GUITAR  >", r.withHeight (24.0f).withTrimmedLeft (16.0f), Justification::centredLeft);
    g.drawText (">  AMP", r.withHeight (24.0f).withTrimmedRight (16.0f), Justification::centredRight);
    // cables between slots
    for (size_t i = 0; i + 1 < slots.size(); ++i)
    {
        const float x = ((float) slots[i]->getRight() + (float) slots[i + 1]->getX()) * 0.5f;
        const float y = (float) slots[i]->getBounds().getCentreY();
        g.setColour (col::mute.withAlpha (0.6f));
        Path arrow; arrow.addTriangle (x - 4, y - 6, x - 4, y + 6, x + 5, y);
        g.fillPath (arrow);
    }
    g.setFont (uiFont (11.0f, false));
    g.drawText ("Add up to 4 pedals. They run left to right into the amp; use < > to reorder and x to remove.",
                r.withTrimmedTop (r.getHeight() - 24.0f), Justification::centred);
}

void StompView::resized()
{
    auto b = getLocalBounds().reduced (18, 28);
    const int gap = 14;
    const int w = (b.getWidth() - gap * (amp::PedalBoard::kSlots - 1)) / amp::PedalBoard::kSlots;
    for (auto& sl : slots) { sl->setBounds (b.removeFromLeft (w)); b.removeFromLeft (gap); }
}

//==============================================================================
// CAB page: front view of the speaker with draggable mics.
namespace micui
{
    const Colour colA { 0xffffb547 };   // mic A: amber
    const Colour colB { 0xff5fd0c7 };   // mic B: teal
}

SpeakerView::SpeakerView (SkunkProcessor& p) : proc (p)
{
    auto* a = proc.apvts.getParameter ("micA.position");
    auto* b = proc.apvts.getParameter ("micB.position");
    posA = std::make_unique<ParameterAttachment> (*a, [this] (float v) { pA = v; repaint(); }, nullptr);
    posB = std::make_unique<ParameterAttachment> (*b, [this] (float v) { pB = v; repaint(); }, nullptr);
    posA->sendInitialUpdate(); posB->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

Point<float> SpeakerView::centre() const { return { getWidth() * 0.5f, radius() * 1.08f + 4.0f }; }
float SpeakerView::radius() const { return jmin ((float) getWidth(), (float) getHeight() - 64.0f) * 0.46f; }

Rectangle<float> SpeakerView::presetButton (int i) const
{
    const auto c = centre(); const float R = radius();
    const float w = 64.0f, gap = 10.0f, x0 = c.x - (3 * w + 2 * gap) * 0.5f;
    return { x0 + (float) i * (w + gap), c.y + R * 1.08f + 8.0f, w, 24.0f };
}

void SpeakerView::refreshIfChanged()
{
    const float now[3] { proc.apvts.getRawParameterValue ("micA.distance")->load(),
                         proc.apvts.getRawParameterValue ("micB.distance")->load(),
                         proc.apvts.getRawParameterValue ("mic.blend")->load() };
    if (now[0] != seen[0] || now[1] != seen[1] || now[2] != seen[2])
    {
        std::copy (now, now + 3, seen);
        repaint();
    }
}

Point<float> SpeakerView::micPoint (int mic) const
{
    const auto c = centre(); const float R = radius();
    const float p = mic == 0 ? pA : pB;
    return { c.x + p * R * 0.9f, c.y + (mic == 0 ? -0.2f : 0.2f) * R };
}

float SpeakerView::xToPosition (float x) const
{
    return jlimit (0.0f, 1.0f, (x - centre().x) / (radius() * 0.9f));
}

void SpeakerView::paint (Graphics& g)
{
    const auto c = centre(); const float R = radius();
    auto circle = [&] (float r) { return Rectangle<float> (r * 2, r * 2).withCentre (c); };

    // basket / frame
    g.setColour (Colour (0xff0b0b0c)); g.fillEllipse (circle (R * 1.06f));
    g.setColour (Colour (0xff3a3a3e)); g.drawEllipse (circle (R * 1.06f), 2.0f);
    // rubber surround
    g.setGradientFill (ColourGradient (Colour (0xff2c2b2f), c.x, c.y - R, Colour (0xff121214), c.x, c.y + R, false));
    g.fillEllipse (circle (R));
    // paper cone with ribs
    const float coneR = R * 0.9f;
    g.setGradientFill (ColourGradient (Colour (0xff3b3833), c.x, c.y, Colour (0xff1e1c19), c.x + coneR, c.y + coneR, true));
    g.fillEllipse (circle (coneR));
    for (int i = 1; i < 9; ++i)
    {
        const float r = coneR * (0.3f + 0.7f * (float) i / 9.0f);
        g.setColour (Colours::black.withAlpha (0.18f)); g.drawEllipse (circle (r), 1.0f);
    }
    // dust cap
    const float capR = coneR * 0.3f;
    g.setGradientFill (ColourGradient (Colour (0xff57534c), c.x - capR * 0.4f, c.y - capR * 0.5f, Colour (0xff23211e), c.x + capR, c.y + capR, true));
    g.fillEllipse (circle (capR));
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (circle (capR), 1.2f);

    // CAP / CONE / EDGE buttons under the speaker: move the selected mic there
    {
        const Colour sel = selected == 0 ? micui::colA : micui::colB;
        const char* names[] = { "CAP", "CONE", "EDGE" };
        const float cur = selected == 0 ? pA : pB;
        for (int i = 0; i < 3; ++i)
        {
            auto r = presetButton (i);
            const bool on = std::abs (cur - presetPos[i]) < 0.06f;
            g.setColour (on ? sel.withAlpha (0.25f) : Colour (0xff232226)); g.fillRoundedRectangle (r, 6.0f);
            g.setColour (on ? sel : col::line); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
            g.setColour (on ? col::ink : col::mute); g.setFont (uiFont (12.0f));
            g.drawText (names[i], r, Justification::centred);
        }
        g.setColour (sel); g.setFont (uiFont (11.5f, false));
        g.drawText (String ("Moving mic ") + (selected == 0 ? "A" : "B") + " (click a mic to select it)",
                    Rectangle<float> (0, presetButton (0).getBottom() + 4, (float) getWidth(), 16), Justification::centred);
    }

    // mics: grille seen from the front; closer mics look bigger
    for (int m : { 1, 0 })
    {
        const auto pt = micPoint (m);
        const float dist = proc.apvts.getRawParameterValue (m == 0 ? "micA.distance" : "micB.distance")->load();
        const float blendB = proc.apvts.getRawParameterValue ("mic.blend")->load() * 0.01f;
        const float level = m == 0 ? 1.0f - blendB : blendB;
        const float rm = jmap (dist, 17.0f, 9.0f);
        const Colour cc = (m == 0 ? micui::colA : micui::colB).withMultipliedAlpha (0.35f + 0.65f * jlimit (0.0f, 1.0f, level * 1.5f));
        g.setColour (Colours::black.withAlpha (0.5f)); g.fillEllipse (Rectangle<float> (rm * 2 + 6, rm * 2 + 6).withCentre (pt.translated (2, 3)));
        g.setColour (Colour (0xff1a1a1a)); g.fillEllipse (Rectangle<float> (rm * 2, rm * 2).withCentre (pt));
        g.setColour (cc); g.drawEllipse (Rectangle<float> (rm * 2, rm * 2).withCentre (pt), 2.5f);
        if (m == selected)
        {
            g.setColour (cc.withAlpha (0.35f)); g.drawEllipse (Rectangle<float> (rm * 2 + 10, rm * 2 + 10).withCentre (pt), 3.0f);
        }
        g.setColour (cc.withMultipliedAlpha (0.35f));
        for (float k = -rm + 4; k < rm - 3; k += 4)
        {
            const float h = std::sqrt (jmax (0.0f, rm * rm - k * k)) - 3.0f;
            g.drawLine (pt.x + k, pt.y - h, pt.x + k, pt.y + h, 1.0f);
        }
        g.setColour (cc); g.setFont (uiFont (13.0f));
        g.drawText (m == 0 ? "A" : "B", Rectangle<float> (40, 18).withCentre (pt.translated (0, m == 0 ? -rm - 12 : rm + 12)), Justification::centred);
    }

    if (! active)
    {
        g.setColour (Colours::black.withAlpha (0.6f)); g.fillEllipse (circle (R * 1.08f));
        g.setColour (col::ink); g.setFont (uiFont (14.0f));
        g.drawFittedText ("Mic placement works with\nthe built-in cabinets", circle (R).toNearestInt(), Justification::centred, 2);
    }
}

void SpeakerView::mouseDown (const MouseEvent& e)
{
    if (! active) return;
    const auto p = e.position;
    for (int i = 0; i < 3; ++i)
        if (presetButton (i).contains (p))
        {
            (selected == 0 ? *posA : *posB).setValueAsCompleteGesture (presetPos[i]);
            return;
        }
    // a mic marker: select it (and drag it); anywhere else on the speaker: move the selected mic
    const float dA = p.getDistanceFrom (micPoint (0)), dB = p.getDistanceFrom (micPoint (1));
    if (dA < 26.0f || dB < 26.0f) select (dA <= dB ? 0 : 1);
    else if (p.getDistanceFrom (centre()) > radius() * 1.08f) return;
    dragging = selected;
    auto& att = dragging == 0 ? *posA : *posB;
    att.beginGesture();
    att.setValueAsPartOfGesture (xToPosition (p.x));
}

void SpeakerView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    (dragging == 0 ? *posA : *posB).setValueAsPartOfGesture (xToPosition (e.position.x));
}

void SpeakerView::mouseUp (const MouseEvent&)
{
    if (dragging < 0) return;
    (dragging == 0 ? *posA : *posB).endGesture();
    dragging = -1;
}

CabView::CabView (SkunkProcessor& p) : proc (p), speaker (p)
{
    addAndMakeVisible (speaker);
    speaker.onSelect = [this] (int) { repaint(); };
    setupColumn (mic[0], "micA", "MIC A");
    setupColumn (mic[1], "micB", "MIC B");
    mic[0].title.setColour (Label::textColourId, micui::colA);
    mic[1].title.setColour (Label::textColourId, micui::colB);

    blend.setSliderStyle (Slider::RotaryVerticalDrag);
    blend.setTextBoxStyle (Slider::TextBoxBelow, true, 110, 20);
    blend.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    blend.setColour (Slider::textBoxTextColourId, col::ink);
    blend.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (blend);
    blendAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "mic.blend", blend);
    blendLbl.setText ("BLEND", dontSendNotification);
    blendLbl.setFont (uiFont (15.0f)); blendLbl.setColour (Label::textColourId, col::ink);
    blendLbl.setJustificationType (Justification::centred);
    addAndMakeVisible (blendLbl);
    blendHint.setText ("Turn right to mix in mic B", dontSendNotification);
    blendHint.setFont (uiFont (12.0f, false)); blendHint.setColour (Label::textColourId, col::mute);
    blendHint.setJustificationType (Justification::centred);
    addAndMakeVisible (blendHint);
    update();
}

CabView::~CabView() = default;

void CabView::setupColumn (MicColumn& m, const String& prefix, const String& title)
{
    m.title.setText (title, dontSendNotification);
    m.title.setFont (uiFont (15.0f));
    addAndMakeVisible (m.title);
    m.type = std::make_unique<SegmentedChoice> (*proc.apvts.getParameter (prefix + ".type"), StringArray { "Dynamic", "Ribbon", "Condenser" });
    addAndMakeVisible (*m.type);
    for (auto [s, l, id, text] : { std::tuple<Slider*, Label*, const char*, const char*> { &m.pos, &m.posLbl, ".position", "Position" },
                                   std::tuple<Slider*, Label*, const char*, const char*> { &m.dist, &m.distLbl, ".distance", "Distance" } })
    {
        s->setSliderStyle (Slider::RotaryVerticalDrag);
        s->setTextBoxStyle (Slider::TextBoxBelow, true, 110, 20);
        s->setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
        s->setColour (Slider::textBoxTextColourId, col::ink);
        s->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
        addAndMakeVisible (*s);
        l->setText (text, dontSendNotification);
        l->setFont (uiFont (13.0f)); l->setColour (Label::textColourId, col::mute);
        l->setJustificationType (Justification::centred);
        addAndMakeVisible (*l);
    }
    for (Component* c : { (Component*) &m.title, (Component*) m.type.get(), (Component*) &m.pos, (Component*) &m.dist,
                          (Component*) &m.posLbl, (Component*) &m.distLbl })
        c->addMouseListener (this, false);
    m.posAtt  = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, prefix + ".position", m.pos);
    m.distAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, prefix + ".distance", m.dist);
}

void CabView::mouseDown (const MouseEvent& e)
{
    const auto p = e.getEventRelativeTo (this).getPosition();
    for (int i = 0; i < 2; ++i)
        if (mic[i].area.contains (p)) speaker.select (i);
}

void CabView::update()
{
    const int cab = (int) proc.apvts.getRawParameterValue ("cab")->load();
    const bool a = cab != amp::Cab::LineOut && ! (cab == amp::Cab::CustomIR && proc.hasIR());
    if (a != active)
    {
        active = a;
        for (auto& m : mic) for (Component* c : { (Component*) m.type.get(), (Component*) &m.pos, (Component*) &m.dist }) c->setEnabled (a);
        blend.setEnabled (a);
        repaint();
    }
    speaker.setActive (a);
    speaker.refreshIfChanged();
}

void CabView::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel); g.fillRoundedRectangle (r, 12.0f);
    g.setColour (col::line);  g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    for (int i = 0; i < 2; ++i)
    {
        auto& m = mic[i];
        const bool sel = speaker.getSelected() == i;
        g.setColour (Colour (0xff151417)); g.fillRoundedRectangle (m.area.toFloat(), 10.0f);
        g.setColour (sel ? (i == 0 ? micui::colA : micui::colB).withAlpha (0.7f) : col::line);
        g.drawRoundedRectangle (m.area.toFloat().reduced (0.5f), 10.0f, sel ? 1.5f : 1.0f);
    }
    g.setColour (Colour (0xff151417)); g.fillRoundedRectangle (blendArea.toFloat(), 10.0f);
    g.setColour (col::line); g.drawRoundedRectangle (blendArea.toFloat().reduced (0.5f), 10.0f, 1.0f);
    if (! active)
    {
        g.setColour (col::mute); g.setFont (uiFont (13.0f, false));
        g.drawText ("Choose a built-in cabinet (not Custom IR / Line Out) to use the mics.",
                    getLocalBounds().removeFromBottom (26).withTrimmedLeft (getWidth() * 2 / 5), Justification::centred);
    }
}

void CabView::resized()
{
    auto b = getLocalBounds().reduced (16);
    speaker.setBounds (b.removeFromLeft (jmin (400, b.getHeight() + 70)));
    b.removeFromLeft (20);
    const int colW = (b.getWidth() - 2 * 14) * 2 / 5;
    for (int i = 0; i < 2; ++i)
    {
        auto& m = mic[i];
        m.area = b.removeFromLeft (colW);
        b.removeFromLeft (14);
        auto a = m.area.reduced (14, 12);
        m.title.setBounds (a.removeFromTop (24));
        a.removeFromTop (4);
        m.type->setBounds (a.removeFromTop (34));
        a.removeFromTop (12);
        auto knobs = a.withHeight (jmin (a.getHeight(), 150)).withY (a.getY() + jmax (0, (a.getHeight() - 150) / 2));
        auto left = knobs.removeFromLeft (knobs.getWidth() / 2);
        m.posLbl.setBounds (left.removeFromTop (20));
        m.pos.setBounds (left.reduced (6, 0));
        m.distLbl.setBounds (knobs.removeFromTop (20));
        m.dist.setBounds (knobs.reduced (6, 0));
    }
    blendArea = b;
    auto a = b.reduced (10, 12);
    blendLbl.setBounds (a.removeFromTop (24));
    blendHint.setBounds (a.removeFromBottom (34));
    blend.setBounds (a.withSizeKeepingCentre (jmin (a.getWidth(), 130), jmin (a.getHeight(), 130)));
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
        refreshPresetList(); // keeps Delete in step with the loaded preset (also when it is the only one)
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

    // Page switch: STOMP / AMP / CAB / TUNER
    for (auto* t : { &stompTab, &ampTab, &cabTab, &tunerTab })
    {
        t->setClickingTogglesState (true);
        t->setRadioGroupId (1001);
        addAndMakeVisible (*t);
    }
    stompTab.setConnectedEdges (Button::ConnectedOnRight);
    ampTab.setConnectedEdges (Button::ConnectedOnLeft | Button::ConnectedOnRight);
    cabTab.setConnectedEdges (Button::ConnectedOnLeft | Button::ConnectedOnRight);
    tunerTab.setConnectedEdges (Button::ConnectedOnLeft);
    ampTab.setToggleState (true, dontSendNotification);
    stompTab.onClick = [this] { if (stompTab.getToggleState()) showPage (pageStomp); };
    ampTab.onClick   = [this] { if (ampTab.getToggleState())   showPage (pageAmp); };
    cabTab.onClick   = [this] { if (cabTab.getToggleState())   showPage (pageCab); };
    tunerTab.onClick = [this] { if (tunerTab.getToggleState()) showPage (pageTuner); };
    tuner = std::make_unique<TunerView> (proc);
    addChildComponent (*tuner);
    cabView = std::make_unique<CabView> (proc);
    addChildComponent (*cabView);
    stompView = std::make_unique<StompView> (proc);
    addChildComponent (*stompView);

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
    if (page != pageAmp)
    {
        panel->setVisible (false);
        if (page == pageTuner && tuner) tuner->toFront (false);
        if (page == pageCab && cabView) cabView->toFront (false);
        if (page == pageStomp && stompView) stompView->toFront (false);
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

void SkunkEditor::showPage (int p)
{
    page = p;
    tuner->setVisible (p == pageTuner);
    cabView->setVisible (p == pageCab);
    stompView->setVisible (p == pageStomp);
    if (panel) panel->setVisible (p == pageAmp);   // the rack (input, gate, cab, meters) stays
    if (p == pageTuner) tuner->toFront (false);
    if (p == pageCab)   cabView->toFront (false);
    if (p == pageStomp) stompView->toFront (false);
    proc.tunerMute.store (p == pageTuner && tuner->muteWanted());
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
    if (! presetBox.isPopupActive()
        && (presetBox.getText() != proc.getCurrentPresetName()
            || deleteBtn.isEnabled() != proc.getPresetNames().contains (proc.getCurrentPresetName())))
        refreshPresetList(); // e.g. host restored a session
    repaint (meterArea);
    if (tuner->isVisible() && (++tick % 2) == 0) tuner->update();
    if (cabView->isVisible()) cabView->update();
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
        logoArea = Rectangle<float> (18.0f, 11.0f, w, h).getSmallestIntegerContainer();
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
    else if (logoArea.contains (e.getPosition())) showAbout();
}

void SkunkEditor::mouseMove (const MouseEvent& e)
{
    setMouseCursor (logoArea.contains (e.getPosition()) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

// About box: licence notice required by the AGPL for programs with an interactive UI.
void SkunkEditor::showAbout()
{
    const String url ("https://github.com/mackie1985/SKUNK");
    AlertWindow::showAsync (MessageBoxOptions()
                                .withIconType (MessageBoxIconType::NoIcon)
                                .withTitle (String ("SKUNK ") + JucePlugin_VersionString)
                                .withMessage ("Guitar amp simulator\n"
                                              "Copyright (C) 2026 mackie1985\n\n"
                                              "SKUNK is free software under the GNU Affero General Public License v3. "
                                              "It comes with ABSOLUTELY NO WARRANTY. You may redistribute and modify it "
                                              "under the terms of that licence.\n\n"
                                              "Source code: " + url + "\n\n"
                                              "Built with JUCE. VST is a registered trademark and ASIO a trademark of Steinberg Media Technologies GmbH. "
                                              "Amp makers' names are trademarks of their owners and are used only to describe "
                                              "the sound being modelled; SKUNK is not affiliated with or endorsed by them.")
                                .withButton ("Source code", 1)
                                .withButton ("OK", 0)
                                .withAssociatedComponent (this),
                            [url] (int result) { if (result == 1) URL (url).launchInDefaultBrowser(); });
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
    cabTab.setBounds (top.removeFromRight (64));
    ampTab.setBounds (top.removeFromRight (64));
    stompTab.setBounds (top.removeFromRight (84));

    rack = b.removeFromBottom (120).reduced (0, 12);
    b.removeFromBottom (4);
    if (panel) panel->setBounds (b);
    if (tuner) tuner->setBounds (b);
    if (cabView) cabView->setBounds (b);
    if (stompView) stompView->setBounds (b);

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
