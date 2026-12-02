#include "ToneLookAndFeel.h"

namespace tf::ui
{
ToneLookAndFeel::ToneLookAndFeel()
{
    setColour (juce::TooltipWindow::textColourId, Colours::ink);
    setColour (juce::TextEditor::textColourId, Colours::amber);
    setColour (juce::TextEditor::highlightColourId, Colours::amber.withAlpha (0.3f));
    setColour (juce::CaretComponent::caretColourId, Colours::amber);
}

void ToneLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                        float startAngle, float endAngle, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const auto c = bounds.getCentre().translated (0, 2.0f);
    const float outer = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float rKnob = outer * 0.64f;

    // ---- printed scale around the knob ----
    auto labels = juce::StringArray::fromTokens (s.getProperties().getWithDefault ("scale", "0,10,20,30,40,50,60,70,80,90,100").toString(), ",", "");
    const int n = juce::jmax (2, labels.size());
    for (int i = 0; i < n; ++i)
    {
        const float t = (float) i / (float) (n - 1);
        const float a = startAngle + t * (endAngle - startAngle);
        const auto dir = juce::Point<float> (std::sin (a), -std::cos (a));
        g.setColour (Colours::ink);
        g.drawLine (juce::Line<float> (c + dir * (rKnob + 3.0f), c + dir * (rKnob + 7.0f)), 1.1f);
        const auto tp = c + dir * (rKnob + 14.0f);
        drawPrinted (g, labels[i], juce::Rectangle<float> (26, 11).withCentre (tp), Fonts::label (9.5f, false));
    }
    for (int i = 0; i < (n - 1) * 2; ++i) // minor ticks
    {
        const float a = startAngle + ((float) i + 0.5f) / (float) ((n - 1) * 2) * (endAngle - startAngle);
        const auto dir = juce::Point<float> (std::sin (a), -std::cos (a));
        g.setColour (Colours::ink.withAlpha (0.6f));
        g.drawLine (juce::Line<float> (c + dir * (rKnob + 3.0f), c + dir * (rKnob + 5.0f)), 0.7f);
    }

    // ---- drop shadow ----
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (c.x - rKnob + 1.5f, c.y - rKnob + 3.0f, rKnob * 2, rKnob * 2);

    // ---- skirt with ridges (bakelite) ----
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3836), c.x, c.y - rKnob, juce::Colour (0xff080808), c.x, c.y + rKnob, false));
    g.fillEllipse (c.x - rKnob, c.y - rKnob, rKnob * 2, rKnob * 2);
    const float angle = startAngle + pos * (endAngle - startAngle);
    for (int i = 0; i < 28; ++i)
    {
        const float a = angle + (float) i * juce::MathConstants<float>::twoPi / 28.0f;
        const auto dir = juce::Point<float> (std::sin (a), -std::cos (a));
        g.setColour (juce::Colours::white.withAlpha (0.06f + 0.06f * std::max (0.0f, -dir.y)));
        g.drawLine (juce::Line<float> (c + dir * (rKnob * 0.80f), c + dir * (rKnob - 0.8f)), 1.2f);
    }

    // ---- cap ----
    const float rCap = rKnob * 0.74f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4c4a47), c.x - rCap * 0.4f, c.y - rCap * 0.6f, juce::Colour (0xff0d0d0d), c.x + rCap * 0.5f, c.y + rCap, true));
    g.fillEllipse (c.x - rCap, c.y - rCap, rCap * 2, rCap * 2);
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.fillEllipse (c.x - rCap * 0.6f, c.y - rCap * 0.8f, rCap * 0.9f, rCap * 0.5f);
    g.setColour (juce::Colours::black);
    g.drawEllipse (c.x - rCap, c.y - rCap, rCap * 2, rCap * 2, 0.8f);

    // ---- white indicator line ----
    const auto dir = juce::Point<float> (std::sin (angle), -std::cos (angle));
    g.setColour (juce::Colour (0xfff4f1ea));
    g.drawLine (juce::Line<float> (c + dir * (rKnob * 0.25f), c + dir * (rKnob * 0.97f)), 2.4f);
}

juce::Rectangle<int> ToneLookAndFeel::getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> area)
{
    juce::AttributedString s;
    s.append (tip, Fonts::type (13.0f), Colours::ink);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, 300.0f);
    const int w = (int) tl.getWidth() + 22, h = (int) tl.getHeight() + 16;
    return juce::Rectangle<int> (pos.x > area.getCentreX() ? pos.x - (w + 12) : pos.x + 18,
                                 pos.y > area.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h).constrainedWithin (area);
}

void ToneLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height)
{
    auto r = juce::Rectangle<float> (0, 0, (float) width, (float) height);
    g.setColour (Colours::paper);
    g.fillRect (r);
    g.setColour (Colours::printRed);
    g.drawRect (r.reduced (2.0f), 1.0f);
    g.drawRect (r, 1.0f);
    juce::AttributedString s;
    s.append (text, Fonts::type (13.0f), Colours::ink);
    s.setJustification (juce::Justification::topLeft);
    juce::TextLayout tl;
    tl.createLayoutWithBalancedLineLengths (s, (float) width - 22.0f);
    tl.draw (g, r.reduced (11.0f, 8.0f));
}

void ToneLookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (juce::Colour (0xff121110));
    g.fillRect (0, 0, w, h);
}
} // namespace tf::ui
