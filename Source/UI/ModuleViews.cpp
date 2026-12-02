#include "ModuleViews.h"

namespace tf::ui
{
const ModuleInfo& moduleInfo (int id)
{
    static const ModuleInfo info[NumModules] = {
        { "BRIGHTNESS / FULLNESS", "DARKEN", "BRIGHTEN",
          "Shows the tone balance from deep bass to air. A column above the line means your mix has too much in that area; below means too little.",
          "This compares how much energy your mix has in each frequency area (after matching loudness). Columns above the centre line show areas where you have more than the reference, columns below show where you have less. The round meter shows the overall tilt: darker (more lows) to brighter (more highs)." },
        { "PUNCH", "LOOSEN", "SQUASH",
          "Shows how much your mix's volume jumps around. Left is loose and dynamic, right is squashed and flat like a heavily compressed master.",
          "Punch looks at how far your peaks stick out above the average level (crest factor), how much the loudness moves over a few seconds (loudness range), and how steady it is. The small meter below moves live with the loudness jumps in the music." },
        { "PUNCH PER AREA", "LOOSEN", "SQUASH",
          "The same punch reading split into lows, low-mids, high-mids and highs, so you can see which area is jumping around.",
          "The mix is split at 120 Hz, 800 Hz and 5 kHz. For each area ToneFigure measures how far peaks stick out and how much the level moves. If one area is much looser than the reference, compress just that area." },
        { "HITS", "SOFTEN", "SHARPEN",
          "The needle flicks on every drum hit. The faint red ghost needle shows how sharp the reference's hits are.",
          "Hits finds the start of every drum hit and measures how big the jump in energy is and how quickly it rises to its peak. Sharp hits have a big, fast jump. Soft hits rise slowly." },
        { "WIDTH", "NARROW", "WIDEN",
          "Shows how wide the stereo picture is in four areas. The green screen is a live picture of your stereo image; amber is the reference's typical shape.",
          "Width compares the 'side' (stereo) energy to the 'mid' (centre) energy in four areas. A tall thin shape on the screen is mono, a wide shape is wide stereo. The MONO SAFE lamp turns red if parts of your mix would cancel out on a mono speaker." },
        { "WARMTH / GRIT", "CLEANER", "WARMER",
          "An estimate of how dense, warm or gritty the mix sounds, like tape or tube saturation. The valve glows brighter the more saturated it sounds.",
          "This is an approximate reading. It combines how 'filled-in' the spectrum is, how much extra high-frequency harmonic energy there is, and how squashed the peaks are. Saturation and distortion raise all three." },
        { "ROOM", "DRIER", "WETTER",
          "An estimate of how much reverb and space there is. The small screen shows how the sound dies away after each hit; amber is the reference.",
          "This is an approximate reading. After every hit ToneFigure measures how fast the sound fades and how much sound remains in the gaps between hits. Long, loud tails mean a roomy or wet mix; fast-fading tails mean a dry mix." },
        { "MOVEMENT", "STEADIER", "MORE PUMP",
          "The paper chart draws your bass level over time; red ticks mark kicks and amber shows how the reference's bass ducks around a kick.",
          "Movement watches the bass level around each kick drum hit to detect 'pumping' (sidechain ducking), and how much the tone balance changes over time. Pumping mixes have bass that dips right after every kick." },
    };
    return info[juce::jlimit (0, NumModules - 1, id)];
}

ModuleView::ModuleView (int moduleId, bool exp)
    : id (moduleId), expanded (exp),
      leftLamp (Colours::amber, moduleInfo (moduleId).leftLamp, Lamp::LabelPos::Right),
      matchedLamp (Colours::green, "MATCHED", Lamp::LabelPos::Right),
      rightLamp (Colours::amber, moduleInfo (moduleId).rightLamp, Lamp::LabelPos::Left)
{
    addAndMakeVisible (leftLamp);
    addAndMakeVisible (matchedLamp);
    addAndMakeVisible (rightLamp);
    addAndMakeVisible (tape);
    tape.setText ("Load a reference track to begin.");
    tape.setDim (true);
    tape.setAngle (moduleId % 2 ? -0.012f : 0.01f);
    if (! expanded)
        setTooltip (juce::String (moduleInfo (moduleId).help) + "\n\nClick for the detailed view.");
    setMouseCursor (expanded ? juce::MouseCursor::NormalCursor : juce::MouseCursor::PointingHandCursor);
}

void ModuleView::resized()
{
    auto r = getLocalBounds();
    auto tapeArea = r.removeFromBottom (expanded ? 54 : 46);
    auto lampRow = r.removeFromBottom (expanded ? 30 : 24);
    tape.setBounds (tapeArea.reduced (2, 3));
    tape.setFontHeight (expanded ? 14.0f : 11.0f);
    const int w = lampRow.getWidth() / 3;
    leftLamp.setBounds (lampRow.removeFromLeft (w).reduced (2, 3));
    rightLamp.setBounds (lampRow.removeFromRight (w).reduced (2, 3));
    matchedLamp.setBounds (lampRow.reduced (4, 3));
    layoutMeters (r.reduced (0, 2));
}

void ModuleView::mouseUp (const juce::MouseEvent& e)
{
    if (! expanded && onClick && e.mouseWasClicked())
        onClick (id);
}

void ModuleView::paintOverChildren (juce::Graphics& g)
{
    if (hover && ! expanded)
    {
        g.setColour (Colours::amber.withAlpha (0.5f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 4.0f, 1.0f);
    }
}

void ModuleView::setData (const AnalysisSnapshot& s)
{
    const auto& m = s.modules[(size_t) id];
    const bool active = s.compared;
    updateLamps (m.main, active);
    if (active)
    {
        // the module's overall status decides the green lamp (e.g. Brightness uses the whole curve)
        matchedLamp.setLevel (m.status == MatchStatus::Close ? 1.0f : 0.0f);
        if (m.status == MatchStatus::Close) { leftLamp.setLevel (0); rightLamp.setLevel (0); }
        tape.setText (m.instruction);
        tape.setDim (false);
    }
    else
    {
        tape.setDim (true);
        tape.setText (! s.hasReference ? "Load a reference track to begin."
                      : s.refLoading ? "Scanning the reference..."
                      : "Play your mix to compare.");
    }
}

void ModuleView::updateLamps (const MeterReading& m, bool active)
{
    if (! active || ! m.valid)
    {
        leftLamp.setLevel (0); rightLamp.setLevel (0); matchedLamp.setLevel (0);
        return;
    }
    leftLamp.setLevel (m.direction < 0 ? m.urgency : 0.0f);
    rightLamp.setLevel (m.direction > 0 ? m.urgency : 0.0f);
    matchedLamp.setLevel (m.matched() ? 1.0f : 0.0f);
}

namespace
{
// ============================================================================
// 1. Brightness: 10-column bank + small DARKER/BRIGHTER VU
// ============================================================================
class BrightnessView : public ModuleView
{
public:
    explicit BrightnessView (bool e) : ModuleView (Brightness, e), vu ("DARKER", "BRIGHTER", "TILT")
    {
        addAndMakeVisible (columns);
        addAndMakeVisible (vu);
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        const auto& m = s.modules[Brightness].main;
        columns.setDiffs (s.areaDiffDb, s.compared);
        vu.setTarget (s.compared ? m.mixPos : 0.0f);
        vu.setReference (m.refPos, m.zone, s.hasReference);
        vu.setLit (s.hasReference);
    }
    void animate (float dt) override { columns.animate (dt); vu.animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        if (expanded) { vu.setBounds (r.removeFromRight (r.getWidth() / 3).reduced (6, r.getHeight() / 6)); columns.setBounds (r.reduced (4)); }
        else { vu.setBounds (r.removeFromBottom (r.getHeight() * 2 / 5).withSizeKeepingCentre (juce::jmin (130, r.getWidth()), r.getHeight() * 2 / 5)); columns.setBounds (r); }
    }
private:
    BandColumns columns;
    VUMeter vu;
};

// ============================================================================
// 2. Punch: VU + live loudness-jumps needle
// ============================================================================
class PunchView : public ModuleView
{
public:
    explicit PunchView (bool e) : ModuleView (Punch, e), vu ("LOOSE /\nJUMPY", "SQUASHED /\nFLAT", "PUNCH"), jumps ("JUMPS", "QUIET", "LOUD")
    {
        addAndMakeVisible (vu);
        addAndMakeVisible (jumps);
        jumps.setCentreLine (true);
        jumps.setBallistics (22.0f, 10.0f);
        jumps.setTarget (0.5f);
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        const auto& m = s.modules[Punch].main;
        vu.setTarget (s.compared ? m.mixPos : 0.0f);
        vu.setReference (m.refPos, m.zone, s.hasReference);
        vu.setLit (s.hasReference);
    }
    void pushLive (const LiveFrame& f) override { jumps.setTarget (0.5f + juce::jlimit (-0.5f, 0.5f, f.jumpDb / 12.0f)); }
    void animate (float dt) override { vu.animate (dt); jumps.animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        jumps.setBounds (r.removeFromBottom (expanded ? 36 : 26).reduced (2, 2));
        vu.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), (int) (r.getHeight() * 1.6f)), r.getHeight()));
    }
