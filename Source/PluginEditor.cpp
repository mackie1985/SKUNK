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
    g.setColour (body.getPerceivedBrightness() < 0.3f ? Colour (0xffd9dadc) : Colours::black.withAlpha (0.55f)); g.fillPath (line, xf);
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

// Clear acrylic fluted knob (EP Booster): a tall clear cylinder seen from above. Fluted
// rim catching the light, clear flat top, a white line inside. No printed scale.
void drawClearAcrylic (Graphics& g, Point<float> c, float d, float ang, float, float, Colour)
{
    const float R = d * 0.5f * 0.94f;
    const auto body = Rectangle<float> (R * 2, R * 2).withCentre (c);
    // drop shadow of the tall cylinder, falling lower right
    g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (body.translated (2.5f, 4.0f));
    g.setColour (Colours::black.withAlpha (0.18f)); g.fillEllipse (body.translated (4.5f, 7.0f).expanded (1.0f));
    // clear body: the dark panel shows through, slightly milky
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.30f), body.getX(), body.getY(), Colours::white.withAlpha (0.10f), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    // flutes around the rim: alternating bright / dark facets, turning with the knob
    const int n = 18;
    const float light = -MathConstants<float>::pi * 0.75f;
    for (int i = 0; i < n; ++i)
    {
        const float a0 = ang + (float) i / n * MathConstants<float>::twoPi;
        const float a1 = a0 + MathConstants<float>::twoPi / n * 0.55f;
        const float lit = 0.5f + 0.5f * std::cos (a0 - light);
        Path seg;
        seg.addCentredArc (c.x, c.y, R, R, 0, a0, a1, true);
        seg.addCentredArc (c.x, c.y, R * 0.70f, R * 0.70f, 0, a1, a0, false);
        seg.closeSubPath();
        g.setColour (Colours::white.withAlpha (0.18f + 0.50f * lit)); g.fillPath (seg);
    }
    g.setColour (Colours::white.withAlpha (0.85f)); g.drawEllipse (body.reduced (0.6f), 1.3f);          // bright outer edge
    // flat clear top
    const auto top = body.reduced (R * 0.30f);
    g.setColour (Colours::white.withAlpha (0.10f)); g.fillEllipse (top);
    g.setColour (Colours::white.withAlpha (0.55f)); g.drawEllipse (top, 1.1f);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.55f), c.x - R * 0.4f, c.y - R * 0.6f, Colours::white.withAlpha (0.0f), c.x, c.y, false));
    g.fillEllipse (Rectangle<float> (R * 0.8f, R * 0.45f).withCentre ({ c.x - R * 0.2f, c.y - R * 0.38f }));
    // white index line moulded inside, from the centre out to the rim
    Path pl; pl.addRoundedRectangle (-R * 0.05f, -R * 0.92f, R * 0.10f, R * 0.70f, R * 0.05f);
    g.setColour (Colours::white.withAlpha (0.95f)); g.fillPath (pl, AffineTransform::rotation (ang).translated (c));
}

// Light grey knob with a black pointer line; printed 0-10 numbers and ticks around it.
// MIDI rack preamp: a red seven-segment style readout of the value over a light-blue square key.
void drawLedKey (Graphics& g, Rectangle<float> area, const String& value, Colour key)
{
    const float w = jmin (area.getWidth() * 0.62f, 74.0f);
    auto col = area.withSizeKeepingCentre (w, area.getHeight());
    auto disp = col.removeFromTop (col.getHeight() * 0.42f).reduced (0.0f, 4.0f);
    g.setColour (Colour (0xff070707)); g.fillRoundedRectangle (disp, 3.0f);
    g.setColour (Colour (0xff3a0606)); g.fillRoundedRectangle (disp.reduced (3.0f), 2.0f);   // red filter glass
    g.setColour (Colour (0xffff2a1a));
    g.setFont (FontOptions (Font::getDefaultMonospacedFontName(), disp.getHeight() * 0.62f, Font::bold));
    g.drawText (value, disp, Justification::centred);
    col.removeFromTop (8.0f);
    const float ks = jmin (w * 0.72f, col.getHeight() - 4.0f);
    auto k = Rectangle<float> (ks, ks).withCentre ({ col.getCentreX(), col.getY() + ks * 0.5f + 2.0f });
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (k.translated (1.5f, 2.5f), 3.0f);
    g.setGradientFill (ColourGradient (key.brighter (0.30f), k.getX(), k.getY(), key.darker (0.35f), k.getX(), k.getBottom(), false));
    g.fillRoundedRectangle (k, 3.0f);
    g.setColour (Colours::white.withAlpha (0.25f)); g.drawRoundedRectangle (k.reduced (0.5f), 3.0f, 1.0f);
    auto dot = Rectangle<float> (ks * 0.16f, ks * 0.16f).withCentre ({ k.getCentreX(), k.getY() + ks * 0.30f });
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRect (dot);   // the key's small printed square
}

void drawNumberedGrey (Graphics& g, Point<float> c, float d, float ang, float start, float end, Colour ink, Colour cap)
{
    const float rn = d * 0.5f - 6.0f;
    g.setFont (uiFont (jlimit (7.0f, 11.0f, d * 0.10f)));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (float) i / 10.0f * (end - start);
        g.setColour (ink);
        g.drawText (String (i), Rectangle<float> (16.0f, 12.0f).withCentre ({ c.x + std::sin (a) * rn, c.y - std::cos (a) * rn }), Justification::centred);
        const float r1 = rn - 7.0f, r0 = r1 - 3.0f;
        g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.1f);
    }
    const float R = (rn - 11.0f);
    const auto body = Rectangle<float> (R * 2, R * 2).withCentre (c);
    Path circ; circ.addEllipse (body);
    shadowFor (g, circ, R);
    g.setGradientFill (ColourGradient (cap.brighter (0.25f), c.x - R * 0.6f, c.y - R * 0.8f, cap.darker (0.30f), c.x + R * 0.6f, c.y + R, false));
    g.fillEllipse (body);
    g.setColour (Colours::black.withAlpha (0.35f)); g.drawEllipse (body, 1.0f);
    const auto top = body.reduced (R * 0.14f);
    g.setGradientFill (ColourGradient (cap.brighter (0.4f), top.getX(), top.getY(), cap.darker (0.1f), top.getRight(), top.getBottom(), false));
    g.fillEllipse (top);
    Path pl; pl.addRoundedRectangle (-R * 0.05f, -R * 0.96f, R * 0.10f, R * 0.70f, R * 0.05f);
    g.setColour (cap.getPerceivedBrightness() < 0.35f ? Colour (0xfff2f2f0) : Colour (0xff141416));   // white line on a black knob
    g.fillPath (pl, AffineTransform::rotation (ang).translated (c));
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

void AmpLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                                       Slider::SliderStyle style, Slider& s)
{
    if (s.getProperties()["style"] == "pan")   // mic pan: a thin track, a centre mark, the fill from the centre
    {
        const float cy = (float) y + (float) h * 0.5f + 5.0f, x0 = (float) x, x1 = (float) (x + w);
        const float cx = (x0 + x1) * 0.5f, px = jlimit (x0, x1, pos);
        g.setColour (Colour (0xff2d2c2f)); g.fillRoundedRectangle (x0, cy - 2.0f, x1 - x0, 4.0f, 2.0f);
        g.setColour (Colour (0xff6f6d69));
        g.fillRect (cx - 0.75f, cy - 8.0f, 1.5f, 16.0f);
        g.setFont (Font (FontOptions (12.0f, Font::bold)));
        g.setColour (std::abs (s.getValue()) < 0.5 ? Colour (0xffffb547) : Colour (0xffa9a7a2));
        g.drawText ("C", Rectangle<float> (20.0f, 13.0f).withCentre ({ cx, cy - 15.5f }), Justification::centred);
        g.setColour (Colour (0xff6f6d69));
        for (float tx : { x0, x1 }) g.fillRect (tx - 0.5f, cy - 5.0f, 1.0f, 10.0f);
        const Colour acc { 0xffffb547 };
        g.setColour (acc.withAlpha (0.9f)); g.fillRoundedRectangle (jmin (cx, px), cy - 2.0f, std::abs (px - cx), 4.0f, 2.0f);
        auto thumb = Rectangle<float> (10.0f, 18.0f).withCentre ({ px, cy });
        g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (thumb.translated (0.5f, 1.5f), 2.5f);
        g.setGradientFill (ColourGradient (Colour (0xffe9e7e3), thumb.getX(), thumb.getY(), Colour (0xffa9a7a2), thumb.getX(), thumb.getBottom(), false));
        g.fillRoundedRectangle (thumb, 2.5f);
        g.setColour (Colours::black.withAlpha (0.7f)); g.fillRect (px - 0.75f, thumb.getY() + 4.0f, 1.5f, thumb.getHeight() - 8.0f);
        return;
    }
    const auto st = s.getProperties()["style"].toString();
    if (st == "hidden") return;                       // drawn by its owner (the wah treadle)
    if (st == "fader")                                // BOSS GE-7 slider: slot and a black cap with a white line
    {
        const float cx = (float) x + (float) w * 0.5f;
        const float capH = 20.0f;
        g.setColour (Colour (0xff0d0d0e));
        g.fillRoundedRectangle (cx - 2.0f, (float) y - 6.0f, 4.0f, (float) h + 12.0f, 2.0f);
        const float capW = jmin ((float) w * 0.80f, 18.0f);
        auto cap = Rectangle<float> (capW, capH).withCentre ({ cx, pos });
        if (s.getProperties().contains ("ticks"))     // amp-panel graphic EQ: dB marks beside the slot, 0 dB longer
        {
            const Colour ink ((uint32) (int64) s.getProperties()["ticks"]);
            const float top = (float) y, bot = (float) (y + h);
            for (int t = 0; t <= 8; ++t)
            {
                const float ty = top + (bot - top) * (float) t / 8.0f, len = t == 4 ? 9.0f : 5.0f;
                g.setColour (ink.withAlpha (t == 4 ? 0.85f : 0.5f));
                g.fillRect (cx - 7.0f - len, ty - 0.5f, len, 1.0f);
                g.fillRect (cx + 7.0f, ty - 0.5f, len, 1.0f);
            }
        }
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (cap.translated (1.0f, 2.0f), 2.5f);
        if (s.getProperties().contains ("fcap"))      // metal cap (amp-panel graphic EQ)
        {
            const Colour c ((uint32) (int64) s.getProperties()["fcap"]);
            g.setGradientFill (ColourGradient (c.brighter (0.25f), cap.getX(), cap.getY(), c.darker (0.55f), cap.getX(), cap.getBottom(), false));
            g.fillRoundedRectangle (cap, 2.5f);
            g.setColour (c.getPerceivedBrightness() < 0.35f ? Colour (0xfff2f2ee) : Colours::black.withAlpha (0.75f));
            g.fillRect (cap.getX() + 1.5f, pos - 1.0f, capW - 3.0f, 2.0f);
            return;
        }
        g.setGradientFill (ColourGradient (Colour (0xff3a3a3e), cap.getX(), cap.getY(), Colour (0xff0b0b0c), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.5f);
        g.setColour (Colours::white.withAlpha (0.10f));
        for (float ry = cap.getY() + 3.0f; ry < cap.getBottom() - 2.0f; ry += 3.0f)
            g.drawHorizontalLine ((int) ry, cap.getX() + 2.0f, cap.getRight() - 2.0f);   // grip ribs
        g.setColour (Colour (0xfff2f2ee));
        g.fillRect (cap.getX() + 1.5f, pos - 1.0f, capW - 3.0f, 2.0f);
        return;
    }
    LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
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
        switch ((int) s.getProperties().getWithDefault ("kstyle", 0))
        {
            case (int) amp::KnobStyle::Skirted:      drawSkirted (g, c, d, pos, start, end, ink); return;
            case (int) amp::KnobStyle::ChickenHead:  drawChickenHead (g, c, d, ang, start, end, ink, capCol); return;
            case (int) amp::KnobStyle::Fluted:       drawFluted (g, c, d, ang, start, end, ink, capCol); return;
            case (int) amp::KnobStyle::RibbedSilver: drawRibbedSilver (g, c, d, ang, start, end, ink); return;
            case (int) amp::KnobStyle::SmoothBlack:  drawSmoothBlack (g, c, d, ang, start, end, ink, (int) s.getProperties().getWithDefault ("steps", 0)); return;
            case (int) amp::KnobStyle::PointerBlack: drawPointerBlack (g, c, d, ang, start, end, ink); return;
            case (int) amp::KnobStyle::ClearAcrylic: drawClearAcrylic (g, c, d, ang, start, end, ink); return;
            case (int) amp::KnobStyle::NumberedGrey: drawNumberedGrey (g, c, d, ang, start, end, ink, capCol); return;
            case (int) amp::KnobStyle::LedKey:
                drawLedKey (g, Rectangle<float> ((float) x, (float) y, (float) w, (float) h), s.getTextFromValue (s.getValue()), capCol); return;
            default: break;
        }

        const int numMode = (int) s.getProperties().getWithDefault ("numbers", 0);
        const bool numbers = numMode != 0, plexi = numMode == 2;
        const float R = d * 0.5f * (plexi ? 0.50f : numbers ? 0.62f : 0.80f);   // leave room for the scale
        const float light = -MathConstants<float>::pi * 0.75f;

        if (numbers) // printed 0-10 scale: even numbers with short ticks between (Marshall style)
        {
            const float rn = d * 0.5f - (plexi ? 4.0f : 6.0f);
            g.setFont (uiFont (jlimit (7.0f, plexi ? 9.5f : 11.0f, d * (plexi ? 0.08f : 0.095f)), ! plexi));
            for (int i = 0; i <= 10; ++i)
            {
                const float a = start + (float) i / 10.0f * (end - start);
                g.setColour (plexi ? ink.withAlpha (0.65f) : ink);
                if (plexi && i % 2 == 1) continue;   // plexi: numbers only, no ticks
                if (i % 2 == 0)
                    g.drawText (String (i), Rectangle<float> (18.0f, 12.0f).withCentre ({ c.x + std::sin (a) * rn, c.y - std::cos (a) * rn }), Justification::centred);
                else
                {
                    const float r1 = rn + 2.0f, r0 = rn - 4.0f;
                    g.drawLine (c.x + std::sin (a) * r0, c.y - std::cos (a) * r0, c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, 1.1f);
                }
            }
        }
        else // scale dots 0..10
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
    if (toggle && push)
    {
        // latching push button: name printed above, the cap sits lower and darker when in
        auto r = getLocalBounds().toFloat();
        const bool on = index > 0;
        g.setColour (rockerInk); g.setFont (uiFont (8.5f));
        g.drawFittedText (rockerName.replace (" ", "\n"), r.withHeight (24.0f).expanded (6.0f, 0).toNearestInt(), Justification::centredBottom, 2, 0.6f);   // "MID\nCONTOUR", as printed
        auto hole = Rectangle<float> (jmin (34.0f, r.getWidth() - 8.0f), 18.0f).withCentre ({ r.getCentreX(), r.getY() + 38.0f });
        g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (hole.expanded (2.0f), 2.5f);   // bezel
        auto cap = on ? hole.reduced (1.5f).translated (0, 1.0f) : hole.translated (0, -1.5f);
        g.setGradientFill (ColourGradient (Colour (on ? 0xff1a1a1c : 0xff3a3a3e), cap.getX(), cap.getY(),
                                           Colour (on ? 0xff070708 : 0xff121214), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.0f);
        g.setColour (Colours::white.withAlpha (on ? 0.06f : 0.22f));
        g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 2.0f, cap.getRight() - 2.0f);
        if (on) { g.setColour (col::lamp.withAlpha (0.9f)); g.fillRect (cap.withSizeKeepingCentre (cap.getWidth() * 0.5f, 2.0f)); }
        return;
    }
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
        g.setFont (uiFont (jmin (13.5f, w / 4.8f)));   // smaller text in narrow switches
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
            if (theme.pushButtons) r->setPushButton (String (s.name), ink);
            else r->setRocker (String (s.name), ink);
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
            k.slider = std::make_unique<Slider> (s.fader ? Slider::LinearVertical : Slider::RotaryVerticalDrag, Slider::TextBoxBelow);
            k.slider->getProperties().set ("style", s.fader ? "fader" : "amp");
            k.fader = s.fader;
            if (s.fader)
            {
                k.slider->getProperties().set ("fcap", (int64) theme.knobCap);
                k.slider->getProperties().set ("ticks", (int64) theme.faceInk);
            }
            k.slider->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            k.slider->setTextBoxStyle (Slider::TextBoxBelow, true, 50, 18);
            k.slider->setColour (Slider::textBoxTextColourId, ink.withAlpha (0.85f));
            k.slider->getProperties().set ("cap", (int64) theme.knobCap);
            k.slider->getProperties().set ("ink", (int64) theme.faceInk);
            k.slider->getProperties().set ("kstyle", (int) theme.knob);
            k.slider->getProperties().set ("numbers", theme.numberedScale);
            if (s.rotary) k.slider->getProperties().set ("steps", (int) s.choices.size()); // stepped selector
            if (s.rotary) k.slider->setTextBoxStyle (Slider::TextBoxBelow, true, 84, 18);       // room for the position name
            k.slider->setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
            k.slider->setNumDecimalPlacesToDisplay (1);
            if (theme.knob == amp::KnobStyle::LedKey && ! s.fader)   // the value is on the LED readout
                k.slider->setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
            if (theme.labelsBelow) // no value box on the panel: show it while dragging
            {
                k.slider->setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
                k.slider->setPopupDisplayEnabled (true, true, this);
            }
            addAndMakeVisible (*k.slider);
            k.attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, pid, *k.slider);
            knobs.push_back (std::move (k));
        }
    }
    for (auto& grp : theme.groups) // a one-knob section named like its knob: the section name is enough
        if (grp.first == grp.last && grp.first < (int) knobs.size() && knobs[(size_t) grp.first].label != nullptr
            && knobs[(size_t) grp.first].label->getText() == String (grp.label))
            knobs[(size_t) grp.first].label->setText ({}, dontSendNotification);
    for (auto& grp : theme.groups) // section ink (e.g. dark lettering on a coloured chorus section)
        if (grp.ink != 0)
            for (int i = grp.first; i <= grp.last && i < (int) knobs.size(); ++i)
            {
                auto& k = knobs[(size_t) i];
                if (k.label) k.label->setColour (Label::textColourId, Colour (grp.ink));
                if (k.slider)
                {
                    if (k.fader) { k.slider->getProperties().set ("fcap", (int64) grp.ink); k.slider->getProperties().set ("ticks", (int64) grp.ink); }
                    k.slider->getProperties().set ("ink", (int64) grp.ink);
                    k.slider->setColour (Slider::textBoxTextColourId, Colour (grp.ink).withAlpha (0.85f));
                }
                for (auto& r : k.rockers) r->setRocker (r->getRockerName(), Colour (grp.ink));
            }
    if (info.id == "nam")
    {
        namBtn = std::make_unique<TextButton> (skunk::tr ("LOAD MODEL..."));
        namBtn->setTooltip (skunk::tr ("Load a Neural Amp Modeler capture (.nam)"));
        namBtn->onClick = [this] { if (onLoadNam) onLoadNam(); };
        addAndMakeVisible (*namBtn);
        namText = p.getNamName();
        namPaused = p.isNamPaused();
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

    const Colour plate (theme.plateInk);
    if (theme.meshGrille) // black expanded-metal grille over the chassis (no name: the amp menu shows it)
    {
        auto gr = b.reduced (8.0f).withHeight ((float) face.getY() - 14.0f);
        g.setGradientFill (ColourGradient (Colour (0xff3a3c40), 0, gr.getY(), Colour (0xff141517), 0, gr.getBottom(), false));
        g.fillRoundedRectangle (gr, 6.0f);
        g.saveState();
        g.reduceClipRegion (gr.toNearestInt());
        Random rnd (3); // glints of tubes and transformers behind the mesh
        for (int i = 0; i < 9; ++i)
        {
            const float x = gr.getX() + gr.getWidth() * (0.25f + 0.05f * (float) i);
            g.setGradientFill (ColourGradient (Colour (0x30ffffff), x, gr.getY(), Colour (0x08ffffff), x + 14.0f, gr.getY(), false));
            g.fillRect (Rectangle<float> (x, gr.getY(), 12.0f, gr.getHeight()));
        }
        const float sx = 26.0f, sy = 11.0f;
        int row = 0;
        for (float y = gr.getY() - sy; y < gr.getBottom() + sy; y += sy, ++row)
            for (float x = gr.getX() - sx + (row % 2 ? sx * 0.5f : 0.0f); x < gr.getRight() + sx; x += sx)
            {
                Path dmd;
                dmd.startNewSubPath (x, y - sy); dmd.lineTo (x + sx * 0.5f, y); dmd.lineTo (x, y + sy); dmd.lineTo (x - sx * 0.5f, y); dmd.closeSubPath();
                g.setColour (Colour (0xff070708)); g.strokePath (dmd, PathStrokeType (3.2f));
                g.setColour (Colours::white.withAlpha (0.10f)); g.strokePath (dmd, PathStrokeType (0.8f), AffineTransform::translation (0, -1.2f));
            }
        g.restoreState();
        g.setColour (Colours::black); g.drawRoundedRectangle (gr, 6.0f, 2.0f);
    }
    else if (theme.hexGrille) // honeycomb grille, a big model number seen through the holes, brand bottom right
    {
        auto gr = b.reduced (8.0f).withHeight ((float) face.getY() - 14.0f);
        g.setColour (Colour (0xff17181a)); g.fillRoundedRectangle (gr, 6.0f);
        g.saveState();
        g.reduceClipRegion (gr.toNearestInt());
        // the logo sits behind the mesh, so the holes show it as light dots
        g.setColour (Colour (0xffd8dadc));
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), gr.getHeight() * 1.05f, Font::bold).withHorizontalScale (1.15f));
        g.drawText (String (theme.grilleLogo), gr.translated (0, gr.getHeight() * 0.04f), Justification::centred);
        const float r = 4.2f, w = r * std::sqrt (3.0f), vstep = r * 1.5f;
        int row = 0;
        Path hex;
        for (int i = 0; i < 6; ++i)
        {
            const float a = MathConstants<float>::pi / 3.0f * (float) i + MathConstants<float>::pi / 6.0f;
            const Point<float> v (r * std::cos (a), r * std::sin (a));
            if (i == 0) hex.startNewSubPath (v); else hex.lineTo (v);
        }
        hex.closeSubPath();
        for (float y = gr.getY() - r; y < gr.getBottom() + r; y += vstep, ++row)
            for (float x = gr.getX() - w + (row % 2 ? w * 0.5f : 0.0f); x < gr.getRight() + w; x += w)
            {
                const auto t = AffineTransform::translation (x, y);
                g.setColour (Colour (0xff0b0b0c)); g.strokePath (hex, PathStrokeType (2.2f), t);
                g.setColour (Colours::white.withAlpha (0.07f)); g.strokePath (hex, PathStrokeType (0.8f), t.translated (0, -1.0f));
            }
        // brand, outlined italic, bottom right
        GlyphArrangement ga;
        ga.addLineOfText (FontOptions (Font::getDefaultSansSerifFontName(), 26.0f, Font::bold | Font::italic), "SKUNK",
                          gr.getRight() - 330.0f, gr.getBottom() - 8.0f);
        Path brand; ga.createPath (brand);
        g.setColour (Colour (0xffd0d2d4)); g.strokePath (brand, PathStrokeType (1.4f));
        g.restoreState();
        g.setColour (Colours::black); g.drawRoundedRectangle (gr, 6.0f, 2.0f);
    }
    else
    {
        // name plate
        g.setColour (plate);
        g.setFont (uiFont (26.0f));
        g.drawText (title, 26, 12, 400, 32, Justification::centredLeft);
        g.setColour (plate.withAlpha (0.75f));
        g.setFont (uiFont (13.0f, false));
        g.drawText (subtitle, 26, 40, 560, 18, Justification::centredLeft);
    }

    // brushed metal face
    auto f = face.toFloat();
    const Colour faceTop (theme.faceTop), faceBot (theme.faceBottom);
    g.setGradientFill (ColourGradient (faceTop, 0, f.getY(), faceBot, 0, f.getBottom(), false));
    g.fillRoundedRectangle (f, 8.0f);
    g.setColour (Colours::black.withAlpha (0.05f));
    for (float x = f.getX(); x < f.getRight(); x += 3.0f) g.drawVerticalLine ((int) x, f.getY(), f.getBottom());
    if (namBtn != nullptr) // loaded capture name
    {
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (namArea.toFloat(), 6.0f);
        if (namPaused)
        {
            g.setColour (Colour (0xffe0483e).withAlpha (0.25f)); g.fillRoundedRectangle (namArea.toFloat(), 6.0f);
            g.setColour (Colour (0xffff7a70)); g.drawRoundedRectangle (namArea.toFloat().reduced (0.5f), 6.0f, 1.2f);
            g.setColour (Colour (0xffffd9d6));
            g.setFont (uiFont (13.0f));
            g.drawFittedText (skunk::tr ("PAUSED to protect your audio driver: the CPU can't keep up at this buffer size. Retrying shortly; a larger buffer size fixes it."),
                              namArea.reduced (12, 2), Justification::centredLeft, 2);
        }
        else
        {
        g.setColour (namText.isEmpty() ? Colour (theme.faceInk).withAlpha (0.6f) : Colour (theme.faceInk));
        g.setFont (uiFont (15.0f, ! namText.isEmpty()));
        g.drawText (namText.isEmpty() ? skunk::tr ("No model loaded: click LOAD MODEL and choose a .nam file") : namText,
                    namArea.reduced (12, 0), Justification::centredLeft, true);
        }
    }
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
    if (! theme.groups.empty() && ! cells.empty())
    {
        const Colour ink (theme.faceInk);
        auto faceAt = [&] (float y) { return faceTop.interpolatedWith (faceBot, jlimit (0.0f, 1.0f, (y - f.getY()) / f.getHeight())); };
        const float bottom = (switches.empty() ? f.getBottom() : (float) face.getBottom() - 62.0f) - 8.0f;
        for (auto& grp : theme.groups)
        {
            if (grp.first < 0 || grp.last >= (int) cells.size() || grp.first > grp.last) continue;
            const auto c0 = cells[(size_t) grp.first].toFloat(), c1 = cells[(size_t) grp.last].toFloat();
            g.setFont (uiFont (11.0f));
            if (theme.groupStyle == amp::GroupStyle::Outline)
            {
                float topY = f.getY() + 20.0f;
                for (auto& k : knobs) if (k.label) { topY = (float) k.label->getBottom() - 8.0f; break; }   // through the knob names
                auto box = Rectangle<float> (c0.getX() + 3.0f, topY, c1.getRight() - c0.getX() - 6.0f, bottom - topY);
                if (grp.fill != 0)   // a painted section (knob names inside it), e.g. orange boxes on a white face
                {
                    const Colour fc (grp.fill), gi = grp.ink != 0 ? Colour (grp.ink) : ink;
                    auto sec = box.withTop (topY - 26.0f);
                    g.setGradientFill (ColourGradient (fc.brighter (0.10f), 0, sec.getY(), fc.darker (0.12f), 0, sec.getBottom(), false));
                    g.fillRoundedRectangle (sec, 6.0f);
                    g.setColour (Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (sec, 6.0f, 1.0f);
                    if (grp.label[0] != 0)
                    {
                        g.setColour (gi);
                        g.drawText (String (grp.label), Rectangle<float> (sec.getWidth(), 14.0f).withCentre ({ sec.getCentreX(), sec.getBottom() - 10.0f }), Justification::centred);
                    }
                    continue;
                }
                g.setColour (ink.withAlpha (0.9f));
                g.drawRoundedRectangle (box, 10.0f, 1.6f);
                // knob names sit on the top line, the section name in the bottom line: cut gaps
                auto gap = [&] (const String& txt, float cx, float y)
                {
                    const float tw = GlyphArrangement::getStringWidth (uiFont (12.5f), txt) + 12.0f;
                    g.setColour (faceAt (y)); g.fillRect (Rectangle<float> (tw, 6.0f).withCentre ({ cx, y }));
                };
                for (int i = grp.first; i <= grp.last; ++i)
                    if (knobs[(size_t) i].label) gap (knobs[(size_t) i].label->getText(), knobs[(size_t) i].label->getBounds().toFloat().getCentreX(), topY);
                gap (String (grp.label), box.getCentreX(), box.getBottom());
                g.setColour (ink); g.drawText (String (grp.label), Rectangle<float> (box.getWidth(), 14.0f).withCentre ({ box.getCentreX(), box.getBottom() }), Justification::centred);
                if (&grp == &theme.groups.front()) // outer printed frame
                {
                    g.setColour (ink.withAlpha (0.9f));
                    g.drawRoundedRectangle (f.reduced (5.0f), 7.0f, 1.4f);
                }
            }
            else // Header
            {
                auto sec = Rectangle<float> (c0.getX() + 2.0f, f.getY() + 6.0f, c1.getRight() - c0.getX() - 4.0f, bottom - f.getY() - 2.0f);
                if (grp.fill != 0)
                {
                    const Colour fc (grp.fill);
                    g.setGradientFill (ColourGradient (fc.brighter (0.12f), 0, sec.getY(), fc.darker (0.15f), 0, sec.getBottom(), false));
                    g.fillRoundedRectangle (sec, 4.0f);
                }
                const Colour gi = grp.ink != 0 ? Colour (grp.ink) : ink;
                g.setColour (ink.withAlpha (0.55f)); g.drawRoundedRectangle (sec, 4.0f, 1.2f);
                const float ry = sec.getY() + 9.0f;
                const float tw = GlyphArrangement::getStringWidth (g.getCurrentFont(), String (grp.label)) + 14.0f;
                g.setColour (gi.withAlpha (0.8f));
                g.drawLine (sec.getX() + 8.0f, ry, sec.getCentreX() - tw * 0.5f, ry, 1.0f);
                g.drawLine (sec.getCentreX() + tw * 0.5f, ry, sec.getRight() - 8.0f, ry, 1.0f);
                g.setColour (gi); g.drawText (String (grp.label), Rectangle<float> (tw, 14.0f).withCentre ({ sec.getCentreX(), ry }), Justification::centred);
                for (int i = grp.first + 1; i <= grp.last; ++i) // thin dividers between the knobs
                {
                    const float x = (float) cells[(size_t) i].getX();
                    g.setColour (gi.withAlpha (0.30f)); g.drawLine (x, ry + 12.0f, x, sec.getBottom() - 8.0f, 1.0f);
                }
            }
        }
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
    if (namBtn != nullptr)
    {
        auto row = inner.removeFromBottom (52).reduced (0, 9);
        namBtn->setBounds (row.removeFromLeft (150));
        row.removeFromLeft (16);
        namArea = row;
    }
    const int nk = (int) knobs.size();
    cells.clear();
    if (! theme.groups.empty()) inner = inner.withTrimmedTop (theme.groupStyle == amp::GroupStyle::Header ? 14 : 6).withTrimmedBottom (14);
    if (nk > 0)
    {
        const int w = inner.getWidth() / nk;
        for (int i = 0; i < nk; ++i)
        {
            auto cell = inner.withX (inner.getX() + i * w).withWidth (w);
            cells.push_back (cell);
            if (knobs[(size_t) i].slider == nullptr) // stacked rockers, centred on the knob row
            {
                auto& rk = knobs[(size_t) i].rockers;
                if (theme.pushButtons) // side by side, level with the knobs
                {
                    const int bw = jmin (58, w / jmax (1, (int) rk.size()));
                    int bx = cell.getCentreX() - bw * (int) rk.size() / 2;
                    const int by = cell.getY() + 30 + (cell.getHeight() - 30 - 18) / 2 - 30;
                    for (auto& r : rk) { r->setBounds (bx, by, bw, 52); bx += bw; }
                    continue;
                }
                const int rh = 26, total = rh * (int) rk.size();
                int y = cell.getY() + 30 + (cell.getHeight() - 30 - 18 - total) / 2;
                for (auto& r : rk) { r->setBounds (cell.getX() + jmax (0, (w - 100) / 2), y, jmin (w, 100), rh - 4); y += rh; }
                continue;
            }
            if (theme.labelsBelow) // names under the knobs
            {
                const int kd = jmin (w, 170, cell.getHeight() - 36);
                auto blk = cell.withSizeKeepingCentre (w, kd + 32);   // knob with its name right under it, centred
                knobs[(size_t) i].label->setJustificationType (Justification::centredTop);
                knobs[(size_t) i].slider->setBounds (blk.removeFromTop (kd).withSizeKeepingCentre (kd, kd));
                knobs[(size_t) i].label->setBounds (blk);
                continue;
            }
            knobs[(size_t) i].label->setBounds (cell.removeFromTop (30));
            if (knobs[(size_t) i].fader)   // a tall, narrow slider with its value under it
            {
                knobs[(size_t) i].slider->setBounds (cell.withSizeKeepingCentre (jmin (w, 50), cell.getHeight() - 4));
                continue;
            }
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
                               : skunk::tr ("Play a single string");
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
        { 0xffc8a54e, 0xff2b1d0e, false, "OVERDRIVE" },    // Gold Horse
        { 0xffdcdddf, 0xffc0171d, false, "DISTORTION / SUSTAINER" }, // Big Pi
        { 0xffd2457f, 0xff141414, false, "ANALOG DELAY" },  // Pink Echo
        { 0xffecebe4, 0xff141414, false, "EQUALIZER" },     // White Seven
        { 0xff1b1b1d, 0xfff2f2ee, false, "WAH" },           // Black Wah
        { 0xff2f62b8, 0xff141414, false, "OCTAVE" },        // Blue Octave
        { 0xff5fb7de, 0xff141414, false, "CHORUS" },        // Aqua Chorus
        { 0xff6a4ca6, 0xff141414, false, "FLANGER" },       // Purple Flange
        { 0xffee7a1e, 0xff141414, false, "PHASER" },        // Orange Phase
        { 0xff2a2a2e, 0xffece6d6, false, "VIBE" },          // Swirl Vibe
        { 0xffbfc3c8, 0xff141414, false, "ENVELOPE FILTER" },  // Chrome Filter
        { 0xffeeeeea, 0xff141414, false, "NOISE SUPPRESSOR" }, // White Hush
        { 0xffe9c21b, 0xff141414, false, "OVERDRIVE" },        // Yellow One
        { 0xff2457b0, 0xff141414, false, "OVERDRIVE" },        // Blue Drive
        { 0xff161616, 0xfff2f2f0, false, "DISTORTION" },       // Rodent
        { 0xff151515, 0xffee7d2a, false, "METAL DISTORTION" }, // Heavy Two
        { 0xffb4b8bc, 0xff141414, false, "BASS PREAMP" },      // Steel Bass
        { 0xff222326, 0xffd8b25a, false, "BASS OVERDRIVE" },   // Dark 7
        { 0xff8e9196, 0xff151515, false, "OVERDRIVE PREAMP" }, // Grey 250
        { 0xffb06a3c, 0xff1a120c, false, "TREBLE BOOSTER" },   // Copper Treble
        { 0xff2c2f36, 0xffe4e6ea, false, "FLANGER" },          // Night Flange
        { 0xff2f4a2e, 0xffe9ecd8, false, "ANALOG DELAY" },     // Moss Echo
        { 0xffe8e2cf, 0xff2a2218, false, "HARMONIZER" },       // Ivory Harmony
        { 0xff4fb8a0, 0xff141414, false, "TREMOLO" },          // Mint Trem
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
    if (hidden) return;
    if (plate)  // TS: small square chrome switch cap
    {
        auto r = getLocalBounds().toFloat();
        auto k = r.withSizeKeepingCentre (jmin (r.getWidth(), 50.0f), jmin (r.getHeight(), 42.0f));
        g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (k.translated (1.5f, 3.0f), 4.0f);
        g.setColour (Colour (0xff6d7177)); g.fillRoundedRectangle (k, 4.0f);                          // bezel
        auto cap = k.reduced (3.0f);
        g.setGradientFill (ColourGradient (Colour (0xfff7f5ee), cap.getX(), cap.getY(), Colour (0xffb9b6ad), cap.getRight(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 3.0f);
        g.setColour (Colours::white.withAlpha (0.7f)); g.drawHorizontalLine ((int) cap.getY() + 1, cap.getX() + 2.0f, cap.getRight() - 2.0f);
        g.setColour (Colours::black.withAlpha (0.25f)); g.drawRoundedRectangle (cap, 3.0f, 1.0f);
        return;
    }
    if (treadle)  // BOSS: flat dark-grey rubber pad over the whole lower body
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r.translated (0, 2), 6.0f);
        g.setGradientFill (ColourGradient (Colour (0xff4a4b4f), r.getX(), r.getY(), Colour (0xff2c2d31), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        auto logo = r.withHeight (r.getHeight() * 0.42f).reduced (r.getWidth() * 0.18f, 0).translated (0, r.getHeight() * 0.06f);
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), logo.getHeight() * 0.62f, Font::bold).withHorizontalScale (1.2f));
        g.setColour (Colours::black.withAlpha (0.35f)); g.drawText ("SKUNK", logo.translated (0, 1.5f), Justification::centred);
        g.setColour (Colours::white.withAlpha (0.10f)); g.drawText ("SKUNK", logo.translated (0, -0.8f), Justification::centred);
        g.setColour (Colour (0xff3d3e42)); g.drawText ("SKUNK", logo, Justification::centred);
        return;
    }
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
    for (auto* b : { (Component*) &addBtn, (Component*) &nameBtn, (Component*) &removeBtn }) addChildComponent (*b);
    removeBtn.onClick = [this] { setParam (pre + ".type", 0.0f); };
    removeBtn.setTooltip (skunk::tr ("Remove pedal"));
    addBtn.onClick = [this] { choosePedal (&addBtn); };
    nameBtn.onClick = [this] { choosePedal (&nameBtn); };
    nameBtn.setTooltip (skunk::tr ("Change or remove this pedal"));
    nameBtn.number = String (slot + 1);
    typeAtt = std::make_unique<ParameterAttachment> (*proc.apvts.getParameter (pre + ".type"),
                                                     [this] (float v) { const int t = roundToInt (v); if (t != type) { type = t; rebuild(); } }, nullptr);
    type = roundToInt (proc.apvts.getRawParameterValue (pre + ".type")->load());
    rebuild();
}

SlotView::~SlotView() { stopTimer(); }

void SlotView::NameButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f, 1.0f);
    if (over || down)
    {
        g.setColour (Colours::white.withAlpha (down ? 0.12f : 0.07f));
        g.fillRoundedRectangle (r, 5.0f);
    }
    auto t = r.reduced (6.0f, 0.0f);
    g.setColour (col::mute); g.setFont (uiFont (11.0f, false));
    const float nw = 18.0f;
    g.drawText (number, t.removeFromLeft (nw), Justification::centredLeft);
    auto chev = t.removeFromRight (12.0f);
    g.setColour (Colour (0xffd8d8dc)); g.setFont (uiFont (12.5f));
    g.drawText (name, t, Justification::centredLeft, true);
    Path p; const auto c = chev.getCentre();
    p.addTriangle (c.x - 4.0f, c.y - 2.0f, c.x + 4.0f, c.y - 2.0f, c.x, c.y + 3.0f);
    g.setColour (col::mute); g.fillPath (p);
}

