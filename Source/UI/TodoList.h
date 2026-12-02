#pragma once
#include "Style.h"
#include "Analysis/AnalysisSnapshot.h"

namespace tf::ui
{
/** Typewritten to-do list on a cream paper strip, most important fix first. Click an item to tick it off. */
class TodoList : public juce::Component, public juce::TooltipClient
{
public:
    TodoList();
    void setItems (const std::vector<TodoItem>& items, std::function<bool (const juce::String&)> isChecked, const juce::String& emptyText);
    std::function<void (const juce::String& key, bool checked)> onToggle;

    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent& e) override { hoverRow = rowAt (e.y); }
    juce::String getTooltip() override;

private:
    int rowAt (int y) const;
    juce::Rectangle<float> rowBounds (int i) const;
    static constexpr int maxRows = 5;
    struct Row { TodoItem item; bool checked = false; };
    std::vector<Row> rows;
    juce::String empty;
    int hoverRow = -1;
    juce::String lastSignature;
};
} // namespace tf::ui
