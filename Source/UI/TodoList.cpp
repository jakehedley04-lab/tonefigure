#include "TodoList.h"

namespace tf::ui
{
TodoList::TodoList() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

void TodoList::setItems (const std::vector<TodoItem>& items, std::function<bool (const juce::String&)> isChecked, const juce::String& emptyText)
{
    juce::String sig = emptyText;
    std::vector<Row> next;
    for (size_t i = 0; i < items.size() && (int) i < maxRows; ++i)
    {
        Row r { items[i], isChecked (items[i].key) };
        sig << r.item.key << r.item.action << (r.checked ? "1" : "0");
        next.push_back (r);
    }
    if (sig != lastSignature)
    {
        rows = std::move (next);
        empty = emptyText;
        lastSignature = sig;
        repaint();
    }
}

juce::Rectangle<float> TodoList::rowBounds (int i) const
{
    auto r = getLocalBounds().toFloat().reduced (10.0f, 6.0f);
    r.removeFromTop (20.0f);
    const float h = r.getHeight() / (float) maxRows;
    return { r.getX(), r.getY() + h * (float) i, r.getWidth(), h };
}

int TodoList::rowAt (int y) const
{
    for (int i = 0; i < (int) rows.size(); ++i)
        if (rowBounds (i).contains (rowBounds (i).getCentreX(), (float) y)) return i;
    return -1;
}

void TodoList::mouseUp (const juce::MouseEvent& e)
{
    const int i = rowAt (e.y);
    if (i >= 0 && e.mouseWasClicked())
    {
        rows[(size_t) i].checked = ! rows[(size_t) i].checked;
        if (onToggle) onToggle (rows[(size_t) i].item.key, rows[(size_t) i].checked);
        lastSignature.clear();
        repaint();
    }
}

juce::String TodoList::getTooltip()
{
    const int i = rowAt (getMouseXYRelative().y);
    if (i < 0) return "Your to-do list: the fixes that will make the biggest difference, in order. Click an item to tick it off.";
    return rows[(size_t) i].item.difference + "\n" + rows[(size_t) i].item.action;
}

void TodoList::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    // paper strip with a faint shadow and sprocket-like punch holes
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillRect (r.translated (1.0f, 2.0f));
    g.setGradientFill (juce::ColourGradient (Colours::paper, r.getX(), r.getY(), Colours::paper.darker (0.06f), r.getX(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (Colours::printRed.withAlpha (0.25f));
    g.drawVerticalLine ((int) r.getX() + 34, r.getY(), r.getBottom());
    for (float y = r.getY() + 8; y < r.getBottom() - 4; y += 16)
    {
        g.setColour (Colours::recess.darker (0.1f));
        g.fillEllipse (r.getX() + 6, y, 6, 6);
    }

    auto head = r.reduced (40.0f, 4.0f).removeFromTop (18.0f);
    g.setColour (Colours::printRed);
    g.setFont (Fonts::type (13.0f, true));
    g.drawText ("TO-DO  (BIGGEST DIFFERENCE FIRST)", head, juce::Justification::centredLeft);

    g.setFont (Fonts::type (12.5f, false));
    if (rows.empty())
    {
        g.setColour (Colours::ink.withAlpha (0.65f));
        g.drawFittedText (empty, rowBounds (1).withTrimmedLeft (30).toNearestInt(), juce::Justification::centredLeft, 2);
        return;
    }
    for (int i = 0; i < (int) rows.size(); ++i)
    {
        const auto& row = rows[(size_t) i];
        auto b = rowBounds (i);
        auto box = b.removeFromLeft (30.0f).withSizeKeepingCentre (12.0f, 12.0f).translated (2, 0);
        g.setColour (Colours::ink.withAlpha (0.8f));
        g.drawRect (box, 1.0f);
        if (row.checked)
        {
            // small inked tick, slightly overshooting the box like a hand/typewriter mark
            juce::Path tick;
            tick.startNewSubPath (box.getX() + 1.5f, box.getCentreY());
            tick.lineTo (box.getX() + box.getWidth() * 0.42f, box.getBottom() - 1.5f);
            tick.lineTo (box.getRight() + 2.5f, box.getY() - 2.5f);
            g.setColour (Colours::ink);
            g.strokePath (tick, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setFont (Fonts::type (12.5f, row.checked ? false : true));
        g.setColour (Colours::ink.withAlpha (row.checked ? 0.38f : 0.9f));
        const auto line = juce::String (i + 1) + ". " + row.item.title.toUpperCase() + " - " + row.item.action;
        g.drawFittedText (line, b.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        if (row.checked)
            g.drawHorizontalLine ((int) b.getCentreY(), b.getX(), b.getX() + juce::jmin (b.getWidth(), 7.2f * (float) line.length()));
    }
}
} // namespace tf::ui
