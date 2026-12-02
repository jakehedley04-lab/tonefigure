#include "ToneFigureEditor.h"
#include "Analysis/ReferenceLoader.h"

namespace tf::ui
{
namespace
{
    float hopSecondsFor (double fs)
    {
        if (fs <= 0) return 0.0107f;
        int order = 6;
        while ((1 << order) < (int) (fs * 0.0213)) ++order;
        return (float) ((1 << (order - 1)) / fs);
    }
    juce::String lufsText (float v) { return v <= -69.0f ? juce::String ("--.-") : juce::String (v, 1); }
}

MainPanel::MainPanel (ToneFigureProcessor& p)
    : proc (p), engine (p.getEngine()), applySection (p.getParameters())
{
    setOpaque (true);

    // ---- header ----
    loadBtn.setClickingTogglesState (false);
    loadBtn.onClick = [this] { chooseReference(); };
    loadBtn.setTooltip ("Load a finished song you like the sound of (WAV, AIFF, FLAC or MP3).");
    fileLabel.setText ("No reference loaded");
    fileLabel.setDim (true);
    startField.onCommit = [this] (double v) { engine.setSection (v, juce::jmax (v + 1.0, endField.getValue())); };
    endField.onCommit = [this] (double v) { engine.setSection (juce::jmin (startField.getValue(), juce::jmax (0.0, v - 1.0)), v); };
    captureBtn.setClickingTogglesState (false);
    captureBtn.onClick = [this] { engine.toggleCapture(); };
    captureBtn.setTooltip ("Press, play a section of your song (e.g. the chorus), then press again. ToneFigure averages the whole captured section for a more accurate comparison.");
    liveBtn.setClickingTogglesState (false);
    liveBtn.onClick = [this] { engine.clearCapture(); };
    liveBtn.setTooltip ("Go back to comparing the last 10 seconds live.");
    abBtn.setTooltip ("Listen to the reference instead of your mix (volume matched to your mix) to compare by ear.");
    abAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (p.getParameters(), ParamIDs::abListen, abBtn);
    mixLufs.setTooltip ("Your mix's loudness (LUFS) over the last 10 seconds.");
    refLufs.setTooltip ("The reference's loudness (LUFS). All comparisons are made after matching the two loudnesses.");
    diffLufs.setTooltip ("How much louder (+) or quieter (-) your mix is than the reference, in dB.");
    for (juce::Component* c : { (juce::Component*) &loadBtn, (juce::Component*) &fileLabel, (juce::Component*) &startField, (juce::Component*) &endField,
                                (juce::Component*) &captureBtn, (juce::Component*) &recLamp, (juce::Component*) &liveBtn, (juce::Component*) &abBtn,
                                (juce::Component*) &mixLufs, (juce::Component*) &refLufs, (juce::Component*) &diffLufs })
        addAndMakeVisible (c);

    // ---- hero ----
    addAndMakeVisible (hero);
    addAndMakeVisible (matchDigits);
    addAndMakeVisible (statusLabel);
    addChildComponent (progressStrip);
    hero.setBallistics (9.0f, 9.0f, 0.75f);
    statusLabel.setFontHeight (12.5f);
    statusLabel.setAngle (-0.01f);

    // ---- modules ----
    for (int i = 0; i < NumModules; ++i)
    {
        modules[(size_t) i] = createModuleView (i, false);
        modules[(size_t) i]->onClick = [this] (int id) { openFocus (id); };
        modules[(size_t) i]->setHopSeconds (hopSec);
        addAndMakeVisible (*modules[(size_t) i]);
    }

    addAndMakeVisible (todo);
    todo.onToggle = [this] (const juce::String& k, bool c) { engine.setTodoChecked (k, c); };
    addAndMakeVisible (applySection);

    addChildComponent (focus);
    focus.onClose = [this] { closeFocus(); };

    setSize (W, H);
}

MainPanel::~MainPanel() = default;

void MainPanel::resized()
{
    // header strip
    loadBtn.setBounds (318, 28, 62, 66);
    fileLabel.setBounds (386, 44, 210, 36);
    startField.setBounds (612, 46, 92, 28);
    endField.setBounds (712, 46, 92, 28);
    captureBtn.setBounds (822, 28, 62, 66);
    recLamp.setBounds (888, 38, 18, 18);
    liveBtn.setBounds (906, 40, 44, 54);
    abBtn.setBounds (958, 28, 72, 66);
    mixLufs.setBounds (1044, 46, 58, 28);
    refLufs.setBounds (1108, 46, 58, 28);
    diffLufs.setBounds (1172, 46, 58, 28);

    // middle: 2 x 4 module grid with the hero MATCH meter in the centre
    const int top = 110, rowH = 274, gap = 6, modW = 220, heroW = 272;
    const int xs[4] = { 48, 48 + modW + gap, 48 + 2 * (modW + gap) + heroW + gap, 48 + 3 * (modW + gap) + heroW + gap };
    static const int order[2][4] = { { Brightness, Punch, PunchPerArea, Hits }, { Width, Warmth, Room, Movement } };
    for (int row = 0; row < 2; ++row)
        for (int c = 0; c < 4; ++c)
        {
            const int id = order[row][c];
            panels[(size_t) id] = { xs[c], top + row * (rowH + gap), modW, rowH };
            modules[(size_t) id]->setBounds (panels[(size_t) id].reduced (7, 0).withTrimmedTop (26).withTrimmedBottom (6));
        }
    heroPanel = { 48 + 2 * (modW + gap), top, heroW, 2 * rowH + gap };
    middleArea = { 48, top, 1184, 2 * rowH + gap };

    auto h = heroPanel.reduced (10);
    h.removeFromTop (26);
    hero.setBounds (h.removeFromTop (196));
    h.removeFromTop (8);
    matchDigits.setBounds (h.removeFromTop (40).withSizeKeepingCentre (110, 40));
    h.removeFromTop (12);
    statusLabel.setBounds (h.removeFromTop (74).reduced (4, 0));
    h.removeFromTop (6);
    progressStrip.setBounds (h.removeFromTop (10).reduced (16, 0));

    // bottom strip
    todoPanel = { 48, 670, 752, 130 };
    applyPanel = { 808, 670, 424, 130 };
    todo.setBounds (todoPanel.reduced (6, 6));
    applySection.setBounds (applyPanel.reduced (4, 2));

    focus.setBounds (middleArea);
    background.invalidate();
}

void MainPanel::paint (juce::Graphics& g)
{
    background.draw (g, getWidth(), getHeight(), [this] (juce::Graphics& bg)
    {
        const auto full = getLocalBounds().toFloat();
        // walnut frame
        drawWalnut (bg, full.withWidth (34), true, 11);
        drawWalnut (bg, full.withLeft (full.getRight() - 34), true, 12);
        drawWalnut (bg, full.withHeight (14).withTrimmedLeft (34).withTrimmedRight (34), false, 13);
        drawWalnut (bg, full.withTop (full.getBottom() - 14).withTrimmedLeft (34).withTrimmedRight (34), false, 14);

        // faceplate
        const auto plate = juce::Rectangle<float> (34, 14, W - 68, H - 28);
        bg.setColour (juce::Colours::black.withAlpha (0.5f));
        bg.fillRect (plate.expanded (1.5f));
        drawBrushedMetal (bg, plate, Colours::panel, 7);
        bg.setColour (juce::Colours::white.withAlpha (0.5f));
        bg.drawHorizontalLine ((int) plate.getY(), plate.getX(), plate.getRight());
        for (auto pt : { juce::Point<float> (46, 26), juce::Point<float> (W - 46, 26), juce::Point<float> (46, H - 26), juce::Point<float> (W - 46, H - 26) })
            drawScrew (bg, pt, 6.0f, 0.4f + pt.x * 0.01f);

        // header
        drawLogo (bg, { 58, 30, 250, 60 });
        auto caption = [&] (juce::Rectangle<int> b, const juce::String& t, juce::Colour c = Colours::ink)
        {
            drawPrinted (bg, t, b.toFloat().withY ((float) b.getY() - 15.0f).withHeight (13.0f), Fonts::label (10.5f), juce::Justification::centred, c);
        };
        caption (fileLabel.getBounds().withTrimmedTop (-2), "REFERENCE TRACK");
        caption (startField.getBounds(), "SECTION START");
        caption (endField.getBounds(), "SECTION END");
        caption (mixLufs.getBounds(), "MIX LUFS");
        caption (refLufs.getBounds(), "REF LUFS");
        caption (diffLufs.getBounds(), "DIFF dB");
        drawPrinted (bg, "REC", recLamp.getBounds().toFloat().translated (0, 18).withHeight (12).expanded (6, 0), Fonts::label (9.0f), juce::Justification::centred, Colours::printRed);
        bg.setColour (Colours::printRed.withAlpha (0.6f));
        bg.drawHorizontalLine (104, 48.0f, (float) W - 48.0f);
        bg.drawHorizontalLine (106, 48.0f, (float) W - 48.0f);

        // module sections
        for (int i = 0; i < NumModules; ++i)
        {
            const auto pr = panels[(size_t) i].toFloat();
            drawRecessedPanel (bg, pr);
            drawPrinted (bg, moduleInfo (i).name, pr.withHeight (24).withTrimmedLeft (10), Fonts::label (12.5f), juce::Justification::centredLeft, Colours::ink);
            bg.setColour (Colours::printRed.withAlpha (0.7f));
            bg.fillRect (pr.getX() + 10, pr.getY() + 21, pr.getWidth() * 0.35f, 1.2f);
            drawPrinted (bg, juce::String (i + 1), pr.withHeight (24).withTrimmedRight (10), Fonts::serif (12.0f, true), juce::Justification::centredRight, Colours::printRed);
        }

        // hero section
        drawRecessedPanel (bg, heroPanel.toFloat());
        drawPrinted (bg, "OVERALL MATCH", heroPanel.toFloat().withHeight (30), Fonts::label (15.0f), juce::Justification::centred, Colours::printRed);
        auto legend = heroPanel.toFloat().withTop ((float) progressStrip.getBottom() + 8).reduced (16, 6);
        drawPrinted (bg, "HOW TO READ EVERY METER", legend.removeFromTop (16), Fonts::label (11.0f), juce::Justification::centred, Colours::printRed);
        const char* lines[] = { "NEEDLE  =  YOUR MIX", "BRASS MARKER  =  THE REFERENCE", "SHADED BAND  =  CLOSE ENOUGH",
                                "GREEN LAMP  =  MATCHED", "AMBER LAMP  =  WHICH WAY TO GO", "CLICK A METER FOR DETAILS" };
        for (auto* l : lines)
            drawPrinted (bg, l, legend.removeFromTop (17), Fonts::label (10.5f, false), juce::Justification::centred);

        // bottom strip
        drawRecessedPanel (bg, todoPanel.toFloat());
        drawRecessedPanel (bg, applyPanel.toFloat());
    });
}

void MainPanel::chooseReference()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a reference track", juce::File(), ReferenceLoader::supportedWildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                                  engine.loadReference (f);
                          });
}

