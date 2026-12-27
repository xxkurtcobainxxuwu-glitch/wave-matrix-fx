#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "BinaryData.h"

namespace skin
{
inline const juce::Colour cyan   { 0xff22d7ff };
inline const juce::Colour pink   { 0xffff2bd6 };
inline const juce::Colour violet { 0xffa64bff };
inline const juce::Colour green  { 0xff7cff6b };
inline const juce::Colour label  { 0xffdee2ec };
inline const juce::Colour dimTeal{ 0xff4aa3c8 };

/** Colour of a distortion family: 0 = saturation (violet), 1 = crunch (pink), 2 = fuzz (blue). */
inline juce::Colour familyColour (int f) { return f == 0 ? violet : (f == 1 ? pink : cyan); }

/** Loads an image embedded with juce_add_binary_data, by its original file name. Cached. */
inline juce::Image image (const juce::String& fileName)   // ImageCache keeps decoded images (cleared by JUCE at shutdown)
{
    juce::Image img;
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
        if (fileName == BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]))
        {
            int size = 0;
            if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                img = juce::ImageCache::getFromMemory (data, size);
            break;
        }
    jassert (img.isValid());
    return img;
}

/** Typefaces shared by all open editors, released when the last editor closes. */
struct FontHolder { juce::Typeface::Ptr regular, semibold; };

inline juce::Typeface::Ptr typeface (bool bold)
{
    juce::SharedResourcePointer<FontHolder> holder;
    auto& tf = bold ? holder->semibold : holder->regular;
    if (tf == nullptr)
    {
        const juce::String file = bold ? "BarlowCondensed-600.ttf" : "BarlowCondensed-500.ttf";
        for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
            if (file == BinaryData::getNamedResourceOriginalFilename (BinaryData::namedResourceList[i]))
            {
                int size = 0;
                if (auto* data = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size))
                    tf = juce::Typeface::createSystemTypefaceFor (data, (size_t) size);
            }
    }
    return tf;
}

inline juce::Font font (float height, bool bold = false)
{
    if (auto tf = typeface (bold)) return juce::Font (juce::FontOptions (tf).withHeight (height));
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

/** Text with a soft neon glow. */
inline void glowText (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, juce::Justification j,
                      const juce::Font& f, juce::Colour c, float glow = 0.35f)
{
    g.setFont (f);
    if (glow > 0.0f)
    {
        g.setColour (c.withAlpha (glow * 0.35f));
        for (int i = 0; i < 8; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
            g.drawText (text, r.translated (std::cos (a) * 1.6f, std::sin (a) * 1.6f), j, false);
        }
    }
    g.setColour (c);
    g.drawText (text, r, j, false);
}

/** Draws an image stretched horizontally, keeping left / right caps unscaled (3-slice). */
inline void drawThreeSlice (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> r, int leftCap, int rightCap)
{
    const int w = img.getWidth(), h = img.getHeight();
    const float sy = r.getHeight() / (float) h;
    const float lc = (float) leftCap * sy, rc = (float) rightCap * sy;
    if (r.getWidth() < lc + rc + 1.0f) { g.drawImage (img, r); return; }
    g.drawImage (img, (int) r.getX(), (int) r.getY(), (int) std::ceil (lc), (int) r.getHeight(), 0, 0, leftCap, h);
    g.drawImage (img, (int) (r.getX() + lc), (int) r.getY(), (int) std::ceil (r.getWidth() - lc - rc) + 1, (int) r.getHeight(),
                 leftCap, 0, w - leftCap - rightCap, h);
    g.drawImage (img, (int) (r.getRight() - rc), (int) r.getY(), (int) std::ceil (rc), (int) r.getHeight(), w - rightCap, 0, rightCap, h);
}

/** Small neon waveform icon used by the shape buttons and LFO displays. */
inline juce::Path wavePath (int shape, juce::Rectangle<float> r, float cycles = 1.5f)
{
    juce::Path p;
    const int n = 96;
    for (int i = 0; i <= n; ++i)
    {
        const float t = (float) i / (float) n * cycles;
        const float ph = t - std::floor (t);
        float v;
        switch (shape)
        {
            case 0:  v = std::sin (juce::MathConstants<float>::twoPi * t); break;
            case 1:  v = ph < 0.25f ? 4 * ph : (ph < 0.75f ? 2 - 4 * ph : 4 * ph - 4); break;
            case 2:  v = ph < 0.5f ? 1.0f : -1.0f; break;
            case 3:  v = 1.0f - 2.0f * ph; break;
            default: v = ((int) (t * 4.0f) * 7919 % 13) / 6.0f - 1.0f; break;    // S&H steps
        }
        const float x = r.getX() + r.getWidth() * (float) i / (float) n;
        const float y = r.getCentreY() - v * r.getHeight() * 0.5f;
        if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
    }
    return p;
}

inline void neonStroke (juce::Graphics& g, const juce::Path& p, juce::Colour c, float w)
{
    g.setColour (c.withAlpha (0.18f)); g.strokePath (p, juce::PathStrokeType (w * 4.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (c.withAlpha (0.35f)); g.strokePath (p, juce::PathStrokeType (w * 2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (c.brighter (0.4f));   g.strokePath (p, juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

/** Dark screen background with a subtle cyan grid (matches the design's displays). */
inline void screen (juce::Graphics& g, juce::Rectangle<float> r, int cols = 20, int rows = 4)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0a0f24), r.getX(), r.getY(),
                                             juce::Colour (0xff050816), r.getX(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (juce::Colour (0x2230b8e8));
    for (int i = 1; i < cols; ++i) { const float x = r.getX() + r.getWidth() * (float) i / (float) cols; g.drawVerticalLine ((int) x, r.getY(), r.getBottom()); }
    for (int i = 1; i < rows; ++i) { const float y = r.getY() + r.getHeight() * (float) i / (float) rows; g.drawHorizontalLine ((int) y, r.getX(), r.getRight()); }
}
} // namespace skin
