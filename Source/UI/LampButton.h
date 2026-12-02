#pragma once
#include "Style.h"

namespace tf::ui
{
/** Square, chunky push button whose translucent cap lights warm white / amber when on. */
class LampButton : public juce::Button
{
public:
    LampButton (const juce::String& name, juce::Colour litColour = juce::Colour (0xfffff1cf), bool labelBelow = true)
        : juce::Button (name), lit (litColour), below (labelBelow)
    {
        setClickingTogglesState (true);
    }

    void setLabelVisible (bool b) { below = b; repaint(); }
    void setLitColour (juce::Colour c) { lit = c; repaint(); }

    void paintButton (juce::Graphics& g, bool over, bool down) override
    {
        auto r = getLocalBounds().toFloat();
        juce::Rectangle<float> textArea;
        if (below) textArea = r.removeFromBottom (juce::jmin (16.0f, r.getHeight() * 0.3f));
        const float s = juce::jmin (r.getWidth(), r.getHeight()) - 4.0f;
        auto cap = juce::Rectangle<float> (s, s).withCentre (r.getCentre());

        // housing
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (cap.expanded (3).translated (0.8f, 1.5f), 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3a38), cap.getX(), cap.getY(), juce::Colour (0xff111111), cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap.expanded (3), 3.0f);

        // cap (pressed = sits deeper)
        if (down) cap = cap.reduced (0.8f).translated (0, 0.8f);
        const bool on = getToggleState();
        const auto baseOff = juce::Colour (0xff5c5a55);
        const auto top = on ? lit.brighter (0.2f) : baseOff.brighter (over ? 0.25f : 0.12f);
        const auto bottom = on ? lit.darker (0.25f) : baseOff.darker (0.4f);
        if (on)
        {
            juce::ColourGradient halo (lit.withAlpha (0.45f), cap.getCentreX(), cap.getCentreY(), lit.withAlpha (0.0f), cap.getRight() + s * 0.5f, cap.getCentreY(), true);
            g.setGradientFill (halo);
            g.fillEllipse (cap.expanded (s * 0.45f));
        }
        g.setGradientFill (juce::ColourGradient (top, cap.getX(), cap.getY(), bottom, cap.getX(), cap.getBottom(), false));
        g.fillRoundedRectangle (cap, 2.0f);
        // translucent inner glow + surface texture
        if (on)
        {
            juce::ColourGradient inner (juce::Colours::white.withAlpha (0.75f), cap.getCentreX(), cap.getCentreY(), juce::Colours::white.withAlpha (0.0f), cap.getRight(), cap.getBottom(), true);
            g.setGradientFill (inner);
            g.fillRoundedRectangle (cap.reduced (1.0f), 2.0f);
        }
        g.setColour (juce::Colours::white.withAlpha (on ? 0.5f : 0.18f));
        g.fillRoundedRectangle (cap.withHeight (cap.getHeight() * 0.33f).reduced (2.0f, 1.5f), 1.5f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawRoundedRectangle (cap, 2.0f, 0.8f);

        if (below)
            drawPrinted (g, getButtonText(), textArea, Fonts::label (10.5f), juce::Justification::centred, Colours::ink);
    }

private:
    juce::Colour lit;
    bool below = true;
};
} // namespace tf::ui
