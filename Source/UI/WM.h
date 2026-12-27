#pragma once
#include "Skin.h"
#include "LayoutWM.h"
#include "../PluginProcessor.h"

// -----------------------------------------------------------------------------
//  Wave Matrix interface widgets. Everything is laid out in design units
//  (709 x 528 picture, plus a strip above and below); the editor scales the whole content.
// -----------------------------------------------------------------------------
namespace wmui
{
inline const juce::Colour ink   { 0xffeeeae2 };
inline const juce::Colour dim   { 0xff9a948a };
inline const juce::Colour amber { 0xffffb347 };
inline const juce::Colour tape  { 0xff141313 };

struct Param
{
    RockMachineProcessor& proc;
    int id;
    juce::RangedAudioParameter& p() const { return *proc.apvts.getParameter (P::idStr (id)); }
    float get() const { return proc.param (id); }
    void set (float plain) const { auto& r = p(); r.beginChangeGesture(); r.setValueNotifyingHost (r.convertTo0to1 (plain)); r.endChangeGesture(); }
};

/** black gaffer-tape strip (preset bar, gain labels) */
inline void gaffer (juce::Graphics& g, juce::Rectangle<float> r, float seed = 0.0f)
{
    juce::Path p;
    const float j = r.getHeight() * 0.06f;
    p.startNewSubPath (r.getX() + j, r.getY());
    p.lineTo (r.getRight() - j * 0.5f, r.getY() + j * 0.4f);
    for (int i = 0; i <= 6; ++i) p.lineTo (r.getRight() + ((i % 2) ? -j : 0.0f) + std::sin (seed + (float) i) * j * 0.6f, r.getY() + r.getHeight() * (float) i / 6.0f);
    p.lineTo (r.getX() + j * 0.3f, r.getBottom() - j * 0.2f);
    for (int i = 6; i >= 0; --i) p.lineTo (r.getX() + ((i % 2) ? j : 0.0f) + std::cos (seed + (float) i) * j * 0.6f, r.getY() + r.getHeight() * (float) i / 6.0f);
    p.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (p, juce::AffineTransform::translation (1.5f, 2.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff232221), r.getX(), r.getY(), juce::Colour (0xff0f0f0f), r.getX(), r.getBottom(), false));
    g.fillPath (p);
    g.setColour (juce::Colours::white.withAlpha (0.035f));
    for (float y = r.getY() + 3.0f; y < r.getBottom() - 2.0f; y += 3.0f) g.drawHorizontalLine ((int) y, r.getX() + 4.0f, r.getRight() - 4.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.strokePath (p, juce::PathStrokeType (0.8f));
}

// =============================================================================
class ValuePopup : public juce::Component
{
public:
    ValuePopup() { setInterceptsMouseClicks (false, false); setAlwaysOnTop (true); setVisible (false); }
    void show (const juce::String& title, const juce::String& value, juce::Point<float> anchorTop)
    {
        t1 = title; t2 = value;
        const int w = juce::jmax (90, (int) juce::GlyphArrangement::getStringWidth (skin::font (19.0f, true), title + "   " + value) + 26);
        setBounds ((int) anchorTop.x - w / 2, (int) anchorTop.y - 34, w, 28);
        setVisible (true); repaint();
    }
    void hide() { setVisible (false); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (1.0f);
        g.setColour (juce::Colour (0xf0121110)); g.fillRoundedRectangle (r, 4.0f);
        g.setColour (amber.withAlpha (0.55f)); g.drawRoundedRectangle (r, 4.0f, 1.0f);
        auto rr = r.reduced (9.0f, 0.0f);
        g.setFont (skin::font (18.0f, false)); g.setColour (dim); g.drawText (t1, rr, juce::Justification::centredLeft);
        g.setFont (skin::font (19.0f, true)); g.setColour (ink); g.drawText (t2, rr, juce::Justification::centredRight);
    }
private:
    juce::String t1, t2;
};


constexpr float kTop = 62.0f;        // header strip above the picture
constexpr float kFoot = 74.0f;       // footer strip below it

// =============================================================================
/** one of the four pots: the knob is in the picture, a pointer is engraved live on its chrome cap */
class Pot : public juce::Slider
{
public:
    Pot (int index, const juce::String& t, ValuePopup& vp) : title (t), cx (lay::potX[index]), cy (lay::potY[index] + kTop), rad (lay::potR), popup (vp)
    {
        setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        setMouseDragSensitivity (260);
        setBounds (juce::Rectangle<float> (cx - 36.0f, cy - 26.0f, 72.0f, 72.0f).toNearestInt());
        setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        setPopupMenuEnabled (false);
    }
    void paint (juce::Graphics& g) override
    {
        const float lx = cx - (float) getX(), ly = cy - (float) getY();
        const float a = juce::degreesToRadians (-140.0f + 280.0f * (float) valueToProportionOfLength (getValue())), sx = std::sin (a), sy = -std::cos (a);
        juce::Path p;
        p.startNewSubPath (lx + sx * rad * 0.18f, ly + sy * rad * 0.18f * 0.9f);
        p.lineTo (lx + sx * rad * 0.90f, ly + sy * rad * 0.90f * 0.9f);        // caps are seen slightly from above: squash vertically
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.strokePath (p, juce::PathStrokeType (2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (0.4f, 0.8f));
        g.setColour (juce::Colour (0xff141414));
        g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (hot)
        {
            g.setColour (juce::Colours::white.withAlpha (0.18f));
            g.drawEllipse (lx - rad - 3.0f, ly - rad - 3.0f, rad * 2.0f + 6.0f, rad * 2.0f + 6.0f, 1.2f);
        }
    }
    bool hitTest (int x, int y) override { return juce::Point<float> ((float) x, (float) y).getDistanceFrom ({ cx - (float) getX(), cy + 12.0f - (float) getY() }) <= 30.0f; }
    void mouseEnter (const juce::MouseEvent&) override { hot = true; show(); repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; if (! isMouseButtonDown()) popup.hide(); repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { juce::Slider::mouseUp (e); if (! isMouseOver()) popup.hide(); }
    void valueChanged() override { if (hot || isMouseButtonDown()) show(); }
    juce::String title;
private:
    void show() { popup.show (title, getTextFromValue (getValue()), { cx, cy - rad - 8.0f }); }
    float cx, cy, rad;
    bool hot = false;
    ValuePopup& popup;
};

/** MODE rotary selector (4 positions): click = next, drag up/down or mouse wheel, right-click = list */
class ModeKnob : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModeKnob()
    {
        setBounds (juce::Rectangle<float> (lay::modeX - lay::modeR - 6.0f, lay::modeY + kTop - lay::modeR - 6.0f, lay::modeR * 2.0f + 16.0f, lay::modeR * 2.0f + 18.0f).toNearestInt());
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    std::function<int()> get;
    std::function<void (int)> set;
    void refresh() { const int m = get ? get() : 0; if (m != shown) { shown = m; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const int m = juce::jlimit (0, 3, get ? get() : 0);
        const float lx = lay::modeX - (float) getX(), ly = lay::modeY + kTop - (float) getY(), r = lay::modeR;
        const float a = juce::degreesToRadians (lay::modeAng[m]), sx = std::sin (a), sy = -std::cos (a);
        // black chicken-head selector knob, drawn whole so it really turns
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.fillEllipse (lx - r * 0.86f + 4.0f, ly - r * 0.86f + 6.0f, r * 1.72f, r * 1.72f);
        const float rb = r * 0.80f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3937), lx - rb * 0.6f, ly - rb, juce::Colour (0xff070707), lx + rb * 0.5f, ly + rb, false));
        g.fillEllipse (lx - rb, ly - rb, rb * 2.0f, rb * 2.0f);
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        for (int i = 0; i < 24; ++i)
        {
            const float aa = a + juce::MathConstants<float>::twoPi * (float) i / 24.0f;
            g.drawLine (lx + std::sin (aa) * rb * 0.84f, ly - std::cos (aa) * rb * 0.84f, lx + std::sin (aa) * rb * 0.99f, ly - std::cos (aa) * rb * 0.99f, 0.9f);
        }
        // the pointer bar (chicken head) on top
        juce::Path bar;
        const float hw = r * 0.26f;
        bar.addRoundedRectangle (-hw, -r * 1.0f, hw * 2.0f, r * 1.32f, hw * 0.9f);
        auto tr = juce::AffineTransform::rotation (a).translated (lx, ly);
        g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillPath (bar, tr.translated (2.5f, 4.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4946), lx - r * 0.5f, ly - r, juce::Colour (0xff0c0c0c), lx + r * 0.5f, ly + r * 0.6f, false));
        g.fillPath (bar, tr);
        g.setColour (juce::Colours::white.withAlpha (0.18f)); g.strokePath (bar, juce::PathStrokeType (0.8f), tr);
        juce::Path p;
        p.startNewSubPath (lx + sx * r * 0.30f, ly + sy * r * 0.30f);
        p.lineTo (lx + sx * r * 0.88f, ly + sy * r * 0.88f);
        g.setColour (juce::Colour (0xffeeeae0));
        g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        if (hot) { g.setColour (juce::Colours::white.withAlpha (0.16f)); g.drawEllipse (lx - r - 2.0f, ly - r - 2.0f, r * 2.0f + 4.0f, r * 2.0f + 4.0f, 1.2f); }
    }
    bool hitTest (int x, int y) override { return juce::Point<float> ((float) x, (float) y).getDistanceFrom ({ lay::modeX - (float) getX(), lay::modeY + kTop - (float) getY() }) <= lay::modeR + 3.0f; }
    void mouseEnter (const juce::MouseEvent&) override { hot = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        dragged = false; startY = e.position.y;
        if (e.mods.isPopupMenu() && onMenu) { dragged = true; onMenu(); }
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float dy = startY - e.position.y;
        if (std::abs (dy) > 18.0f && set && get) { set (juce::jlimit (0, 3, get() + (dy > 0 ? 1 : -1))); startY = e.position.y; dragged = true; repaint(); }
    }
    void mouseUp (const juce::MouseEvent&) override { if (! dragged && set && get) { set ((get() + 1) % 4); repaint(); } }
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w) override
    {
        if (set && get && std::abs (w.deltaY) > 0.0f) { set (juce::jlimit (0, 3, get() + (w.deltaY > 0 ? 1 : -1))); repaint(); }
    }
    std::function<void()> onMenu;