private:
    VUMeter vu;
    LinearMeter jumps;
};

// ============================================================================
// 3. Punch per area: four small VUs with their own matched lamps
// ============================================================================
class PerAreaView : public ModuleView
{
public:
    explicit PerAreaView (bool e) : ModuleView (PunchPerArea, e)
    {
        static const char* names[] = { "LOWS", "LOW-MIDS", "HIGH-MIDS", "HIGHS" };
        for (int i = 0; i < 4; ++i)
        {
            meters[(size_t) i] = std::make_unique<VUMeter> ("LOOSE", "SQUASHED", names[i]);
            lamps[(size_t) i] = std::make_unique<Lamp> (Colours::green);
            addAndMakeVisible (*meters[(size_t) i]);
            addAndMakeVisible (*lamps[(size_t) i]);
        }
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        for (size_t i = 0; i < 4; ++i)
        {
            const auto& m = s.modules[PunchPerArea].sub[i];
            meters[i]->setTarget (s.compared ? m.mixPos : 0.0f);
            meters[i]->setReference (m.refPos, m.zone, s.hasReference);
            meters[i]->setLit (s.hasReference);
            lamps[i]->setLevel (s.compared && m.matched() ? 1.0f : 0.0f);
        }
    }
    void animate (float dt) override { for (auto& m : meters) m->animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        if (expanded)
        {
            const int w = r.getWidth() / 4;
            for (size_t i = 0; i < 4; ++i)
            {
                auto c = r.removeFromLeft (w).reduced (4, 0);
                lamps[i]->setBounds (c.removeFromBottom (20).withSizeKeepingCentre (18, 18));
                meters[i]->setBounds (c.withSizeKeepingCentre (c.getWidth(), juce::jmin (c.getHeight(), (int) (c.getWidth() * 0.75f))));
            }
        }
        else
        {
            const int w = r.getWidth() / 2, h = r.getHeight() / 2;
            for (size_t i = 0; i < 4; ++i)
            {
                auto c = juce::Rectangle<int> (r.getX() + (int) (i % 2) * w, r.getY() + (int) (i / 2) * h, w, h).reduced (2);
                lamps[i]->setBounds (c.getRight() - 13, c.getY() + 1, 12, 12);
                meters[i]->setBounds (c);
            }
        }
        for (auto& l : lamps) l->toFront (false);
    }
private:
    std::array<std::unique_ptr<VUMeter>, 4> meters;
    std::array<std::unique_ptr<Lamp>, 4> lamps;
};

