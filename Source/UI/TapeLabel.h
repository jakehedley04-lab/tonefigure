#pragma once
#include "Style.h"

namespace tf::ui
{
/** A cream paper label "stuck on the panel" carrying one short plain-English instruction. */
class TapeLabel : public juce::Component
{
public:
    TapeLabel() { setInterceptsMouseClicks (false, false); }

    void setText (const juce::String& t)
    {
        if (t != text) { text = t; repaint(); }
    }
    void setDim (bool d) { if (d != dim) { dim = d; repaint(); } }
    void setFontHeight (float h) { fontHeight = h; repaint(); }
    void setAngle (float radians) { angle = radians; repaint(); }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat().reduced (2.0f, 2.0f);
        juce::Path strip;
        // slightly torn / cut ends
        const float notch = 2.5f;
        strip.startNewSubPath (r.getX() + 1, r.getY());
        strip.lineTo (r.getRight() - 1, r.getY());
        for (int i = 0; i <= 4; ++i)
            strip.lineTo (r.getRight() - (i % 2 ? notch : 0.0f), r.getY() + r.getHeight() * (float) i / 4.0f);
        strip.lineTo (r.getX() + 1, r.getBottom());
        for (int i = 4; i >= 0; --i)
            strip.lineTo (r.getX() + (i % 2 ? notch : 0.0f), r.getY() + r.getHeight() * (float) i / 4.0f);
        strip.closeSubPath();

        const auto tr = juce::AffineTransform::rotation (angle, r.getCentreX(), r.getCentreY());
        g.setColour (juce::Colours::black.withAlpha (0.22f));
        g.fillPath (strip, tr.translated (0.8f, 1.4f));
        g.setGradientFill (juce::ColourGradient (Colours::paper, r.getX(), r.getY(), Colours::paper.darker (0.08f), r.getX(), r.getBottom(), false));
        g.fillPath (strip, tr);
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.strokePath (strip, juce::PathStrokeType (0.6f), tr);

        g.saveState();
        g.addTransform (tr);
        g.setColour (dim ? Colours::ink.withAlpha (0.4f) : Colours::ink.withAlpha (0.88f));
        g.setFont (Fonts::type (fontHeight, true));
        g.drawFittedText (text.toUpperCase(), r.reduced (6.0f, 2.0f).toNearestInt(), juce::Justification::centred, 3, 0.8f);
        g.restoreState();
    }

private:
    juce::String text;
    float fontHeight = 11.5f, angle = 0.0f;
    bool dim = false;
};
} // namespace tf::ui