void SlotView::mouseDown (const MouseEvent&) { dragStarted = false; }

void SlotView::mouseDrag (const MouseEvent& e)
{
    if (type <= 0 || dragStarted || e.getDistanceFromDragStart() < 6) return;
    if (auto* c = DragAndDropContainer::findParentDragContainerFor (this))
    {
        dragStarted = true;
        auto img = createComponentSnapshot (shell.toNearestInt().expanded (2), true, 1.0f);
        img.multiplyAllAlphas (0.75f);
        c->startDragging ("slot:" + String (slot), this, ScaledImage (img), false,
                          nullptr, &e.source);
    }
}

bool SlotView::isInterestedInDragSource (const SourceDetails& d)
{
    return d.description.toString().startsWith ("slot:") && d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue() != slot;
}

void SlotView::itemDragEnter (const SourceDetails&) { dropHover = true; repaint(); }
void SlotView::itemDragExit (const SourceDetails&)  { dropHover = false; repaint(); }

void SlotView::itemDragMove (const SourceDetails& d)
{
    if (auto* vp = findParentComponentOfClass<Viewport>())   // near the edges: scroll to the hidden slots
    {
        const auto p = vp->getLocalPoint (this, d.localPosition);
        vp->autoScroll (p.x, p.y, 60, 14);
    }
}

void SlotView::itemDropped (const SourceDetails& d)
{
    dropHover = false; repaint();
    const int from = d.description.toString().fromFirstOccurrenceOf (":", false, false).getIntValue();
    if (onMove && from != slot) onMove (from, slot);
}

void SlotView::paintOverChildren (Graphics& g)
{
    if (! dropHover) return;
    auto r = getLocalBounds().toFloat().reduced (5.0f, 1.0f).withTrimmedTop (type > 0 ? 24.0f : 0.0f);
    g.setColour (Colour (0xffffb547).withAlpha (0.12f)); g.fillRoundedRectangle (r, 14.0f);
    g.setColour (Colour (0xffffb547)); g.drawRoundedRectangle (r, 14.0f, 2.5f);
}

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

void SlotView::choosePedal (Component* target)
{
    // Only the categories are listed; hovering or clicking one opens its pedals to the right.
    // Item ids are the pedal types (amp::PedalType), so presets are unaffected.
    PopupMenu m;
    const auto& defs = pedalDefs();
    auto category = [&] (const char* title, std::initializer_list<int> types)
    {
        PopupMenu sub;
        bool holdsCurrent = false;
        for (int t : types)
        {
            sub.addItem (t, String (defs[(size_t) t - 1].name) + "   (" + stompui::looks[t - 1].kind + ")", true, t == type);
            holdsCurrent = holdsCurrent || t == type;
        }
        // The category of the pedal in this slot is ticked, so it is easy to find again.
        m.addSubMenu (skunk::tr (title), sub, true, nullptr, holdsCurrent);
    };
    category ("DYNAMICS",    { amp::PedalType::Comp, amp::PedalType::Fet, amp::PedalType::NoiseSup });
    category ("DRIVE",       { amp::PedalType::Treble, amp::PedalType::Boost, amp::PedalType::OD250, amp::PedalType::OD, amp::PedalType::SD1, amp::PedalType::BD2, amp::PedalType::Klon,
                               amp::PedalType::Dist, amp::PedalType::Rat, amp::PedalType::HM2, amp::PedalType::Muff, amp::PedalType::Fuzz });
    category ("FILTER / EQ", { amp::PedalType::Wah, amp::PedalType::EnvFilter, amp::PedalType::Geq });
    category ("MODULATION",  { amp::PedalType::Chorus, amp::PedalType::Flanger, amp::PedalType::Flanger117, amp::PedalType::Phaser, amp::PedalType::Vibe, amp::PedalType::Trem });
    category ("PITCH",       { amp::PedalType::Octave, amp::PedalType::Harmony });
    category ("BASS",        { amp::PedalType::BassDI, amp::PedalType::B7K });
    category ("DELAY",       { amp::PedalType::Delay, amp::PedalType::CarbonDelay });
    static constexpr int kRemove = 1000;   // static: usable in the lambda without capturing (MSVC)
    if (type > 0) { m.addSeparator(); m.addItem (kRemove, skunk::tr ("Remove pedal")); }
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target), [this] (int t)
    {
        if (t == kRemove) { setParam (pre + ".type", 0.0f); return; }
        if (t <= 0 || t == type) return;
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
    knobs.clear(); rockers.clear(); foot.reset(); modBtn.reset(); mode.reset(); ratio.reset(); meterSel.reset(); meter.reset();
    stopTimer();
    const bool empty = type <= 0 || type > (int) pedalDefs().size();
    addBtn.setVisible (empty);
    nameBtn.setVisible (! empty);
    removeBtn.setVisible (! empty);
    nameBtn.name = empty ? String() : String (pedalDefs()[(size_t) type - 1].name);
    nameBtn.repaint();
    if (! empty)
    {
        const auto& d = pedalDefs()[(size_t) type - 1];
        const auto& lk = stompui::looks[type - 1];
        for (int k = 0; k < (int) d.knobs.size(); ++k)
        {
            if ((type == amp::PedalType::Vibe && k == 3) || (type == amp::PedalType::EnvFilter && k >= 3))
            {   // two-position controls on the Uni-Vibe / Mu-Tron faces are rocker switches
                const Colour capCol = type == amp::PedalType::Vibe ? Colour (0xfff1ede4)
                                    : k == 3 ? Colour (0xff6fa9c8) : Colour (0xff9a958c);
                auto r = std::make_unique<PedalRocker> (*proc.apvts.getParameter (pre + ".k" + String (k + 1)), capCol);
                addAndMakeVisible (*r);
                rockers.push_back (std::move (r));
                continue;
            }
            Knob kn;
            const bool fader = type == amp::PedalType::Geq;                    // GE-7 sliders
            const bool rocker = (type == amp::PedalType::Wah || type == amp::PedalType::Vibe) && k == 0;   // wah treadle / vibe speed treadle
            if (fader || rocker)
            {
                kn.s = std::make_unique<Slider> (Slider::LinearVertical, Slider::NoTextBox);
                kn.s->setPopupDisplayEnabled (true, true, nullptr);
                kn.s->getProperties().set ("style", fader ? "fader" : "hidden");
                if (fader) kn.s->setDoubleClickReturnValue (true, 5.0);   // double-click = flat
                if (rocker) { kn.s->setMouseDragSensitivity (180); kn.s->setVelocityBasedMode (false); kn.s->onValueChange = [this] { repaint(); }; }
                kn.s->setMouseCursor (rocker ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
                kn.label = d.knobs[(size_t) k].label;
                addAndMakeVisible (*kn.s);
                kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + ".k" + String (k + 1), *kn.s);
                if (fader) kn.s->textFromValueFunction = [] (double v) { const double db = (v - 5.0) * 3.0; return (db > 0.05 ? "+" : "") + String (db, 1) + " dB"; };
                if (rocker && type == amp::PedalType::Wah) kn.s->textFromValueFunction = [] (double v) { return v < 0.3 ? String ("Heel") : v > 9.7 ? String ("Toe") : String (v, 1); };
                if (rocker && type == amp::PedalType::Vibe) kn.s->textFromValueFunction = [] (double v) { return "Speed " + String (v, 1); };
                if (rocker && type == amp::PedalType::Wah) kn.s->setTooltip (skunk::tr ("Drag the pedal up / down. Automate PEDAL in your DAW, or map a MIDI expression pedal to it."));
                if (rocker && type == amp::PedalType::Vibe) kn.s->setTooltip (skunk::tr ("SPEED: drag the foot control up / down."));
                knobs.push_back (std::move (kn));
                continue;
            }
            kn.s = std::make_unique<Slider> (Slider::RotaryVerticalDrag, Slider::NoTextBox);
            kn.s->setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
            kn.s->setPopupDisplayEnabled (true, true, nullptr);
            kn.s->getProperties().set ("style", "amp");
            kn.s->getProperties().set ("ink", (int64) lk.ink);
            kn.s->getProperties().set ("cap", (int64) 0xff2a2a2c);
            amp::KnobStyle ks = amp::KnobStyle::Fluted;
            if (type == amp::PedalType::Fet || type == amp::PedalType::Klon || type == amp::PedalType::Muff) ks = amp::KnobStyle::SmoothBlack;
            if (isBoss()) ks = amp::KnobStyle::RibbedSilver;   // BOSS: black skirt, silver cap
            if (type == amp::PedalType::Comp || type == amp::PedalType::Phaser || type == amp::PedalType::Vibe || type == amp::PedalType::EnvFilter
                || type == amp::PedalType::Rat || type == amp::PedalType::BassDI || type == amp::PedalType::B7K || type == amp::PedalType::OD250
                || type == amp::PedalType::Treble || type == amp::PedalType::Flanger117 || type == amp::PedalType::CarbonDelay
                || type == amp::PedalType::Harmony) ks = amp::KnobStyle::SmoothBlack;
            if (type == amp::PedalType::Boost) ks = amp::KnobStyle::ClearAcrylic;   // MXR: plain black knobs (TS keeps the knurled ones)
            if (type == amp::PedalType::Wah) ks = amp::KnobStyle::SmoothBlack;      // AUTO: small knob on the side
            kn.s->getProperties().set ("kstyle", (int) ks);
            kn.label = d.knobs[(size_t) k].label;
            addAndMakeVisible (*kn.s);
            kn.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pre + ".k" + String (k + 1), *kn.s);
            knobs.push_back (std::move (kn));
        }
        if (type == amp::PedalType::Harmony)
            for (auto& kn : knobs) kn.s->onValueChange = [this] { repaint(); };   // the labels show the setting
        if (type == amp::PedalType::CarbonDelay && knobs.size() > 3)
        {   // MOD is a push button with its own LED, like the original: on = the full wobble
            auto* sl = knobs[3].s.get();
            sl->setVisible (false);
            sl->onValueChange = [this] { repaint(); };
            modBtn = std::make_unique<ClickPad>();
            modBtn->setMouseCursor (MouseCursor::PointingHandCursor);
            modBtn->onClick = [sl] { sl->setValue (sl->getValue() > 0.0 ? 0.0 : 10.0, sendNotificationSync); };
            addAndMakeVisible (*modBtn);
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
        if (isBoss()) foot->setTreadle (Colour (stompui::looks[type - 1].body));
        if (type == amp::PedalType::OD) foot->setPlate();
        if (type == amp::PedalType::Wah || type == amp::PedalType::Vibe) { foot->setHidden(); }   // wah: the toe; vibe: the POWER switch
        if (type == amp::PedalType::EnvFilter)   // the Mu-Tron's red POWER rocker works the same parameter as its footswitch
        {
            auto r = std::make_unique<PedalRocker> (*proc.apvts.getParameter (pre + ".on"), Colour (0xffd8382e));
            addAndMakeVisible (*r);
            rockers.push_back (std::move (r));
        }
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
        g.drawText (skunk::trf ("SLOT %1", String (slot + 1)), r.withHeight (40.0f), Justification::centred);
        return;
    }
    if (type == amp::PedalType::Fet) { paintFet (g); return; }
    if (type == amp::PedalType::Wah) { paintWah (g); return; }
    if (type == amp::PedalType::Vibe) { paintVibe (g); return; }
    if (type == amp::PedalType::EnvFilter) { paintMutron (g); return; }
    if (isBoss()) { paintBoss (g); if (type == amp::PedalType::Geq) paintGeq (g); return; }
    if (type == amp::PedalType::Klon) { paintKlon (g); return; }
    if (type == amp::PedalType::Muff) { paintMuff (g); return; }
    if (isMxr()) { paintMxr (g); return; }
    if (type == amp::PedalType::Rat) { paintRat (g); return; }
    if (type == amp::PedalType::OD)   { paintTs (g); return; }
    if (type == amp::PedalType::Boost) { paintEp (g); return; }
    if (type == amp::PedalType::Fuzz) { paintFuzzFace (g); return; }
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
    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k = knobs[i];
        String text = k.label.toUpperCase();
        if (type == amp::PedalType::Harmony && i < 4)
        {   // stepped knobs: what they are set to, on a line under the name
            static const char* keys[] = { "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };
            const float v = (float) k.s->getValue();
            const String val = i == 0 ? String (keys[amp::IvoryHarmony::keyIndex (v)])
                             : i == 1 ? String (amp::IvoryHarmony::minorScale (v) ? "minor" : "major")
                                      : String (amp::IvoryHarmony::voiceName (amp::IvoryHarmony::voiceIndex (v)));
            g.setColour (Colour (0xff9a2a1c)); g.setFont (uiFont (12.0f));
            g.drawText (val, k.s->getBounds().toFloat().withY ((float) k.s->getBottom() + 11.0f).withHeight (14.0f).expanded (14, 0), Justification::centred);
            g.setColour (ink); g.setFont (uiFont (11.0f));
        }
        g.drawText (text, k.s->getBounds().toFloat().withY ((float) k.s->getBottom() - 2.0f).withHeight (14.0f).expanded (14, 0), Justification::centred);
    }

    auto nameArea = round ? shell.withTrimmedTop (shell.getHeight() * 0.42f).withHeight (42.0f)
                          : shell.withTrimmedTop (shell.getHeight() * 0.47f).withHeight (46.0f);
    if (knobs.size() > 4 && ! round && foot != nullptr)   // two knob rows: the name sits just above the footswitch
        nameArea = shell.withY ((float) foot->getY() - 50.0f).withHeight (44.0f);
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
bool SlotView::isBoss() const
{
    using namespace amp::PedalType;
    return type == Dist || type == Delay || type == Geq || type == Octave || type == Chorus || type == Flanger || type == NoiseSup
        || type == SD1 || type == BD2 || type == HM2 || type == Trem;
}

static void drawLed (Graphics& g, Rectangle<float> led, bool on)
{
    if (on) { g.setColour (Colour (0x66ff2a1a)); g.fillEllipse (led.expanded (6)); }
    g.setColour (on ? Colour (0xffff3b2a) : Colour (0xff4a1612)); g.fillEllipse (led);
    g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (led, 1.0f);
}

// BOSS compact: slightly tapered body, knobs on top, black name plate, big treadle below.
void SlotView::paintBoss (Graphics& g)
{
    const auto& lk = stompui::looks[type - 1];
    const Colour body (lk.body), ink (lk.ink);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 10.0f);
    // narrower top section (shoulders) over the full-width lower body
    auto upper = shell.withHeight (bossStepY - shell.getY()).reduced (7.0f, 0);
    auto lower = shell.withTrimmedTop (bossStepY - shell.getY());
    g.setGradientFill (ColourGradient (body.brighter (0.1f), shell.getX(), shell.getY(), body.darker (0.18f), shell.getX(), shell.getBottom(), false));
    g.fillRoundedRectangle (upper.withBottom (bossStepY + 10.0f), 10.0f);
    g.fillRoundedRectangle (lower, 9.0f);
    g.setColour (Colours::black.withAlpha (0.18f)); g.drawHorizontalLine ((int) bossStepY, lower.getX() + 3.0f, lower.getRight() - 3.0f);
    g.setColour (Colours::white.withAlpha (0.22f)); g.drawHorizontalLine ((int) bossStepY + 1, lower.getX() + 3.0f, lower.getRight() - 3.0f);

    // CHECK LED
    g.setColour (ink); g.setFont (uiFont (7.5f, false));
    if (type != amp::PedalType::Geq)   // the GE-7 has no CHECK label, its LED sits among the sliders
        g.drawText ("CHECK", led.withY (led.getY() - 11.0f).withHeight (10.0f).expanded (16, 0), Justification::centred);
    drawLed (g, led, foot != nullptr && foot->isOn());
    g.setColour (ink); g.setFont (uiFont (10.0f));
    for (size_t i = 0; i < knobs.size() && type != amp::PedalType::Geq; ++i)
    {
        const auto kb = knobs[i].s->getBounds().toFloat();
        const bool centre = (int) i == bossCentreKnob;
        if (centre) g.drawText (knobs[i].label.toUpperCase(), kb.withY (kb.getY() - 11.0f).withHeight (11.0f).expanded (20, 0), Justification::centred);
        else        g.drawText (knobs[i].label.toUpperCase(), kb.withY (kb.getBottom() - 2.0f).withHeight (12.0f).expanded (22, 0), Justification::centred);
    }
    // jack arrows
    g.setFont (uiFont (9.5f));
    g.drawText (String (CharPointer_UTF8 ("\xe2\x86\x90 OUTPUT")), Rectangle<float> (lower.getX() + 8.0f, bossStepY + 6.0f, 80.0f, 14.0f), Justification::centredLeft);
    g.drawText (String (CharPointer_UTF8 ("INPUT \xe2\x86\x90")), Rectangle<float> (lower.getRight() - 88.0f, bossStepY + 6.0f, 80.0f, 14.0f), Justification::centredRight);
    // big type name and the model name, printed in black
    StringArray words; words.addTokens (String (lk.kind).toLowerCase(), " ", {});
    for (auto& w : words) w = w.substring (0, 1).toUpperCase() + w.substring (1);   // "Noise Suppressor"
    const String kind = words.joinIntoString (" ");
    g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), kind.length() > 10 ? 21.0f : 25.0f, Font::bold));
    auto title = Rectangle<float> (lower.getX() + 6.0f, bossStepY + 22.0f, lower.getWidth() - 12.0f, 28.0f);
    g.drawText (kind, title, Justification::centred);
    g.setFont (uiFont (11.5f));
    g.drawText (pedalDefs()[(size_t) type - 1].name, title.translated (0, 24.0f).withHeight (14.0f).reduced (14.0f, 0), Justification::centredRight);
}