// ============================================================================
// 4. Hits: fast needle that flicks on each hit + red ghost needle (reference)
// ============================================================================
class HitsView : public ModuleView
{
public:
    explicit HitsView (bool e) : ModuleView (Hits, e), vu ("SOFT HITS", "SHARP HITS", "HITS")
    {
        addAndMakeVisible (vu);
        vu.setBallistics (60.0f, 7.0f, 0.6f);
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        const auto& m = s.modules[Hits].main;
        mixPos = s.compared ? m.mixPos : 0.0f;
        active = s.compared;
        vu.setReference (m.refPos, m.zone, s.hasReference);
        vu.setGhost (m.refPos, s.hasReference);
        vu.setLit (s.hasReference);
    }
    void pushLive (const LiveFrame& f) override
    {
        if (f.onset && active)
        {
            vu.setTarget (juce::jlimit (0.0f, 1.0f, mixPos * (0.75f + 0.5f * f.hitStrength)));
            hold = 0.06f;
        }
    }
    void animate (float dt) override
    {
        hold -= dt;
        if (hold <= 0) vu.setTarget (0.0f);
        vu.animate (dt);
    }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        vu.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), (int) (r.getHeight() * 1.5f)), r.getHeight()));
    }
private:
    VUMeter vu;
    float mixPos = 0, hold = 0;
    bool active = false;
};