void MainPanel::openFocus (int id)
{
    focus.show (id, engine.getSnapshot(), hopSec);
    focus.setVisible (true);
    focus.toFront (false);
}

void MainPanel::closeFocus()
{
    focus.setVisible (false);
}

void MainPanel::applySnapshot (const AnalysisSnapshot& s)
{
    haveSnapshot = true;

    // header
    if (s.refName.isNotEmpty())
    {
        fileLabel.setText (s.refName + (s.refMissing ? " (NOT FOUND)" : ""));
        fileLabel.setDim (s.refMissing);
    }
    startField.setValue (s.sectionStart, s.refMissing ? 0.0 : s.refDuration);
    endField.setValue (s.sectionEnd > s.sectionStart ? s.sectionEnd : s.refDuration, s.refMissing ? 0.0 : s.refDuration);
    captureBtn.setToggleState (s.captureState == 1, juce::dontSendNotification);
    liveBtn.setEnabled (s.captureState == 2);
    liveBtn.setAlpha (s.captureState == 2 ? 1.0f : 0.55f);
    mixLufs.setText (lufsText (s.mixValid ? s.mixLufs : -70.0f), s.mixValid);
    refLufs.setText (lufsText (s.hasReference ? s.refLufs : -70.0f), s.hasReference);
    diffLufs.setText (s.mixValid && s.hasReference ? ((s.mixLufs - s.refLufs >= 0 ? "+" : "") + juce::String (s.mixLufs - s.refLufs, 1)) : juce::String ("--.-"),
                      s.mixValid && s.hasReference);

    // hero
    hero.setTarget (s.compared ? s.matchPercent / 100.0f : 0.0f);
    hero.setLit (s.hasReference);
    matchDigits.setText (s.compared ? juce::String ((int) std::round (s.matchPercent)) + "%" : juce::String ("--%"), s.compared);

    juce::String status;
    if (s.refLoading && ! s.hasReference)       status = "Scanning the reference... " + juce::String ((int) (s.refLoadProgress * 100)) + "%";
    else if (! s.hasReference && s.refError.isNotEmpty()) status = "Couldn't load the reference: " + s.refError;
    else if (! s.hasReference)                  status = "Load a reference track to begin.";
    else if (s.refMissing)                      status = "Reference file not found - using the saved scan. A/B listening is off.";
    else if (s.refLoading)                      status = "Re-scanning the reference section... " + juce::String ((int) (s.refLoadProgress * 100)) + "%";
    else if (s.refTooShort)                     status = "Warning: the reference is shorter than 5 seconds, so results may be rough.";
    else if (s.captureState == 1)               status = "Capturing your mix: " + juce::String ((int) s.captureSeconds) + " s. Press CAPTURE again to stop.";
    else if (s.captureState == 2)               status = "Comparing your captured section (" + juce::String ((int) s.captureSeconds) + " s). Press LIVE to go back.";
    else if (! s.mixValid)                      status = "Play your mix to compare.";
    else                                        status = s.matchPercent >= 85 ? "Very close to the reference. Fine-tune with the meters." : "Comparing the last 10 seconds. Work down the to-do list.";
    statusLabel.setText (status);
    statusLabel.setDim (! s.hasReference);
    progressStrip.setVisible (s.refLoading);
    progressStrip.progress = s.refLoadProgress;
    progressStrip.repaint();

    for (auto& m : modules) m->setData (s);
    if (focus.isVisible()) focus.setData (s);

    todo.setItems (s.todo, [this] (const juce::String& k) { return engine.isTodoChecked (k); },
                   ! s.hasReference ? "Load a reference track, then play your mix." : ! s.compared ? "Play your mix to see what to change." : "Nothing big to change - your mix is close to the reference!");
}