// Klon style: brushed gold box, fine black print, black knobs.
void SlotView::paintKlon (Graphics& g)
{
    const Colour ink (0xff2a1c0c);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 12.0f);
    g.setGradientFill (ColourGradient (Colour (0xffe9cf86), shell.getX(), shell.getY(), Colour (0xffa9842f), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 12.0f);
    g.saveState();
    g.reduceClipRegion (shell.toNearestInt());
    for (float y = shell.getY(); y < shell.getBottom(); y += 1.5f)           // brushed finish
    {
        const float a = 0.025f + 0.03f * (float) (((int) (y * 7.3f)) % 5) / 5.0f;
        g.setColour (((int) y % 3 == 0) ? Colours::white.withAlpha (a) : Colours::black.withAlpha (a * 0.6f));
        g.drawHorizontalLine ((int) y, shell.getX(), shell.getRight());
    }
    g.restoreState();
    g.setColour (Colours::white.withAlpha (0.35f)); g.drawRoundedRectangle (shell.reduced (1.0f), 12.0f, 1.2f);

    drawLed (g, led, foot != nullptr && foot->isOn());
    g.setColour (ink); g.setFont (uiFont (10.0f, false));
    for (auto& k : knobs)
        g.drawText (k.label.toUpperCase(), k.s->getBounds().toFloat().withY ((float) k.s->getBottom() - 2.0f).withHeight (13.0f).expanded (14, 0), Justification::centred);
    // thin double rule framing the name, like an engraved label
    auto nameArea = shell.withTrimmedTop (shell.getHeight() * 0.46f).withHeight (50.0f).reduced (22.0f, 0);
    g.setColour (ink.withAlpha (0.8f));
    g.drawHorizontalLine ((int) nameArea.getY(), nameArea.getX(), nameArea.getRight());
    g.drawHorizontalLine ((int) nameArea.getY() + 3, nameArea.getX() + 10.0f, nameArea.getRight() - 10.0f);
    g.drawHorizontalLine ((int) nameArea.getBottom() - 3, nameArea.getX() + 10.0f, nameArea.getRight() - 10.0f);
    g.drawHorizontalLine ((int) nameArea.getBottom(), nameArea.getX(), nameArea.getRight());
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 22.0f, Font::italic));
    g.drawText (pedalDefs()[(size_t) type - 1].name, nameArea.withTrimmedBottom (14.0f).withTrimmedTop (4.0f), Justification::centred);
    g.setFont (uiFont (8.0f, false));
    g.drawText ("PROFESSIONAL OVERDRIVE", nameArea.withTrimmedTop (32.0f).withTrimmedBottom (4.0f), Justification::centred);
}

// Big Muff style: wide silver box, red and black print with a black band.
void SlotView::paintMuff (Graphics& g)
{
    const Colour red (0xffc8141b), black (0xff151515);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 6.0f);
    g.setGradientFill (ColourGradient (Colour (0xfff1f2f3), shell.getX(), shell.getY(), Colour (0xffaeb1b6), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 6.0f);
    g.setColour (Colours::black.withAlpha (0.25f)); g.drawRoundedRectangle (shell.reduced (1.0f), 6.0f, 1.2f);

    drawLed (g, led, foot != nullptr && foot->isOn());
    g.setColour (black); g.setFont (uiFont (10.5f));
    for (auto& k : knobs)
        g.drawText (k.label.toUpperCase(), k.s->getBounds().toFloat().withY ((float) k.s->getBottom() - 2.0f).withHeight (13.0f).expanded (14, 0), Justification::centred);

    // big red name over a black band, red pi
    auto band = Rectangle<float> (shell.getX(), shell.getY() + shell.getHeight() * 0.44f, shell.getWidth(), 52.0f);
    g.setColour (black); g.fillRect (band.withTrimmedTop (30.0f));
    g.setColour (red); g.fillRect (band.withTrimmedTop (28.0f).withHeight (2.0f));
    g.setFont (uiFont (26.0f));
    g.setColour (black); g.drawText ("Big Pi", band.withHeight (30.0f).translated (1.5f, 1.5f), Justification::centred);
    g.setColour (red);   g.drawText ("Big Pi", band.withHeight (30.0f), Justification::centred);
    g.setColour (Colour (0xffe9e9e9)); g.setFont (uiFont (8.5f, false));
    g.drawText (stompui::looks[type - 1].kind, band.withTrimmedTop (30.0f), Justification::centred);
}

template <typename KnobList>
static void knobLabels (Graphics& g, const KnobList& knobs, Colour ink, float size, float dy = -2.0f)
{
    g.setColour (ink); g.setFont (uiFont (size));
    for (auto& k : knobs)
        g.drawText (k.label.toUpperCase(), k.s->getBounds().toFloat().withY ((float) k.s->getBottom() + dy).withHeight (13.0f).expanded (16, 0), Justification::centred);
}

// MXR style: small, glossy red box, black knobs, italic script name.
void SlotView::paintMxr (Graphics& g)
{
    const bool darkBox = type == amp::PedalType::Flanger117 || type == amp::PedalType::CarbonDelay;
    const Colour body (stompui::looks[type - 1].body), ink (darkBox ? Colour (stompui::looks[type - 1].ink) : Colour (0xff141414));
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 12.0f);
    g.setGradientFill (ColourGradient (body.brighter (0.12f), shell.getX(), shell.getY(), body.darker (0.2f), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 12.0f);
    g.saveState();                                                         // wrinkle finish
    g.reduceClipRegion (shell.toNearestInt());
    Random rnd (11);
    for (int i = 0; i < 900; ++i)
    {
        const float x = shell.getX() + rnd.nextFloat() * shell.getWidth(), y = shell.getY() + rnd.nextFloat() * shell.getHeight();
        const float d = 1.5f + rnd.nextFloat() * 3.5f;
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f + rnd.nextFloat() * 0.06f));
        g.fillEllipse (x, y, d, d * (0.6f + rnd.nextFloat() * 0.6f));
    }
    g.restoreState();
    g.setColour (Colours::white.withAlpha (0.2f)); g.drawRoundedRectangle (shell.reduced (1.0f), 12.0f, 1.2f);

    if (type == amp::PedalType::CarbonDelay)
    {   // metal-flake green: fine bright sparkles over the wrinkle
        g.saveState(); g.reduceClipRegion (shell.toNearestInt());
        Random sp (29);
        for (int i = 0; i < 1400; ++i)
        {
            g.setColour (Colour (0xff9fe07a).withAlpha (0.10f + sp.nextFloat() * 0.25f));
            g.fillRect (shell.getX() + sp.nextFloat() * shell.getWidth(), shell.getY() + sp.nextFloat() * shell.getHeight(), 1.0f, 1.0f);
        }
        g.restoreState();
    }
    knobLabels (g, knobs, ink, 10.5f, 0.0f);
    // boxed logo
    auto logoBox = Rectangle<float> (0, 0, 104.0f, 30.0f).withCentre ({ shell.getCentreX(), mxrLogoY });
    g.setColour (ink); g.drawRoundedRectangle (logoBox, 5.0f, 2.2f);
    g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 20.0f, Font::bold).withHorizontalScale (1.15f));
    g.drawText ("SKUNK", logoBox, Justification::centred);
    // LED in a black bezel
    g.setColour (Colour (0xff111111)); g.fillEllipse (led.expanded (4.0f));
    drawLed (g, led, foot != nullptr && foot->isOn());
    // lower-case name at the bottom
    if (type == amp::PedalType::CarbonDelay && knobs.size() > 3)
    {   // MOD: a pale round button, its small LED under the label
        const auto b = knobs[3].s->getBounds().toFloat();
        g.setColour (Colours::black.withAlpha (0.45f)); g.fillEllipse (b.translated (0.0f, 1.5f));
        g.setGradientFill (ColourGradient (Colour (0xffeef3f0), b.getX(), b.getY(), Colour (0xffb9c4bf), b.getRight(), b.getBottom(), false));
        g.fillEllipse (b);
        const bool modOn = knobs[3].s->getValue() > 0.0;
        g.setColour (Colour (0xff111111)); g.fillEllipse (modLed.expanded (1.5f));
        g.setColour (modOn ? Colour (0xff9dff9a) : Colour (0xff2b3a2b)); g.fillEllipse (modLed);
        // name in two lines, like the original's model / kind
        g.setColour (ink);
        auto nm = shell.withTrimmedTop (shell.getHeight() - 50.0f).withTrimmedBottom (4.0f);
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 22.0f, Font::plain));
        g.drawText ("moss echo", nm.removeFromTop (25.0f), Justification::centred);
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 15.0f, Font::plain));
        g.drawText ("analog delay", nm, Justification::centred);
        return;
    }
    g.setColour (ink); g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 24.0f, Font::plain));
    g.drawText (String (pedalDefs()[(size_t) type - 1].name).toLowerCase().replace ("orange ", "").replace ("night ", ""), shell.withTrimmedTop (shell.getHeight() - 46.0f).withTrimmedBottom (12.0f), Justification::centred);
}

// RAT style: black wrinkle box, the control names in a boxed strip across the top, white
// scale arcs round the knobs, the name big in a white box, a small switch near the bottom.
void SlotView::paintRat (Graphics& g)
{
    const Colour body (0xff1c1c1d), white (0xffeeeeee);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 6.0f);
    g.setGradientFill (ColourGradient (body.brighter (0.15f), shell.getX(), shell.getY(), body.darker (0.3f), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 6.0f);
    g.saveState(); g.reduceClipRegion (shell.toNearestInt());          // wrinkle finish
    Random rnd (7);
    for (int i = 0; i < 1100; ++i)
    {
        const float x = shell.getX() + rnd.nextFloat() * shell.getWidth(), y = shell.getY() + rnd.nextFloat() * shell.getHeight();
        const float d = 1.2f + rnd.nextFloat() * 2.6f;
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.04f + rnd.nextFloat() * 0.05f));
        g.fillEllipse (x, y, d, d * (0.6f + rnd.nextFloat() * 0.6f));
    }
    g.restoreState();
    // the side plates of the folded-steel box
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillRect (shell.withWidth (6.0f)); g.fillRect (shell.withLeft (shell.getRight() - 6.0f));
    g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (shell.reduced (1.0f), 6.0f, 1.0f);

    // the label strip: one cell per knob
    g.setColour (white);
    g.drawRect (ratStrip, 1.4f);
    g.setFont (uiFont (10.0f));
    const int n = jmin (3, (int) knobs.size());
    for (int i = 0; i < n; ++i)
    {
        auto cell = ratStrip.withWidth (ratStrip.getWidth() / 3.0f).translated (ratStrip.getWidth() * (float) i / 3.0f, 0.0f);
        if (i > 0) g.drawLine (cell.getX(), cell.getY(), cell.getX(), cell.getBottom(), 1.4f);
        g.drawText (knobs[(size_t) i].label.toUpperCase(), cell, Justification::centred);
        // the scale: a white arc round the knob with a tick at each end
        const auto kb = knobs[(size_t) i].s->getBounds().toFloat();
        const float r = kb.getWidth() * 0.5f + 1.0f;
        Path arc; arc.addCentredArc (kb.getCentreX(), kb.getCentreY(), r, r, 0.0f, -MathConstants<float>::pi * 0.75f, MathConstants<float>::pi * 0.75f, true);
        g.strokePath (arc, PathStrokeType (1.6f));
        for (float a : { -MathConstants<float>::pi * 0.75f, MathConstants<float>::pi * 0.75f })
            g.drawLine (kb.getCentreX() + std::sin (a) * r, kb.getCentreY() - std::cos (a) * r,
                        kb.getCentreX() + std::sin (a) * (r - 5.0f), kb.getCentreY() - std::cos (a) * (r - 5.0f), 1.6f);
    }
    // the name, big, white in a white box
    g.drawRect (ratLogo, 2.2f);
    g.drawRect (ratLogo.reduced (4.0f), 1.0f);
    const Font logoFont (FontOptions (Font::getDefaultSansSerifFontName(), 27.0f, Font::bold).withHorizontalScale (1.1f));
    g.setFont (logoFont);
    g.drawText ("RODENT", ratLogo, Justification::centred);
    // the LED is a little triangle inside the logo's O, as the original's sits in the A
    GlyphArrangement ga;
    ga.addFittedText (logoFont, "RODENT", ratLogo.getX(), ratLogo.getY(), ratLogo.getWidth(), ratLogo.getHeight(), Justification::centred, 1);
    if (ga.getNumGlyphs() > 1)
    {
        const auto o = ga.getGlyph (1).getBounds();
        const auto c = juce::Point<float> (o.getCentreX(), o.getCentreY() + o.getHeight() * 0.04f);
        const float t = o.getWidth() * 0.22f;
        Path tri; tri.addTriangle (c.x, c.y - t, c.x - t * 0.95f, c.y + t * 0.7f, c.x + t * 0.95f, c.y + t * 0.7f);
        const bool on = foot != nullptr && foot->isOn();
        if (on) { g.setColour (Colour (0x66ff2a1a)); g.fillEllipse (Rectangle<float> (t * 2.2f, t * 2.2f).withCentre (c)); }
        g.setColour (on ? Colour (0xffff3b2a) : Colour (0xff4a1612)); g.fillPath (tri);
    }
}

// Ibanez TS style: green box, DRIVE and LEVEL at the corners, small TONE between,
// a boxed name and the wide switch plate.
void SlotView::paintTs (Graphics& g)
{
    const Colour body (0xff3fbf4e), ink (0xfffbfbf4);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 10.0f);
    g.setGradientFill (ColourGradient (body.brighter (0.12f), shell.getX(), shell.getY(), body.darker (0.22f), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 10.0f);
    // the raised control section at the top
    auto step = shell.withHeight (tsBoxY - shell.getY() - 8.0f);
    g.setGradientFill (ColourGradient (body.brighter (0.25f), step.getX(), step.getY(), body.darker (0.05f), step.getX(), step.getBottom(), false));
    g.fillRoundedRectangle (step, 10.0f);
    g.setColour (Colours::black.withAlpha (0.25f));
    g.drawHorizontalLine ((int) step.getBottom(), shell.getX() + 4.0f, shell.getRight() - 4.0f);
    g.setColour (Colours::white.withAlpha (0.35f));
    g.drawHorizontalLine ((int) step.getBottom() + 1, shell.getX() + 4.0f, shell.getRight() - 4.0f);
    // white pinstripes along the edges, as printed on the box
    g.setColour (ink.withAlpha (0.9f));
    g.drawRoundedRectangle (shell.reduced (6.0f).withTrimmedTop (step.getHeight() + 2.0f), 6.0f, 1.0f);
    g.setColour (Colours::white.withAlpha (0.2f)); g.drawRoundedRectangle (shell.reduced (1.0f), 10.0f, 1.2f);

    drawLed (g, led, foot != nullptr && foot->isOn());
    g.setColour (ink); g.setFont (uiFont (9.0f));
    static const char* names[] { "OVERDRIVE", "TONE", "LEVEL" };
    for (size_t i = 0; i < knobs.size() && i < 3; ++i)
    {
        const auto kb = knobs[i].s->getBounds().toFloat();
        if (i == 1) g.drawText (names[i], kb.withY (kb.getY() - 11.0f).withHeight (11.0f).expanded (14, 0), Justification::centred);
        else        g.drawText (names[i], kb.withY (kb.getBottom() - 4.0f).withHeight (11.0f).expanded (16, 0), Justification::centred);
    }
    // big condensed name, model line
    auto nameArea = Rectangle<float> (shell.getX() + 10.0f, tsBoxY, shell.getWidth() - 20.0f, 44.0f);
    g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 30.0f, Font::bold).withHorizontalScale (0.72f));
    g.setColour (Colours::black.withAlpha (0.18f)); g.drawText ("GREEN 808", nameArea.withHeight (30.0f).translated (1.0f, 1.0f), Justification::centred);
    g.setColour (ink); g.drawText ("GREEN 808", nameArea.withHeight (30.0f), Justification::centred);
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 11.0f, Font::italic));
    g.drawText ("Overdrive Pro", nameArea.withTrimmedTop (30.0f), Justification::centred);
}

// EP Booster style: small brushed stainless box, one big knob, black print.
void SlotView::paintEp (Graphics& g)
{
    const Colour ink (0xfff4f4f2);
    // satin aluminium mini box
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 10.0f);
    g.setGradientFill (ColourGradient (Colour (0xffd9dcdf), shell.getX(), shell.getY(), Colour (0xff8f9499), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 10.0f);
    g.setColour (Colours::black.withAlpha (0.25f)); g.drawRoundedRectangle (shell.reduced (1.0f), 10.0f, 1.2f);
    // black top label with a silver border
    auto face = shell.reduced (9.0f);
    g.setColour (Colour (0xffc9ccd0)); g.fillRoundedRectangle (face, 7.0f);
    g.setGradientFill (ColourGradient (Colour (0xff1d1e21), face.getX(), face.getY(), Colour (0xff09090a), face.getX(), face.getBottom(), false));
    g.fillRoundedRectangle (face.reduced (2.0f), 6.0f);
    drawLed (g, led, foot != nullptr && foot->isOn());
    // script name (no knob label on the original)
    auto nameArea = Rectangle<float> (shell.getX(), epNameY, shell.getWidth(), 58.0f);
    g.setColour (ink);
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 27.0f, Font::bold | Font::italic));
    g.drawText ("Silver", nameArea.withHeight (34.0f), Justification::centred);
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 15.0f, Font::italic));
    g.drawText ("-booster", nameArea.withTrimmedTop (30.0f).translated (6.0f, 0), Justification::centred);
    g.setFont (uiFont (6.5f, false)); g.setColour (ink.withAlpha (0.7f));
    g.drawText ("IN", Rectangle<float> (face.getRight() - 16.0f, epNameY + 14.0f, 12.0f, 10.0f), Justification::centred);
    g.drawText ("OUT", Rectangle<float> (face.getX() + 3.0f, epNameY + 14.0f, 18.0f, 10.0f), Justification::centred);
}

