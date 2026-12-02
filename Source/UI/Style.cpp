#include "Style.h"

namespace tf::ui
{
void drawBrushedMetal (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour base, int seed)
{
    g.setGradientFill (juce::ColourGradient (base.brighter (0.08f), r.getX(), r.getY(),
                                             base.darker (0.06f), r.getX(), r.getBottom(), false));
    g.fillRect (r);

    // fine horizontal brush streaks
    juce::Random rnd (seed);
    for (float y = r.getY(); y < r.getBottom(); y += 0.7f)
    {
        const float a = rnd.nextFloat() * 0.06f;
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (a));
        const float x0 = r.getX() + rnd.nextFloat() * r.getWidth() * 0.3f;
        g.drawHorizontalLine ((int) y, x0, x0 + r.getWidth() * (0.4f + rnd.nextFloat() * 0.6f));
    }
    // soft sheen
    juce::ColourGradient sheen (juce::Colours::white.withAlpha (0.0f), r.getX(), r.getY(),
                                juce::Colours::white.withAlpha (0.0f), r.getRight(), r.getY(), false);
    sheen.addColour (0.35, juce::Colours::white.withAlpha (0.10f));
    sheen.addColour (0.65, juce::Colours::white.withAlpha (0.02f));
    g.setGradientFill (sheen);
    g.fillRect (r);
}

void drawWalnut (juce::Graphics& g, juce::Rectangle<float> r, bool vertical, int seed)
{
    g.setGradientFill (juce::ColourGradient (Colours::walnutLite, r.getX(), r.getY(),
                                             Colours::walnut, vertical ? r.getRight() : r.getX(), vertical ? r.getY() : r.getBottom(), false));
    g.fillRect (r);

    // procedural grain: wavy lines along the length of the board
    juce::Random rnd (seed);
    const float len = vertical ? r.getHeight() : r.getWidth();
    const float across = vertical ? r.getWidth() : r.getHeight();
    for (int line = 0; line < (int) (across * 0.9f); ++line)
    {
        const float off = rnd.nextFloat() * across;
        const float amp = 0.6f + rnd.nextFloat() * 2.5f, freq = 0.004f + rnd.nextFloat() * 0.02f, ph = rnd.nextFloat() * 6.28f;
        juce::Path p;
        for (float t = 0; t <= len; t += 6.0f)
        {
            const float d = off + amp * std::sin (t * freq + ph) + 0.8f * std::sin (t * freq * 3.7f + ph * 2.0f);
            const auto pt = vertical ? juce::Point<float> (r.getX() + d, r.getY() + t) : juce::Point<float> (r.getX() + t, r.getY() + d);
            if (t == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        const bool dark = rnd.nextFloat() < 0.6f;
        g.setColour ((dark ? juce::Colour (0xff2a160b) : juce::Colour (0xff8a5734)).withAlpha (0.12f + rnd.nextFloat() * 0.18f));
        g.strokePath (p, juce::PathStrokeType (0.6f + rnd.nextFloat() * 1.0f));
    }
    // varnish highlight + edge shading
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.35f), r.getX(), r.getY(),
                                             juce::Colours::transparentBlack, vertical ? r.getX() + across * 0.5f : r.getX(),
                                             vertical ? r.getY() : r.getY() + across * 0.5f, false));
    g.fillRect (r);
    g.setColour (juce::Colours::white.withAlpha (0.05f));
    if (vertical) g.fillRect (r.withWidth (across * 0.25f).translated (across * 0.55f, 0));
    else g.fillRect (r.withHeight (across * 0.25f).translated (0, across * 0.2f));
}

void drawScrew (juce::Graphics& g, juce::Point<float> c, float rad, float angle)
{
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - rad + 0.8f, c.y - rad + 1.2f, rad * 2, rad * 2);
    juce::ColourGradient cg (juce::Colour (0xfff7f7f7), c.x - rad * 0.5f, c.y - rad * 0.6f,
                             juce::Colour (0xff7d7d7d), c.x + rad, c.y + rad, true);
    g.setGradientFill (cg);
    g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
    g.setColour (juce::Colour (0xff555555));
    g.drawEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2, 0.6f);
    juce::Path slot;
    slot.addRectangle (-rad * 0.8f, -rad * 0.12f, rad * 1.6f, rad * 0.24f);
    g.setColour (juce::Colour (0xff3a3a3a));
    g.fillPath (slot, juce::AffineTransform::rotation (angle).translated (c));
}

void drawRecessedPanel (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (Colours::recess);
    g.fillRoundedRectangle (r, 4.0f);
    // inner shadow at the top/left, highlight at the bottom/right
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.16f), r.getX(), r.getY(),
                                             juce::Colours::transparentBlack, r.getX(), r.getY() + 10, false));
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.55f));
    g.drawLine (r.getX() + 4, r.getBottom() + 0.8f, r.getRight() - 4, r.getBottom() + 0.8f, 1.0f);
}

void drawGlassBezel (juce::Graphics& g, juce::Rectangle<float> outer, juce::Rectangle<float> window)
{
    // dark bevelled metal frame
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (outer.translated (1.0f, 1.8f), 5.0f);
    juce::ColourGradient fr (juce::Colour (0xff4a4846), outer.getX(), outer.getY(),
                             juce::Colour (0xff141413), outer.getX(), outer.getBottom(), false);
    g.setGradientFill (fr);
    g.fillRoundedRectangle (outer, 5.0f);
    g.setColour (juce::Colours::white.withAlpha (0.18f));
    g.drawRoundedRectangle (outer.reduced (0.6f), 5.0f, 1.0f);
    // recess lip
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawRoundedRectangle (window.expanded (1.2f), 2.5f, 1.6f);
}

void drawLogo (juce::Graphics& g, juce::Rectangle<float> r)
{
    // An original mark: a sine wave that settles into a flat "matched" line,
    // underlined twice in dark red, with the wordmark beside it.
    const auto red = Colours::printRed;
    auto mark = r.removeFromLeft (r.getHeight() * 1.25f).reduced (2, 6);
    juce::Path wave;
    for (int i = 0; i <= 60; ++i)
    {
        const float t = i / 60.0f;
        const float amp = (1.0f - t) * (1.0f - t);
        const float x = mark.getX() + t * mark.getWidth();
        const float y = mark.getCentreY() - std::sin (t * 4.0f * juce::MathConstants<float>::twoPi) * amp * mark.getHeight() * 0.42f;
        if (i == 0) wave.startNewSubPath (x, y); else wave.lineTo (x, y);
    }
    g.setColour (red);
    g.strokePath (wave, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.drawEllipse (mark.getRight() - 4, mark.getCentreY() - 3, 6, 6, 1.5f);

    auto text = r.reduced (6, 0);
    drawPrinted (g, "TONEFIGURE", text.removeFromTop (text.getHeight() * 0.58f), Fonts::label (22.0f, true).withHorizontalScale (0.9f),
                 juce::Justification::bottomLeft, Colours::ink);
    g.setColour (red);
    const float y = text.getY() + 2.5f;
    g.fillRect (text.getX(), y, text.getWidth() * 0.92f, 1.6f);
    g.fillRect (text.getX(), y + 3.5f, text.getWidth() * 0.80f, 1.6f);
    drawPrinted (g, "REFERENCE MATCHING AMPLIFIER", text.withTrimmedTop (8), Fonts::label (9.5f, true),
                 juce::Justification::topLeft, red);
}
} // namespace tf::ui
