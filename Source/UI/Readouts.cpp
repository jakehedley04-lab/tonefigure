#include "Readouts.h"

namespace tf::ui
{
CounterField::CounterField()
{
    addChildComponent (editor);
    editor.setJustification (juce::Justification::centred);
    editor.setFont (Fonts::type (16.0f, true));
    editor.onReturnKey = [this] { editor.setVisible (false); commit (parse (editor.getText())); };
    editor.onEscapeKey = [this] { editor.setVisible (false); };
    editor.onFocusLost = [this] { if (editor.isVisible()) { editor.setVisible (false); commit (parse (editor.getText())); } };
    setTooltip ("Drag up or down (or use the mouse wheel) to set the time. Double-click to type it, e.g. 1:05.5");
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

juce::String CounterField::format (double s)
{
    s = juce::jmax (0.0, s);
    const int m = (int) (s / 60.0);
    const double sec = s - m * 60.0;
    return juce::String (m).paddedLeft ('0', 2) + ":" + juce::String (sec, 1).paddedLeft ('0', 4);
}

double CounterField::parse (const juce::String& t)
{
    if (t.containsChar (':'))
        return t.upToFirstOccurrenceOf (":", false, false).getDoubleValue() * 60.0 + t.fromFirstOccurrenceOf (":", false, false).getDoubleValue();
    return t.getDoubleValue();
}

void CounterField::setValue (double s, double maxS)
{
    enabled = maxS > 0;
    if (! dragging && (std::abs (s - value) > 1.0e-3 || std::abs (maxS - maxValue) > 1.0e-3))
    {
        value = s; maxValue = maxS;
        repaint();
    }
}

void CounterField::commit (double v)
{
    value = juce::jlimit (0.0, juce::jmax (0.0, maxValue), v);
    repaint();
    if (onCommit) onCommit (value);
}

void CounterField::mouseDown (const juce::MouseEvent&) { dragStart = value; dragging = enabled; }
void CounterField::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    value = juce::jlimit (0.0, maxValue, dragStart - e.getDistanceFromDragStartY() * 0.25);
    repaint();
}
void CounterField::mouseUp (const juce::MouseEvent& e)
{
    if (dragging && e.getDistanceFromDragStart() > 2) { dragging = false; commit (value); }
    dragging = false;
}
void CounterField::mouseDoubleClick (const juce::MouseEvent&)
{
    if (! enabled) return;
    editor.setText (format (value), false);
    editor.setVisible (true);
    editor.grabKeyboardFocus();
    editor.selectAll();
}
void CounterField::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    if (! enabled) return;
    commit (value + (w.deltaY > 0 ? 1.0 : -1.0));
}

void CounterField::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.fillRoundedRectangle (r.translated (0.8f, 1.2f), 3.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3836), r.getX(), r.getY(), juce::Colour (0xff0d0d0d), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 3.0f);
    const auto txt = format (value);
    auto inner = r.reduced (3.0f);
    const float cw = inner.getWidth() / (float) txt.length();
    for (int i = 0; i < txt.length(); ++i)
    {
        auto cell = juce::Rectangle<float> (inner.getX() + cw * i, inner.getY(), cw, inner.getHeight()).reduced (0.6f, 0);
        const auto ch = txt.substring (i, i + 1);
        const bool sep = ch == ":" || ch == ".";
        if (! sep)
        {
            // number drum with a curved shading
            juce::ColourGradient drum (juce::Colour (0xff060606), cell.getX(), cell.getY(), juce::Colour (0xff060606), cell.getX(), cell.getBottom(), false);
            drum.addColour (0.5, juce::Colour (0xff2c2b29));
            g.setGradientFill (drum);
            g.fillRect (cell);
        }
        g.setColour (enabled ? juce::Colour (0xfff2eee3) : juce::Colour (0xff77736b));
        g.setFont (Fonts::type (inner.getHeight() * 0.78f, true));
        g.drawText (ch, cell, juce::Justification::centred);
    }
}
} // namespace tf::ui