// Tapered outline (wider at the toe), with rounded corners: the wah's housing, frame and pad.
static Path taperShape (Rectangle<float> r, float bottomInset, float rTop, float rBottom)
{
    const float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom();
    const float bx0 = x0 + bottomInset, bx1 = x1 - bottomInset;
    Path p;
    p.startNewSubPath (x0 + rTop, y0);
    p.lineTo (x1 - rTop, y0);
    p.quadraticTo (x1, y0, x1, y0 + rTop);
    p.lineTo (bx1, y1 - rBottom);
    p.quadraticTo (bx1, y1, bx1 - rBottom, y1);
    p.lineTo (bx0 + rBottom, y1);
    p.quadraticTo (bx0, y1, bx0, y1 - rBottom);
    p.lineTo (x0, y0 + rTop);
    p.quadraticTo (x0, y0, x0 + rTop, y0);
    p.closeSubPath();
    return p;
}

// White Seven (GE-7 style): BOSS body (drawn by paintBoss) with the slider panel on top:
// frequency labels, +15 / 0 / -15 dB lines and the LEVEL column.
void SlotView::paintGeq (Graphics& g)
{
    if (knobs.size() < 8) return;
    const Colour ink (0xff141414);
    auto yOf = [this] (double v) { auto& sl = *knobs[0].s; return (float) sl.getY() + (float) sl.getPositionOfValue (v); };
    const float x0 = geqArea.getX(), x1 = geqArea.getRight();
    const char* marks[] { "+15", "0", "-15" };
    const double vals[] { 10.0, 5.0, 0.0 };
    for (int i = 0; i < 3; ++i)
    {
        const float y = yOf (vals[i]);
        g.setColour (ink); g.setFont (uiFont (7.5f, false));
        g.drawText (marks[i], Rectangle<float> (x0, y - 5.0f, 18.0f, 10.0f), Justification::centredLeft);
        g.setColour (ink.withAlpha (i == 1 ? 0.8f : 0.45f));
        g.fillRect (x0 + 18.0f, y - (i == 1 ? 0.75f : 0.5f), x1 - x0 - 18.0f, i == 1 ? 1.5f : 1.0f);
    }
    g.setColour (ink); g.setFont (uiFont (8.0f));
    for (auto& k : knobs)
    {
        const auto kb = k.s->getBounds().toFloat();
        g.drawText (k.label.toUpperCase(), Rectangle<float> (kb.getCentreX() - 18.0f, geqArea.getY(), 36.0f, 11.0f), Justification::centred);
    }
    const float lx = ((float) knobs[6].s->getRight() + (float) knobs[7].s->getX()) * 0.5f;
    g.setColour (ink.withAlpha (0.4f));
    g.drawVerticalLine ((int) lx, led.getBottom() + 4.0f, geqArea.getBottom());
}

// Black Wah, seen from above like a modern Cry Baby: black housing tapering toward the heel,
// a brushed steel rocker frame and a rubber pad with V-shaped ribs. Drag the pad for the
// pedal position; click the toe (where the LED is) to switch it on / off.
void SlotView::paintWah (Graphics& g)
{
    const auto s = shell;
    const float taper = s.getWidth() * 0.06f;
    // side knob (AUTO) shaft, under the housing edge
    if (knobs.size() >= 2)
    {
        const auto kb = knobs[1].s->getBounds().toFloat();
        g.setColour (Colour (0xff7d8086)); g.fillRect (s.getRight() - 6.0f, kb.getCentreY() - 3.0f, kb.getX() - s.getRight() + 10.0f, 6.0f);
    }
    const Path housing = taperShape (s, taper, 16.0f, 10.0f);
    DropShadow (Colours::black.withAlpha (0.6f), 16, { 4, 10 }).drawForPath (g, housing);
    g.setGradientFill (ColourGradient (Colour (0xff2b2c2f), s.getX(), s.getY(), Colour (0xff111113), s.getRight(), s.getY(), false));
    g.fillPath (housing);
    g.setColour (Colours::white.withAlpha (0.10f)); g.strokePath (housing, PathStrokeType (1.0f));

    // brushed steel rocker frame
    const auto f = treadle;
    const float ft = taper * f.getHeight() / s.getHeight();
    const Path frame = taperShape (f, ft, 12.0f, 7.0f);
    g.setGradientFill (ColourGradient (Colour (0xff9a9da2), f.getX(), f.getY(), Colour (0xffd9dbde), f.getCentreX(), f.getY(), true));
    g.fillPath (frame);
    g.saveState();
    g.reduceClipRegion (frame);
    for (float y = f.getY(); y < f.getBottom(); y += 1.0f)   // brushing
    {
        const float a = 0.02f + 0.04f * (float) (((int) (y * 5.7f)) % 7) / 7.0f;
        g.setColour (((int) y % 2 == 0) ? Colours::white.withAlpha (a) : Colours::black.withAlpha (a));
        g.drawHorizontalLine ((int) y, f.getX(), f.getRight());
    }
    g.restoreState();
    g.setColour (Colours::black.withAlpha (0.35f)); g.strokePath (frame, PathStrokeType (1.0f));

    // rubber pad: V-shaped ribs pointing to the toe, a smooth band with the name near the heel
    const float topBar = 15.0f, botBar = 14.0f, side = 6.0f;
    auto pr = Rectangle<float> (f.getX() + side, f.getY() + topBar, f.getWidth() - 2.0f * side, f.getHeight() - topBar - botBar);
    const float ptaper = ft * pr.getHeight() / f.getHeight();
    const Path pad = taperShape (pr, ptaper, 5.0f, 4.0f);
    g.setColour (Colour (0xff242427)); g.fillPath (pad);
    g.saveState();
    g.reduceClipRegion (pad);
    const auto band = Rectangle<float> (pr.getX(), pr.getBottom() - 46.0f, pr.getWidth(), 30.0f);
    const float depth = pr.getWidth() * 0.16f, step = 8.0f;
    for (float y = pr.getY() + 6.0f; y < pr.getBottom() + depth; y += step)
    {
        if (y > band.getY() - 3.0f && y - depth < band.getBottom() + 3.0f) continue;
        Path v;
        v.startNewSubPath (pr.getX() - 2.0f, y + depth);
        v.lineTo (pr.getCentreX(), y);
        v.lineTo (pr.getRight() + 2.0f, y + depth);
        g.setColour (Colours::white.withAlpha (0.07f)); g.strokePath (v, PathStrokeType (1.0f), AffineTransform::translation (0, 1.3f));
        g.setColour (Colour (0xff0c0c0e));             g.strokePath (v, PathStrokeType (2.4f, PathStrokeType::mitered));
    }
    g.setColour (Colour (0xff1b1b1e)); g.fillRect (band);
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawHorizontalLine ((int) band.getY(), band.getX(), band.getRight());
    g.setColour (Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) band.getBottom(), band.getX(), band.getRight());
    g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 13.0f, Font::bold));
    g.setColour (Colours::black.withAlpha (0.8f)); g.drawText ("BLACK WAH", band.translated (0, 1.0f), Justification::centred);
    g.setColour (Colours::white.withAlpha (0.22f)); g.drawText ("BLACK WAH", band, Justification::centred);   // moulded in the rubber
    // rocking: the end that is pushed down falls into shadow
    const float p = knobs.empty() ? 0.5f : (float) (knobs[0].s->getValue() / 10.0);
    g.setGradientFill (ColourGradient (Colours::black.withAlpha (0.30f * p), pr.getX(), pr.getY(),
                                       Colours::black.withAlpha (0.30f * (1.0f - p)), pr.getX(), pr.getBottom(), false));
    g.fillPath (pad);
    g.restoreState();
    g.setColour (Colours::black.withAlpha (0.5f)); g.strokePath (pad, PathStrokeType (1.0f));

    drawLed (g, led, foot != nullptr && foot->isOn());
    g.setColour (Colour (0xff2a2b2e).withAlpha (0.8f)); g.setFont (uiFont (6.5f));
    g.drawText ("STUDIO DOREDDO", Rectangle<float> (f.getX(), f.getBottom() - botBar, f.getWidth(), botBar), Justification::centred);

    if (knobs.size() >= 2)
    {
        g.setColour (Colour (0xfff2f2ee).withAlpha (0.8f)); g.setFont (uiFont (7.5f));
        const auto kb = knobs[1].s->getBounds().toFloat();
        g.drawText ("AUTO", kb.withY (kb.getBottom() - 1.0f).withHeight (10.0f).expanded (8, 0), Justification::centred);
    }
}

// Swirl Vibe (Uni-Vibe style): a grey hammertone console with a black panel (script name,
// VOLUME, the CHORUS / VIBRATO rocker, INTENSITY, the red jewel lamp and the POWER toggle,
// which switches it on / off), and its separate foot control below (drag it for SPEED).
void SlotView::paintVibe (Graphics& g)
{
    const Colour ink (0xfff0ece2);
    auto box = shell.withHeight (shell.getHeight() * 0.60f);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (box.translated (3, 6), 8.0f);
    g.setGradientFill (ColourGradient (Colour (0xff5a6066), box.getX(), box.getY(), Colour (0xff33373b), box.getRight(), box.getBottom(), false));
    g.fillRoundedRectangle (box, 8.0f);
    g.saveState(); g.reduceClipRegion (box.toNearestInt());                          // hammertone
    Random rnd (5);
    for (int i = 0; i < 700; ++i)
    {
        const float x = box.getX() + rnd.nextFloat() * box.getWidth(), y = box.getY() + rnd.nextFloat() * box.getHeight();
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f));
        g.fillEllipse (x, y, 3.0f, 3.0f);
    }
    g.restoreState();
    const auto pn = panelArea;
    g.setColour (Colour (0xff0d0d0f)); g.fillRoundedRectangle (pn, 3.0f);
    g.setColour (Colours::white.withAlpha (0.15f)); g.drawRoundedRectangle (pn.reduced (0.5f), 3.0f, 1.0f);
    for (auto c : { pn.getTopLeft(), pn.getTopRight(), pn.getBottomLeft(), pn.getBottomRight() })   // screws
    {
        const Point<float> at (c.x + (c.x < pn.getCentreX() ? 6.0f : -6.0f), c.y + (c.y < pn.getCentreY() ? 6.0f : -6.0f));
        g.setColour (Colour (0xffb8bcc0)); g.fillEllipse (Rectangle<float> (5, 5).withCentre (at));
    }
    g.setColour (ink);
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 26.0f, Font::bold | Font::italic));
    g.drawText ("Swirl-Vibe", pn.withHeight (40.0f).translated (0, 6.0f).withTrimmedRight (30.0f), Justification::centred);
    // jewel lamp
    const bool on = foot != nullptr && foot->isOn();
    g.setColour (Colour (0xffa9adb2)); g.fillEllipse (led.expanded (4.0f));
    g.setGradientFill (ColourGradient (on ? Colour (0xffff6a3a) : Colour (0xff5a1a10), led.getX(), led.getY(), on ? Colour (0xffb01808) : Colour (0xff2a0a06), led.getRight(), led.getBottom(), false));
    g.fillEllipse (led);
    if (on) { g.setColour (Colour (0x55ff4a20)); g.fillEllipse (led.expanded (8.0f)); }
    g.setFont (uiFont (8.0f)); g.setColour (ink);
    for (size_t i = 1; i < knobs.size(); ++i)
    {
        const auto kb = knobs[i].s->getBounds().toFloat();
        g.drawText (knobs[i].label.toUpperCase(), kb.withY (kb.getBottom() + 1.0f).withHeight (10.0f).expanded (14, 0), Justification::centred);
        g.setFont (uiFont (6.5f, false));
        g.drawText ("MIN", Rectangle<float> (kb.getX() - 12.0f, kb.getBottom() - 9.0f, 20.0f, 8.0f), Justification::centred);
        g.drawText ("MAX", Rectangle<float> (kb.getRight() - 8.0f, kb.getBottom() - 9.0f, 20.0f, 8.0f), Justification::centred);
        g.setFont (uiFont (8.0f));
    }
    if (! rockers.empty())
    {
        const auto rb = rockers[0]->getBounds().toFloat();
        g.setFont (uiFont (7.0f));
        g.drawText ("CHORUS", Rectangle<float> (rb.getX() - 24.0f, rb.getBottom() + 3.0f, 44.0f, 9.0f), Justification::centred);
        g.drawText ("VIBRATO", Rectangle<float> (rb.getRight() - 20.0f, rb.getBottom() + 3.0f, 44.0f, 9.0f), Justification::centred);
    }
    // POWER toggle (the on / off switch)
    if (foot != nullptr)
    {
        const auto fb = foot->getBounds().toFloat();
        const auto nut = Rectangle<float> (12, 12).withCentre (fb.getCentre());
        g.setColour (Colour (0xffc9ccd0)); g.fillEllipse (nut);
        const Point<float> tip (fb.getCentreX(), fb.getCentreY() + (on ? -10.0f : 10.0f));
        g.setColour (Colour (0xffe6e8ea)); g.drawLine ({ fb.getCentre(), tip }, 3.5f);
        g.fillEllipse (Rectangle<float> (5, 5).withCentre (tip));
        g.setColour (ink); g.setFont (uiFont (7.0f));
        g.drawText ("ON", Rectangle<float> (fb.getX() - 16.0f, fb.getY(), 16.0f, 10.0f), Justification::centredRight);
        g.drawText ("POWER SW.", Rectangle<float> (fb.getX() - 52.0f, fb.getBottom() - 10.0f, 50.0f, 9.0f), Justification::centredRight);
    }
    // the foot control: a rocker on a black base, two black rubber strips on a steel plate
    const auto t = treadle;
    auto base = t.expanded (6.0f, 4.0f);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (base.translated (3, 6), 8.0f);
    g.setColour (Colour (0xff2b2d30)); g.fillRoundedRectangle (base, 8.0f);
    const float p = knobs.empty() ? 0.5f : (float) (knobs[0].s->getValue() / 10.0);
    g.setGradientFill (ColourGradient (Colour (0xffe8eaec).darker (0.25f * p), t.getX(), t.getY(), Colour (0xffb4b8bc).darker (0.25f * (1.0f - p)), t.getX(), t.getBottom(), false));
    g.fillRoundedRectangle (t, 5.0f);
    g.setColour (Colours::black.withAlpha (0.3f)); g.drawRoundedRectangle (t, 5.0f, 1.0f);
    const float sw = t.getWidth() * 0.26f;
    for (float cx : { t.getX() + t.getWidth() * 0.30f, t.getX() + t.getWidth() * 0.70f })
    {
        g.setColour (Colour (0xff121214));
        g.fillRoundedRectangle (Rectangle<float> (sw, t.getHeight() - 18.0f).withCentre ({ cx, t.getCentreY() }), sw * 0.5f);
    }
    g.setColour (ink.withAlpha (0.7f)); g.setFont (uiFont (7.5f));
    g.drawText ("SPEED", base.withY (base.getBottom() + 1.0f).withHeight (10.0f), Justification::centred);
}

// Chrome Filter (Mu-Tron III style): brushed aluminium, a blue and black panel with MODE /
// PEAK / GAIN and the RANGE, DRIVE and POWER rockers, the footswitch on the step below.
void SlotView::paintMutron (Graphics& g)
{
    const Colour white (0xfff4f4f0);
    g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (shell.translated (3, 6), 6.0f);
    g.setGradientFill (ColourGradient (Colour (0xffd2d5d9), shell.getX(), shell.getY(), Colour (0xff9da2a8), shell.getRight(), shell.getBottom(), false));
    g.fillRoundedRectangle (shell, 6.0f);
    g.saveState(); g.reduceClipRegion (shell.toNearestInt());
    for (float y = shell.getY(); y < shell.getBottom(); y += 1.0f)                       // brushing
    {
        g.setColour (((int) y % 3 == 0) ? Colours::white.withAlpha (0.05f) : Colours::black.withAlpha (0.03f));
        g.drawHorizontalLine ((int) y, shell.getX(), shell.getRight());
    }
    g.restoreState();
    // the bend between the top and the footswitch step
    const float stepY = panelArea.getBottom() + 12.0f;
    g.setColour (Colours::black.withAlpha (0.25f)); g.fillRect (shell.getX(), stepY, shell.getWidth(), 3.0f);
    g.setColour (Colours::white.withAlpha (0.35f)); g.fillRect (shell.getX(), stepY + 3.0f, shell.getWidth(), 1.5f);

    // panel: black, with the blue L (left column + top band)
    const auto pn = panelArea;
    g.setColour (Colour (0xff121214)); g.fillRoundedRectangle (pn, 10.0f);
    Path blue;
    const float colW = pn.getWidth() * 0.50f, bandH = pn.getHeight() * 0.36f;
    blue.addRoundedRectangle (pn.getX(), pn.getY(), colW, pn.getHeight(), 10.0f);
    blue.addRoundedRectangle (pn.getX(), pn.getY(), pn.getWidth(), bandH, 10.0f);
    blue.addRectangle (pn.getX() + colW - 12.0f, pn.getY() + bandH - 12.0f, 14.0f, 14.0f);
    g.setColour (Colour (0xff1f3d8c)); g.fillPath (blue);
    g.setColour (Colour (0xff121214)); g.fillRoundedRectangle (pn.getX() + colW, pn.getY() + bandH, pn.getWidth() - colW, pn.getHeight() - bandH, 10.0f);
    // knob names (white, bold) and the MODE positions
    g.setColour (white); g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 12.5f, Font::bold));
    for (auto& k : knobs)
    {
        const auto kb = k.s->getBounds().toFloat();
        g.drawText (k.label.toUpperCase(), Rectangle<float> (pn.getX() + 6.0f, kb.getBottom() - 2.0f, colW, 14.0f), Justification::centredLeft);
    }
    if (! knobs.empty())
    {
        const auto kb = knobs[0].s->getBounds().toFloat();
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 9.0f, Font::bold));
        g.drawText ("LP", Rectangle<float> (kb.getX() - 14.0f, kb.getY() - 2.0f, 16.0f, 10.0f), Justification::centred);
        g.drawText ("BP", Rectangle<float> (kb.getCentreX() - 8.0f, kb.getY() - 11.0f, 16.0f, 10.0f), Justification::centred);
        g.drawText ("HP", Rectangle<float> (kb.getRight() - 2.0f, kb.getY() - 2.0f, 16.0f, 10.0f), Justification::centred);
    }
    // name plate in the blue band
    auto mark = Rectangle<float> (pn.getX() + colW + 8.0f, pn.getY() + 10.0f, pn.getWidth() - colW - 18.0f, bandH - 22.0f);
    g.setColour (white); g.drawRoundedRectangle (mark, 4.0f, 1.5f);
    g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 15.0f, Font::bold));
    g.drawText ("SKUNK", mark.withTrimmedBottom (mark.getHeight() * 0.45f), Justification::centredBottom);
    g.setFont (uiFont (7.5f, false));
    g.drawText ("ENVELOPE FILTER", mark.withTrimmedTop (mark.getHeight() * 0.58f), Justification::centredTop);
    // rocker labels
    const char* names[3][3] { { "LOW", "HIGH", "RANGE" }, { "DOWN", "UP", "DRIVE" }, { "OFF", "ON", "POWER" } };
    for (size_t i = 0; i < rockers.size() && i < 3; ++i)
    {
        const auto rb = rockers[i]->getBounds().toFloat();
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 8.5f, Font::bold));
        g.drawText (names[i][0], Rectangle<float> (rb.getX() - 34.0f, rb.getY(), 32.0f, rb.getHeight()), Justification::centredRight);
        g.drawText (names[i][1], Rectangle<float> (rb.getRight() + 2.0f, rb.getY(), 32.0f, rb.getHeight()), Justification::centredLeft);
        g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 11.0f, Font::bold));
        g.drawText (names[i][2], rb.withY (rb.getBottom() + 1.0f).withHeight (13.0f).expanded (20, 0), Justification::centred);
    }
    // green "on" LED next to RANGE, like the original
    const bool on = foot != nullptr && foot->isOn();
    if (on) { g.setColour (Colour (0x5538ff6a)); g.fillEllipse (led.expanded (5.0f)); }
    g.setColour (on ? Colour (0xff3ee870) : Colour (0xff12401f)); g.fillEllipse (led);
    // engraved name on the step
    g.setFont (FontOptions (Font::getDefaultSansSerifFontName(), 17.0f, Font::bold).withHorizontalScale (1.2f));
    auto nm = Rectangle<float> (shell.getX(), stepY + 6.0f, shell.getWidth(), 20.0f);
    g.setColour (Colours::white.withAlpha (0.45f)); g.drawText ("CHROME FILTER", nm.translated (0, 1.0f), Justification::centred);
    g.setColour (Colours::black.withAlpha (0.22f)); g.drawText ("CHROME FILTER", nm, Justification::centred);
}


