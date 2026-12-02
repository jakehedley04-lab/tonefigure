#pragma once
#include "Style.h"

namespace tf::ui
{
/** Small round jewel indicator lamp (amber / green / red) with an optional printed label. */
class Lamp : public juce::Component
{
public:
    enum class LabelPos { None, Below, Right, Left };

    explicit Lamp (juce::Colour c = Colours::amber, juce::String text = {}, LabelPos lp = LabelPos::Below)
        : colour (c), label (std::move (text)), labelPos (lp)
    {
        setInterceptsMouseClicks (false, false);
        if (label.isEmpty()) labelPos = LabelPos::None;
    }

    void setLevel (float newLevel)
    {
        newLevel = juce::jlimit (0.0f, 1.0f, newLevel);
        if (std::abs (newLevel - level) > 0.02f || (newLevel == 0.0f && level != 0.0f))
        {
            level = newLevel;
            repaint();
        }
    }
    float getLevel() const { return level; }
    void setColour (juce::Colour c) { if (c != colour) { colour = c; repaint(); } }
    void setLabel (const juce::String& s) { label = s; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        juce::Rectangle<float> jewelArea = r, textArea;
        const float d = juce::jmin (16.0f, labelPos == LabelPos::Below ? r.getHeight() * 0.55f : r.getHeight());
        if (labelPos == LabelPos::Below)      { jewelArea = r.removeFromTop (d + 4); textArea = r; }
        else if (labelPos == LabelPos::Right) { jewelArea = r.removeFromLeft (d + 6); textArea = r; }
        else if (labelPos == LabelPos::Left)  { jewelArea = r.removeFromRight (d + 6); textArea = r; }

        const auto c = jewelArea.getCentre();
        const float rad = d * 0.5f;

        if (level > 0.01f) // soft glow halo
        {
            juce::ColourGradient halo (colour.withAlpha (0.55f * level), c.x, c.y, colour.withAlpha (0.0f), c.x + rad * 2.2f, c.y, true);
            g.setGradientFill (halo);
            g.fillEllipse (c.x - rad * 2.2f, c.y - rad * 2.2f, rad * 4.4f, rad * 4.4f);
        }
        // chrome bezel
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeeeeee), c.x - rad, c.y - rad, juce::Colour (0xff6a6a6a), c.x + rad, c.y + rad, false));
        g.fillEllipse (c.x - rad, c.y - rad, rad * 2, rad * 2);
        // jewel
        const float jr = rad * 0.74f;
        const auto off = colour.darker (2.2f).withSaturation (colour.getSaturation() * 0.6f);
        const auto on = colour.interpolatedWith (juce::Colours::white, 0.35f * level);
        juce::ColourGradient jg (off.interpolatedWith (on, level).brighter (0.3f * level), c.x - jr * 0.3f, c.y - jr * 0.3f,
                                 off.interpolatedWith (colour.darker (0.3f), level), c.x + jr, c.y + jr, true);
        g.setGradientFill (jg);
        g.fillEllipse (c.x - jr, c.y - jr, jr * 2, jr * 2);
        // facets / specular
        g.setColour (juce::Colours::white.withAlpha (0.35f + 0.3f * level));
        g.fillEllipse (c.x - jr * 0.55f, c.y - jr * 0.65f, jr * 0.6f, jr * 0.42f);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.drawEllipse (c.x - jr, c.y - jr, jr * 2, jr * 2, 0.7f);

        if (labelPos != LabelPos::None)
        {
            const auto just = labelPos == LabelPos::Below ? juce::Justification::centredTop
                            : labelPos == LabelPos::Right ? juce::Justification::centredLeft : juce::Justification::centredRight;
            drawPrinted (g, label, textArea, Fonts::label (juce::jmin (10.5f, getHeight() * 0.42f)), just, Colours::ink);
        }
    }

private:
    juce::Colour colour;
    juce::String label;
    LabelPos labelPos = LabelPos::None;
    float level = 0.0f;
};
} // namespace tf::ui
