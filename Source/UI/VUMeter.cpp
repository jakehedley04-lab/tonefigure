#include "VUMeter.h"

namespace tf::ui
{
VUMeter::VUMeter (juce::String l, juce::String r, juce::String c, Kind k)
    : left (std::move (l)), right (std::move (r)), centre (std::move (c)), kind (k)
{
    setInterceptsMouseClicks (false, false);
}

void VUMeter::setReference (float pos, float zone, bool show)
{
    refPos = juce::jlimit (0.0f, 1.0f, pos);
    refZone = zone;
    refOn = show;
}

VUMeter::Geo VUMeter::geometry() const
{
    Geo g;
    g.outer = getLocalBounds().toFloat().reduced (1.0f);
    const float bez = juce::jlimit (4.0f, 10.0f, g.outer.getHeight() * 0.06f);
    g.window = g.outer.reduced (bez);
    const auto& w = g.window;
    g.radius = w.getHeight() * 0.98f;
    g.pivot = { w.getCentreX(), w.getY() + w.getHeight() * 0.20f + g.radius };
    g.halfAngle = std::asin (juce::jmin (0.92f, w.getWidth() * 0.42f / g.radius));
    g.halfAngle = juce::jmin (g.halfAngle, juce::degreesToRadians (52.0f));
    return g;
}

void VUMeter::animate (float dt)
{
    const bool moved = needle.step (dt);
    const bool refChanged = std::abs (shownRef - (refOn ? refPos : -1.0f)) > 0.002f || std::abs (shownZone - refZone) > 0.002f
                         || std::abs (shownGhost - (ghostOn ? ghostPos : -1.0f)) > 0.002f;
    if (moved || refChanged)
        repaint();
}

void VUMeter::paintFace (juce::Graphics& g, const Geo& geo)
{
    drawGlassBezel (g, geo.outer, geo.window);

    // backlit cream face with a warm glow in the middle
    const auto& w = geo.window;
    g.setColour (Colours::cream);
    g.fillRect (w);
    if (lit)
    {
        juce::ColourGradient glow (Colours::creamGlow, w.getCentreX(), w.getY() + w.getHeight() * 0.55f,
                                   Colours::cream.darker (0.18f), w.getX(), w.getY(), true);
        g.setGradientFill (glow);
        g.fillRect (w);
    }
    else
    {
        g.setColour (juce::Colour (0xffc9bc98));
        g.fillRect (w);
    }

    g.saveState();
    g.reduceClipRegion (w.toNearestInt());

    const float rScale = geo.radius * 0.80f;
    const bool hero = kind == Kind::Hero;
    const float lineW = hero ? 1.6f : 1.1f;

    // red zone (module meters: top end; hero: red-to-green colour band)
    if (hero)
    {
        const int steps = 60;
        for (int i = 0; i < steps; ++i)
        {
            const float t0 = (float) i / steps, t1 = (float) (i + 1) / steps;
            const auto c = t0 < 0.5f ? Colours::redZone.interpolatedWith (Colours::amberDeep, t0 * 2.0f)
                                     : Colours::amberDeep.interpolatedWith (juce::Colour (0xff2f9e4f), (t0 - 0.5f) * 2.0f);
            juce::Path seg;
            seg.addCentredArc (geo.pivot.x, geo.pivot.y, rScale + 6, rScale + 6, 0, angleFor (geo, t0), angleFor (geo, t1) + 0.002f, true);
            g.setColour (c);
            g.strokePath (seg, juce::PathStrokeType (7.0f));
        }
    }
    else
    {
        juce::Path red;
        red.addCentredArc (geo.pivot.x, geo.pivot.y, rScale + 3.5f, rScale + 3.5f, 0, angleFor (geo, 0.86f), angleFor (geo, 1.0f), true);
        g.setColour (Colours::redZone);
        g.strokePath (red, juce::PathStrokeType (juce::jmax (3.0f, w.getHeight() * 0.035f)));
    }

    // main scale arc + ticks
    juce::Path arc;
    arc.addCentredArc (geo.pivot.x, geo.pivot.y, rScale, rScale, 0, angleFor (geo, 0), angleFor (geo, 1), true);
    g.setColour (Colours::ink);
    g.strokePath (arc, juce::PathStrokeType (lineW));

    const int majors = 10;
    for (int i = 0; i <= majors * 2; ++i)
    {
        const float t = (float) i / (majors * 2);
        const bool major = (i % 2) == 0;
        const float len = (major ? 0.075f : 0.04f) * w.getHeight();
        g.setColour (t >= 0.86f && ! hero ? Colours::redZone : Colours::ink);
        g.drawLine (juce::Line<float> (pointAt (geo, t, rScale), pointAt (geo, t, rScale + len)), major ? lineW : lineW * 0.7f);
        if (hero && major)
        {
            const auto p = pointAt (geo, t, rScale + len + w.getHeight() * 0.07f);
            g.setColour (Colours::ink);
            g.setFont (Fonts::serif (w.getHeight() * 0.075f));
            g.drawText (juce::String (i * 5), juce::Rectangle<float> (30, 14).withCentre (p), juce::Justification::centred);
        }
    }
    if (! hero)
    {
        // "-" and "+" hints at the ends, like a VU's -20 / +3
        g.setFont (Fonts::serif (w.getHeight() * 0.11f, true));
        g.setColour (Colours::ink);
        g.drawText ("-", juce::Rectangle<float> (16, 14).withCentre (pointAt (geo, 0.03f, rScale + w.getHeight() * 0.15f)), juce::Justification::centred);
        g.setColour (Colours::redZone);
        g.drawText ("+", juce::Rectangle<float> (16, 14).withCentre (pointAt (geo, 0.97f, rScale + w.getHeight() * 0.15f)), juce::Justification::centred);
    }

    // plain-word scale ends
    const float wordH = juce::jlimit (7.5f, 13.0f, w.getHeight() * (hero ? 0.07f : 0.095f));
    auto words = w.withTrimmedTop (w.getHeight() * 0.62f).reduced (w.getWidth() * 0.04f, w.getHeight() * 0.04f);
    g.setColour (Colours::ink);
    g.setFont (Fonts::label (wordH));
    g.drawFittedText (left, words.removeFromLeft (words.getWidth() * 0.45f).toNearestInt(), juce::Justification::bottomLeft, 2, 0.8f);
    g.drawFittedText (right, words.toNearestInt(), juce::Justification::bottomRight, 2, 0.8f);

    if (centre.isNotEmpty())
    {
        g.setColour (Colours::printRed);
        const float ch = juce::jlimit (7.0f, 22.0f, w.getHeight() * (hero ? 0.12f : 0.1f));
        g.setFont (Fonts::serif (ch, true));
        g.drawText (centre, w.withTrimmedTop (w.getHeight() * (hero ? 0.40f : 0.47f)).withHeight (ch * 1.3f), juce::Justification::centred);
    }

    if (approx)
    {
        // red rubber-stamp "APPROX" mark
        auto st = juce::Rectangle<float> (w.getWidth() * 0.30f, w.getHeight() * 0.13f).withCentre ({ w.getX() + w.getWidth() * 0.78f, w.getY() + w.getHeight() * 0.62f });
        g.saveState();
        g.addTransform (juce::AffineTransform::rotation (-0.18f, st.getCentreX(), st.getCentreY()));
        g.setColour (Colours::redZone.withAlpha (0.75f));
        g.drawRect (st, 1.2f);
        g.setFont (Fonts::label (st.getHeight() * 0.75f));
        g.drawText ("APPROX", st, juce::Justification::centred);
        g.restoreState();
    }
    g.restoreState();
}

void VUMeter::paint (juce::Graphics& g)
{
    const auto geo = geometry();
    face.draw (g, getWidth(), getHeight(), [&] (juce::Graphics& fg) { paintFace (fg, geo); });

    g.saveState();
    g.reduceClipRegion (geo.window.toNearestInt());
    const float rScale = geo.radius * 0.80f;

    // match zone + brass reference marker
    shownRef = refOn ? refPos : -1.0f;
    shownZone = refZone;
    if (refOn)
    {
        juce::Path zone;
        const float a0 = angleFor (geo, refPos - refZone), a1 = angleFor (geo, refPos + refZone);
        zone.addCentredArc (geo.pivot.x, geo.pivot.y, rScale - 1, rScale - 1, 0, a0, a1, true);
        zone.lineTo (pointAt (geo, refPos + refZone, rScale * 0.72f));
        zone.addCentredArc (geo.pivot.x, geo.pivot.y, rScale * 0.72f, rScale * 0.72f, 0, a1, a0, false);
        zone.closeSubPath();
        g.setColour (juce::Colour (0xff3b8f4f).withAlpha (0.16f));
        g.fillPath (zone);

        const auto tip = pointAt (geo, refPos, rScale + 1.0f);
        const float a = angleFor (geo, refPos);
        const float s = juce::jlimit (5.0f, 11.0f, geo.window.getHeight() * 0.07f);
        juce::Path tri;
        tri.addTriangle (0, 0, -s * 0.6f, -s * 1.2f, s * 0.6f, -s * 1.2f);
        const auto t = juce::AffineTransform::rotation (a).translated (tip);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.fillPath (tri, t.translated (0.6f, 1.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3d77a), tip.x - s, tip.y - s, Colours::brass.darker (0.4f), tip.x + s, tip.y, false));
        g.fillPath (tri, t);
        g.setColour (Colours::brass.darker (0.8f));
        g.strokePath (tri, juce::PathStrokeType (0.6f), t);
    }

