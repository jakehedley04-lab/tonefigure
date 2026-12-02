#include "BandColumns.h"

namespace tf::ui
{
BandColumns::BandColumns()
{
    setInterceptsMouseClicks (false, false);
    for (auto& c : cols) { c.pos = c.target = 0.5f; c.riseOmega = c.fallOmega = 12.0f; }
}

void BandColumns::setDiffs (const std::array<float, 10>& d, bool v)
{
    valid = v;
    for (size_t i = 0; i < 10; ++i)
    {
        values[i] = v ? d[i] : 0.0f;
        cols[i].target = 0.5f + 0.5f * juce::jlimit (-1.0f, 1.0f, values[i] / rangeDb);
    }
}

void BandColumns::animate (float dt)
{
    bool moved = false;
    for (auto& c : cols) moved |= c.step (dt);
    if (moved) repaint();
}

juce::Rectangle<float> BandColumns::slotsArea() const
{
    auto r = getLocalBounds().toFloat();
    r.removeFromBottom (juce::jmin (26.0f, r.getHeight() * 0.24f));
    r.removeFromLeft (14.0f);
    return r.reduced (1.0f, 2.0f);
}

juce::Rectangle<float> BandColumns::columnArea (int i) const
{
    const auto s = slotsArea();
    const float w = s.getWidth() / 10.0f;
    return { s.getX() + w * (float) i, s.getY(), w, s.getHeight() };
}

void BandColumns::paint (juce::Graphics& g)
{
    face.draw (g, getWidth(), getHeight(), [this] (juce::Graphics& fg)
    {
        const auto s = slotsArea();
        // "+" / "-" printed beside the bank
        drawPrinted (fg, "+", juce::Rectangle<float> (0, s.getY(), 14, 14), Fonts::label (12.0f));
        drawPrinted (fg, "-", juce::Rectangle<float> (0, s.getBottom() - 14, 14, 14), Fonts::label (12.0f));
        drawPrinted (fg, "0", juce::Rectangle<float> (0, s.getCentreY() - 7, 14, 14), Fonts::label (9.0f, false));

        fg.setColour (juce::Colour (0xff181716));
        fg.fillRoundedRectangle (s.expanded (2.0f), 3.0f);
        const auto& areas = frequencyAreas();
        for (int i = 0; i < 10; ++i)
        {
            auto c = columnArea (i).reduced (1.5f, 1.0f);
            fg.setColour (juce::Colour (0xff2b2622));
            fg.fillRoundedRectangle (c, 1.5f);
            // fine scale marks every 2 dB
            fg.setColour (juce::Colours::white.withAlpha (0.08f));
            for (int k = -3; k <= 3; ++k)
                fg.drawHorizontalLine ((int) (c.getCentreY() - k * c.getHeight() / 8.0f), c.getX() + 1, c.getRight() - 1);

            auto lbl = juce::Rectangle<float> (columnArea (i).getX() - 3, getHeight() - juce::jmin (26.0f, getHeight() * 0.24f),
                                               columnArea (i).getWidth() + 6, juce::jmin (26.0f, getHeight() * 0.24f));
            const float fh = juce::jlimit (6.0f, 10.0f, columnArea (i).getWidth() * 0.32f);
            drawPrinted (fg, areas[(size_t) i].name, lbl.removeFromTop (lbl.getHeight() * 0.5f), Fonts::label (fh).withHorizontalScale (0.7f));
            drawPrinted (fg, areas[(size_t) i].hzLabel, lbl, Fonts::label (fh * 0.85f, false).withHorizontalScale (0.65f), juce::Justification::centred, Colours::printRed);
        }
        // centre line = same as reference
        fg.setColour (Colours::brass);
        fg.drawHorizontalLine ((int) s.getCentreY(), s.getX() - 2, s.getRight() + 2);
    });

    for (int i = 0; i < 10; ++i)
    {
        auto c = columnArea (i).reduced (2.5f, 2.0f);
        const float cy = c.getCentreY();
        const float y = c.getY() + (1.0f - cols[(size_t) i].pos) * c.getHeight();
        const bool close = std::abs (values[(size_t) i]) < 1.0f;
        const auto col = ! valid ? juce::Colour (0xff6b5a40) : close ? Colours::green : Colours::amber;
        auto bar = juce::Rectangle<float>::leftTopRightBottom (c.getX(), juce::jmin (y, cy), c.getRight(), juce::jmax (y, cy));
        if (bar.getHeight() < 1.0f) bar = bar.withSizeKeepingCentre (bar.getWidth(), 1.0f);
        // glow + light
        g.setColour (col.withAlpha (0.25f));
        g.fillRect (bar.expanded (1.5f, 1.0f));
        g.setGradientFill (juce::ColourGradient (col.brighter (0.4f), bar.getCentreX(), bar.getCentreY(), col.darker (0.3f), bar.getX(), bar.getCentreY(), true));
        g.fillRect (bar);
        // slider-needle cap
        g.setColour (juce::Colour (0xfff2efe8));
        g.fillRect (c.getX() - 1.0f, y - 1.0f, c.getWidth() + 2.0f, 2.0f);
    }
}
} // namespace tf::ui
