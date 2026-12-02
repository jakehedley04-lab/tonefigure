#pragma once
#include "Style.h"
#include "Analysis/StreamingAnalyser.h"
#include "Analysis/Fingerprint.h"

namespace tf::ui
{
/**
    Vintage paper chart recorder. The paper scrolls slowly to the left:
      black pen  = your mix's bass level over time
      red ticks  = kick hits
      amber line = how the reference's bass typically moves around a kick
*/
class ChartRecorder : public juce::Component
{
public:
    ChartRecorder();
    void pushLive (const LiveFrame&);
    void setReferenceKickCurve (const std::array<float, kKickPoints>& c, bool show) { refCurve = c; refOn = show; }
    void setHopSeconds (float s) { hopSec = juce::jmax (0.001f, s); }
    void animate (float dt);
    void paint (juce::Graphics&) override;
    void resized() override { face.invalidate(); }

private:
    static constexpr int historySize = 512;
    std::array<float, historySize> low {};
    std::array<bool, historySize> kick {};
    int writePos = 0, count = 0;
    float hopSec = 0.0107f;
    float scrollPhase = 0;       // smooth sub-hop scrolling
    float topDb = -10.0f;        // auto ranging
    std::array<float, kKickPoints> refCurve {};
    bool refOn = false, changed = true;
    CachedLayer face;
};
} // namespace tf::ui
