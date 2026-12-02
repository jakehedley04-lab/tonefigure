#pragma once
#include "Style.h"
#include "Analysis/AnalysisSnapshot.h"

namespace tf::ui
{
/**
    Graphic-EQ style bank of 10 light columns, one per frequency area.
    The centre line = "same as reference". A column rises above the line
    where your mix has too much and drops below where it has too little.
*/
class BandColumns : public juce::Component
{
public:
    BandColumns();
    void setDiffs (const std::array<float, 10>& diffDb, bool valid);
    void animate (float dt);
    void paint (juce::Graphics&) override;
    void resized() override { face.invalidate(); }

    static constexpr float rangeDb = 8.0f;

private:
    juce::Rectangle<float> columnArea (int i) const;
    juce::Rectangle<float> slotsArea() const;
    std::array<Ballistics, 10> cols;
    std::array<float, 10> values {};
    bool valid = false;
    CachedLayer face;
};
} // namespace tf::ui