// Fuzz Face style: round grey hammertone shell on a black base ring; knobs as eyes,
// the name as the nose, the footswitch as the mouth.
void SlotView::paintFuzzFace (Graphics& g)
{
    const Colour ink (0xff111213), body (0xff7aa9ae);
    const auto c = shell.getCentre();
    const float R = shell.getWidth() * 0.5f;
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillEllipse (shell.translated (3, 7));
    g.setGradientFill (ColourGradient (body.brighter (0.2f), shell.getX(), shell.getY(), body.darker (0.35f), shell.getRight(), shell.getBottom(), false));
    g.fillEllipse (shell);
    g.saveState();                                                                               // hammertone
    Path clip; clip.addEllipse (shell); g.reduceClipRegion (clip);
    Random rnd (7);
    for (int i = 0; i < 520; ++i)
    {
        const float x = shell.getX() + rnd.nextFloat() * shell.getWidth(), y = shell.getY() + rnd.nextFloat() * shell.getHeight();
        const float d = 2.5f + rnd.nextFloat() * 6.0f;
        g.setColour ((rnd.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f + rnd.nextFloat() * 0.06f));
        g.fillEllipse (x, y, d, d * 0.8f);
    }
    // IN / OUT jack notches at the top
    g.setColour (Colours::black.withAlpha (0.35f));
    for (float sx : { -0.22f, 0.22f })
    {
        g.drawLine (c.x + R * sx, shell.getY(), c.x + R * sx * 0.7f, shell.getY() + R * 0.22f, 1.4f);
    }
    g.setColour (ink); g.setFont (uiFont (9.0f));
    g.drawText ("IN",  Rectangle<float> (c.x - R * 0.32f, shell.getY() + 6.0f, 22.0f, 12.0f), Justification::centred);
    g.drawText ("OUT", Rectangle<float> (c.x + R * 0.12f, shell.getY() + 6.0f, 26.0f, 12.0f), Justification::centred);

    // black ribbed rubber pad (the "mouth") with the stomp switch
    Path pad;
    const float py = c.y + R * 0.02f;
    pad.startNewSubPath (c.x - R * 0.16f, py);
    pad.lineTo (c.x + R * 0.16f, py);
    pad.quadraticTo (c.x + R * 0.36f, py + R * 0.30f, c.x + R * 0.62f, c.y + R * 0.80f);
    pad.lineTo (c.x - R * 0.62f, c.y + R * 0.80f);
    pad.quadraticTo (c.x - R * 0.36f, py + R * 0.30f, c.x - R * 0.16f, py);
    pad.closeSubPath();
    g.setColour (Colour (0xff141416)); g.fillPath (pad);
    {
        g.saveState(); g.reduceClipRegion (pad);
        for (float x = c.x - R * 0.7f; x < c.x + R * 0.7f; x += 3.0f)
        {
            g.setColour (Colours::white.withAlpha (0.07f)); g.drawVerticalLine ((int) x, py, c.y + R);
        }
        g.restoreState();
    }
    // silver nameplate strip along the bottom
    Path strip;
    strip.addCentredArc (c.x, c.y, R * 0.86f, R * 0.86f, 0.0f, MathConstants<float>::pi * 0.80f, MathConstants<float>::pi * 1.20f, true);
    g.setColour (Colour (0xffd9dcdf)); g.strokePath (strip, PathStrokeType (R * 0.07f, PathStrokeType::curved, PathStrokeType::butt));
    g.setColour (ink); g.setFont (uiFont (6.5f));
    g.drawText ("STUDIO DOREDDO", Rectangle<float> (c.x - 40.0f, c.y + R * 0.82f, 80.0f, 10.0f), Justification::centred);
    g.restoreState();

    drawLed (g, led, foot != nullptr && foot->isOn());
    // labels beside the knobs, toward the rim
    g.setColour (ink); g.setFont (uiFont (9.5f));
    if (knobs.size() >= 2)
    {
        const auto k0 = knobs[0].s->getBounds().toFloat(), k1 = knobs[1].s->getBounds().toFloat();
        g.drawText ("VOLUME", k0.withY (k0.getBottom() - 4.0f).withHeight (12.0f).expanded (14, 0).translated (-8.0f, 0), Justification::centred);
        g.drawText ("FUZZ", k1.withY (k1.getBottom() - 4.0f).withHeight (12.0f).expanded (14, 0).translated (8.0f, 0), Justification::centred);
    }
    // playful lettering between the eyes
    const String name ("ROUND FUZZ");
    g.setFont (FontOptions (Font::getDefaultSerifFontName(), 19.0f, Font::bold).withHorizontalScale (0.85f));
    float x = c.x - 53.0f;
    for (int i = 0; i < name.length(); ++i)
    {
        const String ch = name.substring (i, i + 1);
        const float w = ch == " " ? 6.0f : 11.0f;
        const float dy = (i % 2 == 0 ? -2.0f : 2.0f);
        g.drawText (ch, Rectangle<float> (x, c.y - R * 0.40f + dy, w + 2.0f, 22.0f), Justification::centred);
        x += w;
    }
}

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
    // the pedal name (click: change / remove) above the pedal
    auto top = full.removeFromTop (24).reduced (8, 0);
    removeBtn.setBounds (top.removeFromRight (28));
    top.removeFromRight (6);
    nameBtn.setBounds (top.withWidth (jmin (top.getWidth(), 190)));
    addBtn.setBounds (full.withSizeKeepingCentre (jmin (150, full.getWidth() - 20), 40));

    if (type <= 0) return;
    const bool round = stompui::looks[type - 1].round;
    auto b = full.toFloat().reduced (8.0f, 4.0f);
    if (round)
    {
        const float d = jmin (b.getWidth(), b.getHeight() * 0.86f);
        shell = Rectangle<float> (d, d).withCentre ({ b.getCentreX(), b.getY() + d * 0.5f + (b.getHeight() - d) * 0.3f });
    }
    else if (type == amp::PedalType::Boost) shell = b.withSizeKeepingCentre (b.getWidth() * 0.62f, b.getHeight());   // mini pedal
    else if (type == amp::PedalType::Wah) shell = b.withSizeKeepingCentre (jmin (b.getWidth() * 0.56f, b.getHeight() * 0.42f), b.getHeight());
    else shell = b;
    const auto s = shell;
    led = Rectangle<float> (12, 12).withCentre ({ s.getCentreX(), s.getY() + (round ? s.getHeight() * 0.09f : 18.0f) });
    if (type == amp::PedalType::Boost) // EP Booster: clear knob top right, LED beside it, script name, small switch
    {
        const float kd = 0.54f * s.getWidth() / 0.94f;   // big clear knob, about half the box width like the original
        const float ky = s.getY() + 16.0f + kd * 0.47f;
        if (! knobs.empty()) knobs[0].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ s.getCentreX(), ky }).toNearestInt());
        led = Rectangle<float> (6, 6).withCentre ({ s.getCentreX(), ky + kd * 0.47f + 10.0f });   // small LED right under the knob
        epNameY = led.getBottom() + 4.0f;
        if (mode) mode->setBounds (Rectangle<float> (s.getWidth() - 34.0f, 22).withCentre ({ s.getCentreX(), epNameY + 74.0f }).toNearestInt());
        if (foot) foot->setBounds (Rectangle<float> (46, 46).withCentre ({ s.getCentreX(), s.getBottom() - 36.0f }).toNearestInt());
        return;
    }
    if (type == amp::PedalType::Rat) // RAT: the boxed label strip on top, three knobs with scales, a big boxed logo
    {
        ratStrip = Rectangle<float> (s.getX() + 12.0f, s.getY() + 12.0f, s.getWidth() - 24.0f, 22.0f);
        const float kd = 54.0f, ky = ratStrip.getBottom() + 16.0f + kd * 0.5f;
        for (int i = 0; i < (int) knobs.size() && i < 3; ++i)
            knobs[(size_t) i].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ ratStrip.getX() + ratStrip.getWidth() * (0.5f + (float) i) / 3.0f, ky }).toNearestInt());
        ratLogo = Rectangle<float> (s.getWidth() * 0.72f, 48.0f).withCentre ({ s.getCentreX(), ky + kd * 0.5f + 56.0f });
        if (foot) foot->setBounds (Rectangle<float> (40, 40).withCentre ({ s.getCentreX(), s.getBottom() - 46.0f }).toNearestInt());
        led = {};   // the LED is in the logo (paintRat)
        return;
    }
    if (type == amp::PedalType::Fuzz) // Fuzz Face: knobs as eyes, small switch in the rubber pad
    {
        const auto c = s.getCentre();
        const float R = s.getWidth() * 0.5f, kd = 40.0f;
        if (knobs.size() >= 2)
        {
            knobs[0].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ c.x - R * 0.60f, c.y - R * 0.16f }).toNearestInt());
            knobs[1].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ c.x + R * 0.60f, c.y - R * 0.16f }).toNearestInt());
        }
        led = Rectangle<float> (7, 7).withCentre ({ c.x, c.y - R * 0.60f });
        if (foot) foot->setBounds (Rectangle<float> (32, 32).withCentre ({ c.x, c.y + R * 0.52f }).toNearestInt());
        return;
    }
    if (isMxr()) // MXR: big knobs, boxed logo, LED, switch, name at the bottom
    {
        const float rowY = s.getY() + 8.0f;
        // the knob row: one or two big ones (Phase 90, Dyna Comp), four across (M117 flanger), or the
        // delay's three with MOD as a small knob below (on the Carbon Copy it is a button)
        // One layout for every MXR box: the knobs sit on the same line (bottoms level, so the
        // labels line up), and the logo, LED and switch are always in the same place.
        const float zone = 86.0f;
        if (type == amp::PedalType::CarbonDelay && knobs.size() > 3)
        {   // the analog delay's triangle: MIX on top, REGEN and DELAY below it; MOD button top left
            const float kd = 56.0f, W = s.getWidth();
            knobs[1].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ s.getX() + W * 0.5f,  rowY + kd * 0.5f }).toNearestInt());
            knobs[0].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ s.getX() + W * 0.24f, rowY + zone - kd * 0.5f }).toNearestInt());
            knobs[2].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ s.getX() + W * 0.76f, rowY + zone - kd * 0.5f }).toNearestInt());
            const auto btn = Rectangle<float> (16, 16).withCentre ({ s.getX() + W * 0.13f, rowY + 6.0f });
            knobs[3].s->setBounds (btn.toNearestInt());                   // hidden: carries the parameter and the MOD label
            if (modBtn) modBtn->setBounds (btn.expanded (6.0f).toNearestInt());
            modLed = Rectangle<float> (6, 6).withCentre ({ btn.getCentreX() + 2.0f, btn.getBottom() + 22.0f });
        }
        else
        {
            const int row = (int) knobs.size();
            const float kd = row <= 2 ? zone : row == 3 ? 66.0f : 54.0f;
            for (int i = 0; i < row; ++i)
            {
                const float fx = row == 1 ? 0.5f : row == 2 ? (i == 0 ? 0.28f : 0.72f) : (0.5f + (float) i) / (float) row;
                knobs[(size_t) i].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ s.getX() + s.getWidth() * fx, rowY + zone - kd * 0.5f }).toNearestInt());
            }
        }
        mxrLogoY = rowY + zone + 30.0f;
        led = Rectangle<float> (8, 8).withCentre ({ s.getCentreX(), mxrLogoY + 32.0f });
        if (foot) foot->setBounds (Rectangle<float> (48, 48).withCentre ({ s.getCentreX(), mxrLogoY + 72.0f }).toNearestInt());
        return;
    }
    if (type == amp::PedalType::OD) // TS: OVERDRIVE / LEVEL at the corners, TONE a little lower between
    {
        led = Rectangle<float> (8, 8).withCentre ({ s.getCentreX(), s.getY() + 16.0f });
        const float big = 46.0f, rowY = s.getY() + 14.0f;
        if (knobs.size() >= 3)
        {
            knobs[0].s->setBounds (Rectangle<float> (big, big).withCentre ({ s.getX() + s.getWidth() * 0.22f, rowY + big * 0.5f }).toNearestInt());
            knobs[1].s->setBounds (Rectangle<float> (big, big).withCentre ({ s.getCentreX(), rowY + big * 0.5f + 34.0f }).toNearestInt());
            knobs[2].s->setBounds (Rectangle<float> (big, big).withCentre ({ s.getX() + s.getWidth() * 0.78f, rowY + big * 0.5f }).toNearestInt());
        }
        tsBoxY = rowY + big + 52.0f;
        if (foot)
        {
            const float top = tsBoxY + 50.0f;
            foot->setBounds (Rectangle<float> (s.getCentreX() - 30.0f, top, 60.0f, jmin (54.0f, s.getBottom() - top - 16.0f)).toNearestInt());
        }
        return;
    }
    if (type == amp::PedalType::Vibe) // Uni-Vibe: console on top, the speed foot control below
    {
        auto box = s.withHeight (s.getHeight() * 0.60f);
        panelArea = box.reduced (9.0f);
        const float rowY = panelArea.getY() + 82.0f;
        if (knobs.size() >= 3)
        {
            knobs[2].s->setBounds (Rectangle<float> (44, 44).withCentre ({ panelArea.getX() + panelArea.getWidth() * 0.20f, rowY }).toNearestInt());   // VOLUME
            knobs[1].s->setBounds (Rectangle<float> (44, 44).withCentre ({ panelArea.getX() + panelArea.getWidth() * 0.80f, rowY - 14.0f }).toNearestInt());   // INTENSITY
        }
        if (! rockers.empty()) rockers[0]->setBounds (Rectangle<float> (34, 20).withCentre ({ panelArea.getX() + panelArea.getWidth() * 0.48f, rowY - 30.0f }).toNearestInt());
        led = Rectangle<float> (14, 14).withCentre ({ panelArea.getRight() - 20.0f, panelArea.getY() + 24.0f });
        if (foot) foot->setBounds (Rectangle<float> (26, 30).withCentre ({ panelArea.getRight() - 30.0f, panelArea.getBottom() - 24.0f }).toNearestInt());
        treadle = Rectangle<float> (s.getCentreX() - s.getWidth() * 0.30f, box.getBottom() + 18.0f, s.getWidth() * 0.60f, s.getBottom() - box.getBottom() - 34.0f);
        if (! knobs.empty()) knobs[0].s->setBounds (treadle.toNearestInt());
        return;
    }
    if (type == amp::PedalType::EnvFilter) // Mu-Tron III: knob column on the left, rockers on the right, footswitch on the step
    {
        panelArea = Rectangle<float> (s.getX() + 12.0f, s.getY() + 12.0f, s.getWidth() - 24.0f, s.getHeight() * 0.64f);
        const float colX = panelArea.getX() + panelArea.getWidth() * 0.25f;
        const float ys[3] { 0.17f, 0.52f, 0.84f };
        for (int i = 0; i < (int) knobs.size() && i < 3; ++i)
            knobs[(size_t) i].s->setBounds (Rectangle<float> (46, 46).withCentre ({ colX, panelArea.getY() + panelArea.getHeight() * ys[i] - 6.0f }).toNearestInt());
        const float rx = panelArea.getX() + panelArea.getWidth() * 0.75f;
        const float rys[3] { 0.47f, 0.66f, 0.85f };
        for (int i = 0; i < (int) rockers.size() && i < 3; ++i)
            rockers[(size_t) i]->setBounds (Rectangle<float> (40, 18).withCentre ({ rx, panelArea.getY() + panelArea.getHeight() * rys[i] - 6.0f }).toNearestInt());
        led = Rectangle<float> (8, 8).withCentre ({ rx - 34.0f, panelArea.getY() + panelArea.getHeight() * 0.40f - 8.0f });
        if (foot) foot->setBounds (Rectangle<float> (36, 36).withCentre ({ s.getCentreX(), s.getBottom() - 30.0f }).toNearestInt());
        return;
    }
    if (type == amp::PedalType::Wah) // Cry Baby: steel rocker over the housing, toe = on/off, side knob
    {
        treadle = s.reduced (5.0f, 0).withTrimmedTop (4.0f).withTrimmedBottom (6.0f);
        const float toeZone = treadle.getHeight() * 0.16f;
        if (foot) foot->setBounds (treadle.withHeight (toeZone).toNearestInt());
        if (! knobs.empty()) knobs[0].s->setBounds (treadle.withTrimmedTop (toeZone).toNearestInt());
        if (knobs.size() >= 2) knobs[1].s->setBounds (Rectangle<float> (30, 30).withCentre ({ s.getRight() + 20.0f, s.getY() + s.getHeight() * 0.62f }).toNearestInt());
        led = Rectangle<float> (7, 7).withCentre ({ s.getCentreX(), treadle.getY() + 7.5f });
        return;
    }
    if (type == amp::PedalType::Geq) // GE-7: CHECK LED top left, seven sliders and LEVEL on top, BOSS treadle below
    {
        led = Rectangle<float> (7, 7).withCentre ({ s.getX() + 24.0f, s.getY() + 20.0f });
        geqArea = Rectangle<float> (s.getX() + 14.0f, s.getY() + 28.0f, s.getWidth() - 28.0f, 80.0f);
        const float sx = geqArea.getX() + 18.0f, gap = 6.0f;
        const float colW = (geqArea.getRight() - sx - gap) / 8.0f;
        for (int i = 0; i < (int) knobs.size() && i < 8; ++i)
            knobs[(size_t) i].s->setBounds (Rectangle<float> (sx + colW * (float) i + (i == 7 ? gap : 0.0f), geqArea.getY() + 12.0f,
                                                              colW, geqArea.getHeight() - 12.0f).toNearestInt());
        bossStepY = s.getY() + 116.0f;   // same body split (and treadle) as the other BOSS pedals
        if (knobs.size() >= 8)            // CHECK LED between the 6.4k and LEVEL sliders, at the top of the slots
            led = Rectangle<float> (6, 6).withCentre ({ ((float) knobs[6].s->getRight() + (float) knobs[7].s->getX()) * 0.5f, geqArea.getY() + 17.0f });
        if (foot) foot->setBounds (Rectangle<float> (s.getX() + 14.0f, bossStepY + 66.0f, s.getWidth() - 28.0f, s.getBottom() - bossStepY - 78.0f).toNearestInt());
        return;
    }
    if (isBoss()) // BOSS compact: two outer knobs, a smaller centre knob a little lower, treadle below
    {
        bossCentreKnob = type == amp::PedalType::Dist ? 0 : 1;   // DS-1: LEVEL in the middle; DM-2: ECHO; OC-2: DIRECT LEVEL
        if (knobs.size() != 3) bossCentreKnob = -1;              // CE-2 / NS-2: two knobs; BF-2: four in a row
        led = Rectangle<float> (7, 7).withCentre ({ s.getCentreX(), s.getY() + 20.0f });
        const float big = 50.0f, small = 38.0f, rowY = s.getY() + 14.0f;
        if (knobs.size() == 4)
        {
            const float kd = 40.0f;
            for (int i = 0; i < 4; ++i)
                knobs[(size_t) i].s->setBounds (Rectangle<float> (kd, kd).withCentre ({ s.getX() + s.getWidth() * (0.15f + 0.233f * (float) i), rowY + big * 0.5f + 16.0f }).toNearestInt());
            bossStepY = rowY + big + 52.0f;
            if (foot) foot->setBounds (Rectangle<float> (s.getX() + 14.0f, bossStepY + 66.0f, s.getWidth() - 28.0f, s.getBottom() - bossStepY - 78.0f).toNearestInt());
            return;
        }
        int outer = 0;
        for (int i = 0; i < (int) knobs.size(); ++i)
        {
            if (i == bossCentreKnob)
                knobs[(size_t) i].s->setBounds (Rectangle<float> (small, small).withCentre ({ s.getCentreX(), rowY + big * 0.5f + 30.0f }).toNearestInt());
            else
                knobs[(size_t) i].s->setBounds (Rectangle<float> (big, big).withCentre ({ s.getX() + s.getWidth() * (outer++ == 0 ? 0.23f : 0.77f), rowY + big * 0.5f + 6.0f }).toNearestInt());
        }
        bossStepY = rowY + big + 52.0f;
        if (foot) foot->setBounds (Rectangle<float> (s.getX() + 14.0f, bossStepY + 66.0f, s.getWidth() - 28.0f, s.getBottom() - bossStepY - 78.0f).toNearestInt());
        return;
    }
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
    if (n > 4 && ! round)   // SansAmp / B7K style: two rows of smaller knobs
    {
        const int top = (n + 1) / 2;
        const float kd2 = 40.0f, span2 = s.getWidth() - 20.0f;
        for (int i = 0; i < n; ++i)
        {
            const int row = i < top ? 0 : 1, inRow = row == 0 ? top : n - top, idx = row == 0 ? i : i - top;
            const float cx = s.getCentreX() - span2 * 0.5f + span2 * ((float) idx + 0.5f) / (float) inRow;
            knobs[(size_t) i].s->setBounds (Rectangle<float> (kd2, kd2).withCentre ({ cx, s.getY() + 26.0f + kd2 * 0.5f + (float) row * 62.0f }).toNearestInt());
        }
        if (foot) foot->setBounds (Rectangle<float> (50, 50).withCentre ({ s.getCentreX(), s.getBottom() - 32.0f }).toNearestInt());
        return;
    }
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
        strip.addChildComponent (*slots.back());
        strip.views.push_back (slots.back().get());
    }
    view.setViewedComponent (&strip, false);
    view.setScrollBarsShown (false, true);
    view.setScrollBarThickness (8);
    view.getHorizontalScrollBar().setColour (ScrollBar::thumbColourId, col::mute.withAlpha (0.55f));
    view.setSingleStepSizes (40, 40);
    addAndMakeVisible (view);
    addAndMakeVisible (addSlotsBtn);
    addChildComponent (removeSlotsBtn);
    addSlotsBtn.setTooltip (skunk::tr ("Add four more slots (scroll right to see them)"));
    removeSlotsBtn.setTooltip (skunk::tr ("Remove the last four slots (only when they are empty)"));
    addSlotsBtn.onClick = [this] { addSlots(); };
    removeSlotsBtn.onClick = [this] { removeSlots(); };
    const int saved = (int) proc.apvts.state.getProperty ("stompSlots", 4);
    shown = jlimit (4, amp::PedalBoard::kSlots, jmax (saved, neededSlots()) / 4 * 4);
    startTimerHz (5);
}

StompView::~StompView() { stopTimer(); }

int StompView::neededSlots() const
{
    int last = -1;
    for (int i = 0; i < amp::PedalBoard::kSlots; ++i)
        if (roundToInt (proc.apvts.getRawParameterValue ("slot" + String (i + 1) + ".type")->load()) > 0) last = i;
    return jmax (4, (last / 4 + 1) * 4);
}

void StompView::setShown (int n, bool save)
{
    n = jlimit (4, amp::PedalBoard::kSlots, n / 4 * 4);
    if (save) proc.apvts.state.setProperty ("stompSlots", n, nullptr);
    if (n == shown) return;
    shown = n;
    layoutStrip();
}

void StompView::addSlots()
{
    setShown (shown + 4, true);
    scrollToSlot (shown - 4);
}

void StompView::removeSlots()
{
    if (shown <= 4 || neededSlots() >= shown) return;
    setShown (shown - 4, true);
}

void StompView::scrollToSlot (int i)
{
    if (! isPositiveAndBelow (i, (int) slots.size())) return;
    view.setViewPosition (jmin (slots[(size_t) (i / 4 * 4)]->getX(), strip.getWidth() - view.getMaximumVisibleWidth()), 0);
}

// Pedals can be loaded into hidden slots (preset, session, automation): show them; and the
// "- 4 SLOTS" button only when the last group is empty.
void StompView::timerCallback()
{
    const int need = neededSlots();
    const int saved = (int) proc.apvts.state.getProperty ("stompSlots", 4);
    const int want = jlimit (4, amp::PedalBoard::kSlots, jmax (need, saved / 4 * 4));
    if (want != shown) setShown (want, false);
    removeSlotsBtn.setVisible (shown > 4 && need < shown);
    addSlotsBtn.setEnabled (shown < amp::PedalBoard::kSlots);
}

// Moving a pedal swaps everything in the two slots (type, footswitch, knobs).
void StompView::swapSlots (int a, int b)
{
    if (! isPositiveAndBelow (a, amp::PedalBoard::kSlots) || ! isPositiveAndBelow (b, amp::PedalBoard::kSlots)) return;
    const String pa = "slot" + String (a + 1), pb = "slot" + String (b + 1);
    StringArray suffixes { ".ratio", ".meter", ".on", ".type" };
    for (int k = SkunkProcessor::kPedalKnobs; k >= 1; --k) suffixes.insert (0, ".k" + String (k));
    for (auto& suffix : suffixes)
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
    g.setFont (uiFont (11.0f, false));
    g.drawText (skunk::tr ("Pedals run left to right into the amp. Drag a pedal to another slot to move it; click its name to change it; x removes it."),
                r.withTrimmedTop (r.getHeight() - 24.0f).withTrimmedRight (200.0f).withTrimmedLeft (60.0f), Justification::centred);
}

// cables between slots
void StompView::Strip::paint (Graphics& g)
{
    for (int i = 0; i + 1 < shown && i + 1 < (int) views.size(); ++i)
    {
        const float x = ((float) views[(size_t) i]->getRight() + (float) views[(size_t) i + 1]->getX()) * 0.5f;
        const float y = (float) views[(size_t) i]->getBounds().getCentreY();
        g.setColour (col::mute.withAlpha (0.6f));
        Path arrow; arrow.addTriangle (x - 4, y - 6, x - 4, y + 6, x + 5, y);
        g.fillPath (arrow);
    }
}

void StompView::resized()
{
    auto r = getLocalBounds();
    auto foot = r.withTrimmedTop (r.getHeight() - 24).reduced (16, 2);
    addSlotsBtn.setBounds (foot.removeFromRight (86));
    foot.removeFromRight (6);
    removeSlotsBtn.setBounds (foot.removeFromRight (86));
    view.setBounds (r.reduced (18, 28));
    layoutStrip();
}

