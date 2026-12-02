#pragma once
#include "Style.h"
#include "Analysis/StreamingAnalyser.h"
#include "Analysis/Fingerprint.h"

namespace tf::ui
{
/**
    Small round vintage oscilloscope with a green phosphor afterglow.
      Vector mode: live stereo vectorscope; the reference's typical shape in amber.
      Decay mode:  level after each hit; the reference's average decay in amber.
*/
class Scope : public juce::Component
{
public:
    enum class Mode { Vector, Decay };
    explicit Scope (Mode m);

    void pushScope (const float* xy, int numPairs);
    void pushLive (const LiveFrame& f);
    void setReferenceShape (float sideToMidRatio, bool show) { refWidth = std::sqrt (juce::jmax (0.0f, sideToMidRatio)); refOn = show; }
    void setReferenceDecay (const std::array<float, kDecayPoints>& curve, bool show) { refDecay = curve; refOn = show; }
    void setMixDecay (const std::array<float, kDecayPoints>& curve, bool show) { mixDecay = curve; mixDecayOn = show; }
    void setHopSeconds (float s) { hopSec = juce::jmax (0.001f, s); }
    void animate (float dt);

    void paint (juce::Graphics&) override;
    void resized() override { face.invalidate(); trail = {}; }

private:
    juce::Rectangle<float> screen() const;
    void ensureTrail();

    Mode mode;
    juce::Image trail;
    float trailScale = 1.0f;
    std::vector<juce::Point<float>> pending;   // new points (normalised -1..1) since last frame
    float level = 0.05f;                       // auto-gain for the vectorscope
    // decay trace
    std::vector<float> trace;                  // dB relative to the hit peak
    float tracePeak = -100.0f;
    float hopSec = 0.0107f;
    bool tracing = false;
    std::array<float, kDecayPoints> refDecay {}, mixDecay {};
    float refWidth = 0.4f;
    bool refOn = false, mixDecayOn = false, dirty = true;
    CachedLayer face;
};
} // namespace tf::ui