// ============================================================================
// 5. Width: vectorscope + 4 band needles + MONO SAFE lamp
// ============================================================================
class WidthView : public ModuleView
{
public:
    explicit WidthView (bool e) : ModuleView (Width, e), scope (Scope::Mode::Vector), mono (Colours::green, "MONO SAFE", Lamp::LabelPos::Below)
    {
        static const char* names[] = { "LOWS", "LOW-MIDS", "HI-MIDS", "HIGHS" };
        addAndMakeVisible (scope);
        addAndMakeVisible (mono);
        for (int i = 0; i < 4; ++i)
        {
            bands[(size_t) i] = std::make_unique<LinearMeter> (names[i], "NARROW", "WIDE");
            addAndMakeVisible (*bands[(size_t) i]);
        }
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        for (size_t i = 0; i < 4; ++i)
        {
            const auto& m = s.modules[Width].sub[i];
            bands[i]->setTarget (s.compared ? m.mixPos : 0.0f);
            bands[i]->setReference (m.refPos, m.zone, s.hasReference);
        }
        const float refSm = 0.1f * s.ref.sideToMid[0] + 0.2f * s.ref.sideToMid[1] + 0.35f * s.ref.sideToMid[2] + 0.35f * s.ref.sideToMid[3];
        scope.setReferenceShape (refSm, s.hasReference);
        if (s.mixValid)
        {
            mono.setColour (s.monoWarning ? Colours::redZone : Colours::green);
            mono.setLevel (1.0f);
        }
        else mono.setLevel (0.0f);
    }
    void pushScope (const float* xy, int n) override { scope.pushScope (xy, n); }
    void animate (float dt) override { scope.animate (dt); for (auto& b : bands) b->animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        auto left = r.removeFromLeft (juce::jmin (r.getHeight(), r.getWidth() * 9 / 20));
        mono.setBounds (left.removeFromBottom (expanded ? 34 : 28));
        scope.setBounds (left);
        const int h = r.getHeight() / 4;
        for (auto& b : bands) b->setBounds (r.removeFromTop (h).reduced (2, expanded ? 8 : 4));
    }
private:
    Scope scope;
    Lamp mono;
    std::array<std::unique_ptr<LinearMeter>, 4> bands;
};

// ============================================================================
// 6. Warmth: VU (APPROX) + glowing valve
// ============================================================================
class WarmthView : public ModuleView
{
public:
    explicit WarmthView (bool e) : ModuleView (Warmth, e), vu ("CLEAN", "WARM /\nGRITTY", "WARMTH")
    {
        vu.setApprox (true);
        addAndMakeVisible (vu);
        addAndMakeVisible (tube);
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        const auto& m = s.modules[Warmth].main;
        vu.setTarget (s.compared ? m.mixPos : 0.0f);
        vu.setReference (m.refPos, m.zone, s.hasReference);
        vu.setLit (s.hasReference);
        tube.setTarget (s.compared ? m.mixPos : 0.0f);
        tube.setReference (m.refPos, s.hasReference);
    }
    void animate (float dt) override { vu.animate (dt); tube.animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        tube.setBounds (r.removeFromRight (r.getWidth() * 3 / 10));
        vu.setBounds (r.withSizeKeepingCentre (r.getWidth(), juce::jmin (r.getHeight(), (int) (r.getWidth() * 0.8f))));
    }
private:
    VUMeter vu;
    TubeGlow tube;
};

