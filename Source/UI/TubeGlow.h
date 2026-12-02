#pragma once
#include "Style.h"

namespace tf::ui
{
/** A drawn vacuum tube whose filament glows brighter the more saturated / dense the mix is,
    with a small glow scale beside it (brass tick = reference, amber pointer = your mix). */
class TubeGlow : public juce::Component
{
public:
    TubeGlow() { setInterceptsMouseClicks (false, false); glow.riseOmega = glow.fallOmega = 6.0f; }
    void setTarget (float v) { glow.target = juce::jlimit (0.0f, 1.0f, v); }
    void setReference (float v, bool show) { refPos = v; refOn = show; }
    void animate (float dt)
    {
        flicker = 0.97f + 0.03f * rnd.nextFloat();
        if (glow.step (dt) || glow.pos > 0.05f || refOn != shownRefOn) repaint();
        shownRefOn = refOn;
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        auto scale = r.removeFromRight (juce::jmin (22.0f, r.getWidth() * 0.28f)).reduced (3.0f, r.getHeight() * 0.12f);
        auto tube = r.reduced (r.getWidth() * 0.12f, 2.0f);
        const float lvl = juce::jlimit (0.0f, 1.0f, glow.pos) * flicker;

        // socket
        auto base = tube.removeFromBottom (tube.getHeight() * 0.16f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3836), base.getX(), base.getY(), juce::Colour (0xff0b0b0b), base.getX(), base.getBottom(), false));
        g.fillRoundedRectangle (base, 3.0f);

        // glass envelope
        juce::Path glass;
        glass.addRoundedRectangle (tube.getX(), tube.getY(), tube.getWidth(), tube.getHeight() + 2, tube.getWidth() * 0.48f, tube.getWidth() * 0.48f, true, true, false, false);
        if (lvl > 0.01f)
        {
            juce::ColourGradient halo (Colours::amber.withAlpha (0.45f * lvl), tube.getCentreX(), tube.getCentreY() + tube.getHeight() * 0.15f,
                                       Colours::amber.withAlpha (0.0f), tube.getRight() + 10, tube.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillEllipse (tube.expanded (12.0f, 6.0f));
        }
        g.setColour (juce::Colour (0xff6f6a60).withAlpha (0.35f));
        g.fillPath (glass);

        // plates
        auto plates = tube.reduced (tube.getWidth() * 0.22f, tube.getHeight() * 0.22f).withTrimmedBottom (tube.getHeight() * 0.02f);
        g.setColour (juce::Colour (0xff3b3b3b));
        g.fillRect (plates.withWidth (plates.getWidth() * 0.18f));
        g.fillRect (plates.withTrimmedLeft (plates.getWidth() * 0.82f));
        g.setColour (juce::Colour (0xff7d7a72));
        g.fillRect (plates.withHeight (2.0f).withY (plates.getY() - 4));

        // filament (orange glow)
        auto fil = plates.reduced (plates.getWidth() * 0.3f, plates.getHeight() * 0.1f);
        const auto hot = juce::Colour (0xffff7a1a).interpolatedWith (juce::Colour (0xffffd27a), lvl);
        g.setColour (juce::Colour (0xff3a1a08).interpolatedWith (hot, juce::jlimit (0.15f, 1.0f, lvl + 0.15f)));
        for (int i = 0; i < 3; ++i)
            g.drawLine (fil.getX() + fil.getWidth() * (0.2f + 0.3f * i), fil.getY(), fil.getX() + fil.getWidth() * (0.2f + 0.3f * i), fil.getBottom(), 1.6f);
        if (lvl > 0.02f)
        {
            juce::ColourGradient core (hot.withAlpha (0.8f * lvl), fil.getCentreX(), fil.getCentreY(), hot.withAlpha (0.0f), fil.getRight() + fil.getWidth(), fil.getCentreY(), true);
            g.setGradientFill (core);
            g.fillEllipse (fil.expanded (fil.getWidth() * 0.9f, fil.getHeight() * 0.3f));
        }
        // glass highlight
        g.setColour (juce::Colours::white.withAlpha (0.28f));
        g.strokePath (glass, juce::PathStrokeType (1.0f));
        g.fillRect (tube.getX() + tube.getWidth() * 0.18f, tube.getY() + tube.getHeight() * 0.15f, 2.0f, tube.getHeight() * 0.5f);

        // glow scale
        g.setColour (juce::Colour (0xff1c1b1a));
        g.fillRoundedRectangle (scale, 2.0f);
        auto inner = scale.reduced (2.5f);
        g.setGradientFill (juce::ColourGradient (Colours::amber.withAlpha (0.9f), inner.getX(), inner.getY(), juce::Colour (0xff3a2410), inner.getX(), inner.getBottom(), false));
        g.fillRect (inner);
        auto yFor = [&] (float v) { return inner.getBottom() - inner.getHeight() * juce::jlimit (0.0f, 1.0f, v); };
        g.setColour (Colours::ink);
        g.fillRect (inner.getX(), yFor (glow.pos) - 1.0f, inner.getWidth(), 2.0f);
        if (refOn)
        {
            juce::Path tri;
            const float y = yFor (refPos);
            tri.addTriangle (scale.getX() - 1, y, scale.getX() - 7, y - 4, scale.getX() - 7, y + 4);
            g.setColour (Colours::brass);
            g.fillPath (tri);
            g.setColour (Colours::brass.darker (0.7f));
            g.strokePath (tri, juce::PathStrokeType (0.5f));
        }
    }

private:
    Ballistics glow;
    float refPos = 0.5f, flicker = 1.0f;
    bool refOn = false, shownRefOn = false;
    juce::Random rnd;
};
} // namespace tf::ui