void StompView::layoutStrip()
{
    const int gap = 14, vw = view.getWidth();
    const int w = (vw - gap * 3) / 4;
    const bool scroll = shown > 4;
    const int h = view.getHeight() - (scroll ? view.getScrollBarThickness() : 0);
    strip.shown = shown;
    strip.setSize (shown * w + (shown - 1) * gap, h);
    for (int i = 0; i < (int) slots.size(); ++i)
    {
        auto& sl = *slots[(size_t) i];
        sl.setVisible (i < shown);
        if (i < shown) sl.setBounds (i * (w + gap), 0, w, h);
    }
    strip.repaint();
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
    const float now[5] { proc.apvts.getRawParameterValue ("micA.distance")->load(),
                         proc.apvts.getRawParameterValue ("micB.distance")->load(),
                         proc.apvts.getRawParameterValue ("mic.blend")->load(),
                         proc.apvts.getRawParameterValue ("micA.on")->load(),
                         proc.apvts.getRawParameterValue ("micB.on")->load() };
    if (! std::equal (now, now + 5, seen))
    {
        std::copy (now, now + 5, seen);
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
        g.drawText (skunk::trf ("Moving mic %1 (click a mic to select it)", selected == 0 ? "A" : "B"),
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
        const bool on = proc.apvts.getRawParameterValue (m == 0 ? "micA.on" : "micB.on")->load() >= 0.5f;
        const Colour cc = on ? (m == 0 ? micui::colA : micui::colB).withMultipliedAlpha (0.35f + 0.65f * jlimit (0.0f, 1.0f, level * 1.5f))
                             : Colour (0xff6f6d69).withAlpha (0.45f);   // switched off: a grey outline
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
        g.drawFittedText (skunk::tr ("Mic placement works with\nthe built-in cabinets"), circle (R).toNearestInt(), Justification::centred, 2);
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

//==============================================================================
namespace cabart
{
enum class Cover  { Plain, Tweed, BlueCheck, Carpet };
enum class Grille { Cloth, Basket, Diamond, Sparkle, Wheat, Mesh, Cane };
struct Look
{
    float wIn, hIn;            // outside size in inches (proportions of the real cabinet)
    uint32_t cover, grille, piping, corner;
    Cover coverKind; Grille grilleKind;
    int cols, rows;            // speakers
    float speakerIn;           // speaker size
    float panelTop;            // combo: control panel band at the top, fraction of the height (0 = none)
    uint32_t panel;            // its colour
    bool slant, horn, pipingFrame;
};

static Look lookFor (int cab)
{
    using C = Cover; using G = Grille;
    switch (cab)
    {   //                       w     h     cover        grille       piping       corner
        case amp::Cab::Open1x12:          return { 24.5f, 17.5f, 0xff141415, 0xff9ea3a8, 0xffd8d8d8, 0,          C::Plain,  G::Sparkle, 1, 1, 12, 0.20f, 0xff1d1d1f, false, false, true };
        case amp::Cab::Open1x12Tweed:     return { 20.0f, 16.5f, 0xffc8a86c, 0xff7b3a26, 0,          0,          C::Tweed,  G::Wheat,   1, 1, 12, 0.00f, 0,          false, false, false };
        case amp::Cab::Combo1x12:         return { 22.0f, 16.0f, 0xff111112, 0xff1b1b1c, 0xffbfbfbf, 0xff121212, C::Plain,  G::Cloth,   1, 1, 12, 0.24f, 0xff0e0e0f, false, false, false };
        case amp::Cab::Open2x12:          return { 27.0f, 22.5f, 0xff151516, 0xff6e4d34, 0xffc8b48a, 0xff1a1a1a, C::Plain,  G::Diamond, 2, 1, 12, 0.18f, 0xff7a2a1c, false, false, true };
        case amp::Cab::Open2x12Clean:     return { 30.0f, 22.0f, 0xff141415, 0xff2a2b2d, 0xffb9bcc0, 0xffb9bcc0, C::Plain,  G::Mesh,    2, 1, 12, 0.18f, 0xff1c1c1d, false, false, true };
        case amp::Cab::Closed2x12:        return { 30.0f, 20.0f, 0xff131314, 0xff2a2a2a, 0xffe8e6e0, 0xff1a1a1a, C::Plain,  G::Basket,  2, 1, 12, 0.00f, 0,          false, false, true };
        case amp::Cab::Closed4x12:        return { 30.0f, 30.0f, 0xff131314, 0xff262626, 0xffe8e6e0, 0xff1a1a1a, C::Plain,  G::Basket,  2, 2, 12, 0.00f, 0,          false, false, true };
        case amp::Cab::Closed4x12Vintage: return { 30.0f, 30.0f, 0xff131314, 0xffb9ab8c, 0xffe8e6e0, 0xff1a1a1a, C::Plain,  G::Basket,  2, 2, 12, 0.00f, 0,          true,  false, true };
        case amp::Cab::Closed4x12T75:     return { 30.0f, 30.0f, 0xff131314, 0xff2c2c2d, 0xffe8e6e0, 0xff1a1a1a, C::Plain,  G::Cloth,   2, 2, 12, 0.00f, 0,          true,  false, true };
        case amp::Cab::Closed4x12Birch:   return { 30.0f, 30.0f, 0xffe8731e, 0xffcdbb94, 0,          0xff111111, C::Plain,  G::Basket,  2, 2, 12, 0.00f, 0,          false, false, false };
        case amp::Cab::Bass8x10:          return { 24.0f, 48.0f, 0xff121213, 0xff3a3b3d, 0xffd0d0d0, 0xff1a1a1a, C::Plain,  G::Cloth,   2, 4, 10, 0.00f, 0,          false, false, true };
        case amp::Cab::Bass4x12:          return { 30.0f, 31.0f, 0xff131314, 0xff2a2a2a, 0xffe8e6e0, 0xff1a1a1a, C::Plain,  G::Basket,  2, 2, 12, 0.00f, 0,          false, false, true };
        case amp::Cab::Bass4x10Horn:      return { 24.0f, 26.0f, 0xff1c1c1d, 0xff3c3e41, 0,          0xff2a2a2a, C::Carpet, G::Mesh,    2, 2, 10, 0.00f, 0,          false, true,  false };
        case amp::Cab::Bass1x15:          return { 22.0f, 26.0f, 0xff2c4f86, 0xff3a3b3d, 0xffd0d0d0, 0xffc9cbcf, C::BlueCheck, G::Cloth, 1, 1, 15, 0.00f, 0,          false, false, true };
        case amp::Cab::Bass1x18:          return { 24.0f, 30.0f, 0xff131314, 0xff2a2a2a, 0xffe8e6e0, 0xff1a1a1a, C::Plain,  G::Basket,  1, 1, 18, 0.00f, 0,          false, false, true };
        default:                          return { 30.0f, 30.0f, 0xff131314, 0xff262626, 0,          0,          C::Plain,  G::Cloth,   0, 0, 12, 0.00f, 0,          false, false, false };
    }
}

static void grillePattern (Graphics& g, Rectangle<float> r, Grille kind, Colour c)
{
    g.saveState();
    g.reduceClipRegion (r.toNearestInt());
    g.setGradientFill (ColourGradient (c.brighter (0.08f), r.getX(), r.getY(), c.darker (0.25f), r.getX(), r.getBottom(), false));
    g.fillRect (r);
    const float s = jmax (3.0f, r.getWidth() / 40.0f);
    switch (kind)
    {
        case Grille::Basket:   // woven: alternating short strokes
            for (float y = r.getY(); y < r.getBottom(); y += s)
                for (float x = r.getX(); x < r.getRight(); x += s)
                {
                    const bool h = ((int) ((x - r.getX()) / s) + (int) ((y - r.getY()) / s)) % 2 == 0;
                    g.setColour ((h ? c.brighter (0.35f) : c.darker (0.35f)).withAlpha (0.55f));
                    if (h) g.fillRect (x + 0.5f, y + s * 0.35f, s - 1.0f, s * 0.3f); else g.fillRect (x + s * 0.35f, y + 0.5f, s * 0.3f, s - 1.0f);
                }
            break;
        case Grille::Diamond:  // diamond weave
            g.setColour (c.brighter (0.45f).withAlpha (0.45f));
            for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += s * 1.6f)
            {
                g.drawLine (x, r.getY(), x + r.getHeight(), r.getBottom(), 1.0f);
                g.drawLine (x + r.getHeight(), r.getY(), x, r.getBottom(), 1.0f);
            }
            break;
        case Grille::Sparkle:  // silver sparkle: fine flecks
        {
            Random rnd (7);
            for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 6.0f); ++i)
            {
                g.setColour (Colours::white.withAlpha (rnd.nextFloat() * 0.35f));
                g.fillRect (r.getX() + rnd.nextFloat() * r.getWidth(), r.getY() + rnd.nextFloat() * r.getHeight(), 1.0f, 1.0f);
            }
            g.setColour (c.darker (0.4f).withAlpha (0.25f));
            for (float y = r.getY(); y < r.getBottom(); y += 2.0f) g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            break;
        }
        case Grille::Wheat:    // coarse weave, horizontal and vertical threads
        case Grille::Cloth:
        case Grille::Cane:
            g.setColour (c.brighter (0.3f).withAlpha (kind == Grille::Wheat ? 0.35f : 0.18f));
            for (float y = r.getY(); y < r.getBottom(); y += 2.0f) g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
            g.setColour (c.darker (0.4f).withAlpha (0.25f));
            for (float x = r.getX(); x < r.getRight(); x += 2.0f) g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
            break;
        case Grille::Mesh:     // perforated metal
            for (float y = r.getY() + s * 0.5f; y < r.getBottom(); y += s * 0.8f)
                for (float x = r.getX() + s * 0.5f; x < r.getRight(); x += s * 0.8f)
                {
                    g.setColour (Colours::black.withAlpha (0.55f));
                    g.fillEllipse (x - s * 0.22f, y - s * 0.22f, s * 0.44f, s * 0.44f);
                }
            break;
    }
    g.restoreState();
}

static void cover (Graphics& g, Rectangle<float> r, const Look& L)
{
    const Colour c (L.cover);
    g.setGradientFill (ColourGradient (c.brighter (0.15f), r.getX(), r.getY(), c.darker (0.3f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 5.0f);
    g.saveState();
    Path clip; clip.addRoundedRectangle (r, 5.0f); g.reduceClipRegion (clip);
    if (L.coverKind == Cover::Tweed)        // diagonal twill
    {
        for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 3.0f)
        {
            g.setColour ((((int) x) / 3 % 2 == 0 ? c.darker (0.35f) : c.brighter (0.2f)).withAlpha (0.35f));
            g.drawLine (x, r.getBottom(), x + r.getHeight(), r.getY(), 1.2f);
        }
    }
    else if (L.coverKind == Cover::BlueCheck)   // blue diamond check
    {
        g.setColour (Colours::white.withAlpha (0.12f));
        for (float x = r.getX() - r.getHeight(); x < r.getRight(); x += 6.0f)
        {
            g.drawLine (x, r.getY(), x + r.getHeight(), r.getBottom(), 1.0f);
            g.drawLine (x + r.getHeight(), r.getY(), x, r.getBottom(), 1.0f);
        }
    }
    else if (L.coverKind == Cover::Carpet)
    {
        Random rnd (3);
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 3.0f); ++i)
        {
            g.setColour (Colours::white.withAlpha (rnd.nextFloat() * 0.07f));
            g.fillRect (r.getX() + rnd.nextFloat() * r.getWidth(), r.getY() + rnd.nextFloat() * r.getHeight(), 1.0f, 1.0f);
        }
    }
    else    // levant grain
    {
        Random rnd (5);
        for (int i = 0; i < (int) (r.getWidth() * r.getHeight() / 9.0f); ++i)
        {
            g.setColour (Colours::white.withAlpha (rnd.nextFloat() * 0.05f));
            g.fillEllipse (r.getX() + rnd.nextFloat() * r.getWidth(), r.getY() + rnd.nextFloat() * r.getHeight(), 1.5f, 1.5f);
        }
    }
    g.restoreState();
}
} // namespace cabart

void CabArt::paint (Graphics& g)
{
    using namespace cabart;
    auto area = getLocalBounds().toFloat();
    if (showName)
    {
        auto nameArea = area.removeFromBottom (36.0f);
        const auto& names = amp::cabinetNames();
        g.setColour (col::mute); g.setFont (uiFont (12.0f));
        if (cab >= 0 && cab < (int) names.size())
            g.drawFittedText (String (names[(size_t) cab]), nameArea.toNearestInt(), Justification::centred, 2);
    }
    if (cab < 0 || cab >= amp::Cab::NumSpeakerCabs)
    {
        g.setColour (col::line); g.drawRoundedRectangle (area.reduced (10.0f, 30.0f), 8.0f, 1.0f);
        return;
    }
    const Look L = lookFor (cab);
    // fit the cabinet's real proportions into the area (a full stack of 8 speakers fills the height)
    const float maxH = area.getHeight() - 8.0f, maxW = area.getWidth() - 8.0f;
    // one scale for all of them (the widest are 30"), so their sizes compare; only the tall 8x10
    // is shrunk to fit
    float sc = jmin (maxW / 30.0f, maxH / 34.0f);
    if (L.hIn * sc > maxH) sc = maxH / L.hIn;
    auto body = Rectangle<float> (L.wIn * sc, L.hIn * sc).withCentre ({ area.getCentreX(), area.getBottom() - 4.0f - L.hIn * sc * 0.5f });
    const float u = body.getWidth() / L.wIn;   // pixels per inch

    // shadow, body
    g.setColour (Colours::black.withAlpha (0.45f)); g.fillRoundedRectangle (body.translated (2.0f, 4.0f), 6.0f);
    cover (g, body, L);
    if (L.slant)   // angled top: the slanted face catches less light
    {
        g.setColour (Colours::black.withAlpha (0.22f));
        g.fillRect (body.withHeight (body.getHeight() * 0.16f).reduced (u * 0.5f, 0.0f));
    }
    auto inner = body.reduced (u * 1.2f);
    if (L.panelTop > 0.0f)   // combo control panel
    {
        auto panel = inner.removeFromTop (body.getHeight() * L.panelTop).reduced (u * 0.3f, u * 0.4f);
        g.setColour (Colour (L.panel)); g.fillRoundedRectangle (panel, 2.0f);
        g.setColour (Colours::white.withAlpha (0.10f)); g.drawRoundedRectangle (panel, 2.0f, 0.8f);
        for (int k = 0; k < 6; ++k)
        {
            const float kx = panel.getX() + panel.getWidth() * (0.35f + 0.1f * (float) k);
            g.setColour (Colours::black.withAlpha (0.8f)); g.fillEllipse (kx - u * 0.5f, panel.getCentreY() - u * 0.5f, u, u);
            g.setColour (Colours::white.withAlpha (0.25f)); g.drawEllipse (kx - u * 0.5f, panel.getCentreY() - u * 0.5f, u, u, 0.6f);
        }
        inner.removeFromTop (u * 0.5f);
    }
    else if (L.coverKind == Cover::Tweed)
        inner = inner.withTrimmedTop (u * 1.2f).withTrimmedBottom (u * 1.2f);   // narrow tweed strips above and below
    auto grille = inner;
    grillePattern (g, grille, L.grilleKind, Colour (L.grille));
    if (L.piping != 0 && L.pipingFrame)
    {
        g.setColour (Colour (L.piping).withAlpha (0.85f));
        g.drawRoundedRectangle (grille, 2.0f, jmax (1.0f, u * 0.25f));
    }
    // logo plate (blank: no makers' names)
    {
        auto plate = Rectangle<float> (u * 6.0f, u * 1.4f).withCentre ({ grille.getCentreX(), grille.getY() + u * 2.0f });
        if (L.cols * L.rows >= 4) plate = plate.withCentre ({ grille.getCentreX(), grille.getY() + u * 1.6f });
        g.setColour (Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (plate.translated (0.5f, 1.0f), 2.0f);
        g.setColour (L.coverKind == Cover::Tweed ? Colour (0xff3a2414) : Colour (0xffd9d6cc).withAlpha (0.9f));
        g.fillRoundedRectangle (plate, 2.0f);
    }
    // speakers behind the grille, the miked one (top left) highlighted
    if (L.cols > 0)
    {
        auto sp = grille.reduced (u * 0.6f).withTrimmedTop (L.cols * L.rows >= 4 ? u * 2.2f : u * 1.6f);
        if (L.horn) sp = sp.withTrimmedTop (u * 3.0f);
        const float cw = sp.getWidth() / (float) L.cols, ch = sp.getHeight() / (float) L.rows;
        const float d = jmin (cw, ch, L.speakerIn * u) * 0.94f;
        for (int rIdx = 0; rIdx < L.rows; ++rIdx)
            for (int cIdx = 0; cIdx < L.cols; ++cIdx)
            {
                const auto c = Point<float> (sp.getX() + cw * ((float) cIdx + 0.5f), sp.getY() + ch * ((float) rIdx + 0.5f));
                const bool miked = rIdx == 0 && cIdx == 0;
                g.setColour (Colours::black.withAlpha (0.28f)); g.fillEllipse (Rectangle<float> (d, d).withCentre (c));
                g.setColour (Colours::black.withAlpha (0.35f)); g.fillEllipse (Rectangle<float> (d * 0.36f, d * 0.36f).withCentre (c));
                if (miked)
                {
                    g.setColour (micui::colA.withAlpha (0.9f)); g.drawEllipse (Rectangle<float> (d, d).withCentre (c), 2.0f);
                    g.setColour (micui::colA); g.fillEllipse (Rectangle<float> (5.0f, 5.0f).withCentre (c));
                }
            }
        if (L.horn)
        {
            auto h = Rectangle<float> (u * 6.0f, u * 2.0f).withCentre ({ grille.getCentreX(), grille.getY() + u * 3.6f });
            g.setColour (Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (h, 2.0f);
        }
    }
    // corners
    if (L.corner != 0)
    {
        const float cs = u * 2.0f;
        g.setColour (Colour (L.corner));
        for (auto p : { body.getTopLeft(), body.getTopRight().translated (-cs, 0), body.getBottomLeft().translated (0, -cs), body.getBottomRight().translated (-cs, -cs) })
            g.fillRoundedRectangle (Rectangle<float> (p.x, p.y, cs, cs), 2.0f);
    }
    g.setColour (Colours::black.withAlpha (0.6f)); g.drawRoundedRectangle (body, 5.0f, 1.0f);
}


//==============================================================================
// ROOM view
namespace roomui
{
    struct Look { Colour floor, board, wall, side; };
    // per room type, in amp::roomTypes() order: booth, bedroom, live room, garage, hall
    inline Look lookFor (int type)
    {
        switch (type)
        {
            case 0:  return { Colour (0xff3a3a40), Colour (0xff333339), Colour (0xff2b2b31), Colour (0xff25252a) };   // foam and carpet
            case 1:  return { Colour (0xff4a4f5a), Colour (0xff444954), Colour (0xff3d3a38), Colour (0xff353230) };   // carpet, painted walls
            case 3:  return { Colour (0xff5a5856), Colour (0xff504e4c), Colour (0xff47464a), Colour (0xff3e3d41) };   // concrete
            case 4:  return { Colour (0xff4a3423), Colour (0xff42301f), Colour (0xff302624), Colour (0xff2a2120) };   // dark wood
            default: return { Colour (0xff5c4230), Colour (0xff523a2a), Colour (0xff3a3632), Colour (0xff302d2a) };   // live room: wood
        }
    }
    const Colour micCol { 0xff96c8ff };
}

RoomView::RoomView (SkunkProcessor& p) : proc (p)
{
    art.setShowName (false);
    art.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (art);
}

Rectangle<float> RoomView::roomArea() const
{
    return getLocalBounds().toFloat().reduced (2.0f, 2.0f).withTrimmedBottom (22.0f);
}

Point<float> RoomView::floorPoint (float u, float v) const
{
    const auto a = roomArea();
    const float yb = a.getY() + a.getHeight() * 0.34f, yf = a.getBottom();
    const float bx0 = a.getX() + a.getWidth() * 0.26f, bx1 = a.getRight() - a.getWidth() * 0.26f;
    const float x0 = bx0 + (a.getX() - bx0) * v, x1 = bx1 + (a.getRight() - bx1) * v;
    return { x0 + (x1 - x0) * u, yb + (yf - yb) * v };
}

float RoomView::pixelsPerMetre (float v) const
{
    const auto& rooms = amp::roomTypes();
    const auto& room = rooms[(size_t) jlimit (0, (int) rooms.size() - 1, (int) proc.apvts.getRawParameterValue ("room.type")->load())];
    return (floorPoint (1.0f, v).x - floorPoint (0.0f, v).x) / room.w;
}

void RoomView::floorFrom (Point<float> p, float& u, float& v) const
{
    const auto a = roomArea();
    const float yb = a.getY() + a.getHeight() * 0.34f, yf = a.getBottom();
    v = (p.y - yb) / (yf - yb);
    const float x0 = floorPoint (0.0f, v).x, x1 = floorPoint (1.0f, v).x;
    u = (p.x - x0) / jmax (1.0f, x1 - x0);
}

void RoomView::itemUV (int item, float& u, float& v) const
{
    const auto& rooms = amp::roomTypes();
    const auto& room = rooms[(size_t) jlimit (0, (int) rooms.size() - 1, (int) proc.apvts.getRawParameterValue ("room.type")->load())];
    float n[4];
    static const char* ids[] { "room.cabx", "room.caby", "room.micx", "room.micy" };
    for (int i = 0; i < 4; ++i) n[i] = proc.apvts.getRawParameterValue (ids[i])->load();
    const auto pl = amp::placementFromNormalised (room, amp::cabRadiationFor (proc.getRoomCab()), n);
    u = (item == 0 ? pl.cabX : pl.micX) / room.w;
    v = (item == 0 ? pl.cabY : pl.micY) / room.d;
}

Rectangle<float> RoomView::cabBounds() const
{
    float u, v; itemUV (0, u, v);
    const auto foot = floorPoint (u, v);
    // drawn at about twice their real size against the room, so they can be seen and grabbed
    const float ppm = pixelsPerMetre (v) * kObjectScale;
    // CabArt draws every cab at one scale: 30" across its width minus 8 px, 34" up its height
    const float w = 0.762f * ppm + 8.0f, h = 0.8636f * ppm + 8.0f;
    // drawn larger than life, so keep it on the floor between the side walls
    const float x0 = floorPoint (0.0f, v).x, x1 = floorPoint (1.0f, v).x;
    const float cx = x1 - x0 > w ? jlimit (x0 + w * 0.5f, x1 - w * 0.5f, foot.x) : (x0 + x1) * 0.5f;
    return { cx - w * 0.5f, foot.y + 4.0f - h, w, h };
}

Point<float> RoomView::micsPoint() const
{
    float u, v; itemUV (1, u, v);
    // the pair 1.5 m up; heights are foreshortened (the room is seen from above)
    return floorPoint (u, v).translated (0.0f, -1.5f * pixelsPerMetre (v) * kObjectScale * 0.3f);
}

void RoomView::layoutArt()
{
    art.setCab (proc.getRoomCab());
    art.setBounds (cabBounds().toNearestInt());
}

int RoomView::hitTest (Point<float> p) const
{
    const auto m = micsPoint();
    float u, v; itemUV (1, u, v);
    const auto foot = floorPoint (u, v);
    const bool onStand = std::abs (p.x - m.x) < 8.0f && p.y > m.y - 10.0f && p.y < foot.y + 6.0f;
    if (p.getDistanceFrom (m) < 16.0f || onStand) return 1;
    auto c = cabBounds();
    c = c.withSizeKeepingCentre (jmax (28.0f, c.getWidth()), jmax (28.0f, c.getHeight()));
    return c.contains (p) ? 0 : -1;
}

void RoomView::drawMics (Graphics& g) const
{
    float u, v; itemUV (1, u, v);
    const auto foot = floorPoint (u, v);
    const auto m = micsPoint();
    const float ppm = pixelsPerMetre (v) * kObjectScale;
    const float half = jmax (6.0f, 0.085f * ppm);
    const bool hot = hover == 1 || dragging == 1;
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (26.0f, 6.0f).withCentre (foot));
    g.setColour (Colour (0xffb4b4b4));
    g.drawLine (foot.x, foot.y, m.x, m.y, 2.0f);
    g.drawLine (m.x - half, m.y, m.x + half, m.y, 2.0f);
    for (float dx : { -half, half })
    {
        auto cap = Rectangle<float> (9.0f, 12.0f).withCentre ({ m.x + dx, m.y - 4.0f });
        g.setColour (roomui::micCol.withAlpha (hot ? 1.0f : 0.85f)); g.fillRoundedRectangle (cap, 3.0f);
    }
    g.setColour (roomui::micCol); g.setFont (uiFont (11.0f));
    g.drawText ("ROOM MICS", Rectangle<float> (90.0f, 14.0f).withPosition (m.x + half + 8.0f, m.y - 12.0f), Justification::centredLeft);
}

void RoomView::paint (Graphics& g)
{
    const auto& rooms = amp::roomTypes();
    const int type = jlimit (0, (int) rooms.size() - 1, (int) proc.apvts.getRawParameterValue ("room.type")->load());
    const auto L = roomui::lookFor (type);
    const auto a = roomArea();
    const auto b0 = floorPoint (0.0f, 0.0f), b1 = floorPoint (1.0f, 0.0f), f0 = floorPoint (0.0f, 1.0f), f1 = floorPoint (1.0f, 1.0f);
    g.setColour (Colour (0xff121113)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    {
        Graphics::ScopedSaveState s (g);
        Path clip; clip.addRoundedRectangle (a, 8.0f); g.reduceClipRegion (clip);
        Path left, right, floor;
        left.startNewSubPath (a.getX(), a.getY()); left.lineTo (b0.x, a.getY()); left.lineTo (b0); left.lineTo (f0); left.closeSubPath();
        right.startNewSubPath (a.getRight(), a.getY()); right.lineTo (b1.x, a.getY()); right.lineTo (b1); right.lineTo (f1); right.closeSubPath();
        floor.startNewSubPath (b0); floor.lineTo (b1); floor.lineTo (f1); floor.lineTo (f0); floor.closeSubPath();
        g.setColour (L.side); g.fillPath (left); g.fillPath (right);
        g.setColour (L.wall); g.fillRect (Rectangle<float>::leftTopRightBottom (b0.x, a.getY(), b1.x, b0.y));
        g.setColour (L.floor); g.fillPath (floor);
        g.setColour (L.board);
        for (int k = 1; k < 12; ++k) { const float u = (float) k / 12.0f; g.drawLine (Line<float> (floorPoint (u, 0.0f), floorPoint (u, 1.0f)), 1.0f); }
        for (int k = 1; k < 5; ++k)  { const float v = (float) k / 5.0f;  g.drawLine (Line<float> (floorPoint (0.0f, v), floorPoint (1.0f, v)), 1.0f); }
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawLine (Line<float> (b0, b1), 1.0f); g.drawLine (Line<float> (b0, f0), 1.0f); g.drawLine (Line<float> (b1, f1), 1.0f);

        // the sound's paths from the cab to the mics: straight, and off the nearest side wall
        const bool on = proc.apvts.getRawParameterValue ("room.on")->load() >= 0.5f;
        const auto cb = cabBounds();
        const auto from = Point<float> (cb.getCentreX(), cb.getY() + cb.getHeight() * 0.45f);
        const auto to = micsPoint();
        g.setColour (roomui::micCol.withAlpha (on ? 0.55f : 0.2f));
        g.drawLine (Line<float> (from, to), 1.5f);
        float cu, cv; itemUV (0, cu, cv);
        const auto wallHit = floorPoint (cu < 0.5f ? 0.0f : 1.0f, jmin (1.0f, cv + 0.2f)).translated (0.0f, -cb.getHeight() * 0.5f);
        g.setColour (roomui::micCol.withAlpha (on ? 0.25f : 0.1f));
        g.drawLine (Line<float> (from, wallHit), 1.0f); g.drawLine (Line<float> (wallHit, to), 1.0f);

        // the cab's shadow on the floor
        float u, v; itemUV (0, u, v);
        const auto foot = floorPoint (u, v);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (Rectangle<float> (cb.getWidth() * 1.1f, jmax (6.0f, cb.getWidth() * 0.12f)).withCentre (foot));
        if (! (micsInFront())) drawMics (g);
    }
    g.setColour (col::mute); g.setFont (uiFont (11.0f, false));
    const bool lineOut = (int) proc.apvts.getRawParameterValue ("cab")->load() == amp::Cab::LineOut;
    const bool on = proc.apvts.getRawParameterValue ("room.on")->load() >= 0.5f;
    const String hint = lineOut ? skunk::tr ("Line Out has no cabinet, so the room isn't used.")
                      : on      ? skunk::tr ("Drag the cabinet or the room mics.")
                                : skunk::tr ("The room is off: turn on ROOM to hear it. You can place the cabinet now.");
    g.drawFittedText (hint, getLocalBounds().removeFromBottom (22), Justification::centred, 1);
}

void RoomView::paintOverChildren (Graphics& g)
{
    if (dragging == 0 || hover == 0)
    {
        g.setColour (Colour (0xffffd640).withAlpha (dragging == 0 ? 0.9f : 0.6f));
        g.drawRoundedRectangle (cabBounds().reduced (2.0f, 2.0f).withTrimmedBottom (2.0f), 4.0f, 1.5f);
    }
    if (micsInFront())
    {
        Graphics::ScopedSaveState s (g);
        Path clip; clip.addRoundedRectangle (roomArea(), 8.0f); g.reduceClipRegion (clip);
        drawMics (g);
    }
}

void RoomView::setNorm (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (jlimit (0.0f, 1.0f, v));   // 0..1 ranges: value = normalised
}

void RoomView::mouseMove (const MouseEvent& e)
{
    const int h = hitTest (e.position);
    if (h != hover) { hover = h; repaint(); }
    setMouseCursor (h >= 0 ? MouseCursor::DraggingHandCursor : MouseCursor::NormalCursor);
}

void RoomView::mouseExit (const MouseEvent&)
{
    if (hover != -1) { hover = -1; repaint(); }
}

void RoomView::mouseDown (const MouseEvent& e)
{
    dragging = hitTest (e.position);
    if (dragging < 0) return;
    float mu, mv, iu, iv;
    floorFrom (e.position, mu, mv);
    itemUV (dragging, iu, iv);
    grabDu = iu - mu; grabDv = iv - mv;
    for (auto* id : dragging == 0 ? std::initializer_list<const char*> { "room.cabx", "room.caby" } : std::initializer_list<const char*> { "room.micx", "room.micy" })
        if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
    repaint();
}

void RoomView::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const auto& rooms = amp::roomTypes();
    const auto& room = rooms[(size_t) jlimit (0, (int) rooms.size() - 1, (int) proc.apvts.getRawParameterValue ("room.type")->load())];
    const auto rad = amp::cabRadiationFor (proc.getRoomCab());
    float mu, mv; floorFrom (e.position, mu, mv);
    const float u = jlimit (0.0f, 1.0f, mu + grabDu), v = jlimit (0.0f, 1.0f, mv + grabDv);
    float n[4];
    static const char* ids[] { "room.cabx", "room.caby", "room.micx", "room.micy" };
    for (int i = 0; i < 4; ++i) n[i] = proc.apvts.getRawParameterValue (ids[i])->load();
    auto pl = amp::placementFromNormalised (room, rad, n);
    if (dragging == 0) { pl.cabX = u * room.w; pl.cabY = v * room.d; }
    else               { pl.micX = u * room.w; pl.micY = v * room.d; }
    amp::normalisedFromPlacement (room, rad, pl, n);
    if (dragging == 0) { setNorm ("room.cabx", n[0]); setNorm ("room.caby", n[1]); }
    else               { setNorm ("room.micx", n[2]); setNorm ("room.micy", n[3]); }
    refreshIfChanged();
}

void RoomView::mouseUp (const MouseEvent&)
{
    if (dragging < 0) return;
    for (auto* id : dragging == 0 ? std::initializer_list<const char*> { "room.cabx", "room.caby" } : std::initializer_list<const char*> { "room.micx", "room.micy" })
        if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
    dragging = -1;
    repaint();
}

void RoomView::refreshIfChanged()
{
    static const char* ids[] { "room.type", "room.cabx", "room.caby", "room.micx", "room.micy", "room.on", "cab" };
    float now[8];
    for (int i = 0; i < 7; ++i) now[i] = proc.apvts.getRawParameterValue (ids[i])->load();
    now[7] = proc.hasIR() ? 1.0f : 0.0f;
    bool changed = false;
    for (int i = 0; i < 8; ++i) if (now[i] != seen[i]) { seen[i] = now[i]; changed = true; }
    if (! changed) return;
    layoutArt();
    repaint();
}

//==============================================================================
CabView::CabView (SkunkProcessor& p) : proc (p), speaker (p), room (p)
{
    addAndMakeVisible (art);
    addAndMakeVisible (speaker);
    addChildComponent (room);
    // ROOM / SPEAKER: what the left side shows (the room, or the close-up for the mics)
    for (auto* t : { &roomTab, &speakerTab })
    {
        t->setClickingTogglesState (true);
        t->setRadioGroupId (0x5a0d);
        addAndMakeVisible (*t);
    }
    roomTab.onClick    = [this] { if (roomTab.getToggleState())    showRoom (true); };
    speakerTab.onClick = [this] { if (speakerTab.getToggleState()) showRoom (false); };
    {
        int id = 1;
        for (auto& r : amp::roomTypes())
        {
            const auto dims = String (r.w, 1).trimCharactersAtEnd (".0") + " x " + String (r.d, 1).trimCharactersAtEnd (".0") + " m";
            roomBox.addItem (String (r.name) + "  (" + dims + ")", id++);
        }
    }
    addChildComponent (roomBox);
    roomBoxAtt = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "room.type", roomBox);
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
    blendHint.setText (skunk::tr ("Turn right to mix in mic B"), dontSendNotification);
    blendHint.setFont (uiFont (12.0f, false)); blendHint.setColour (Label::textColourId, col::mute);
    blendHint.setJustificationType (Justification::centred);
    addAndMakeVisible (blendHint);

    // ROOM: the room mics on / off and their level
    roomLbl.setText ("ROOM", dontSendNotification);
    roomLbl.setFont (uiFont (15.0f)); roomLbl.setColour (Label::textColourId, roomui::micCol);
    addAndMakeVisible (roomLbl);
    roomOn.setClickingTogglesState (true);
    roomOn.setTooltip (skunk::tr ("Room mics on / off"));
    roomOn.setColour (TextButton::buttonOnColourId, roomui::micCol.withAlpha (0.9f));
    roomOn.setColour (TextButton::textColourOnId, Colours::black);
    addAndMakeVisible (roomOn);
    roomOnAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "room.on", roomOn);
    roomLevel.setSliderStyle (Slider::RotaryVerticalDrag);
    roomLevel.setTextBoxStyle (Slider::TextBoxBelow, true, 90, 20);
    roomLevel.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    roomLevel.setColour (Slider::textBoxTextColourId, col::ink);
    roomLevel.setRotaryParameters (MathConstants<float>::pi * 1.25f, MathConstants<float>::pi * 2.75f, true);
    addAndMakeVisible (roomLevel);
    roomLevelAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "room.level", roomLevel);
    roomLevel.setDoubleClickReturnValue (true, (double) amp::kRoomSuggestedDb);
    roomOnShown = proc.apvts.getRawParameterValue ("room.on")->load() >= 0.5f;
    roomLevel.setAlpha (roomOnShown ? 1.0f : 0.35f);
    showRoom (roomOnShown);   // a session with the room on opens on the room
    update();
}

