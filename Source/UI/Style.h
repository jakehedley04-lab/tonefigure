#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

/** Colours, fonts and small drawing helpers shared by every UI component. */
namespace tf::ui
{
namespace Colours
{
    inline const juce::Colour panel      { 0xffdedbd3 };  // brushed silver / off-white
    inline const juce::Colour panelDark  { 0xffc4c0b6 };
    inline const juce::Colour recess     { 0xffcfcbc2 };
    inline const juce::Colour walnut     { 0xff4a2a17 };
    inline const juce::Colour walnutLite { 0xff6e4126 };
    inline const juce::Colour cream      { 0xfff3e6c0 };  // meter face
    inline const juce::Colour creamGlow  { 0xfffff4d2 };
    inline const juce::Colour paper      { 0xfff6efd9 };  // tape labels, to-do paper
    inline const juce::Colour ink        { 0xff1b1a18 };
    inline const juce::Colour printRed   { 0xff8f1c17 };  // dark red printed accents
    inline const juce::Colour redZone    { 0xffb3261e };
    inline const juce::Colour amber      { 0xffffa726 };
    inline const juce::Colour amberDeep  { 0xffd9730d };
    inline const juce::Colour green      { 0xff52d273 };  // matched only
    inline const juce::Colour brass      { 0xffc9a227 };
    inline const juce::Colour bezel      { 0xff2b2a29 };
    inline const juce::Colour phosphor   { 0xff6bff9c };
}

namespace Fonts
{
    /** Condensed uppercase panel lettering. */
    inline juce::Font label (float h, bool bold = true)
    {
        return juce::Font (juce::FontOptions (h).withStyle (bold ? "Bold" : "Regular")
                               .withHorizontalScale (0.86f).withKerningFactor (0.06f));
    }
    /** Vintage serif for meter scale numbers. */
    inline juce::Font serif (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), h, bold ? juce::Font::bold : juce::Font::plain));
    }
    /** Typewriter for tape labels and the to-do list. */
    inline juce::Font type (float h, bool bold = false)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, bold ? juce::Font::bold : juce::Font::plain)
                               .withHorizontalScale (0.92f));
    }
}

/** Printed-on-metal text: dark ink with a faint highlight underneath (looks engraved). */
inline void drawPrinted (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> r, juce::Font f,
                         juce::Justification j = juce::Justification::centred, juce::Colour c = Colours::ink)
{
    g.setFont (f);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText (text, r.translated (0, 0.8f), j, false);
    g.setColour (c);
    g.drawText (text, r, j, false);
}

/**
    Caches static artwork (faceplates, dial faces, scales) as an image at the
    real pixel density, so it stays sharp at any window scale / Windows DPI
    and is only redrawn when the size or scale changes.
*/
class CachedLayer
{
public:
    template <typename Painter>
    void draw (juce::Graphics& g, int w, int h, Painter&& painter)
    {
        const float s = juce::jmax (0.25f, g.getInternalContext().getPhysicalPixelScaleFactor());
        if (img.isNull() || std::abs (s - scale) > 0.001f || w != width || h != height)
        {
            scale = s; width = w; height = h;
            img = juce::Image (juce::Image::ARGB, juce::jmax (1, (int) std::ceil (w * s)), juce::jmax (1, (int) std::ceil (h * s)), true);
            juce::Graphics ig (img);
            ig.addTransform (juce::AffineTransform::scale (s));
            painter (ig);
        }
        g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / scale));
    }
    void invalidate() { img = {}; }

private:
    juce::Image img;
    float scale = 0;
    int width = 0, height = 0;
};

/** Spring-damper needle ballistics (~300 ms rise/fall with a touch of overshoot, like a VU meter). */
struct Ballistics
{
    float pos = 0, vel = 0, target = 0;
    float riseOmega = 14.0f, fallOmega = 14.0f, zeta = 0.78f;

    /** Returns true if it moved noticeably. */
    bool step (float dt)
    {
        const float before = pos;
        const int sub = 4;
        const float h = dt / sub;
        for (int i = 0; i < sub; ++i)
        {
            const float w = target > pos ? riseOmega : fallOmega;
            const float acc = w * w * (target - pos) - 2.0f * zeta * w * vel;
            vel += acc * h;
            pos += vel * h;
        }
        pos = juce::jlimit (-0.03f, 1.03f, pos); // the pin stops at the ends
        if ((pos <= -0.03f && vel < 0) || (pos >= 1.03f && vel > 0)) vel = 0;
        return std::abs (pos - before) > 0.0004f;
    }
};

void drawBrushedMetal (juce::Graphics&, juce::Rectangle<float>, juce::Colour base, int seed);
void drawWalnut (juce::Graphics&, juce::Rectangle<float>, bool vertical, int seed);
void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
void drawRecessedPanel (juce::Graphics&, juce::Rectangle<float>);
void drawGlassBezel (juce::Graphics&, juce::Rectangle<float> outer, juce::Rectangle<float> window);
void drawLogo (juce::Graphics&, juce::Rectangle<float>);
} // namespace tf::ui