private:
    int shown = -1;
    float startY = 0.0f;
    bool hot = false, dragged = false;
};

/** BLEND toggle switch: lever up = blend on, down = off. Click to flip. */
class Toggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    Toggle()
    {
        setBounds (juce::Rectangle<float> (lay::pivotX - 18.0f, lay::pivotY + kTop - 28.0f, 36.0f, 50.0f).toNearestInt());
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
    }
    std::function<bool()> get;
    std::function<void (bool)> set;
    void refresh() { const int v = get && get() ? 1 : 0; if (v != shown) { shown = v; repaint(); } }
    void paint (juce::Graphics& g) override
    {
        const bool up = get && get();
        const float px = lay::pivotX - (float) getX(), py = lay::pivotY + kTop - (float) getY();
        const float dx = lay::leverUpX - lay::pivotX, dy = lay::leverUpY - lay::pivotY;
        const float ex = px + (up ? dx : -dx * 0.9f), ey = py + (up ? dy : -dy * 0.75f);
        juce::Path shaft; shaft.startNewSubPath (px, py); shaft.lineTo (ex, ey);
        g.setColour (juce::Colours::black.withAlpha (0.45f));
        g.strokePath (shaft, juce::PathStrokeType (4.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), juce::AffineTransform::translation (2.0f, 2.5f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeeeeea), px - 3.0f, py, juce::Colour (0xff5d5a55), px + 3.0f, py, false));
        g.strokePath (shaft, juce::PathStrokeType (3.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillEllipse (ex - 4.5f + 1.5f, ey - 4.5f + 2.0f, 9.0f, 9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white, ex - 2.5f, ey - 3.0f, juce::Colour (0xff4a4845), ex + 4.0f, ey + 5.0f, true));
        g.fillEllipse (ex - 4.5f, ey - 4.5f, 9.0f, 9.0f);
        if (hot) { g.setColour (juce::Colours::white.withAlpha (0.12f)); g.fillEllipse (px - 13.0f, py - 13.0f, 26.0f, 26.0f); }
    }
    void mouseEnter (const juce::MouseEvent&) override { hot = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && get && set) { set (! get()); repaint(); } }
