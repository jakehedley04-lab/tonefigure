#include "FocusView.h"

namespace tf::ui
{
FocusView::FocusView()
{
    close.setClickingTogglesState (false);
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
}

void FocusView::show (int id, const AnalysisSnapshot& s, float hopSec)
{
    view = createModuleView (id, true);
    view->setHopSeconds (hopSec);
    addAndMakeVisible (*view);
    title = moduleInfo (id).name;
    explain = moduleInfo (id).explain;
    resized();
    setData (s);
}

void FocusView::setData (const AnalysisSnapshot& s)
{
    if (view == nullptr) return;
    view->setData (s);
    const auto& m = s.modules[(size_t) view->getModuleId()];
    hasData = s.compared;
    approx = m.approximate;
    score = m.score;
    status = hasData ? statusText (m.status) : juce::String ("--");
    mixText = hasData ? m.mixValue : juce::String ("--");
    refText = s.hasReference && hasData ? m.refValue : juce::String ("--");
    diffText = hasData ? m.diffValue : juce::String ("--");
    difference = hasData ? m.difference : juce::String (! s.hasReference ? "Load a reference track to begin." : "Play your mix to compare.");
    action = hasData ? m.action : juce::String();
    repaint (cardArea);
}

void FocusView::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto top = r.removeFromTop (36);
    close.setBounds (top.removeFromRight (70).withSizeKeepingCentre (64, 34).translated (0, 4));
    r.removeFromTop (6);
    cardArea = r.removeFromRight (r.getWidth() * 2 / 5).reduced (6, 0);
    if (view) view->setBounds (r.reduced (8, 4));
}

void FocusView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    drawBrushedMetal (g, r, Colours::panel, 77);
    drawRecessedPanel (g, r.reduced (6.0f));
    drawPrinted (g, title, r.reduced (24, 14).removeFromTop (30), Fonts::label (22.0f), juce::Justification::centredLeft, Colours::ink);
    if (approx)
        drawPrinted (g, "(APPROXIMATE ESTIMATE)", r.reduced (24, 14).removeFromTop (30).withTrimmedLeft (380), Fonts::label (13.0f), juce::Justification::centredLeft, Colours::redZone);

    // typewritten paper card with the numbers and the explanation
    auto c = cardArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (c.translated (1.5f, 2.5f));
    g.setColour (Colours::paper);
    g.fillRect (c);
    auto t = c.reduced (16.0f, 12.0f);
    auto line = [&] (const juce::String& label, const juce::String& value, juce::Colour col)
    {
        auto row = t.removeFromTop (22.0f);
        g.setFont (Fonts::type (13.0f, true));
        g.setColour (Colours::printRed);
        g.drawText (label, row.removeFromLeft (118.0f), juce::Justification::centredLeft);
        g.setFont (Fonts::type (13.0f));
        g.setColour (col);
        g.drawFittedText (value, row.toNearestInt(), juce::Justification::centredLeft, 2, 0.7f);
    };
    line ("MATCH", hasData ? juce::String ((int) std::round (score)) + "%  (" + status + ")" : status, Colours::ink);
    line ("YOUR MIX", mixText, Colours::ink);
    line ("REFERENCE", refText, Colours::ink);
    line ("DIFFERENCE", diffText, Colours::ink);
    t.removeFromTop (8);
    g.setColour (Colours::printRed.withAlpha (0.4f));
    g.drawHorizontalLine ((int) t.getY(), t.getX(), t.getRight());
    t.removeFromTop (8);

    auto para = [&] (const juce::String& head, const juce::String& body, float maxH)
    {
        if (body.isEmpty()) return;
        g.setFont (Fonts::type (13.0f, true));
        g.setColour (Colours::printRed);
        g.drawText (head, t.removeFromTop (18.0f), juce::Justification::centredLeft);
        juce::AttributedString as;
        as.append (body, Fonts::type (13.0f), Colours::ink);
        juce::TextLayout tl;
        tl.createLayout (as, t.getWidth());
        const float h = juce::jmin (maxH, tl.getHeight());
        tl.draw (g, t.removeFromTop (h));
        t.removeFromTop (8.0f);
    };
    para ("WHAT'S DIFFERENT", difference, 70.0f);
    para ("WHAT TO DO", action, 90.0f);
    para ("HOW IT WORKS", explain, t.getHeight());
}
} // namespace tf::ui
