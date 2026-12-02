#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "ToneLookAndFeel.h"
#include "ModuleViews.h"
#include "LampButton.h"
#include "Readouts.h"
#include "TodoList.h"
#include "ApplySection.h"
#include "FocusView.h"

namespace tf::ui
{
/** All panel content at a fixed logical size of 1280 x 820; the editor scales it. */
class MainPanel : public juce::Component
{
public:
    static constexpr int W = 1280, H = 820;

    explicit MainPanel (ToneFigureProcessor&);
    ~MainPanel() override;

    void tick (float dt);            // called by the editor's 30 fps timer
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void applySnapshot (const AnalysisSnapshot&);
    void openFocus (int id);
    void closeFocus();
    void chooseReference();

    ToneFigureProcessor& proc;
    AnalysisEngine& engine;

    // header
    LampButton loadBtn { "LOAD REF", juce::Colour (0xfffff1cf) };
    TapeLabel fileLabel;
    CounterField startField, endField;
    LampButton captureBtn { "CAPTURE", juce::Colour (0xffff5a4a) };
    Lamp recLamp { Colours::redZone };
    LampButton liveBtn { "LIVE", juce::Colour (0xfffff1cf) };
    LampButton abBtn { "A/B REF", Colours::amber };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> abAttach;
    DigitWindow mixLufs, refLufs, diffLufs;

    // hero
    VUMeter hero { "NO MATCH", "MATCHED", "MATCH", VUMeter::Kind::Hero };
    DigitWindow matchDigits;
    TapeLabel statusLabel;
    struct ProgressStrip : juce::Component
    {
        float progress = 0;
        void paint (juce::Graphics& g) override
        {
            auto r = getLocalBounds().toFloat();
            g.setColour (juce::Colour (0xff1c1b1a)); g.fillRoundedRectangle (r, 2.0f);
            g.setColour (Colours::amber); g.fillRect (r.reduced (2.0f).withWidth ((r.getWidth() - 4.0f) * juce::jlimit (0.0f, 1.0f, progress)));
        }
    } progressStrip;

    // modules
    std::array<std::unique_ptr<ModuleView>, NumModules> modules;
    std::array<juce::Rectangle<int>, NumModules> panels;
    juce::Rectangle<int> heroPanel, middleArea, todoPanel, applyPanel;

    TodoList todo;
    ApplySection applySection;
    FocusView focus;

    std::unique_ptr<juce::FileChooser> chooser;
    std::vector<LiveFrame> liveBuf = std::vector<LiveFrame> (512);
    std::vector<float> scopeBuf = std::vector<float> (2 * 8192);
    float hopSec = 0.0107f, blink = 0;
    bool haveSnapshot = false;
    CachedLayer background;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainPanel)
};
} // namespace tf::ui

/** The plugin window: scales the 1280 x 820 panel between 75% and 150% (fixed aspect ratio). */
class ToneFigureEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ToneFigureEditor (ToneFigureProcessor&);
    ~ToneFigureEditor() override;
    void resized() override;
    void paint (juce::Graphics& g) override { g.fillAll (tf::ui::Colours::walnut); }

private:
    void timerCallback() override;
    tf::ui::ToneLookAndFeel lnf;
    tf::ui::MainPanel panel;
    juce::TooltipWindow tooltips { this, 650 };
    double lastTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ToneFigureEditor)
};
