#pragma once
#include "Style.h"

namespace tf::ui
{
/**
    Classic VU-style analog meter. Same reading rules everywhere:
      needle       = your mix (moves live, VU ballistics)
      brass marker = the reference
      shaded band  = the "matched" zone around the reference
      ghost needle = optional (semi-transparent red), e.g. how far the reference's hits reach
*/
class VUMeter : public juce::Component
{
public:
    enum class Kind { Module, Hero };

    VUMeter (juce::String leftWord, juce::String rightWord, juce::String centreWord = {}, Kind k = Kind::Module);

    void setTarget (float pos) { needle.target = juce::jlimit (-0.02f, 1.02f, pos); }
    void setReference (float pos, float zone, bool show);
    void setGhost (float pos, bool show) { ghostPos = pos; ghostOn = show; }
    void setApprox (bool b) { approx = b; face.invalidate(); repaint(); }
    void setBallistics (float riseOmega, float fallOmega, float zeta = 0.78f) { needle.riseOmega = riseOmega; needle.fallOmega = fallOmega; needle.zeta = zeta; }
    void setLit (bool b) { if (b != lit) { lit = b; face.invalidate(); repaint(); } }
    float getNeedle() const { return needle.pos; }

    /** Call at 30 fps. Repaints only when something visibly moved. */
    void animate (float dt);

    void paint (juce::Graphics&) override;
    void resized() override { face.invalidate(); glass.invalidate(); }

private:
    struct Geo { juce::Rectangle<float> outer, window; juce::Point<float> pivot; float radius, halfAngle; };
    Geo geometry() const;
    float angleFor (const Geo& g, float pos) const { return -g.halfAngle + juce::jlimit (-0.03f, 1.03f, pos) * 2.0f * g.halfAngle; }
    juce::Point<float> pointAt (const Geo& g, float pos, float r) const
    {
        const float a = angleFor (g, pos);
        return { g.pivot.x + std::sin (a) * r, g.pivot.y - std::cos (a) * r };
    }
    void paintFace (juce::Graphics&, const Geo&);

    juce::String left, right, centre;
    Kind kind;
    Ballistics needle;
    float refPos = 0.5f, refZone = 0.06f, ghostPos = 0;
    bool refOn = false, ghostOn = false, approx = false, lit = true;
    float shownRef = -1, shownZone = -1, shownGhost = -1;
    CachedLayer face, glass;
};

/** Small horizontal needle meter (width per band, loudness jumps, movement). */
class LinearMeter : public juce::Component
{
public:
    LinearMeter (juce::String name, juce::String leftWord, juce::String rightWord);
    void setTarget (float pos) { needle.target = juce::jlimit (0.0f, 1.0f, pos); }
    void setReference (float pos, float zone, bool show);
    void setBallistics (float rise, float fall) { needle.riseOmega = rise; needle.fallOmega = fall; }
    void setCentreLine (bool b) { centreLine = b; }
    void animate (float dt);
    void paint (juce::Graphics&) override;
    void resized() override { face.invalidate(); }
private:
    juce::Rectangle<float> scaleArea() const;
    juce::String name, left, right;
    Ballistics needle;
    float refPos = 0.5f, refZone = 0.06f, shownRef = -1;
    bool refOn = false, centreLine = false;
    CachedLayer face;
};
} // namespace tf::ui