// ============================================================================
// 7. Room: VU (APPROX) + decay oscilloscope
// ============================================================================
class RoomView : public ModuleView
{
public:
    explicit RoomView (bool e) : ModuleView (Room, e), vu ("DRY", "ROOMY /\nWET", "ROOM"), scope (Scope::Mode::Decay)
    {
        vu.setApprox (true);
        addAndMakeVisible (vu);
        addAndMakeVisible (scope);
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        const auto& m = s.modules[Room].main;
        vu.setTarget (s.compared ? m.mixPos : 0.0f);
        vu.setReference (m.refPos, m.zone, s.hasReference);
        vu.setLit (s.hasReference);
        scope.setReferenceDecay (s.ref.decayCurve, s.hasReference);
        scope.setMixDecay (s.mix.decayCurve, s.mixValid);
    }
    void pushLive (const LiveFrame& f) override { scope.pushLive (f); }
    void setHopSeconds (float h) override { scope.setHopSeconds (h); }
    void animate (float dt) override { vu.animate (dt); scope.animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        if (expanded) { scope.setBounds (r.removeFromRight (r.getWidth() / 2).reduced (6)); vu.setBounds (r.reduced (6)); }
        else { scope.setBounds (r.removeFromBottom (r.getHeight() * 2 / 5)); vu.setBounds (r.withSizeKeepingCentre (juce::jmin (r.getWidth(), (int) (r.getHeight() * 1.6f)), r.getHeight())); }
    }
private:
    VUMeter vu;
    Scope scope;
};

// ============================================================================
// 8. Movement: paper chart recorder + STEADY/PUMPING needle
// ============================================================================
class MovementView : public ModuleView
{
public:
    explicit MovementView (bool e) : ModuleView (Movement, e), meter ("", "STEADY", "PUMPING")
    {
        addAndMakeVisible (chart);
        addAndMakeVisible (meter);
    }
    void setData (const AnalysisSnapshot& s) override
    {
        ModuleView::setData (s);
        const auto& m = s.modules[Movement].main;
        meter.setTarget (s.compared ? m.mixPos : 0.0f);
        meter.setReference (m.refPos, m.zone, s.hasReference);
        chart.setReferenceKickCurve (s.ref.kickCurve, s.hasReference && s.ref.kickCount >= 3);
    }
    void pushLive (const LiveFrame& f) override { chart.pushLive (f); }
    void setHopSeconds (float h) override { chart.setHopSeconds (h); }
    void animate (float dt) override { chart.animate (dt); meter.animate (dt); }
protected:
    void layoutMeters (juce::Rectangle<int> r) override
    {
        meter.setBounds (r.removeFromBottom (expanded ? 34 : 24).reduced (2, 1));
        chart.setBounds (r);
    }
private:
    ChartRecorder chart;
    LinearMeter meter;
};
} // namespace

std::unique_ptr<ModuleView> createModuleView (int id, bool expanded)
{
    switch (id)
    {
        case Brightness:   return std::make_unique<BrightnessView> (expanded);
        case Punch:        return std::make_unique<PunchView> (expanded);
        case PunchPerArea: return std::make_unique<PerAreaView> (expanded);
        case Hits:         return std::make_unique<HitsView> (expanded);
        case Width:        return std::make_unique<WidthView> (expanded);
        case Warmth:       return std::make_unique<WarmthView> (expanded);
        case Room:         return std::make_unique<RoomView> (expanded);
        default:           return std::make_unique<MovementView> (expanded);
    }
}
} // namespace tf::ui
