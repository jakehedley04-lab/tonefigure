// Host-style test harness: drives the real ToneFigureProcessor and editor.
// Build with -DTONEFIGURE_BUILD_TESTS=ON; run ToneFigureHarness <outputDir>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "Common/Params.h"

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "[ OK ]" : "[FAIL]", what.toRawUTF8());
    if (! ok) ++failures;
}

// simple "song" generator (kick, bass, hats, chords)
void renderSong (juce::AudioBuffer<float>& b, double fs, juce::int64 startSample, float bass, bool sidechain, float width, juce::Random& rnd)
{
    const double pi2 = juce::MathConstants<double>::twoPi;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = (double) (startSample + i) / fs, tb = std::fmod (t, 0.5), th = std::fmod (t + 0.25, 0.5);
        const float kick = (float) (std::sin (pi2 * (50 + 100 * std::exp (-tb * 30)) * tb) * std::exp (-tb * 12)) * 0.5f;
        const float duck = sidechain ? (float) (1.0 - 0.75 * std::exp (-tb * 8.0)) : 1.0f;
        const float bs = (float) std::sin (pi2 * 55.0 * t) * 0.25f * bass * duck;
        const float hat = (rnd.nextFloat() * 2 - 1) * (float) std::exp (-th * 60) * 0.12f;
        const float c1 = (float) std::sin (pi2 * 440.0 * t) * 0.06f, c2 = (float) std::sin (pi2 * 554.0 * t) * 0.06f;
        const float side = (rnd.nextFloat() * 2 - 1) * 0.03f * width;
        b.setSample (0, i, kick + bs + hat + c1 * (0.5f + width) + c2 * (0.5f - 0.5f * width) + side);
        if (b.getNumChannels() > 1)
            b.setSample (1, i, kick + bs + hat * 0.9f + c2 * (0.5f + width) + c1 * (0.5f - 0.5f * width) - side);
    }
}

bool allFinite (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
            if (! std::isfinite (b.getSample (ch, i))) return false;
    return true;
}

void setParam (ToneFigureProcessor& p, const char* id, float plainValue)
{
    auto* prm = p.getParameters().getParameter (id);
    prm->setValueNotifyingHost (prm->convertTo0to1 (plainValue));
}

// The tests run on a worker thread (acting as the host's audio thread) while the
// main thread runs the message loop; UI work is marshalled with onMsg().
void pumpMessages (int ms) { juce::Thread::sleep (ms); }

template <typename F>
void onMsg (F&& f)
{
    juce::MessageManager::getInstance()->callFunctionOnMessageThread ([] (void* d) -> void* { (*static_cast<std::remove_reference_t<F>*> (d))(); return nullptr; }, &f);
}

/** Runs audio through the processor in real-time-ish chunks so the analysis thread keeps up. */
void playSong (ToneFigureProcessor& p, double fs, int block, double seconds, float bass, bool sc, float width, bool realtime)
{
    juce::Random rnd (3);
    juce::AudioBuffer<float> buf (2, block);
    juce::MidiBuffer midi;
    juce::int64 pos = 0;
    const auto total = (juce::int64) (fs * seconds);
    while (pos < total)
    {
        renderSong (buf, fs, pos, bass, sc, width, rnd);
        p.processBlock (buf, midi);
        pos += block;
        if (realtime && (pos % (juce::int64) (fs * 0.05)) < block)
            pumpMessages (45);
    }
}

void snapshot (juce::Component& c, const juce::File& file, float scale)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream out (file);
    juce::PNGImageFormat png;
    png.writeImageToStream (img, out);
    std::printf ("       wrote %s (%dx%d)\n", file.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
}
} // namespace

