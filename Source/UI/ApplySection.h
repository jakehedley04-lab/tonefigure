#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Style.h"
#include "LampButton.h"

namespace tf::ui
{
/** The (deliberately smaller) auto-fix section: APPLY, AMOUNT, EQ/WIDTH/COMP, OUTPUT TRIM, BYPASS. */
class ApplySection : public juce::Component
{
public:
    explicit ApplySection (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    LampButton apply { "APPLY", Colours::amber }, eq { "EQ" }, width { "WIDTH" }, comp { "COMP" }, bypass { "BYPASS", juce::Colour (0xffff6b4a) };
    juce::Slider amount, trim;
    std::unique_ptr<BA> aApply, aEq, aWidth, aComp, aBypass;
    std::unique_ptr<SA> aAmount, aTrim;
    CachedLayer face;
};
} // namespace tf::ui
