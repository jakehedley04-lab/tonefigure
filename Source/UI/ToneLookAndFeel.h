#pragma once
#include "Style.h"

namespace tf::ui
{
/** Bakelite knobs with printed scales, vintage tooltips and typewriter text fields. */
class ToneLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ToneLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
    void drawTooltip (juce::Graphics&, const juce::String& text, int width, int height) override;

    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int, int, juce::TextEditor&) override {}
};
} // namespace tf::ui
