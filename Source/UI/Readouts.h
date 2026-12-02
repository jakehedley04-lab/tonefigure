#pragma once
#include "Style.h"

namespace tf::ui
{
/** Amber glowing digit window (Nixie-style) for LUFS and match readouts. */
class DigitWindow : public juce::Component, public juce::SettableTooltipClient
{
public:
    DigitWindow() = default;
    void setText (const juce::String& t, bool lit = true)
    {
        if (t != text || lit != on) { text = t; on = lit; repaint(); }
    }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillRoundedRectangle (r.translated (0.8f, 1.2f), 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3836), r.getX(), r.getY(), juce::Colour (0xff0d0d0d), r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);
        auto w = r.reduced (3.0f);
        g.setColour (juce::Colour (0xff120a05));
        g.fillRect (w);
        const auto c = on ? Colours::amber : Colours::amber.withAlpha (0.25f);
        g.setFont (Fonts::serif (w.getHeight() * 0.78f, true));
        if (on)
        {
            g.setColour (c.withAlpha (0.25f));
            g.drawText (text, w.translated (0, 0.5f).expanded (1.0f), juce::Justification::centred);
        }
        g.setColour (c);
        g.drawText (text, w, juce::Justification::centred);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f), w.getX(), w.getY(), juce::Colours::transparentWhite, w.getX(), w.getCentreY(), false));
        g.fillRect (w);
    }
private:
    juce::String text { "--.-" };
    bool on = false;
};

/**
    Mechanical counter (mm:ss.s) for the reference section start / end.
    Drag up/down or use the mouse wheel to change it; double-click to type a time.
*/
class CounterField : public juce::Component, public juce::SettableTooltipClient
{
public:
    CounterField();
    void setValue (double seconds, double maxSeconds);
    double getValue() const { return value; }
    std::function<void (double)> onCommit;

    void paint (juce::Graphics&) override;
    void resized() override { editor.setBounds (getLocalBounds()); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

    static juce::String format (double s);
    static double parse (const juce::String& s);

private:
    void commit (double v);
    juce::TextEditor editor;
    double value = 0, maxValue = 0, dragStart = 0;
    bool dragging = false, enabled = false;
};
} // namespace tf::ui