void CabView::showRoom (bool r)
{
    showingRoom = r;
    room.setVisible (r);
    roomBox.setVisible (r);
    art.setVisible (! r);
    speaker.setVisible (! r);
    roomTab.setToggleState (r, dontSendNotification);
    speakerTab.setToggleState (! r, dontSendNotification);
    if (r) room.refreshIfChanged();
    resized();
    repaint();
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
    // stereo row: a small PAN knob (centre detent) and the polarity switch
    m.pan.setSliderStyle (Slider::LinearHorizontal);
    m.pan.getProperties().set ("style", "pan");
    m.pan.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);   // the value is shown in the label
    m.pan.setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    m.pan.setColour (Slider::textBoxTextColourId, col::ink);
    m.pan.setDoubleClickReturnValue (true, 0.0);
    addAndMakeVisible (m.pan);
    m.panLbl.setText ("Pan", dontSendNotification);
    m.onOff.setClickingTogglesState (true);
    m.onOff.setTooltip ("Mic on / off");
    m.onOff.setColour (TextButton::buttonOnColourId, micui::colA.withAlpha (0.9f));
    m.onOff.setColour (TextButton::textColourOnId, Colours::black);
    addAndMakeVisible (m.onOff);
    m.onOff.addMouseListener (this, false);
    m.panLbl.setFont (uiFont (13.0f)); m.panLbl.setColour (Label::textColourId, col::mute);
    m.panLbl.setJustificationType (Justification::centredLeft);
    addAndMakeVisible (m.panLbl);
    m.phase.setClickingTogglesState (true);
    m.phase.setTooltip ("Polarity invert");
    m.phase.setColour (TextButton::buttonOnColourId, micui::colA.withAlpha (0.9f));   // both lit amber
    m.phase.setColour (TextButton::textColourOnId, Colours::black);
    addAndMakeVisible (m.phase);
    for (Component* c : { (Component*) &m.pan, (Component*) &m.panLbl, (Component*) &m.phase }) c->addMouseListener (this, false);
    m.panAtt   = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, prefix + ".pan", m.pan);
    // the value sits on the side the mic is panned to: L.. left of the slider, R.. right of it
    for (auto* l : { &m.panL, &m.panR })
    {
        l->setFont (uiFont (13.0f)); l->setColour (Label::textColourId, col::ink);
        addAndMakeVisible (*l);
        l->addMouseListener (this, false);
    }
    m.panL.setJustificationType (Justification::centredRight);
    m.panR.setJustificationType (Justification::centredLeft);
    auto showPan = [&m]
    {
        const int v = roundToInt (m.pan.getValue());
        m.panL.setText (v < 0 ? "L" + String (-v) : String(), dontSendNotification);
        m.panR.setText (v > 0 ? "R" + String (v) : String(), dontSendNotification);
        m.pan.repaint();
    };
    m.pan.onValueChange = showPan;
    showPan();
    m.phaseAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, prefix + ".phase", m.phase);
    m.onAtt    = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, prefix + ".on", m.onOff);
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
        for (auto& m : mic) for (Component* c : { (Component*) m.type.get(), (Component*) &m.pos, (Component*) &m.dist,
                                                  (Component*) &m.pan, (Component*) &m.phase, (Component*) &m.onOff }) c->setEnabled (a);
        blend.setEnabled (a);
        repaint();
    }
    {   // both mics off: say what you hear
        const bool none = ! mic[0].onOff.getToggleState() && ! mic[1].onOff.getToggleState();
        const String hint = none ? skunk::tr ("Both mics off: the cabinet as it is") : skunk::tr ("Turn right to mix in mic B");
        if (blendHint.getText() != hint) blendHint.setText (hint, dontSendNotification);
        blend.setAlpha (none ? 0.3f : 1.0f);
    }
    // a mic switched off: its whole column greys out (only its ON switch stays bright)
    for (int i = 0; i < 2; ++i)
    {
        auto& m = mic[i];
        const bool on = m.onOff.getToggleState();
        if (on == micOnShown[i]) continue;
        micOnShown[i] = on;
        const float al = on ? 1.0f : 0.3f;
        for (Component* c : { (Component*) &m.title, (Component*) m.type.get(), (Component*) &m.pos, (Component*) &m.dist,
                              (Component*) &m.posLbl, (Component*) &m.distLbl, (Component*) &m.pan, (Component*) &m.panLbl,
                              (Component*) &m.panL, (Component*) &m.panR, (Component*) &m.phase })
            c->setAlpha (al);
        repaint (m.area);
    }
    speaker.setActive (a);
    speaker.refreshIfChanged();
    art.setCab (cab == amp::Cab::CustomIR && ! proc.hasIR() ? amp::Cab::Closed4x12 : cab);
    {   // ROOM: switching it on shows the room; off, its level knob greys out
        const bool rOn = proc.apvts.getRawParameterValue ("room.on")->load() >= 0.5f;
        if (rOn != roomOnShown)
        {
            roomOnShown = rOn;
            roomLevel.setAlpha (rOn ? 1.0f : 0.35f);
            if (rOn && ! showingRoom) showRoom (true);
        }
    }
    if (showingRoom) room.refreshIfChanged();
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
        const bool on = mic[i].onOff.getToggleState();
        g.setColour (on ? Colour (0xff151417) : Colour (0xff121113)); g.fillRoundedRectangle (m.area.toFloat(), 10.0f);
        g.setColour (sel && on ? (i == 0 ? micui::colA : micui::colB).withAlpha (0.7f) : col::line);
        g.drawRoundedRectangle (m.area.toFloat().reduced (0.5f), 10.0f, sel ? 1.5f : 1.0f);
    }
    for (auto r : { blendArea, roomArea })
    {
        g.setColour (Colour (0xff151417)); g.fillRoundedRectangle (r.toFloat(), 10.0f);
        g.setColour (col::line); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.0f, 1.0f);
    }
    if (! active)
    {
        g.setColour (col::mute); g.setFont (uiFont (13.0f, false));
        g.drawText (skunk::tr ("Choose a built-in cabinet (not Custom IR / Line Out) to use the mics."),
                    getLocalBounds().removeFromBottom (26).withTrimmedLeft (getWidth() * 2 / 5), Justification::centred);
    }
}

void CabView::resized()
{
    auto b = getLocalBounds().reduced (16);
    auto left = b.removeFromLeft (jmin (460, b.getHeight() + 130));
    {   // ROOM / SPEAKER switch, and the room menu while the room shows
        auto row = left.removeFromTop (26);
        roomTab.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (4);
        speakerTab.setBounds (row.removeFromLeft (84));
        row.removeFromLeft (10);
        roomBox.setBounds (row);
        left.removeFromTop (8);
    }
    room.setBounds (left);
    art.setBounds (left.removeFromLeft (left.getWidth() * 37 / 100).withTrimmedTop (left.getHeight() / 8));
    speaker.setBounds (left);
    b.removeFromLeft (20);
    const int colW = (b.getWidth() - 2 * 14) * 2 / 5;
    for (int i = 0; i < 2; ++i)
    {
        auto& m = mic[i];
        m.area = b.removeFromLeft (colW);
        b.removeFromLeft (14);
        auto a = m.area.reduced (14, 12);
        {   // title row: the mic name, and the polarity switch at the right
            auto t = a.removeFromTop (28);
            m.phase.setBounds (t.removeFromRight (40).withSizeKeepingCentre (38, 28));
            t.removeFromRight (6);
            m.onOff.setBounds (t.removeFromRight (46).withSizeKeepingCentre (44, 28));
            m.title.setBounds (t);
        }
        a.removeFromTop (4);
        m.type->setBounds (a.removeFromTop (34));
        a.removeFromTop (10);
        // bottom row: Pan (small knob with its value) and the polarity switch
        auto row = a.removeFromBottom (40);
        m.panLbl.setBounds (row.removeFromLeft (32));
        m.panL.setBounds (row.removeFromLeft (36));
        m.panR.setBounds (row.removeFromRight (36));
        m.pan.setBounds (row);
        a.removeFromBottom (6);
        auto knobs = a.withHeight (jmin (a.getHeight(), 150)).withY (a.getY() + jmax (0, (a.getHeight() - 150) / 2));
        auto left = knobs.removeFromLeft (knobs.getWidth() / 2);
        m.posLbl.setBounds (left.removeFromTop (20));
        m.pos.setBounds (left.reduced (6, 0));
        m.distLbl.setBounds (knobs.removeFromTop (20));
        m.dist.setBounds (knobs.reduced (6, 0));
    }
    // BLEND on top, ROOM under it
    roomArea = b.removeFromBottom (b.getHeight() * 44 / 100);
    b.removeFromBottom (10);
    blendArea = b;
    auto a = b.reduced (10, 10);
    blendLbl.setBounds (a.removeFromTop (22));
    blendHint.setBounds (a.removeFromBottom (30));
    blend.setBounds (a.withSizeKeepingCentre (jmin (a.getWidth(), 110), jmin (a.getHeight(), 110)));
    auto rr = roomArea.reduced (10, 8);
    {
        auto t = rr.removeFromTop (26);
        roomOn.setBounds (t.removeFromRight (44).withSizeKeepingCentre (44, 24));
        roomLbl.setBounds (t);
    }
    rr.removeFromTop (2);
    roomLevel.setBounds (rr.withSizeKeepingCentre (jmin (rr.getWidth(), 100), rr.getHeight()));
}

//==============================================================================
SkunkEditor::SkunkEditor (SkunkProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    logo = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);

    {   // guitar amps, bass amps, captures. Menu order follows the family, but each item's ID stays
        // "amp index + 1", so the "amp" parameter, sessions, presets and automation keep their numbers.
        static const char* const headings[] = { "GUITAR AMPS", "BASS AMPS", "CAPTURES" };
        const auto& infos = proc.getAmpInfo();
        for (int fam = 0; fam < 3; ++fam)
        {
            bool headed = false;
            std::vector<size_t> order;
            for (size_t i = 0; i < infos.size(); ++i) order.push_back (i);
            std::stable_sort (order.begin(), order.end(), [&] (size_t a, size_t b) { return infos[a].year < infos[b].year; });
            for (size_t i : order)
            {
                if (jlimit (0, 2, infos[i].family) != fam) continue;
                if (! headed) { ampBox.addSectionHeading (skunk::tr (headings[fam])); headed = true; }
                ampBox.addItem (infos[i].name, (int) i + 1);
            }
        }
    }
    addAndMakeVisible (ampBox);
    if (auto* ampParam = proc.apvts.getParameter ("amp"))
    {
        ampParamAtt = std::make_unique<ParameterAttachment> (*ampParam,
            [this] (float v) { ampBox.setSelectedId (roundToInt (v) + 1, dontSendNotification); });
        ampBox.onChange = [this]
        {
            if (const int id = ampBox.getSelectedId(); id > 0 && ampParamAtt != nullptr)
                ampParamAtt->setValueAsCompleteGesture ((float) (id - 1));
        };
        ampParamAtt->sendInitialUpdate();
    }

    presetBox.setTextWhenNothingSelected (skunk::tr ("No preset"));
    presetBox.setTextWhenNoChoicesAvailable (skunk::tr ("No saved presets"));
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
    autoBtn.setClickingTogglesState (false);
    autoBtn.onClick = [this] { autoGainClicked(); };
    addAndMakeVisible (autoBtn);
    updateAutoGainButton();
    gateAtt = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "gate", gateKnob);
    outAtt  = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, "output", outKnob);
    addAndMakeVisible (limBtn);
    limAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "limiter", limBtn);
    addAndMakeVisible (dualBtn);
    dualAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "dualmono", dualBtn);

    irBtn.onClick = [this]
    {
        chooser = std::make_unique<FileChooser> (skunk::tr ("Load a cabinet impulse response"), File(), "*.wav;*.aif;*.aiff;*.flac");
        chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                              [this] (const FileChooser& fc)
                              {
                                  if (fc.getResult().existsAsFile() && proc.loadImpulseResponse (fc.getResult()))
                                      repaint (toWindow (irNameArea));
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
    if (auto* m = proc.getMidiControl())  // standalone: MIDI footswitch settings
    {
        midiBtn.setTooltip (skunk::tr ("MIDI footswitch: presets, pedals on/off, tuner"));
        midiBtn.onClick = [this] { showMidiSettings(); };
        addAndMakeVisible (midiBtn);
        seenTunerPresses = m->tunerPresses.load();
    }
    settingsBtn.setTooltip (skunk::tr ("Settings"));
    settingsBtn.onClick = [this] { showSettingsMenu(); };
    addAndMakeVisible (settingsBtn);
    tuner = std::make_unique<TunerView> (proc);
    addChildComponent (*tuner);
    cabView = std::make_unique<CabView> (proc);
    addChildComponent (*cabView);
    stompView = std::make_unique<StompView> (proc);
    addChildComponent (*stompView);
    // update check: a strip over the bottom of the page when a newer release is out
    addChildComponent (updateBanner);
    updates = std::make_unique<skunk::UpdateCheck> (SkunkProcessor::getDataFolder().getChildFile ("Update.xml"));
    updateBanner.onSkip = [this] { if (updates != nullptr) updates->skip (updateTag); };
    updates->start (JucePlugin_VersionString, [safe = SafePointer<SkunkEditor> (this)] (String tag)
    {
        if (safe != nullptr) { safe->updateTag = tag; safe->updateBanner.show (tag); }
    });

    // Resizable: drag the bottom-right corner; the whole UI scales, keeping its proportions.
    // The last size is remembered (for all instances), and a window too big for the screen
    // starts smaller so it fits.
    float scale = loadSavedScale();
    if (auto* d = Desktop::getInstance().getDisplays().getPrimaryDisplay())
    {
        const auto area = d->userArea;
        scale = jmin (scale, (float) (area.getWidth() - 20) / (float) kBaseW, (float) (area.getHeight() - 60) / (float) kBaseH);
    }
    scale = jlimit (0.6f, 2.0f, scale);
    setResizable (true, true);
    setResizeLimits (roundToInt (kBaseW * 0.6f), roundToInt (kBaseH * 0.6f), kBaseW * 2, kBaseH * 2);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) kBaseW / (double) kBaseH);
    setSize (roundToInt (kBaseW * scale), roundToInt (kBaseH * scale));
    rebuildAmp();
    startTimerHz (30);
}

SkunkEditor::~SkunkEditor()
{
    stopTimer();
    saveScale (uiScale());
    proc.tunerMute.store (false);
    panel.reset();
    setLookAndFeel (nullptr);
}

void SkunkEditor::rebuildAmp()
{
    shownAmp = jlimit (0, (int) proc.getAmpInfo().size() - 1, (int) proc.apvts.getRawParameterValue ("amp")->load());
    panel = std::make_unique<AmpPanel> (proc, shownAmp);
    addAndMakeVisible (*panel);
    if (panel->isNamPanel())
        panel->onLoadNam = [this]
        {
            chooser = std::make_unique<FileChooser> (skunk::tr ("Load a NAM capture"), File(), "*.nam");
            chooser->launchAsync (FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles,
                                  [this] (const FileChooser& fc)
                                  {
                                      if (! fc.getResult().existsAsFile()) return;
                                      const auto err = proc.loadNamModel (fc.getResult());
                                      if (err.isNotEmpty())
                                          AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::WarningIcon)
                                                                      .withTitle ("NAM Capture").withMessage (err).withButton (skunk::tr ("OK"), 0), nullptr);
                                      if (panel) panel->setNamText (proc.getNamName());
                                  });
        };

    resized();
    if (page != pageAmp)
    {
        panel->setVisible (false);
        if (page == pageTuner && tuner) tuner->toFront (false);
        if (page == pageCab && cabView) cabView->toFront (false);
        if (page == pageStomp && stompView) stompView->toFront (false);
    }
    if (resizableCorner != nullptr) resizableCorner->toFront (false);
    if (updateBanner.isVisible()) updateBanner.toFront (false);   // stays above the page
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
    auto* w = new AlertWindow (skunk::tr ("Save preset"), skunk::tr ("Name for this setting:"), MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.getCurrentPresetName().isNotEmpty() ? proc.getCurrentPresetName() : String ("My Sound"));
    w->addButton (skunk::tr ("Save"), 1, KeyPress (KeyPress::returnKey));
    w->addButton (skunk::tr ("Cancel"), 0, KeyPress (KeyPress::escapeKey));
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
                                .withTitle (skunk::tr ("Delete preset"))
                                .withMessage (skunk::trf ("Delete \"%1\"?", name))
                                .withButton (skunk::tr ("Delete"), 1)
                                .withButton (skunk::tr ("Cancel"), 0)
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
                          (Component*) &cabBox, (Component*) &irBtn, (Component*) &limBtn, (Component*) &dualBtn })
        c->setVisible (v);
}

