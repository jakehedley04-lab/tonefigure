#include "Scope.h"

namespace tf::ui
{
Scope::Scope (Mode m) : mode (m)
{
    setInterceptsMouseClicks (false, false);
    pending.reserve (8192);
}

juce::Rectangle<float> Scope::screen() const
{
    const auto r = getLocalBounds().toFloat();
    const float d = juce::jmin (r.getWidth(), r.getHeight()) - 10.0f;
    return mode == Mode::Vector ? juce::Rectangle<float> (d, d).withCentre (r.getCentre())
                                : r.reduced (6.0f);
}

void Scope::pushScope (const float* xy, int n)
{
    if (mode != Mode::Vector) return;
    double ms = 0;
    for (int i = 0; i < n; ++i) ms += xy[2 * i] * xy[2 * i] + xy[2 * i + 1] * xy[2 * i + 1];
    if (n > 0)
    {
        const float rms = (float) std::sqrt (ms / (2.0 * n));
        level += (juce::jmax (0.002f, rms) - level) * 0.08f; // slow auto gain so the shape fills the screen
    }
    const float k = 0.35f / juce::jmax (0.002f, level);
    for (int i = 0; i < n && pending.size() < 8000; ++i)
    {
        const float l = xy[2 * i], r = xy[2 * i + 1];
        pending.push_back ({ (r - l) * 0.7071f * k, -(l + r) * 0.7071f * k }); // M up, S sideways
    }
    dirty = true;
}

void Scope::pushLive (const LiveFrame& f)
{
    if (mode != Mode::Decay) return;
    if (f.onset)
    {
        tracing = true;
        trace.clear();
        tracePeak = f.energyDb;
    }
    if (tracing)
    {
        tracePeak = juce::jmax (tracePeak, trace.size() < 5 ? f.energyDb : tracePeak);
        trace.push_back (f.energyDb);
        if ((float) trace.size() * hopSec > kDecayPoints * kDecayStepSec) tracing = false;
        dirty = true;
    }
}

void Scope::ensureTrail()
{
    const float s = juce::jmax (1.0f, juce::Component::getApproximateScaleFactorForComponent (this));
    const auto sc = screen();
    const int w = juce::jmax (1, (int) (sc.getWidth() * s)), h = juce::jmax (1, (int) (sc.getHeight() * s));
    if (trail.isNull() || trail.getWidth() != w || trail.getHeight() != h)
    {
        trail = juce::Image (juce::Image::ARGB, w, h, true);
        trailScale = s;
    }
}

void Scope::animate (float)
{
    if (! isShowing()) { pending.clear(); return; }
    ensureTrail();
    {
        juce::Graphics tg (trail);
        // phosphor afterglow: fade what was there
        tg.setColour (juce::Colour (0xff04140a).withAlpha (mode == Mode::Vector ? 0.22f : 0.12f));
        tg.fillAll();
        const float w = (float) trail.getWidth(), h = (float) trail.getHeight();

        if (mode == Mode::Vector)
        {
            tg.setColour (Colours::phosphor.withAlpha (0.7f));
            const float dot = juce::jmax (1.5f, trailScale * 1.6f);
            for (auto& p : pending)
            {
                const float x = w * 0.5f + p.x * w * 0.5f, y = h * 0.5f + p.y * h * 0.5f;
                tg.fillRect (x, y, dot, dot);
            }
        }
        else if (! trace.empty())
        {
            juce::Path path;
            const float span = kDecayPoints * kDecayStepSec;
            for (size_t i = 0; i < trace.size(); ++i)
            {
                const float x = w * ((float) i * hopSec / span);
                const float y = h * juce::jlimit (0.0f, 1.0f, -(trace[i] - tracePeak) / 48.0f) * 0.85f + h * 0.08f;
                if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
            }
            tg.setColour (Colours::phosphor.withAlpha (0.9f));
            tg.strokePath (path, juce::PathStrokeType (1.4f * trailScale));
        }
    }
    pending.clear();
    dirty = false;
    repaint(); // the afterglow keeps fading every frame
}

void Scope::paint (juce::Graphics& g)
{
    const auto sc = screen();
    const bool round = mode == Mode::Vector;
    face.draw (g, getWidth(), getHeight(), [&] (juce::Graphics& fg)
    {
        const auto outer = sc.expanded (4.0f);
        fg.setColour (juce::Colours::black.withAlpha (0.35f));
        if (round) fg.fillEllipse (outer.translated (1, 2)); else fg.fillRoundedRectangle (outer.translated (1, 2), 6.0f);
        fg.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4846), outer.getX(), outer.getY(), juce::Colour (0xff121212), outer.getX(), outer.getBottom(), false));
        if (round) fg.fillEllipse (outer); else fg.fillRoundedRectangle (outer, 6.0f);
    });

    juce::Path clip;
    if (round) clip.addEllipse (sc); else clip.addRoundedRectangle (sc, 5.0f);
    g.saveState();
    g.reduceClipRegion (clip);
    g.setColour (juce::Colour (0xff04140a));
    g.fillRect (sc);
    // graticule
    g.setColour (Colours::phosphor.withAlpha (0.12f));
    if (round)
    {
        g.drawLine (sc.getCentreX(), sc.getY(), sc.getCentreX(), sc.getBottom(), 0.6f);
        g.drawLine (sc.getX(), sc.getCentreY(), sc.getRight(), sc.getCentreY(), 0.6f);
        g.drawEllipse (sc.reduced (sc.getWidth() * 0.25f), 0.5f);
    }
    else
    {
        for (int i = 1; i < 6; ++i) g.drawVerticalLine ((int) (sc.getX() + sc.getWidth() * i / 6.0f), sc.getY(), sc.getBottom());
        for (int i = 1; i < 4; ++i) g.drawHorizontalLine ((int) (sc.getY() + sc.getHeight() * i / 4.0f), sc.getX(), sc.getRight());
    }
    if (trail.isValid())
        g.drawImage (trail, sc);

    if (refOn)
    {
        g.setColour (Colours::amber.withAlpha (0.55f));
        if (round)
        {
            // reference's typical shape: an ellipse, tall = centred (mono), wide = wide stereo
            const float ry = sc.getHeight() * 0.38f, rx = juce::jlimit (0.04f, 1.0f, refWidth) * sc.getWidth() * 0.38f;
            g.drawEllipse (juce::Rectangle<float> (rx * 2, ry * 2).withCentre (sc.getCentre()), 1.2f);
        }
        else
        {
            auto curvePath = [&] (const std::array<float, kDecayPoints>& c)
            {
                juce::Path p;
                for (int i = 0; i < kDecayPoints; ++i)
                {
                    const float x = sc.getX() + sc.getWidth() * (float) i / (kDecayPoints - 1);
                    const float y = sc.getY() + sc.getHeight() * (juce::jlimit (0.0f, 1.0f, -c[(size_t) i] / 48.0f) * 0.85f + 0.08f);
                    if (i == 0) p.startNewSubPath (x, y); else p.lineTo (x, y);
                }
                return p;
            };
            g.strokePath (curvePath (refDecay), juce::PathStrokeType (1.5f));
            if (mixDecayOn)
            {
                g.setColour (Colours::phosphor.withAlpha (0.3f));
                g.strokePath (curvePath (mixDecay), juce::PathStrokeType (1.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
            }
        }
    }
    // curved glass highlight
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.12f), sc.getX(), sc.getY(), juce::Colours::white.withAlpha (0.0f), sc.getCentreX(), sc.getCentreY(), false));
    g.fillRect (sc);
    g.restoreState();
}
} // namespace tf::ui
