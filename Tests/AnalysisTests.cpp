// Offline checks for the analysis and DSP code using synthetic signals.
// Build with -DTONEFIGURE_BUILD_TESTS=ON and run ToneFigureTests.
#include <juce_core/juce_core.h>
#include "Analysis/StreamingAnalyser.h"
#include "Analysis/Aggregator.h"
#include "Analysis/Comparison.h"
#include "Analysis/FixFitter.h"
#include "DSP/ToneChain.h"

using namespace tf;

namespace
{
int failures = 0;
void check (bool ok, const juce::String& what)
{
    std::printf ("%s  %s\n", ok ? "[ OK ]" : "[FAIL]", what.toRawUTF8());
    if (! ok) ++failures;
}

struct Stereo { std::vector<float> L, R; };

Fingerprint analyse (const Stereo& s, double fs)
{
    StreamingAnalyser a; a.prepare (fs);
    FeatureStore st;
    a.process (s.L.data(), s.R.data(), (int) s.L.size(), st);
    return aggregateFeatures (st, a.getTiming(), 0);
}

// A little "song": kick + bass + noisy hats + chords, optional sidechain on the bass
Stereo makeSong (double fs, double seconds, float bassGain, bool sidechain, float width, float reverb, juce::uint32 seed = 1)
{
    juce::Random rnd ((juce::int64) seed);
    const int n = (int) (fs * seconds);
    Stereo s; s.L.assign ((size_t) n, 0); s.R.assign ((size_t) n, 0);
    const double beat = 0.5; // 120 bpm
    float revL = 0, revR = 0;
    double phB = 0, phC1 = 0, phC2 = 0;
    for (int i = 0; i < n; ++i)
    {
        const double t = i / fs;
        const double tb = std::fmod (t, beat);
        const float kick = (float) (std::sin (2 * juce::MathConstants<double>::pi * (50 + 100 * std::exp (-tb * 30)) * tb) * std::exp (-tb * 12)) * 0.6f;
        float duck = 1.0f;
        if (sidechain) duck = (float) (1.0 - 0.75 * std::exp (-tb * 8.0));
        phB += 2 * juce::MathConstants<double>::pi * 55.0 / fs;
        const float bass = (float) std::sin (phB) * 0.3f * bassGain * duck;
        const double th = std::fmod (t + 0.25, beat);
        const float hat = (rnd.nextFloat() * 2 - 1) * (float) std::exp (-th * 60) * 0.15f;
        phC1 += 2 * juce::MathConstants<double>::pi * 440.0 / fs; phC2 += 2 * juce::MathConstants<double>::pi * 554.0 / fs;
        const float chordL = (float) (std::sin (phC1) * 0.08), chordR = (float) (std::sin (phC2) * 0.08);
        const float noiseSide = (rnd.nextFloat() * 2 - 1) * 0.03f * width;
        float l = kick + bass + hat + chordL * (0.5f + width) + chordR * (0.5f - width * 0.5f) + noiseSide;
        float r = kick + bass + hat * 0.9f + chordR * (0.5f + width) + chordL * (0.5f - width * 0.5f) - noiseSide;
        revL = revL * 0.9995f + l * 0.0005f * reverb * 40; revR = revR * 0.9993f + r * 0.0005f * reverb * 40;
        s.L[(size_t) i] = l + revL; s.R[(size_t) i] = r + revR;
    }
    return s;
}
}