    const float needleLen = geo.radius * (kind == Kind::Hero ? 0.93f : 0.95f);

    shownGhost = ghostOn ? ghostPos : -1.0f;
    if (ghostOn)
    {
        g.setColour (Colours::redZone.withAlpha (0.35f));
        g.drawLine (juce::Line<float> (geo.pivot, pointAt (geo, ghostPos, needleLen)), 2.0f);
    }

    // needle with a soft shadow
    const auto tip = pointAt (geo, needle.pos, needleLen);
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.drawLine (juce::Line<float> (geo.pivot.translated (2.5f, 2.0f), tip.translated (2.5f, 2.0f)), kind == Kind::Hero ? 2.2f : 1.6f);
    g.setColour (Colours::ink);
    g.drawLine (juce::Line<float> (geo.pivot, tip), kind == Kind::Hero ? 1.8f : 1.3f);
    g.restoreState();

    // needle base cover + glass reflection
    glass.draw (g, getWidth(), getHeight(), [&] (juce::Graphics& gg)
    {
        const auto& w = geo.window;
        auto base = juce::Rectangle<float> (w.getWidth() * 0.34f, w.getHeight() * 0.12f).withCentre ({ w.getCentreX(), w.getBottom() });
        gg.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3937), base.getX(), base.getY(), juce::Colour (0xff0e0e0e), base.getX(), base.getBottom(), false));
        gg.fillRoundedRectangle (base, 3.0f);
        juce::Path refl;
        refl.startNewSubPath (w.getX(), w.getY());
        refl.lineTo (w.getX() + w.getWidth() * 0.55f, w.getY());
        refl.lineTo (w.getX() + w.getWidth() * 0.25f, w.getBottom());
        refl.lineTo (w.getX(), w.getBottom());
        refl.closeSubPath();
        gg.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.16f), w.getX(), w.getY(),
                                                  juce::Colours::white.withAlpha (0.0f), w.getX() + w.getWidth() * 0.4f, w.getCentreY(), false));
        gg.fillPath (refl);
        gg.setColour (juce::Colours::black.withAlpha (0.25f));
        gg.drawRect (w, 1.0f);
    });
}