private:
    int shown = -1;
    bool hot = false;
};

/** STATUS LED. */
class Led : public juce::Component
{
public:
    Led() { setInterceptsMouseClicks (false, false); const float s = lay::ledR * 5.0f; setBounds ((int) (lay::ledX - s), (int) (lay::ledY + kTop - s), (int) (s * 2), (int) (s * 2)); }
    float level = 0.0f;
    void paint (juce::Graphics& g) override
    {
        if (level < 0.01f) return;
        const float c = (float) getWidth() * 0.5f, r = lay::ledR * 0.95f;
        const juce::Colour red (0xffff2418);
        g.setGradientFill (juce::ColourGradient (red.withAlpha (0.45f * level), c, c, red.withAlpha (0.0f), c + r * 5.0f, c, true));
        g.fillEllipse (c - r * 5.0f, c - r * 5.0f, r * 10.0f, r * 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffffc4b4).withAlpha (level), c - r * 0.3f, c - r * 0.35f, juce::Colour (0xffd0140a).withAlpha (level), c + r, c + r, true));
        g.fillEllipse (c - r, c - r, r * 2.0f, r * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.75f * level)); g.fillEllipse (c - r * 0.45f, c - r * 0.55f, r * 0.4f, r * 0.32f);
    }
};

/** Footswitch (and the area around it). */
class Footswitch : public juce::Component, public juce::SettableTooltipClient
{
public:
    Footswitch()
    {
        setBounds (juce::Rectangle<float> ({ lay::bodyX0, lay::bodyY0 + kTop }, juce::Point<float> { lay::bodyX1, lay::bodyY1 + kTop }).toNearestInt());
        setMouseCursor (juce::MouseCursor::PointingHandCursor);
        setTooltip ("Footswitch: effect on / off");
    }
    std::function<void()> onPress;
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); if (onPress) onPress(); }
    void mouseUp (const juce::MouseEvent&) override { down = false; repaint(); }
    void paint (juce::Graphics& g) override
    {
        if (! down) return;
        const float x = lay::footX - (float) getX(), y = lay::footY + kTop - (float) getY(), r = lay::footR;
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillEllipse (x - r * 0.8f, y - r * 0.8f, r * 1.6f, r * 1.6f);
    }
