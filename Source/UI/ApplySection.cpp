#include "ApplySection.h"
#include "Common/Params.h"

namespace tf::ui
{
ApplySection::ApplySection (juce::AudioProcessorValueTreeState& s)
{
    for (auto* b : { &apply, &eq, &width, &comp, &bypass })
        addAndMakeVisible (*b);
    for (auto* k : { &amount, &trim })
    {
        k->setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        k->setRotaryParameters (juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        addAndMakeVisible (*k);
    }
    amount.getProperties().set ("scale", "0,10,20,30,40,50,60,70,80,90,100");
    trim.getProperties().set ("scale", "-12,-6,0,+6,+12");
    amount.setDoubleClickReturnValue (true, 60.0);
    trim.setDoubleClickReturnValue (true, 0.0);
    amount.setTextValueSuffix (" %");
    trim.setTextValueSuffix (" dB");
    amount.setPopupDisplayEnabled (true, true, this);
    trim.setPopupDisplayEnabled (true, true, this);

    apply.setTooltip ("Applies the safe fixes (Match EQ, width per band, gentle glue compression) with automatic volume matching. Press again to turn them off.");
    amount.setTooltip ("How strongly the fixes are applied. 60% is a sensible start.");
    eq.setTooltip ("Match EQ on/off (up to 10 gentle EQ bands, max 6 dB each).");
    width.setTooltip ("Width per band on/off (bass is never made wider).");
    comp.setTooltip ("Glue compressor on/off (max 4 dB of gain reduction).");
    trim.setTooltip ("Output volume trim.");
    bypass.setTooltip ("Bypass the fixes for a quick before/after comparison.");

    using namespace tf::ParamIDs;
    aApply  = std::make_unique<BA> (s, ParamIDs::apply, apply);
    aEq     = std::make_unique<BA> (s, eqOn, eq);
    aWidth  = std::make_unique<BA> (s, widthOn, width);
    aComp   = std::make_unique<BA> (s, compOn, comp);
    aBypass = std::make_unique<BA> (s, ParamIDs::bypass, bypass);
    aAmount = std::make_unique<SA> (s, ParamIDs::amount, amount);
    aTrim   = std::make_unique<SA> (s, ParamIDs::trim, trim);
}

void ApplySection::resized()
{
    auto r = getLocalBounds().reduced (4, 2);
    r.removeFromTop (16);
    apply.setBounds (r.removeFromLeft (62).withSizeKeepingCentre (60, 72));
    amount.setBounds (r.removeFromLeft (90).withTrimmedBottom (12));
    auto toggles = r.removeFromLeft (114).withSizeKeepingCentre (114, 58);
    for (auto* b : { &eq, &width, &comp })
        b->setBounds (toggles.removeFromLeft (38).reduced (2, 0));
    trim.setBounds (r.removeFromLeft (90).withTrimmedBottom (12));
    bypass.setBounds (r.withSizeKeepingCentre (juce::jmin (60, r.getWidth()), 64));
}

void ApplySection::paint (juce::Graphics& g)
{
    face.draw (g, getWidth(), getHeight(), [this] (juce::Graphics& fg)
    {
        auto r = getLocalBounds().toFloat();
        drawPrinted (fg, "AUTO FIX", r.removeFromTop (16).withTrimmedLeft (8), Fonts::label (11.5f), juce::Justification::centredLeft, Colours::printRed);
        fg.setColour (Colours::printRed.withAlpha (0.7f));
        fg.drawHorizontalLine (9, 70.0f, (float) getWidth() - 8.0f);
        auto lab = [&] (juce::Component& c, const juce::String& t)
        {
            drawPrinted (fg, t, juce::Rectangle<float> ((float) c.getX() - 10, (float) c.getBottom() - 2, (float) c.getWidth() + 20, 14), Fonts::label (10.5f));
        };
        lab (amount, "AMOUNT");
        lab (trim, "OUTPUT TRIM");
        drawPrinted (fg, "FIXES", juce::Rectangle<float> ((float) eq.getX(), (float) eq.getY() - 14, 114, 12), Fonts::label (9.5f, false));
    });
}
} // namespace tf::ui