// =============================================================================
LinearMeter::LinearMeter (juce::String n, juce::String l, juce::String r)
    : name (std::move (n)), left (std::move (l)), right (std::move (r))
{
    setInterceptsMouseClicks (false, false);
    needle.riseOmega = needle.fallOmega = 14.0f;
}

void LinearMeter::setReference (float pos, float zone, bool show)
{
    refPos = juce::jlimit (0.0f, 1.0f, pos); refZone = zone; refOn = show;
}

juce::Rectangle<float> LinearMeter::scaleArea() const
{
    auto r = getLocalBounds().toFloat();
    const float nameW = name.isEmpty() ? 0.0f : juce::jmin (64.0f, r.getWidth() * 0.3f);
    r.removeFromLeft (nameW);
    return r.reduced (2.0f, 1.0f);
}

void LinearMeter::animate (float dt)
{
    if (needle.step (dt) || std::abs (shownRef - (refOn ? refPos : -1.0f)) > 0.002f)
        repaint();
}

void LinearMeter::paint (juce::Graphics& g)
{
    const auto area = scaleArea();
    const auto win = area.reduced (2.0f);
    face.draw (g, getWidth(), getHeight(), [&] (juce::Graphics& fg)
    {
        if (name.isNotEmpty())
            drawPrinted (fg, name, getLocalBounds().toFloat().withWidth (area.getX() - 2), Fonts::label (juce::jmin (10.5f, getHeight() * 0.5f)), juce::Justification::centredRight);
        fg.setColour (juce::Colour (0xff1c1b1a));
        fg.fillRoundedRectangle (area, 2.5f);
        fg.setGradientFill (juce::ColourGradient (Colours::creamGlow, win.getCentreX(), win.getCentreY(), Colours::cream.darker (0.15f), win.getX(), win.getY(), true));
        fg.fillRect (win);
        fg.setColour (Colours::ink);
        for (int i = 0; i <= 10; ++i)
        {
            const float x = win.getX() + 3 + (win.getWidth() - 6) * (float) i / 10.0f;
            fg.drawVerticalLine ((int) x, win.getY(), win.getY() + (i % 5 == 0 ? win.getHeight() * 0.4f : win.getHeight() * 0.22f));
        }
        fg.setFont (Fonts::label (juce::jlimit (6.5f, 9.0f, win.getHeight() * 0.42f)));
        fg.drawText (left, win.reduced (3, 1), juce::Justification::bottomLeft);
        fg.drawText (right, win.reduced (3, 1), juce::Justification::bottomRight);
    });

    auto xFor = [&] (float p) { return win.getX() + 3 + (win.getWidth() - 6) * juce::jlimit (-0.02f, 1.02f, p); };
    g.saveState();
    g.reduceClipRegion (win.toNearestInt());
    shownRef = refOn ? refPos : -1.0f;
    if (refOn)
    {
        g.setColour (juce::Colour (0xff3b8f4f).withAlpha (0.18f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xFor (refPos - refZone), win.getY(), xFor (refPos + refZone), win.getBottom()));
        juce::Path tri;
        const float x = xFor (refPos), s = juce::jmin (5.0f, win.getHeight() * 0.35f);
        tri.addTriangle (x, win.getY() + s * 1.3f, x - s, win.getY(), x + s, win.getY());
        g.setColour (Colours::brass);
        g.fillPath (tri);
        g.setColour (Colours::brass.darker (0.7f));
        g.strokePath (tri, juce::PathStrokeType (0.5f));
    }
    if (centreLine)
    {
        g.setColour (Colours::ink.withAlpha (0.4f));
        g.drawVerticalLine ((int) xFor (0.5f), win.getY(), win.getBottom());
    }
    const float x = xFor (needle.pos);
    g.setColour (juce::Colours::black.withAlpha (0.2f));
    g.drawLine (x + 1.5f, win.getY() + 1, x + 1.5f, win.getBottom(), 1.3f);
    g.setColour (Colours::ink);
    g.drawLine (x, win.getY(), x, win.getBottom(), 1.3f);
    g.restoreState();
}
} // namespace tf::ui