private:
    bool down = false;
};

/** small gain trim on gaffer tape: drag up/down, double-click = 0 dB */
class Trim : public juce::Component, public juce::SettableTooltipClient
{
public:
    Trim (Param p, const juce::String& t, bool gate = false) : prm (p), title (t), isGate (gate) { setMouseCursor (juce::MouseCursor::UpDownResizeCursor); }
    void paint (juce::Graphics& g) override
    {
        gaffer (g, getLocalBounds().toFloat().reduced (2.0f), title.length() * 0.7f);
        auto r = getLocalBounds().toFloat().reduced (12.0f, 2.0f);
        g.setFont (skin::font (17.0f, false)); g.setColour (dim); g.drawText (title, r, juce::Justification::centredLeft);
        const float v = prm.get();
        g.setFont (skin::font (19.0f, true));
        if (isGate) { g.setColour (v <= -89.9f ? dim : amber); g.drawText (v <= -89.9f ? juce::String ("OFF") : juce::String (v, 0) + " dB", r, juce::Justification::centredRight); return; }
        g.setColour (std::abs (v) < 0.05f ? ink : amber);
        g.drawText ((v > 0.04f ? "+" : "") + juce::String (v, 1) + " dB", r, juce::Justification::centredRight);
    }
    void mouseDown (const juce::MouseEvent&) override { startV = prm.get(); prm.p().beginChangeGesture(); }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        const float step = e.mods.isShiftDown() ? 0.02f : 0.12f;
        auto& r = prm.p();
        const float v = juce::jlimit (r.getNormalisableRange().start, r.getNormalisableRange().end, startV - (float) e.getDistanceFromDragStartY() * step);
        r.setValueNotifyingHost (r.convertTo0to1 (isGate ? std::round (v) : std::round (v * 10.0f) / 10.0f));
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { prm.p().endChangeGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override { prm.set (isGate ? prm.p().convertFrom0to1 (prm.p().getDefaultValue()) : 0.0f); repaint(); }
private:
    Param prm;
    juce::String title;
    bool isGate = false;
    float startV = 0.0f;
};

class Button : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit Button (const juce::String& t) : text (t) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    std::function<void()> onClick;
    juce::String text;
    juce::Justification just = juce::Justification::centred;
    float size = 19.0f;
    bool bold = true;
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        if (hot) { g.setColour (juce::Colours::white.withAlpha (down ? 0.14f : 0.07f)); g.fillRoundedRectangle (r.reduced (1.0f, 3.0f), 3.0f); }
        g.setFont (skin::font (size, bold)); g.setColour (hot ? amber : ink);
        g.drawText (text, r.reduced (6.0f, 0.0f), just, true);
    }
    void mouseEnter (const juce::MouseEvent&) override { hot = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hot = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override { down = true; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { down = false; repaint(); if (e.mouseWasClicked() && contains (e.getPosition()) && onClick) onClick(); }
private:
    bool hot = false, down = false;
};
} // namespace wmui
