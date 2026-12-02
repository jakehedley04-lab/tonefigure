#include "ChartRecorder.h"

namespace tf::ui
{
ChartRecorder::ChartRecorder()
{
    setInterceptsMouseClicks (false, false);
    low.fill (-100.0f);
}

void ChartRecorder::pushLive (const LiveFrame& f)
{
    low[(size_t) writePos] = f.lowDb;
    kick[(size_t) writePos] = f.kick;
    writePos = (writePos + 1) % historySize;
    count = juce::jmin (count + 1, historySize);
    changed = true;
}

void ChartRecorder::animate (float)
{
    // auto range: follow the loudest recent bass
    float mx = -100.0f;
    for (int i = 0; i < count; ++i) mx = juce::jmax (mx, low[(size_t) i]);
    const float target = juce::jlimit (-60.0f, 0.0f, mx + 3.0f);
    topDb += (target - topDb) * 0.05f;
    if (changed) { repaint(); changed = false; }
}

void ChartRecorder::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (3.0f);
    auto paper = r.reduced (4.0f, 3.0f);
    face.draw (g, getWidth(), getHeight(), [&] (juce::Graphics& fg)
    {
        // the recorder housing
        fg.setColour (juce::Colours::black.withAlpha (0.3f));
        fg.fillRoundedRectangle (r.translated (1, 2), 4.0f);
        fg.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4846), r.getX(), r.getY(), juce::Colour (0xff141413), r.getX(), r.getBottom(), false));
        fg.fillRoundedRectangle (r, 4.0f);
    });

    const int visible = juce::jmin (count, historySize);
    const float dx = paper.getWidth() / (float) (historySize - 1);
    // scrolling paper with faint red grid
    g.setColour (Colours::paper);
    g.fillRect (paper);
    g.saveState();
    g.reduceClipRegion (paper.toNearestInt());
    const float gridStep = paper.getWidth() / 8.0f;
    const float offset = std::fmod ((float) writePos * dx, gridStep);
    g.setColour (Colours::printRed.withAlpha (0.16f));
    for (float x = paper.getRight() - offset; x > paper.getX(); x -= gridStep)
        g.drawVerticalLine ((int) x, paper.getY(), paper.getBottom());
    for (int i = 1; i < 6; ++i)
        g.drawHorizontalLine ((int) (paper.getY() + paper.getHeight() * i / 6.0f), paper.getX(), paper.getRight());

    const float rangeDb = 36.0f;
    auto yFor = [&] (float db) { return paper.getY() + paper.getHeight() * (0.08f + 0.84f * juce::jlimit (0.0f, 1.0f, (topDb - db) / rangeDb)); };

    // pen trace (oldest at left)
    juce::Path pen;
    bool started = false;
    for (int i = 0; i < visible; ++i)
    {
        const int idx = (writePos - visible + i + historySize) % historySize;
        const float x = paper.getRight() - (float) (visible - 1 - i) * dx;
        const float y = yFor (low[(size_t) idx]);
        if (! started) { pen.startNewSubPath (x, y); started = true; } else pen.lineTo (x, y);

        if (kick[(size_t) idx])
        {
            g.setColour (Colours::redZone);
            g.fillRect (x - 0.75f, paper.getY(), 1.5f, paper.getHeight() * 0.1f);

            if (refOn) // reference's typical bass movement around a kick, anchored at this kick
            {
                float pre = 0; int pc = 0;
                for (int q = 2; q <= 9; ++q) { const int k = (idx - q + historySize) % historySize; if (i - q >= 0) { pre += low[(size_t) k]; ++pc; } }
                if (pc > 0)
                {
                    pre /= (float) pc;
                    juce::Path ref;
                    for (int j = 0; j < kKickPoints; ++j)
                    {
                        const float t = kKickStartSec + j * kKickStepSec;
                        const float rx = x + t / hopSec * dx;
                        const float ry = yFor (pre + refCurve[(size_t) j]);
                        if (j == 0) ref.startNewSubPath (rx, ry); else ref.lineTo (rx, ry);
                    }
                    g.setColour (Colours::amberDeep.withAlpha (0.55f));
                    g.strokePath (ref, juce::PathStrokeType (1.3f));
                }
            }
        }
    }
    g.setColour (Colours::ink.withAlpha (0.85f));
    g.strokePath (pen, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // pen carriage at the right edge
    if (visible > 0)
    {
        const float y = yFor (low[(size_t) ((writePos - 1 + historySize) % historySize)]);
        g.setColour (Colours::printRed);
        g.fillEllipse (paper.getRight() - 3.5f, y - 2.5f, 5, 5);
    }
    // paper curl shading at the edges
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.18f), paper.getX(), 0, juce::Colours::transparentBlack, paper.getX() + 14, 0, false));
    g.fillRect (paper.withWidth (14));
    g.restoreState();
}
} // namespace tf::ui