void SkunkEditor::selectPage (int p)
{
    TextButton* tabs[] { &stompTab, &ampTab, &cabTab, &tunerTab };
    if (isPositiveAndBelow (p, 4)) tabs[p]->setToggleState (true, dontSendNotification);
    showPage (p);
}

void SkunkEditor::showMidiSettings()
{
    auto* m = proc.getMidiControl();
    if (m == nullptr) return;
    DialogWindow::LaunchOptions o;
    o.content.setOwned (new MidiSettingsView (*m));
    o.dialogTitle = skunk::tr ("MIDI footswitch");
    o.dialogBackgroundColour = col::panel;
    o.escapeKeyTriggersCloseButton = true;
    o.useNativeTitleBar = true;
    o.resizable = false;
    o.componentToCentreAround = this;
    o.launchAsync();
}

MidiSettingsView::MidiSettingsView (MidiControl& m) : midi (m)
{
    for (int a = 0; a < MidiControl::NumActions; ++a)
    {
        auto r = std::make_unique<Row>();
        r->name.setText (MidiControl::actionName (a), dontSendNotification);
        r->name.setFont (uiFont (14.0f, false));
        r->assigned.setFont (uiFont (14.0f));
        r->assigned.setJustificationType (Justification::centred);
        r->learn.setClickingTogglesState (false);
        r->learn.onClick = [this, a] { if (midi.learningAction() == a) midi.stopLearning(); else midi.startLearning (a); refresh(); };
        r->clear.onClick = [this, a] { midi.setCC (a, -1); refresh(); };
        for (Component* c : { (Component*) &r->name, (Component*) &r->assigned, (Component*) &r->learn, (Component*) &r->clear })
            addAndMakeVisible (*c);
        rows.push_back (std::move (r));
    }
    toggleMode.setToggleState (midi.isToggleMode(), dontSendNotification);
    toggleMode.onClick = [this] { midi.setToggleMode (toggleMode.getToggleState()); };
    addAndMakeVisible (toggleMode);
    info.setText (skunk::tr ("Program Change 1, 2, 3... loads your presets in name order "
                             "(name them \"01 Clean\", \"02 Crunch\"... to choose the order). "
                             "Click Learn, then press the footswitch (or move the expression pedal)."), dontSendNotification);
    info.setFont (uiFont (13.0f, false));
    info.setColour (Label::textColourId, col::mute);
    info.setJustificationType (Justification::topLeft);
    for (auto* l : { &info, &devices, &last }) addAndMakeVisible (*l);
    devices.setFont (uiFont (13.0f, false));
    last.setFont (uiFont (13.0f, false));
    devices.setColour (Label::textColourId, col::mute);
    last.setColour (Label::textColourId, col::mute);
    setSize (520, 60 + MidiControl::NumActions * 34 + 150);
    refresh();
    startTimerHz (10);
}

void MidiSettingsView::refresh()
{
    for (int a = 0; a < (int) rows.size(); ++a)
    {
        auto& r = *rows[(size_t) a];
        const bool learning = midi.learningAction() == a;
        const int c = midi.getCC (a);
        r.assigned.setText (learning ? skunk::tr ("press a switch...") : (c >= 0 ? "CC " + String (c) : String ("-")), dontSendNotification);
        r.assigned.setColour (Label::textColourId, learning ? col::lamp : col::ink);
        r.learn.setButtonText (skunk::tr (learning ? "Cancel" : "Learn"));
    }
    const auto devs = midi.connectedDevices();
    devices.setText (skunk::trf ("MIDI inputs: %1", devs.isEmpty() ? skunk::tr ("none found (plug in your controller)") : devs.joinIntoString (", ")), dontSendNotification);
    last.setText (skunk::trf ("Last message: %1", midi.lastMessage().isEmpty() ? String ("-") : midi.lastMessage()), dontSendNotification);
}

void MidiSettingsView::timerCallback() { refresh(); }

void MidiSettingsView::paint (Graphics& g)
{
    g.fillAll (col::panel);
    g.setColour (col::ink); g.setFont (uiFont (15.0f));
    g.drawText (skunk::tr ("Footswitch actions (MIDI CC)"), 20, 14, 400, 22, Justification::centredLeft);
}

void MidiSettingsView::resized()
{
    int y = 44;
    for (auto& r : rows)
    {
        r->name.setBounds (20, y, 180, 28);
        r->assigned.setBounds (204, y, 130, 28);
        r->learn.setBounds (340, y + 2, 80, 24);
        r->clear.setBounds (426, y + 2, 70, 24);
        y += 34;
    }
    y += 6;
    toggleMode.setBounds (16, y, 480, 26); y += 32;
    info.setBounds (20, y, 480, 52); y += 54;
    devices.setBounds (20, y, 480, 20); y += 22;
    last.setBounds (20, y, 480, 20);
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
    if (resizableCorner != nullptr) resizableCorner->toFront (false);   // keep the resize handle on top
    if (updateBanner.isVisible()) updateBanner.toFront (false);   // stays above the page
}

void SkunkEditor::timerCallback()
{
    if (auto* m = proc.getMidiControl()) // tuner footswitch: show the tuner, press again to go back
    {
        const int presses = m->tunerPresses.load();
        if (presses != seenTunerPresses)
        {
            const bool odd = ((presses - seenTunerPresses) & 1) != 0;
            seenTunerPresses = presses;
            if (odd)
            {
                if (page == pageTuner) selectPage (pageBeforeTuner);
                else { pageBeforeTuner = page; selectPage (pageTuner); }
            }
        }
    }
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
        // Block 120 is a very high-gain amp (as noisy as the real one), so picking it switches the
        // noise gate on at -65 dB when it is OFF. A gate the user has set is left alone.
        if (userChange && proc.getAmpInfo()[(size_t) shownAmp].id == "block120")
            if (auto* gateP = proc.apvts.getParameter ("gate"))
                if (proc.apvts.getRawParameterValue ("gate")->load() <= -89.5f)
                {
                    gateP->beginChangeGesture();
                    gateP->setValueNotifyingHost (gateP->convertTo0to1 (-65.0f));
                    gateP->endChangeGesture();
                }
    }
    if (panel && panel->isNamPanel()) panel->setNamText (proc.getNamName());   // e.g. a preset loaded another capture
    seenStateLoads = proc.stateLoads.load();
    if (panel && panel->isNamPanel()) panel->setNamPaused (proc.isNamPaused());
    mIn  = proc.meterIn.load();
    cpu  = proc.cpuLoad.load();
    mOut = proc.meterOut.load();
    const auto now = Time::getMillisecondCounter();
    if (proc.clipIn.exchange (false))  clipInUntil  = now + 2000;  // hold for 2 s after the last clip
    if (proc.clipOut.exchange (false)) clipOutUntil = now + 2000;
    if (! presetBox.isPopupActive()
        && (presetBox.getText() != proc.getCurrentPresetName()
            || deleteBtn.isEnabled() != proc.getPresetNames().contains (proc.getCurrentPresetName())))
        refreshPresetList(); // e.g. host restored a session
    repaint (toWindow (meterArea.withTop (meterArea.getY() - 16)));   // the meters and the CPU line above them
    if (tuner->isVisible() && (++tick % 2) == 0) tuner->update();
    if (cabView->isVisible()) cabView->update();
    repaint (toWindow (irNameArea));
    const float gs = proc.gateState.load();
    // fast attack, slower release so short closes stay visible
    gateShown = gs < 0.0f ? -1.0f : (gateShown < 0.0f ? gs : (gs < gateShown ? gs : gateShown + 0.25f * (gs - gateShown)));
    repaint (toWindow (gateLed.expanded (8)));
    updateAutoGainButton();
    {
        const bool stereoIn = proc.getTotalNumInputChannels() >= 2;
        if (dualBtn.isEnabled() != stereoIn || dualBtn.getTooltip().isEmpty())
        {
            dualBtn.setEnabled (stereoIn);
            dualBtn.setAlpha (stereoIn ? 1.0f : 0.45f);
            dualBtn.setTooltip (stereoIn ? skunk::tr ("Dual Mono: left and right each go through their own pedals, amp and cabinet with the same settings (e.g. two double-tracked takes). Uses about twice the CPU.")
                                         : skunk::tr ("Dual Mono needs a stereo input. Use SKUNK on a stereo track (in a DAW)."));
        }
    }
}

// ---- Auto Gain button ----
void SkunkEditor::autoGainClicked()
{
    const int st = proc.getAutoGainState();
    if (st == SkunkProcessor::agLearning) { proc.cancelAutoGainLearn(); updateAutoGainButton(); return; }
    if (st == SkunkProcessor::agOff)      { proc.startAutoGainLearn();  updateAutoGainButton(); return; }

    PopupMenu m;
    m.addItem (1, skunk::tr ("Learn again (play for a few seconds)"));
    m.addItem (2, skunk::tr ("Turn Auto Gain off"));
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&autoBtn),
                     [safe = Component::SafePointer<SkunkEditor> (this)] (int r)
                     {
                         if (safe == nullptr) return;
                         if (r == 1) safe->proc.startAutoGainLearn();
                         if (r == 2) safe->proc.setAutoGainOff();
                         safe->updateAutoGainButton();
                     });
}

void SkunkEditor::updateAutoGainButton()
{
    const auto now = Time::getMillisecondCounter();
    if (proc.consumeAutoGainFailed()) autoFailUntil = now + 3000;
    const int st = proc.getAutoGainState();
    String text, tip;
    if (st == SkunkProcessor::agLearning)
    {
        const int pct = roundToInt (proc.getAutoGainProgress() * 100.0f);
        text = skunk::tr ("MEASURING") + (pct > 0 ? " " + String (pct) + "%" : String());
        tip  = skunk::tr ("Auto Gain is listening: play as you normally do, including your loudest parts, for a few seconds. Click to cancel.");
    }
    else if (now < autoFailUntil)
    {
        text = skunk::tr ("NO SIGNAL");
        tip  = skunk::tr ("Auto Gain heard too little playing. Check the input and try again.");
    }
    else if (st == SkunkProcessor::agOn)
    {
        const float db = proc.getAutoGainDb();
        text = String (db >= 0.0f ? "+" : "") + String (db, 1) + " dB";
        tip  = skunk::tr ("Auto Gain is on: this gain is added to the Input knob so your guitar hits the amps at the level they are set up for. Click to learn again or turn it off.");
    }
    else
    {
        text = "AUTO ON";
        tip  = skunk::tr ("Auto Gain: click, then play for a few seconds. SKUNK sets the input level for your guitar and interface.");
    }
    if (autoBtn.getButtonText() != text) autoBtn.setButtonText (text);
    autoBtn.setTooltip (tip);
    autoBtn.setToggleState (st == SkunkProcessor::agOn, dontSendNotification);
}

void SkunkEditor::paint (Graphics& g)
{
    g.fillAll (col::bg);
    g.addTransform (AffineTransform::scale (uiScale()));   // everything below is in base (1100 x 540) coordinates
    const Rectangle<int> base (0, 0, kBaseW, kBaseH);
    g.setGradientFill (ColourGradient (Colour (0xff2a2830), (float) kBaseW * 0.5f, 0, col::bg, (float) kBaseW * 0.5f, (float) kBaseH * 0.7f, true));
    g.fillRect (base);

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
    g.drawFittedText (proc.hasIR() ? proc.getIRName() : skunk::tr ("no IR loaded"), irNameArea, Justification::centredRight, 1);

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
    {   // CPU: this SKUNK's share of the audio block's time, above the meters
        const float pc = cpu * 100.0f;
        const auto row = meterArea.toFloat().withY ((float) meterArea.getY() - 16.0f).withHeight (14.0f);
        g.setFont (uiFont (12.0f, false));
        g.setColour (col::mute);
        g.drawText ("CPU", row.withWidth (30.0f), Justification::centredLeft);
        g.setColour (pc >= 80.0f ? col::lamp : pc >= 50.0f ? Colour (0xffffb547) : col::mute);
        g.drawText (pc < 10.0f ? String (pc, 1) + " %" : String (roundToInt (pc)) + " %",
                    row.withTrimmedLeft (30.0f), Justification::centredLeft);
    }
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
    const auto pos = toBase (e.position);
    if (meterArea.contains (pos)) { clipInUntil = clipOutUntil = 0; repaint (toWindow (meterArea)); }
    else if (logoArea.contains (pos)) showAbout();
}

void SkunkEditor::mouseMove (const MouseEvent& e)
{
    setMouseCursor (logoArea.contains (toBase (e.position)) ? MouseCursor::PointingHandCursor : MouseCursor::NormalCursor);
}

//==============================================================================
PedalRocker::PedalRocker (RangedAudioParameter& p, Colour c) : param (p), cap (c)
{
    att = std::make_unique<ParameterAttachment> (p, [this] (float v) { value = param.convertTo0to1 (v); repaint(); });
    att->sendInitialUpdate();
    setMouseCursor (MouseCursor::PointingHandCursor);
}

void PedalRocker::mouseDown (const MouseEvent&)
{
    att->setValueAsCompleteGesture (param.convertFrom0to1 (value >= 0.5f ? 0.0f : 1.0f));
}

void PedalRocker::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colours::black.withAlpha (0.85f)); g.fillRoundedRectangle (r, 3.0f);          // bezel
    auto c = r.reduced (2.5f);
    const bool right = value >= 0.5f;
    auto l = c.withWidth (c.getWidth() * 0.5f), rr = c.withTrimmedLeft (c.getWidth() * 0.5f);
    auto pressed = right ? rr : l, raised = right ? l : rr;
    g.setGradientFill (ColourGradient (cap.brighter (0.25f), raised.getX(), raised.getY(), cap.darker (0.15f), raised.getX(), raised.getBottom(), false));
    g.fillRoundedRectangle (raised, 2.0f);
    g.setGradientFill (ColourGradient (cap.darker (0.35f), pressed.getX(), pressed.getY(), cap.darker (0.05f), pressed.getX(), pressed.getBottom(), false));
    g.fillRoundedRectangle (pressed, 2.0f);
    g.setColour (Colours::white.withAlpha (0.35f));
    g.drawHorizontalLine ((int) raised.getY() + 1, raised.getX() + 2.0f, raised.getRight() - 2.0f);
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawVerticalLine ((int) c.getCentreX(), c.getY() + 1.0f, c.getBottom() - 1.0f);
}

//==============================================================================
UpdateBanner::UpdateBanner()
{
    for (auto* b : { &download, &later, &skip }) addAndMakeVisible (*b);
    download.setColour (TextButton::buttonColourId, col::lamp.darker (0.2f));
    download.onClick = [this] { URL (skunk::UpdateCheck::kReleases).launchInDefaultBrowser(); setVisible (false); };
    later.onClick = [this] { setVisible (false); };
    skip.onClick = [this] { if (onSkip) onSkip(); setVisible (false); };
    setVisible (false);
}

void UpdateBanner::show (const String& t) { tag = t; setVisible (true); toFront (false); repaint(); }

void UpdateBanner::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (Colours::black.withAlpha (0.4f)); g.fillRoundedRectangle (r.translated (0, 2), 8.0f);
    g.setColour (col::panel.brighter (0.08f)); g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::lamp.withAlpha (0.8f)); g.drawRoundedRectangle (r, 8.0f, 1.2f);
    g.setColour (col::ink); g.setFont (uiFont (13.0f));
    g.drawText (skunk::trf ("SKUNK %1 is available (this is v%2)", tag, JucePlugin_VersionString),
                getLocalBounds().reduced (14, 0).withTrimmedRight (320), Justification::centredLeft);
}

void UpdateBanner::resized()
{
    auto r = getLocalBounds().reduced (6, 5);
    skip.setBounds (r.removeFromRight (130)); r.removeFromRight (6);
    later.setBounds (r.removeFromRight (66)); r.removeFromRight (6);
    download.setBounds (r.removeFromRight (96));
}

// About box: licence notice required by the AGPL for programs with an interactive UI.
void SkunkEditor::showAbout()
{
    const String url ("https://github.com/mackie1985/SKUNK");
    const bool updOn = updates != nullptr && updates->isEnabled();
    const String aboutText = skunk::lang::isJapanese()
        ? skunk::trf ("ABOUT_TEXT", url, skunk::tr (updOn ? "ABOUT_ON" : "ABOUT_OFF"))
        : String ("Guitar amp simulator\n"
                  "Copyright (C) 2026 mackie1985\n\n"
                  "SKUNK is free software under the GNU Affero General Public License v3. "
                  "It comes with ABSOLUTELY NO WARRANTY. You may redistribute and modify it "
                  "under the terms of that licence.\n\n"
                  "Source code: " + url + "\n\n"
                  "Update check: once a day SKUNK asks GitHub for the latest release number "
                  "(nothing about you is sent). It is " + String (updOn ? "on" : "off") + ".\n\n"
                  "Built with JUCE. VST is a registered trademark and ASIO a trademark of Steinberg Media Technologies GmbH. "
                  "Amp makers' names are trademarks of their owners and are used only to describe "
                  "the sound being modelled; SKUNK is not affiliated with or endorsed by them.");
    AlertWindow::showAsync (MessageBoxOptions()
                                .withIconType (MessageBoxIconType::NoIcon)
                                .withTitle (String ("SKUNK ") + JucePlugin_VersionString)
                                .withMessage (aboutText)
                                .withButton (skunk::tr ("Source code"), 1)
                                .withButton (skunk::tr (updates != nullptr && updates->isEnabled() ? "Turn off update check" : "Turn on update check"), 2)
                                .withButton (skunk::tr ("OK"), 0)
                                .withAssociatedComponent (this),
                            [url, safe = SafePointer<SkunkEditor> (this)] (int result)
                            {
                                if (result == 1) URL (url).launchInDefaultBrowser();
                                if (result == 2 && safe != nullptr && safe->updates != nullptr)
                                    safe->updates->setEnabled (! safe->updates->isEnabled());
                            });
}

void SkunkEditor::GearButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Colour (0xff2a2a2e).brighter (down ? 0.25f : over ? 0.12f : 0.0f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (Colour (0xff4a4a50)); g.drawRoundedRectangle (r, 5.0f, 1.0f);
    const auto c = r.getCentre();
    const float ro = jmin (r.getWidth(), r.getHeight()) * 0.34f, ri = ro * 0.74f;
    Path gear;
    const int teeth = 8;
    for (int i = 0; i < teeth * 4; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) (teeth * 4);
        const float rad = (i % 4 == 1 || i % 4 == 2) ? ro : ri;
        const Point<float> p (c.x + rad * std::sin (a), c.y - rad * std::cos (a));
        if (i == 0) gear.startNewSubPath (p); else gear.lineTo (p);
    }
    gear.closeSubPath();
    gear.addEllipse (Rectangle<float> (ri * 0.8f, ri * 0.8f).withCentre (c));
    gear.setUsingNonZeroWinding (false);
    g.setColour (Colour (0xffd8d8dc).withAlpha (isEnabled() ? 1.0f : 0.4f));
    g.fillPath (gear);
}

void SkunkEditor::showSettingsMenu()
{
    PopupMenu m;
    const int q = proc.getQuality();
    m.addSectionHeader (skunk::tr ("QUALITY"));
    m.addItem (PopupMenu::Item (skunk::tr ("High (4x oversampling)")).setID (1).setTicked (q == 2)
               .setAction ([this] { proc.setQuality (2); }));
    m.addItem (PopupMenu::Item (skunk::tr ("Eco (2x oversampling, less CPU)")).setID (2).setTicked (q == 1)
               .setAction ([this] { proc.setQuality (1); }));
    m.addSectionHeader (skunk::tr ("LANGUAGE"));
    const auto lm = skunk::lang::getMode();
    auto langItem = [&] (const String& text, skunk::lang::Mode mode, int id)
    {
        m.addItem (PopupMenu::Item (text).setID (id).setTicked (lm == mode).setAction ([this, mode, lm]
        {
            if (mode == lm) return;
            const bool before = skunk::lang::isJapanese();
            skunk::lang::setMode (mode);
            if (skunk::lang::isJapanese() != before)
                AlertWindow::showAsync (MessageBoxOptions().withIconType (MessageBoxIconType::InfoIcon)
                                            .withTitle (skunk::tr ("Language"))
                                            .withMessage (skunk::tr ("The new language is used the next time the SKUNK window opens (in the standalone app: after a restart)."))
                                            .withButton (skunk::tr ("OK"), 0)
                                            .withAssociatedComponent (this), nullptr);
        }));
    };
    langItem (skunk::tr ("Automatic (system language)"), skunk::lang::Mode::Automatic, 20);
    langItem ("English", skunk::lang::Mode::English, 21);
    langItem (String (CharPointer_UTF8 ("\346\227\245\346\234\254\350\252\236")), skunk::lang::Mode::Japanese, 22);   // Japanese
    m.addSeparator();
    const bool upd = updates != nullptr && updates->isEnabled();
    m.addItem (PopupMenu::Item (skunk::tr ("Check for updates")).setID (10).setTicked (upd)
               .setAction ([this, upd] { if (updates != nullptr) updates->setEnabled (! upd); }));
    m.addItem (PopupMenu::Item (skunk::tr ("About SKUNK...")).setID (11).setAction ([this] { showAbout(); }));
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&settingsBtn));
}

float SkunkEditor::loadSavedScale()
{
    auto xml = parseXML (SkunkProcessor::getDataFolder().getChildFile ("UiSettings.xml"));
    return xml != nullptr ? (float) xml->getDoubleAttribute ("scale", 1.0) : 1.0f;
}

void SkunkEditor::saveScale (float s)
{
    XmlElement xml ("UiSettings");
    xml.setAttribute ("scale", (double) s);
    xml.writeTo (SkunkProcessor::getDataFolder().getChildFile ("UiSettings.xml"));
}

void SkunkEditor::resized()
{
    // Children are laid out in base coordinates, then all scaled to the window size.
    const auto scaleTf = AffineTransform::scale (uiScale());
    for (auto* c : getChildren())
        if (c != resizableCorner.get()) c->setTransform (scaleTf);
    if (resizableCorner != nullptr) resizableCorner->toFront (false);

    auto b = Rectangle<int> (0, 0, kBaseW, kBaseH).reduced (16, 0);
    auto top = b.removeFromTop (58).reduced (0, 12);
    top.removeFromLeft (140);
    ampBox.setBounds (top.removeFromLeft (184));
    top.removeFromLeft (16);
    presetBox.setBounds (top.removeFromLeft (184));
    top.removeFromLeft (6);
    saveBtn.setBounds (top.removeFromLeft (62));
    top.removeFromLeft (6);
    deleteBtn.setBounds (top.removeFromLeft (70));
    if (midiBtn.isVisible()) { top.removeFromLeft (6); midiBtn.setBounds (top.removeFromLeft (56)); }
    tunerTab.setBounds (top.removeFromRight (84));
    cabTab.setBounds (top.removeFromRight (64));
    ampTab.setBounds (top.removeFromRight (64));
    stompTab.setBounds (top.removeFromRight (84));
    top.removeFromRight (8);
    settingsBtn.setBounds (top.removeFromRight (34));

    rack = b.removeFromBottom (120).reduced (0, 12);
    b.removeFromBottom (4);
    if (panel) panel->setBounds (b);
    if (tuner) tuner->setBounds (b);
    if (cabView) cabView->setBounds (b);
    if (stompView) stompView->setBounds (b);
    updateBanner.setBounds (b.withSizeKeepingCentre (640, 38).withY (b.getBottom() - 46));

    auto r = rack.reduced (16, 10);
    auto place = [&r] (Label& l, Component& c, int w)
    {
        auto cell = r.removeFromLeft (w);
        l.setBounds (cell.removeFromTop (22));
        c.setBounds (cell.removeFromLeft (130).reduced (0, 2));
        r.removeFromLeft (14);
    };
    place (inLbl, inKnob, 140);
    {
        const int iw = (int) GlyphArrangement::getStringWidth (inLbl.getFont(), inLbl.getText());
        autoBtn.setBounds (inLbl.getX() + iw + 10, inLbl.getY() + 1, 104, 20);
    }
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
    {   // Limiter and Dual Mono stacked
        auto cell = r.removeFromLeft (104);
        limBtn.setBounds (cell.withSizeKeepingCentre (104, 24).translated (0, -1));
        dualBtn.setBounds (cell.withSizeKeepingCentre (104, 24).translated (0, 23));
    }
    r.removeFromLeft (24);
    meterArea = r.withTrimmedTop (16);

    // LED right after the "Noise Gate" label text
    const int tw = (int) GlyphArrangement::getStringWidth (gateLbl.getFont(), gateLbl.getText());
    gateLed = { gateLbl.getX() + tw + 12, gateLbl.getY() + 6, 11, 11 };
}
