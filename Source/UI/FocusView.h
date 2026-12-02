#pragma once
#include "ModuleViews.h"
#include "LampButton.h"

namespace tf::ui
{
/** Expanded view of one module: bigger meters, exact numbers and the full explanation. */
class FocusView : public juce::Component
{
public:
    FocusView();
    void show (int moduleId, const AnalysisSnapshot& s, float hopSec);
    int getModuleId() const { return view ? view->getModuleId() : -1; }
    ModuleView* getView() { return view.get(); }
    void setData (const AnalysisSnapshot& s);
    std::function<void()> onClose;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    std::unique_ptr<ModuleView> view;
    LampButton close { "CLOSE", juce::Colour (0xfffff1cf) };
    juce::String title, status, mixText, refText, diffText, difference, action, explain;
    bool approx = false, hasData = false;
    float score = 0;
    juce::Rectangle<int> cardArea;
};
} // namespace tf::ui