void runTests (const juce::File outDir)
{

    // ---- 1. sample rates, block sizes, mono, silence, denormals ----
    {
        ToneFigureProcessor p;
        check (p.getLatencySamples() == 0, "Reports zero latency");
        auto layout = p.getBusesLayout();
        layout.inputBuses.getReference (0) = juce::AudioChannelSet::mono();
        check (p.checkBusesLayoutSupported (layout), "Mono in -> stereo out supported");
        layout.outputBuses.getReference (0) = juce::AudioChannelSet::mono();
        check (! p.checkBusesLayoutSupported (layout), "Mono out rejected");

        bool ok = true;
        for (double fs : { 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
            for (int block : { 32, 256, 4096 })
            {
                p.prepareToPlay (fs, block);
                setParam (p, tf::ParamIDs::apply, 1.0f);
                juce::Random rnd (1);
                juce::AudioBuffer<float> buf (2, block);
                juce::MidiBuffer midi;
                for (int k = 0; k < 20; ++k) { renderSong (buf, fs, (juce::int64) k * block, 1, false, 0.5f, rnd); p.processBlock (buf, midi); ok &= allFinite (buf); }
                buf.clear();
                for (int k = 0; k < 10; ++k) { p.processBlock (buf, midi); ok &= allFinite (buf); }
                buf.setSample (0, 0, 1.0e-39f);
                p.processBlock (buf, midi); ok &= allFinite (buf);
            }
        check (ok, "44.1-192 kHz x 32/256/4096 blocks incl. silence & denormals: output finite");

        // variable block sizes in one session
        p.prepareToPlay (48000.0, 512);
        juce::MidiBuffer midi; juce::Random rnd (2); bool ok2 = true;
        for (int n : { 1, 7, 512, 13, 300, 512, 64 })
        {
            juce::AudioBuffer<float> b (2, n);
            renderSong (b, 48000.0, 0, 1, false, 0.5f, rnd);
            p.processBlock (b, midi); ok2 &= allFinite (b);
        }
        check (ok2, "Odd / varying block sizes");
    }

    // ---- 2. Write a reference WAV and load it ----
    const double fs = 48000.0;
    const auto refFile = outDir.getChildFile ("test_reference.wav");
    {
        juce::AudioBuffer<float> ref (2, (int) (fs * 24));
        juce::Random rnd (9);
        renderSong (ref, fs, 0, 1.0f, true, 1.0f, rnd);
        refFile.deleteFile();
        juce::WavAudioFormat wav;
        std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (new juce::FileOutputStream (refFile), 44100.0, 2, 24, {}, 0));
        w->writeFromAudioSampleBuffer (ref, 0, ref.getNumSamples()); // written as 44.1 kHz -> tests resampling to 48 kHz
    }

    ToneFigureProcessor p;
    p.prepareToPlay (fs, 256);
    auto& eng = p.getEngine();
    eng.loadReference (refFile);
    for (int i = 0; i < 400 && ! (eng.fetchSnapshot() && eng.getSnapshot().hasReference && ! eng.getSnapshot().refLoading); ++i)
        pumpMessages (25);
    {
        const auto& s = eng.getSnapshot();
        check (s.hasReference, "Reference loaded and scanned (" + s.refName + ", " + juce::String (s.refDuration, 1) + " s, " + juce::String (s.refLufs, 1) + " LUFS)");
        check (eng.getRefAudioForAudioThread() != nullptr && std::abs (eng.getRefAudioForAudioThread()->sampleRate - fs) < 1, "Reference resampled 44.1 -> 48 kHz for A/B");
    }

    // ---- 3. Play a mix through it, check the comparison ----
    playSong (p, fs, 256, 12.0, 1.8f, false, 0.2f, true);
    pumpMessages (400);
    eng.fetchSnapshot();
    float before = 0;
    {
        const auto& s = eng.getSnapshot();
        before = s.matchPercent;
        check (s.mixValid && s.compared, "Mix analysed live, match " + juce::String (s.matchPercent, 1) + "%, mix " + juce::String (s.mixLufs, 1) + " LUFS");
        check (! s.todo.empty(), "To-do top item: " + (s.todo.empty() ? juce::String() : s.todo[0].title + " -> " + s.todo[0].action));
    }

    // ---- 4. Editor screenshots (grid, then focus view) ----
    {
        std::unique_ptr<juce::AudioProcessorEditor> ed;
        onMsg ([&] { ed.reset (p.createEditor()); ed->setVisible (true); ed->addToDesktop (0); });
        playSong (p, fs, 256, 3.0, 1.8f, false, 0.2f, true);
        onMsg ([&] { snapshot (*ed, outDir.getChildFile ("ui_main.png"), 1.0f); snapshot (*ed, outDir.getChildFile ("ui_main_2x.png"), 2.0f);
                     ed->setSize ((int) (1280 * 0.75), (int) (820 * 0.75)); });
        pumpMessages (100);
        onMsg ([&] { snapshot (*ed, outDir.getChildFile ("ui_small_75pct.png"), 1.0f); ed->setSize (1280, 820); });

        // open the focus view for Brightness by simulating a click on its panel
        onMsg ([&] {
        if (auto* panel = ed->getChildComponent (0))
        {
            auto* target = panel->getComponentAt (150, 250);
            while (target != nullptr && dynamic_cast<juce::SettableTooltipClient*> (target) == nullptr) target = target->getParentComponent();
            if (target != nullptr)
            {
                const auto pt = target->getLocalBounds().getCentre().toFloat();
                juce::MouseEvent e (juce::Desktop::getInstance().getMainMouseSource(), pt, juce::ModifierKeys(), 1.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                    target, target, juce::Time::getCurrentTime(), pt, juce::Time::getCurrentTime(), 1, false);
                target->mouseUp (e);
            }
        } });
        playSong (p, fs, 256, 2.0, 1.8f, false, 0.2f, true);
        onMsg ([&] { snapshot (*ed, outDir.getChildFile ("ui_focus_brightness.png"), 1.0f); });

        // apply on, re-snapshot after it settles
        setParam (p, tf::ParamIDs::apply, 1.0f);
        setParam (p, tf::ParamIDs::apply, 0.0f);
        setParam (p, tf::ParamIDs::apply, 1.0f);
        playSong (p, fs, 256, 14.0, 1.8f, false, 0.2f, true);
        pumpMessages (400);
        onMsg ([&] { ed.reset(); });
    }

    {
        const auto& s = eng.getSnapshot();
        check (s.matchPercent > before, "After Apply the match improves: " + juce::String (before, 1) + "% -> " + juce::String (s.matchPercent, 1) + "%");
    }

    // ---- 5. A/B listen outputs the reference ----
    {
        setParam (p, tf::ParamIDs::abListen, 1.0f);
        juce::AudioBuffer<float> b (2, 4096); juce::MidiBuffer midi;
        for (int k = 0; k < 8; ++k) { b.clear(); p.processBlock (b, midi); }
        check (b.getRMSLevel (0, 0, 4096) > 0.01f, "A/B plays the reference (silent input -> RMS " + juce::String (b.getRMSLevel (0, 0, 4096), 3) + ")");
        setParam (p, tf::ParamIDs::abListen, 0.0f);
    }

    // ---- 6. State save / restore (and missing file) ----
    {
        setParam (p, tf::ParamIDs::amount, 42.0f);
        eng.setSection (2.0, 12.0);
        pumpMessages (1500);
        juce::MemoryBlock state;
        p.getStateInformation (state);

        ToneFigureProcessor p2;
        p2.setStateInformation (state.getData(), (int) state.getSize());
        p2.prepareToPlay (fs, 256);
        pumpMessages (1500);
        p2.getEngine().fetchSnapshot();
        const auto& s2 = p2.getEngine().getSnapshot();
        check (std::abs (p2.getParameters().getRawParameterValue (tf::ParamIDs::amount)->load() - 42.0f) < 0.2f, "Amount restored");
        check (s2.hasReference && std::abs (s2.sectionStart - 2.0) < 0.05 && std::abs (s2.sectionEnd - 12.0) < 0.05, "Reference + section restored (" + juce::String (s2.sectionStart, 1) + "-" + juce::String (s2.sectionEnd, 1) + " s)");

        refFile.deleteFile();
        ToneFigureProcessor p3;
        p3.setStateInformation (state.getData(), (int) state.getSize());
        p3.prepareToPlay (fs, 256);
        pumpMessages (800);
        p3.getEngine().fetchSnapshot();
        const auto& s3 = p3.getEngine().getSnapshot();
        check (s3.refMissing && s3.hasReference, "Missing file: saved fingerprint kept + 'not found' flag");
        std::unique_ptr<juce::AudioProcessorEditor> ed3;
        onMsg ([&] { ed3.reset (p3.createEditor()); ed3->setVisible (true); ed3->addToDesktop (0); });
        pumpMessages (500);
        onMsg ([&] { snapshot (*ed3, outDir.getChildFile ("ui_missing_ref.png"), 1.0f); ed3.reset(); });
    }

    // ---- 7. Empty state screenshot ----
    {
        ToneFigureProcessor p4;
        p4.prepareToPlay (fs, 256);
        std::unique_ptr<juce::AudioProcessorEditor> ed;
        onMsg ([&] { ed.reset (p4.createEditor()); ed->setVisible (true); ed->addToDesktop (0); });
        pumpMessages (500);
        onMsg ([&] { snapshot (*ed, outDir.getChildFile ("ui_empty.png"), 1.0f); ed.reset(); });
    }

    // ---- 8. CPU cost of the audio thread (Apply on) ----
    {
        ToneFigureProcessor pc;
        pc.prepareToPlay (48000.0, 256);
        juce::MemoryBlock st; p.getStateInformation (st); pc.setStateInformation (st.getData(), (int) st.getSize());
        setParam (pc, tf::ParamIDs::apply, 1.0f);
        juce::AudioBuffer<float> b (2, 256); juce::MidiBuffer midi; juce::Random rnd (5);
        renderSong (b, 48000.0, 0, 1, false, 0.5f, rnd);
        const int blocks = (int) (48000.0 * 20 / 256);
        const double t0 = juce::Time::getMillisecondCounterHiRes();
        for (int k = 0; k < blocks; ++k) pc.processBlock (b, midi);
        const double ms = juce::Time::getMillisecondCounterHiRes() - t0;
        check (ms < 20000 * 0.03, "Audio thread: 20 s of audio in " + juce::String (ms, 1) + " ms (" + juce::String (ms / 200.0, 2) + "% of one core)");
    }

    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL HARNESS CHECKS PASSED" : "SOME CHECKS FAILED", failures);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::File outDir (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    outDir.createDirectory();
    std::thread worker ([outDir] { runTests (outDir); juce::MessageManager::getInstance()->stopDispatchLoop(); });
    juce::MessageManager::getInstance()->runDispatchLoop();
    worker.join();
    return failures == 0 ? 0 : 1;
}