int main()
{
    const double fs = 48000.0;

    // ---- 1. LUFS of a stereo 997 Hz sine at -20 dBFS should be -20 LUFS ----
    {
        Stereo s; const int n = (int) (fs * 10);
        s.L.resize ((size_t) n); s.R.resize ((size_t) n);
        for (int i = 0; i < n; ++i) s.L[(size_t) i] = s.R[(size_t) i] = 0.1f * (float) std::sin (2 * juce::MathConstants<double>::pi * 997.0 * i / fs);
        auto f = analyse (s, fs);
        check (std::abs (f.integratedLufs + 20.0f) < 0.15f, "Sine -20 dBFS -> " + juce::String (f.integratedLufs, 2) + " LUFS (expect -20.0)");
        check (std::abs (f.crestDb - 3.01f) < 0.3f, "Sine crest " + juce::String (f.crestDb, 2) + " dB (expect 3.0)");
        check (f.overallCorrelation > 0.99f, "Mono sine correlation " + juce::String (f.overallCorrelation, 3));
        check (f.lra < 0.5f, "Steady sine LRA " + juce::String (f.lra, 2));
        // same at 96 kHz
        const double fs2 = 96000.0; Stereo s2; const int n2 = (int) (fs2 * 10);
        s2.L.resize ((size_t) n2); s2.R.resize ((size_t) n2);
        for (int i = 0; i < n2; ++i) s2.L[(size_t) i] = s2.R[(size_t) i] = 0.1f * (float) std::sin (2 * juce::MathConstants<double>::pi * 997.0 * i / fs2);
        auto f2 = analyse (s2, fs2);
        check (std::abs (f2.integratedLufs + 20.0f) < 0.15f, "96 kHz sine -> " + juce::String (f2.integratedLufs, 2) + " LUFS");
    }

    // ---- 2. Silence ----
    {
        Stereo s; s.L.assign ((size_t) (fs * 5), 0); s.R = s.L;
        auto f = analyse (s, fs);
        check (! f.valid, "Silence gives no fingerprint");
    }

    // ---- 3. Songs: reference vs a muddier, narrower, non-pumping, wetter mix ----
    auto refSong = makeSong (fs, 20, 1.0f, true, 1.0f, 0.2f, 1);
    auto mixSong = makeSong (fs, 20, 1.8f, false, 0.2f, 1.5f, 2);
    auto ref = analyse (refSong, fs);
    auto mix = analyse (mixSong, fs);
    check (ref.valid && mix.valid, "Song fingerprints valid");
    std::printf ("   ref: LUFS %.1f crest %.1f onsets/s %.2f strength %.1f attack %.1fms pump %.1f kicks %d decay %.0f gap %.1f\n",
                 ref.integratedLufs, ref.crestDb, ref.onsetRate, ref.transientStrengthDb, ref.attackMs, ref.pumpDb, ref.kickCount, ref.decayDbPerSec, ref.gapToPeakDb);
    std::printf ("   mix: LUFS %.1f crest %.1f onsets/s %.2f strength %.1f attack %.1fms pump %.1f kicks %d decay %.0f gap %.1f\n",
                 mix.integratedLufs, mix.crestDb, mix.onsetRate, mix.transientStrengthDb, mix.attackMs, mix.pumpDb, mix.kickCount, mix.decayDbPerSec, mix.gapToPeakDb);
    check (ref.onsetRate > 1.5f && ref.onsetRate < 6.0f, "Onsets found (" + juce::String (ref.onsetRate, 2) + "/s, expect ~4)");
    check (ref.pumpDb > mix.pumpDb + 2.0f, "Sidechain detected: ref pump " + juce::String (ref.pumpDb, 1) + " dB vs mix " + juce::String (mix.pumpDb, 1));
    check (Scales::widthPos (ref, 3) > Scales::widthPos (mix, 3), "Reference highs wider than mix");

    AnalysisSnapshot snap;
    compareFingerprints (mix, ref, snap);
    std::printf ("   Match %.1f%%\n", snap.matchPercent);
    for (int m = 0; m < NumModules; ++m)
        std::printf ("   [%d] score %5.1f %-12s | %s\n       -> %s\n       tape: %s\n", m, snap.modules[(size_t) m].score,
                     statusText (snap.modules[(size_t) m].status).toRawUTF8(), snap.modules[(size_t) m].difference.toRawUTF8(),
                     snap.modules[(size_t) m].action.toRawUTF8(), snap.modules[(size_t) m].instruction.toRawUTF8());
    std::printf ("   areas:"); for (auto a : snap.areaDiffDb) std::printf (" %.1f", a); std::printf ("\n");
    check (snap.areaDiffDb[1] > 2.0f, "Bass area shows too much bass in mix (" + juce::String (snap.areaDiffDb[1], 1) + " dB)");
    check (! snap.todo.empty(), "To-do list has " + juce::String ((int) snap.todo.size()) + " items, top: " + (snap.todo.empty() ? juce::String() : snap.todo[0].title));

    AnalysisSnapshot same;
    compareFingerprints (ref, ref, same);
    check (same.matchPercent > 99.0f, "Reference vs itself = " + juce::String (same.matchPercent, 1) + "%");

    // ---- 4. Apply: fit fixes, process the mix, re-analyse ----
    auto fx = fitFixes (mix, ref);
    std::printf ("   fix: %d EQ bands, side gains %.2f %.2f %.2f %.2f, comp %d ratio %.2f thr %.1f\n", fx.numEq,
                 fx.sideGain[0], fx.sideGain[1], fx.sideGain[2], fx.sideGain[3], (int) fx.compActive, fx.compRatio, fx.compThresholdDb);
    for (int k = 0; k < fx.numEq; ++k)
        std::printf ("     band %d type %d %.0f Hz %+.1f dB Q %.2f\n", k, fx.eq[(size_t) k].type, fx.eq[(size_t) k].freq, fx.eq[(size_t) k].gainDb, fx.eq[(size_t) k].q);
    check (fx.numEq > 0 && fx.numEq <= 10, "Match EQ uses 1..10 bands");
    bool clamped = true; for (int k = 0; k < fx.numEq; ++k) clamped &= std::abs (fx.eq[(size_t) k].gainDb) <= 6.0f;
    check (clamped, "EQ gains within +/-6 dB");
    check (fx.sideGain[0] <= 1.0f, "Bass never widened");

    for (float amt : { 0.6f, 1.0f })
    {
        ToneChain chain; chain.prepare (fs); fx.serial = 7; chain.setFixSettings (fx);
        auto processed = mixSong;
        ChainParams p; p.active = true; p.amount = amt;
        for (size_t pos = 0; pos < processed.L.size(); pos += 256)
        {
            const int n = (int) std::min<size_t> (256, processed.L.size() - pos);
            chain.process (processed.L.data() + pos, processed.R.data() + pos, n, p);
        }
        auto after = analyse (processed, fs);
        AnalysisSnapshot s2; compareFingerprints (after, ref, s2);
        check (s2.modules[Brightness].score > snap.modules[Brightness].score,
               "Amount " + juce::String ((int) (amt * 100)) + "%: brightness score " + juce::String (snap.modules[Brightness].score, 1) + " -> " + juce::String (s2.modules[Brightness].score, 1)
               + ", match " + juce::String (snap.matchPercent, 1) + " -> " + juce::String (s2.matchPercent, 1));
        check (std::abs (after.integratedLufs - mix.integratedLufs) < 1.0f,
               "Auto gain keeps loudness: " + juce::String (mix.integratedLufs, 2) + " -> " + juce::String (after.integratedLufs, 2) + " LUFS");
    }

    // ---- 5. Chain off = bit-exact bypass ----
    {
        ToneChain chain; chain.prepare (fs); chain.setFixSettings (fx);
        auto x = mixSong; ChainParams p; p.active = false;
        chain.process (x.L.data(), x.R.data(), 4096, p);
        bool same2 = true; for (int i = 0; i < 4096; ++i) same2 &= x.L[(size_t) i] == mixSong.L[(size_t) i];
        check (same2, "Apply off is a clean bypass");
    }

    // ---- 6. Fingerprint state round trip ----
    {
        auto back = Fingerprint::fromValueTree (ref.toValueTree());
        check (back.valid && std::abs (back.spectrum[10] - ref.spectrum[10]) < 0.01f && std::abs (back.pumpDb - ref.pumpDb) < 0.01f, "Fingerprint save/load round trip");
        auto fb = fixFromValueTree (fixToValueTree (fx));
        check (fb.numEq == fx.numEq && std::abs (fb.eq[0].gainDb - fx.eq[0].gainDb) < 0.01f, "Fix save/load round trip");
    }

    std::printf ("\n%s (%d failures)\n", failures == 0 ? "ALL TESTS PASSED" : "SOME TESTS FAILED", failures);
    return failures == 0 ? 0 : 1;
}