void MainPanel::tick (float dt)
{
    const float newHop = hopSecondsFor (engine.getSampleRate());
    if (std::abs (newHop - hopSec) > 1.0e-5f)
    {
        hopSec = newHop;
        for (auto& m : modules) m->setHopSeconds (hopSec);
    }

    if (engine.fetchSnapshot())
        applySnapshot (engine.getSnapshot());

    auto* focusView = focus.isVisible() ? focus.getView() : nullptr;

    const int nLive = engine.readLiveFrames (liveBuf.data(), (int) liveBuf.size());
    for (int i = 0; i < nLive; ++i)
    {
        for (auto& m : modules) m->pushLive (liveBuf[(size_t) i]);
        if (focusView) focusView->pushLive (liveBuf[(size_t) i]);
    }
    const int nScope = engine.readScopePoints (scopeBuf.data(), (int) scopeBuf.size() / 2);
    if (nScope > 0)
    {
        modules[Width]->pushScope (scopeBuf.data(), nScope);
        if (focusView && focusView->getModuleId() == Width) focusView->pushScope (scopeBuf.data(), nScope);
    }

    for (auto& m : modules) m->animate (dt);
    if (focusView) focusView->animate (dt);
    hero.animate (dt);

    // recording lamp: blinks red while capturing, steady amber when holding a capture
    blink += dt;
    const int cs = haveSnapshot ? engine.getSnapshot().captureState : 0;
    recLamp.setColour (cs == 2 ? Colours::amber : Colours::redZone);
    recLamp.setLevel (cs == 1 ? (std::fmod (blink, 1.0f) < 0.55f ? 1.0f : 0.15f) : cs == 2 ? 0.8f : 0.0f);
}
} // namespace tf::ui

// =============================================================================
ToneFigureEditor::ToneFigureEditor (ToneFigureProcessor& p)
    : AudioProcessorEditor (p), panel (p)
{
    setLookAndFeel (&lnf);
    addAndMakeVisible (panel);
    setResizable (true, true);
    const int W = tf::ui::MainPanel::W, H = tf::ui::MainPanel::H;
    setResizeLimits ((int) (W * 0.75), (int) (H * 0.75), (int) (W * 1.5), (int) (H * 1.5));
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) W / (double) H);
    setSize (W, H);
    startTimerHz (30);
}

ToneFigureEditor::~ToneFigureEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void ToneFigureEditor::resized()
{
    const float s = (float) getWidth() / (float) tf::ui::MainPanel::W;
    panel.setBounds (0, 0, tf::ui::MainPanel::W, tf::ui::MainPanel::H);
    panel.setTransform (juce::AffineTransform::scale (s));
}

void ToneFigureEditor::timerCallback()
{
    // No animation work while the window is hidden; analysis keeps running in the background.
    if (! isShowing())
        return;
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = lastTick > 0 ? (float) juce::jlimit (0.005, 0.1, (now - lastTick) * 0.001) : 1.0f / 30.0f;
    lastTick = now;
    panel.tick (dt);
}
