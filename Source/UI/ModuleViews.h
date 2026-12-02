#pragma once
#include "Style.h"
#include "Lamp.h"
#include "TapeLabel.h"
#include "VUMeter.h"
#include "BandColumns.h"
#include "Scope.h"
#include "ChartRecorder.h"
#include "TubeGlow.h"
#include "Analysis/AnalysisSnapshot.h"

namespace tf::ui
{
/** Static text for each module: printed name, direction lamp words, hover help, focus explanation. */
struct ModuleInfo
{
    const char* name;
    const char* leftLamp;   // lights when the needle should move left
    const char* rightLamp;  // lights when the needle should move right
    const char* help;       // tooltip (one or two plain sentences)
    const char* explain;    // longer explanation in the focus view
};
const ModuleInfo& moduleInfo (int id);

/**
    Base for every module meter set. Lays out:
        [ meters ............................ ]
        [ left lamp ]  [ MATCHED ]  [ right lamp ]
        [ tape label: what to do ............ ]
    Compact (grid) and expanded (focus view) use the same classes.
*/
class ModuleView : public juce::Component, public juce::SettableTooltipClient
{
public:
    ModuleView (int moduleId, bool expanded);

    virtual void setData (const AnalysisSnapshot& s);
    virtual void pushLive (const LiveFrame&) {}
    virtual void pushScope (const float*, int) {}
    virtual void setHopSeconds (float) {}
    virtual void animate (float dt) = 0;

    std::function<void (int)> onClick;
    int getModuleId() const { return id; }

    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void paintOverChildren (juce::Graphics&) override;

protected:
    virtual void layoutMeters (juce::Rectangle<int> area) = 0;
    /** Shared lamp logic for a main reading. */
    void updateLamps (const MeterReading& m, bool active);

    int id;
    bool expanded, hover = false;
    Lamp leftLamp, matchedLamp, rightLamp;
    TapeLabel tape;
};

std::unique_ptr<ModuleView> createModuleView (int moduleId, bool expanded);
} // namespace tf::ui
