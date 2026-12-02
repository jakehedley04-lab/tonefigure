#include "Comparison.h"
#include <cmath>
#include <algorithm>

namespace tf
{
namespace
{
    inline float clamp01 (float x) { return std::clamp (x, 0.0f, 1.0f); }
    inline float lin (float x, float from, float to) { return clamp01 ((x - from) / (to - from)); }

    /** Rounds to the nearest 0.5 and prints without trailing ".0" (e.g. "2.5", "3"). */
    juce::String num (float v)
    {
        const float r = std::round (std::abs (v) * 2.0f) / 2.0f;
        return std::fmod (r, 1.0f) == 0.0f ? juce::String ((int) r) : juce::String (r, 1);
    }

    juce::String pct (float v) { return juce::String ((int) std::round (std::abs (v))) + "%"; }

    MeterReading reading (float mixPos, float refPos, float zone)
    {
        MeterReading m;
        m.valid = true;
        m.mixPos = clamp01 (mixPos);
        m.refPos = clamp01 (refPos);
        m.zone = zone;
        const float d = std::abs (m.mixPos - m.refPos);
        m.status = d < zone ? MatchStatus::Close : d < 2.5f * zone ? MatchStatus::SlightlyOff : MatchStatus::FarOff;
        m.direction = m.status == MatchStatus::Close ? 0.0f : (m.refPos > m.mixPos ? 1.0f : -1.0f);
        m.urgency = m.status == MatchStatus::Close ? 0.0f : std::clamp (0.45f + 0.55f * (d - zone) / (2.5f * zone), 0.45f, 1.0f);
        return m;
    }

    MatchStatus statusFrom (float d, float tc)
    {
        return d < tc ? MatchStatus::Close : d < 2.5f * tc ? MatchStatus::SlightlyOff : MatchStatus::FarOff;
    }

    /** ~85 at the edge of the match zone, ~40 at 2.4x the zone, falls towards 0 beyond. */
    float scoreFrom (float d, float tc) { const float x = 0.4f * d / tc; return 100.0f * std::exp (-x * x); }

    const char* bandName (int b)
    {
        static const char* n[] = { "lows (below 120 Hz)", "low-mids (120-800 Hz)", "high-mids (800 Hz-5 kHz)", "highs (above 5 kHz)" };
        return n[b];
    }
    const char* bandShort (int b)
    {
        static const char* n[] = { "below 120 Hz", "120-800 Hz", "800 Hz-5 kHz", "above 5 kHz" };
        return n[b];
    }
}

// ===========================================================================
// Meter scales. Each one squeezes a few measurements into one dial position.
// ===========================================================================
namespace Scales
{
    float tiltDb (const Fingerprint& f)
    {
        float hi = 0, lo = 0; int nh = 0, nl = 0;
        for (int b = 0; b < kNumThirdOct; ++b)
        {
            const float fc = thirdOctaveCentre (b);
            if (fc >= 1900 && fc <= 16500) { hi += f.spectrum[(size_t) b]; ++nh; }
            if (fc >= 38 && fc <= 320)     { lo += f.spectrum[(size_t) b]; ++nl; }
        }
        return hi / std::max (1, nh) - lo / std::max (1, nl);
    }

    float brightnessPos (const Fingerprint& f) { return lin (tiltDb (f), -32.0f, 0.0f); }

    // "Squashed" = small crest factor, small loudness range, steady loudness.
    float squash (const Fingerprint& f)
    {
        return 0.5f * lin (f.crestDb, 22.0f, 8.0f) + 0.3f * lin (f.lra, 14.0f, 2.0f) + 0.2f * lin (f.shortTermStd, 5.0f, 0.5f);
    }

    float bandSquash (const Fingerprint& f, int b)
    {
        return 0.6f * lin (f.bandCrestDb[(size_t) b], 22.0f, 8.0f) + 0.4f * lin (f.bandVariationDb[(size_t) b], 9.0f, 1.0f);
    }

    // "Sharp" hits = big energy jump at onsets + quick rise time.
    float hits (const Fingerprint& f)
    {
        if (f.onsetRate < 0.2f) return 0.0f;
        return 0.6f * lin (f.transientStrengthDb, 3.0f, 18.0f) + 0.4f * lin (f.attackMs, 40.0f, 3.0f);
    }

    float widthPos (const Fingerprint& f, int b) { return clamp01 (std::sqrt (std::max (0.0f, f.sideToMid[(size_t) b]))); }

    float widthOverall (const Fingerprint& f)
    {
        return 0.1f * widthPos (f, 0) + 0.2f * widthPos (f, 1) + 0.35f * widthPos (f, 2) + 0.35f * widthPos (f, 3);
    }

    // Approximate: flat spectrum + extra HF harmonics + low crest = dense / saturated.
    float warmth (const Fingerprint& f)
    {
        return 0.4f * lin (f.flatness, 0.03f, 0.35f) + 0.4f * lin (f.hfDensityDb, -20.0f, 6.0f) + 0.2f * lin (f.crestDb, 20.0f, 8.0f);
    }

    // Approximate: slow decay + loud gaps between hits = roomy / wet.
    float room (const Fingerprint& f)
    {
        if (f.onsetRate < 0.2f) return 0.5f * lin (f.gapToPeakDb, -40.0f, -6.0f);
        const float decay = f.decayDbPerSec > 0 ? lin (f.decayDbPerSec, 150.0f, 15.0f) : 0.5f;
        return 0.5f * lin (f.gapToPeakDb, -40.0f, -6.0f) + 0.5f * decay;
    }

    float movement (const Fingerprint& f)
    {
        const float mv = (f.bandMovementDb[0] + f.bandMovementDb[1] + f.bandMovementDb[2] + f.bandMovementDb[3]) * 0.25f;
        return 0.7f * lin (f.pumpDb, 0.0f, 8.0f) + 0.3f * lin (mv, 1.0f, 6.0f);
    }
}

std::array<float, kNumThirdOct> spectralDifference (const Fingerprint& mix, const Fingerprint& ref)
{
    std::array<float, kNumThirdOct> d {};
    float mean = 0; int n = 0;
    for (int b = 0; b < kNumThirdOct; ++b)
    {
        d[(size_t) b] = mix.spectrum[(size_t) b] - ref.spectrum[(size_t) b];
        const float fc = thirdOctaveCentre (b);
        if (fc >= 30 && fc <= 18000) { mean += d[(size_t) b]; ++n; }
    }
    mean /= std::max (1, n);
    for (auto& v : d) v -= mean;
    return d;
}

void fillReferenceOnly (const Fingerprint& ref, AnalysisSnapshot& out)
{
    auto refOnly = [] (float pos, float zone) { MeterReading m; m.refPos = clamp01 (pos); m.zone = zone; m.valid = false; return m; };
    auto& M = out.modules;
    M[Brightness].main = refOnly (Scales::brightnessPos (ref), 0.05f);
    M[Punch].main = refOnly (Scales::squash (ref), 0.06f);
    for (int b = 0; b < kNumBands; ++b)
    {
        M[PunchPerArea].sub[(size_t) b] = refOnly (Scales::bandSquash (ref, b), 0.07f);
        M[Width].sub[(size_t) b] = refOnly (Scales::widthPos (ref, b), 0.06f);
    }
    M[PunchPerArea].main = refOnly (0.5f, 0.06f);
    M[Hits].main = refOnly (Scales::hits (ref), 0.06f);
    M[Width].main = refOnly (Scales::widthOverall (ref), 0.05f);
    M[Warmth].main = refOnly (Scales::warmth (ref), 0.07f);
    M[Room].main = refOnly (Scales::room (ref), 0.07f);
    M[Movement].main = refOnly (Scales::movement (ref), 0.07f);
    M[Warmth].approximate = M[Room].approximate = true;
}

void compareFingerprints (const Fingerprint& mix, const Fingerprint& ref, AnalysisSnapshot& out)
{
    auto& M = out.modules;
    for (auto& m : M) m = ModuleResult();
    M[Warmth].approximate = M[Room].approximate = true;
    out.todo.clear();
    out.compared = mix.valid && ref.valid;
    if (! out.compared)
    {
        if (ref.valid) fillReferenceOnly (ref, out);
        return;
    }

    // ---------------------------------------------------------------------
    // 1. BRIGHTNESS / FULLNESS
    // ---------------------------------------------------------------------
    {
        auto& r = M[Brightness];
        const auto diff = spectralDifference (mix, ref);
        float sq = 0; int n = 0;
        for (int b = 0; b < kNumThirdOct; ++b)
        {
            const float fc = thirdOctaveCentre (b);
            if (fc >= 30 && fc <= 18000) { sq += diff[(size_t) b] * diff[(size_t) b]; ++n; }
        }
        const float rms = std::sqrt (sq / std::max (1, n));

        const auto& areas = frequencyAreas();
        for (size_t a = 0; a < areas.size(); ++a)
        {
            float s = 0; int c = 0;
            for (int b = 0; b < kNumThirdOct; ++b)
            {
                const float fc = thirdOctaveCentre (b);
                if (fc >= areas[a].lo * 0.95f && fc < areas[a].hi * 0.95f) { s += diff[(size_t) b]; ++c; }
            }
            out.areaDiffDb[a] = c > 0 ? s / c : 0.0f;
        }

        const float tm = Scales::tiltDb (mix), tr = Scales::tiltDb (ref);
        r.main = reading (Scales::brightnessPos (mix), Scales::brightnessPos (ref), 0.05f);
        r.status = statusFrom (rms, 1.0f);
        r.main.status = r.status;
        if (r.status == MatchStatus::Close) { r.main.direction = 0; r.main.urgency = 0; }
        else
        {
            // the lamps follow the tilt; how bright they glow follows the whole curve
            if (r.main.direction == 0) r.main.direction = tr > tm ? 1.0f : -1.0f;
            r.main.urgency = std::clamp (0.45f + 0.55f * (rms - 1.0f) / 3.0f, 0.45f, 1.0f);
        }
        r.score = scoreFrom (rms, 1.0f);

        int most = 0, least = 0;
        for (int a = 1; a < 10; ++a)
        {
            if (out.areaDiffDb[(size_t) a] > out.areaDiffDb[(size_t) most]) most = a;
            if (out.areaDiffDb[(size_t) a] < out.areaDiffDb[(size_t) least]) least = a;
        }
        const float tooMuch = out.areaDiffDb[(size_t) most], tooLittle = -out.areaDiffDb[(size_t) least];
        const auto& A = areas[(size_t) most];
        const auto& B = areas[(size_t) least];
        const juce::String aHz = juce::String (A.hzLabel) + " Hz", bHz = juce::String (B.hzLabel) + " Hz";

        r.mixValue = "Tilt " + juce::String (tm, 1) + " dB";
        r.refValue = "Tilt " + juce::String (tr, 1) + " dB";
        r.diffValue = "Tone curve off by " + juce::String (rms, 1) + " dB on average";

        if (r.status == MatchStatus::Close)
        {
            r.title = "Brightness matches";
            r.difference = "Your tonal balance is within about 1 dB of the reference.";
            r.action = "Nothing to change here.";
            r.instruction = "Tone balance matches - leave it.";
        }
        else
        {
            juce::StringArray diffParts, doParts;
            if (tooMuch >= 1.0f)
            {
                diffParts.add ("about " + num (tooMuch) + " dB too much around " + aHz + " (the " + A.friendly + ")");
                doParts.add ("turn " + aHz + " down by about " + num (tooMuch) + " dB with a wide EQ bell");
            }
            if (tooLittle >= 1.0f)
            {
                diffParts.add ("about " + num (tooLittle) + " dB too little around " + bHz + " (the " + B.friendly + ")");
                doParts.add ("turn " + bHz + " up by about " + num (tooLittle) + " dB"
                             + (least >= 8 ? " with a high shelf (a tone control that lifts everything above a point)"
                                           : least <= 1 ? " with a low shelf (a tone control that lifts everything below a point)" : " with a wide EQ bell"));
            }
            if (diffParts.isEmpty())
            {
                diffParts.add ("small differences spread across the whole range");
                doParts.add (tr > tm ? "brighten slightly with a gentle high shelf of about 1 dB" : "darken slightly with a gentle high shelf cut of about 1 dB");
            }
            r.difference = "Your mix has " + diffParts.joinIntoString (", and ") + ".";
            r.action = doParts.joinIntoString (", and ").substring (0, 1).toUpperCase()
                     + doParts.joinIntoString (", and ").substring (1) + ".";

            if (tooMuch >= tooLittle && tooMuch >= 1.0f)
            {
                r.title = juce::String ("Too much ") + (most == 3 ? juce::String ("mud") : most == 8 ? juce::String ("top end") : juce::String (A.friendly));
                r.instruction = "Turn " + aHz + " down about " + num (tooMuch) + " dB.";
            }
            else if (tooLittle >= 1.0f)
            {
                r.title = juce::String ("Not enough ") + B.friendly;
                r.instruction = "Turn " + bHz + " up about " + num (tooLittle) + " dB.";
            }
            else
            {
                r.title = tr > tm ? "Mix is a little dark" : "Mix is a little bright";
                r.instruction = tr > tm ? "Brighten the top ~1 dB." : "Darken the top ~1 dB.";
            }
        }
    }

    // ---------------------------------------------------------------------
    // 2. PUNCH (overall dynamics)
    // ---------------------------------------------------------------------
    {
        auto& r = M[Punch];
        r.main = reading (Scales::squash (mix), Scales::squash (ref), 0.06f);
        const float d = std::abs (r.main.mixPos - r.main.refPos);
        r.status = r.main.status;
        r.score = scoreFrom (d, 0.06f);
        const float crestDiff = mix.crestDb - ref.crestDb;
        r.mixValue = "Peaks " + juce::String (mix.crestDb, 1) + " dB over average, range " + juce::String (mix.lra, 1) + " LU";
        r.refValue = "Peaks " + juce::String (ref.crestDb, 1) + " dB over average, range " + juce::String (ref.lra, 1) + " LU";
        r.diffValue = "Peak difference " + juce::String (crestDiff, 1) + " dB";

        if (r.status == MatchStatus::Close)
        {
            r.title = "Punch matches";
            r.difference = "Your mix's loud and quiet moments behave like the reference's.";
            r.action = "Nothing to change here.";
            r.instruction = "Punch matches - leave it.";
        }
        else if (r.main.refPos > r.main.mixPos)
        {
            const int lo = (int) std::clamp (std::floor (std::abs (crestDiff) * 0.7f), 1.0f, 5.0f);
            r.title = "Reference is more squashed";
            r.difference = "The reference's loud and quiet moments are closer together - its peaks stick out about "
                         + num (std::max (0.5f, crestDiff)) + " dB less than yours.";
            r.action = "Add gentle compression (an automatic volume rider) with about " + juce::String (lo) + "-" + juce::String (lo + 1)
                     + " dB of gain reduction, a slow attack (around 30 ms) and a medium release (around 150 ms).";
            r.instruction = "Compress gently: " + juce::String (lo) + "-" + juce::String (lo + 1) + " dB, slow attack.";
        }
        else
        {
            const int lo = (int) std::clamp (std::floor (std::abs (crestDiff) * 0.7f), 1.0f, 5.0f);
            r.title = "Your mix is over-squashed";
            r.difference = "Your mix is flatter than the reference - it has lost some bounce and its peaks stick out "
                         + num (std::max (0.5f, -crestDiff)) + " dB less.";
            r.action = "Back off your bus compressor or limiter by about " + juce::String (lo) + "-" + juce::String (lo + 1)
                     + " dB of gain reduction, or use a slower attack so hits get through.";
            r.instruction = "Ease off compression ~" + juce::String (lo) + " dB.";
        }
    }

    // ---------------------------------------------------------------------
    // 3. PUNCH PER AREA (4 bands)
    // ---------------------------------------------------------------------
    {
        auto& r = M[PunchPerArea];
        float sum = 0, worst = -1; int wb = 0;
        for (int b = 0; b < kNumBands; ++b)
        {
            r.sub[(size_t) b] = reading (Scales::bandSquash (mix, b), Scales::bandSquash (ref, b), 0.07f);
            const float d = std::abs (r.sub[(size_t) b].mixPos - r.sub[(size_t) b].refPos);
            sum += d;
            if (d > worst) { worst = d; wb = b; }
        }
        const float avg = sum / kNumBands;
        r.main = reading (0.5f + (r.sub[(size_t) wb].mixPos - r.sub[(size_t) wb].refPos), 0.5f, 0.07f);
        r.status = statusFrom (avg, 0.07f);
        r.score = scoreFrom (avg, 0.07f);
        const auto& w = r.sub[(size_t) wb];
        r.mixValue = r.refValue = {};
        for (int b = 0; b < kNumBands; ++b)
        {
            r.mixValue << (b ? ", " : "") << juce::String (mix.bandCrestDb[(size_t) b], 1) << " dB";
            r.refValue << (b ? ", " : "") << juce::String (ref.bandCrestDb[(size_t) b], 1) << " dB";
        }
        r.mixValue = "Peaks over average (lows to highs): " + r.mixValue;
        r.refValue = "Peaks over average (lows to highs): " + r.refValue;
        r.diffValue = "Biggest difference in the " + juce::String (bandName (wb));

        const float varDiff = mix.bandVariationDb[(size_t) wb] - ref.bandVariationDb[(size_t) wb];
        if (r.status == MatchStatus::Close && w.status == MatchStatus::Close)
        {
            r.status = MatchStatus::Close;
            r.title = "Punch per area matches";
            r.difference = "Each frequency area moves like the reference's.";
            r.action = "Nothing to change here.";
            r.instruction = "All areas match - leave them.";
        }
        else if (w.refPos > w.mixPos)
        {
            if (r.status == MatchStatus::Close) r.status = MatchStatus::SlightlyOff;
            r.title = "Your " + juce::String (bandName (wb)).upToFirstOccurrenceOf (" (", false, false) + " jump around too much";
            r.difference = "Your " + juce::String (bandName (wb)) + " jump around more than the reference's (about "
                         + num (std::max (0.5f, varDiff)) + " dB more up-and-down).";
            r.action = "Compress just " + juce::String (bandShort (wb)) + " with a multiband compressor (a compressor that only works on one frequency area), aiming for 2-3 dB of gain reduction.";
            r.instruction = "Compress " + juce::String (bandShort (wb)) + " 2-3 dB.";
        }
        else
        {
            if (r.status == MatchStatus::Close) r.status = MatchStatus::SlightlyOff;
            r.title = "Your " + juce::String (bandName (wb)).upToFirstOccurrenceOf (" (", false, false) + " are too squashed";
            r.difference = "Your " + juce::String (bandName (wb)) + " are flatter than the reference's.";
            r.action = "Ease off any compression or limiting on " + juce::String (bandShort (wb)) + " by 1-2 dB, or use a slower attack.";
            r.instruction = "Less squash " + juce::String (bandShort (wb)) + ".";
        }
    }

    // ---------------------------------------------------------------------
    // 4. HITS (transients)
    // ---------------------------------------------------------------------
    {
        auto& r = M[Hits];
        r.main = reading (Scales::hits (mix), Scales::hits (ref), 0.06f);
        r.status = r.main.status;
        r.score = scoreFrom (std::abs (r.main.mixPos - r.main.refPos), 0.06f);
        const float sd = ref.transientStrengthDb - mix.transientStrengthDb;
        r.mixValue = "Hits jump " + juce::String (mix.transientStrengthDb, 1) + " dB, rise in " + juce::String (mix.attackMs, 1) + " ms";
        r.refValue = "Hits jump " + juce::String (ref.transientStrengthDb, 1) + " dB, rise in " + juce::String (ref.attackMs, 1) + " ms";
        r.diffValue = "Hit strength difference " + juce::String (-sd, 1) + " dB";
        if (r.status == MatchStatus::Close)
        {
            r.title = "Hits match";
            r.difference = "Your drum hits are as strong and quick as the reference's.";
            r.action = "Nothing to change here.";
            r.instruction = "Hits match - leave them.";
        }
        else if (r.main.refPos > r.main.mixPos)
        {
            const bool slower = mix.attackMs > ref.attackMs + 1.0f;
            r.title = slower ? "Hits are softer and slower" : "Hits are softer";
            r.difference = "Your drum hits are " + juce::String (slower ? "softer and slower" : "softer")
                         + " than the reference's (about " + num (std::max (0.5f, sd)) + " dB less jump).";
            r.action = "Add attack with a transient shaper (a tool that makes hits pop) by about +" + num (std::clamp (sd, 1.0f, 6.0f))
                     + " dB, or use a compressor with a slower attack (20-40 ms) on the drums.";
            r.instruction = "Add attack ~" + num (std::clamp (sd, 1.0f, 6.0f)) + " dB on drums.";
        }
        else
        {
            r.title = "Hits are too spiky";
            r.difference = "Your drum hits poke out more sharply than the reference's (about " + num (std::max (0.5f, -sd)) + " dB more jump).";
            r.action = "Soften them: lower the attack on a transient shaper by about " + num (std::clamp (-sd, 1.0f, 6.0f))
                     + " dB, or use a faster compressor attack (1-5 ms) on the drums.";
            r.instruction = "Soften hits ~" + num (std::clamp (-sd, 1.0f, 6.0f)) + " dB.";
        }
    }

    // ---------------------------------------------------------------------
    // 5. WIDTH (stereo per band)
    // ---------------------------------------------------------------------
    {
        auto& r = M[Width];
        static const float wts[] = { 0.2f, 0.2f, 0.3f, 0.3f };
        float dsum = 0, worst = -1; int wb = 0;
        for (int b = 0; b < kNumBands; ++b)
        {
            r.sub[(size_t) b] = reading (Scales::widthPos (mix, b), Scales::widthPos (ref, b), 0.06f);
            const float d = std::abs (r.sub[(size_t) b].mixPos - r.sub[(size_t) b].refPos);
            dsum += d * wts[b];
            if (d * wts[b] > worst) { worst = d * wts[b]; wb = b; }
        }
        r.main = reading (Scales::widthOverall (mix), Scales::widthOverall (ref), 0.05f);
        r.status = statusFrom (dsum, 0.05f);
        r.score = scoreFrom (dsum, 0.05f);

        out.monoWarning = mix.sideToMid[0] > 0.12f || mix.correlationLow5 < 0.0f || mix.correlation[0] < 0.5f;
        r.mixValue = r.refValue = {};
        for (int b = 0; b < kNumBands; ++b)
        {
            r.mixValue << (b ? ", " : "") << (int) std::round (100.0f * Scales::widthPos (mix, b)) << "%";
            r.refValue << (b ? ", " : "") << (int) std::round (100.0f * Scales::widthPos (ref, b)) << "%";
        }
        r.mixValue = "Width (lows to highs): " + r.mixValue + ", correlation " + juce::String (mix.overallCorrelation, 2);
        r.refValue = "Width (lows to highs): " + r.refValue + ", correlation " + juce::String (ref.overallCorrelation, 2);
        r.diffValue = "Biggest difference in the " + juce::String (bandName (wb));

        auto changePct = [&] (int b)
        {
            const float m = std::max (0.02f, Scales::widthPos (mix, b)), f = std::max (0.0f, Scales::widthPos (ref, b));
            return std::clamp ((f / m - 1.0f) * 100.0f, -50.0f, 50.0f);
        };

        if (r.status == MatchStatus::Close)
        {
            r.title = "Width matches";
            r.difference = "Your stereo spread is like the reference's in every area.";
            r.action = "Nothing to change here.";
            r.instruction = "Width matches - leave it.";
        }
        else
        {
            juce::StringArray dp, ap;
            for (int b = 0; b < kNumBands; ++b)
            {
                const auto& s = r.sub[(size_t) b];
                if (s.status == MatchStatus::Close) continue;
                const float c = changePct (b);
                if (s.refPos > s.mixPos)
                {
                    if (b == 0) continue; // never suggest widening the bass
                    dp.add ("your " + juce::String (bandName (b)) + " are narrower");
                    ap.add ("widen " + juce::String (bandShort (b)) + " by about " + pct (c));
                }
                else
                {
                    dp.add ("your " + juce::String (bandName (b)) + " are wider");
                    ap.add ("narrow " + juce::String (bandShort (b)) + " by about " + pct (c));
                }
            }
            if (dp.isEmpty()) { dp.add ("your stereo spread is a little different"); ap.add ("check your stereo wideners"); }
            r.title = r.sub[(size_t) wb].refPos > r.sub[(size_t) wb].mixPos && wb > 0 ? "Mix is too narrow" : "Mix is too wide";
            if (wb == 0) r.title = "Bass is too wide";
            r.difference = "Compared to the reference, " + dp.joinIntoString (" and ") + ".";
            const auto a = ap.joinIntoString (", and ");
            r.action = a.substring (0, 1).toUpperCase() + a.substring (1) + " (use a stereo width or mid/side tool).";
            r.instruction = ap[0].substring (0, 1).toUpperCase() + ap[0].substring (1) + ".";
        }
    }

    // ---------------------------------------------------------------------
    // 6. WARMTH / GRIT (approximate)
    // ---------------------------------------------------------------------
    {
        auto& r = M[Warmth];
        r.main = reading (Scales::warmth (mix), Scales::warmth (ref), 0.07f);
        r.status = r.main.status;
        r.score = scoreFrom (std::abs (r.main.mixPos - r.main.refPos), 0.07f);
        r.mixValue = "Density " + juce::String ((int) std::round (r.main.mixPos * 100)) + " / 100 (approx.)";
        r.refValue = "Density " + juce::String ((int) std::round (r.main.refPos * 100)) + " / 100 (approx.)";
        r.diffValue = "Difference " + juce::String ((int) std::round ((r.main.mixPos - r.main.refPos) * 100)) + " points";
        if (r.status == MatchStatus::Close)
        {
            r.title = "Warmth matches";
            r.difference = "Your mix sounds about as dense and warm as the reference (estimate).";
            r.action = "Nothing to change here.";
            r.instruction = "Warmth matches - leave it.";
        }
        else if (r.main.refPos > r.main.mixPos)
        {
            r.title = "Reference sounds warmer";
            r.difference = "The reference sounds denser and warmer than your mix (estimate).";
            r.action = "Try light tape or tube saturation (gentle distortion that adds warmth) on the mix bus or key elements - start subtle, about 10-20% drive.";
            r.instruction = "Add light tape/tube saturation.";
        }
        else
        {
            r.title = "Mix sounds grittier";
            r.difference = "Your mix sounds more distorted or gritty than the reference (estimate).";
            r.action = "Check for clipping and back off any saturation or distortion drive by about a third.";
            r.instruction = "Back off saturation a little.";
        }
    }

    // ---------------------------------------------------------------------
    // 7. ROOM (approximate)
    // ---------------------------------------------------------------------
    {
        auto& r = M[Room];
        r.main = reading (Scales::room (mix), Scales::room (ref), 0.07f);
        r.status = r.main.status;
        r.score = scoreFrom (std::abs (r.main.mixPos - r.main.refPos), 0.07f);
        const float gd = mix.gapToPeakDb - ref.gapToPeakDb;
        r.mixValue = "Tails fade " + juce::String ((int) std::round (mix.decayDbPerSec)) + " dB/s, gaps " + juce::String (mix.gapToPeakDb, 1) + " dB under hits";
        r.refValue = "Tails fade " + juce::String ((int) std::round (ref.decayDbPerSec)) + " dB/s, gaps " + juce::String (ref.gapToPeakDb, 1) + " dB under hits";
        r.diffValue = "Gap level difference " + juce::String (gd, 1) + " dB";
        if (r.status == MatchStatus::Close)
        {
            r.title = "Room matches";
            r.difference = "Your amount of space and reverb is close to the reference (estimate).";
            r.action = "Nothing to change here.";
            r.instruction = "Room matches - leave it.";
        }
        else if (r.main.refPos < r.main.mixPos)
        {
            r.title = "Reference is drier";
            r.difference = "The reference is drier - your mix has more tail between hits (about " + num (std::max (0.5f, gd)) + " dB more).";
            r.action = "Shorten your reverbs (lower the decay time) or turn the reverb returns down by about " + num (std::clamp (gd, 1.0f, 6.0f)) + " dB.";
            r.instruction = "Turn reverbs down ~" + num (std::clamp (gd, 1.0f, 6.0f)) + " dB.";
        }
        else
        {
            r.title = "Reference is roomier";
            r.difference = "The reference has more space around the sounds (about " + num (std::max (0.5f, -gd)) + " dB more tail between hits).";
            r.action = "Add a little more reverb or room, or turn the reverb returns up by about " + num (std::clamp (-gd, 1.0f, 6.0f)) + " dB.";
            r.instruction = "Add reverb ~" + num (std::clamp (-gd, 1.0f, 6.0f)) + " dB.";
        }
    }

    // ---------------------------------------------------------------------
    // 8. MOVEMENT (sidechain pumping, tone changing over time)
    // ---------------------------------------------------------------------
    {
        auto& r = M[Movement];
        r.main = reading (Scales::movement (mix), Scales::movement (ref), 0.07f);
        r.status = r.main.status;
        r.score = scoreFrom (std::abs (r.main.mixPos - r.main.refPos), 0.07f);
        const float pd = ref.pumpDb - mix.pumpDb;
        r.mixValue = "Bass dips " + juce::String (mix.pumpDb, 1) + " dB after kicks";
        r.refValue = "Bass dips " + juce::String (ref.pumpDb, 1) + " dB after kicks";
        r.diffValue = "Dip difference " + juce::String (-pd, 1) + " dB";
        if (r.status == MatchStatus::Close)
        {
            r.title = "Movement matches";
            r.difference = "Your mix moves and breathes like the reference.";
            r.action = "Nothing to change here.";
            r.instruction = "Movement matches - leave it.";
        }
        else if (r.main.refPos > r.main.mixPos)
        {
            if (pd > 1.0f)
            {
                r.title = "Reference's bass ducks on kicks";
                r.difference = "The reference's bass dips by about " + num (ref.pumpDb) + " dB each time the kick hits; yours dips " + num (mix.pumpDb) + " dB.";
                r.action = "Try sidechain compression on the bass from the kick (the bass dips each time the kick hits), aiming for about "
                         + num (std::clamp (pd, 1.0f, 8.0f)) + " dB of dip, or use a dynamic EQ.";
                r.instruction = "Sidechain bass to kick ~" + num (std::clamp (pd, 1.0f, 8.0f)) + " dB.";
            }
            else
            {
                r.title = "Reference moves more";
                r.difference = "The reference's tone changes more over time than yours.";
                r.action = "Add a bit of automation or movement - e.g. filter sweeps or level rides between sections.";
                r.instruction = "Add more movement over time.";
            }
        }
        else
        {
            r.title = pd < -1.0f ? "Your mix pumps more" : "Your mix wobbles more";
            r.difference = pd < -1.0f ? "Your bass dips about " + num (-pd) + " dB more after kicks than the reference's."
                                      : "Your tone changes more over time than the reference's.";
            r.action = pd < -1.0f ? "Reduce your sidechain amount by about " + num (std::clamp (-pd, 1.0f, 8.0f)) + " dB or use a faster release."
                                  : "Smooth out big level or EQ changes between sections.";
            r.instruction = pd < -1.0f ? "Less sidechain ~" + num (std::clamp (-pd, 1.0f, 8.0f)) + " dB." : "Steady the tone a little.";
        }
    }

    // ---------------------------------------------------------------------
    // Overall match % and the to-do list
    // ---------------------------------------------------------------------
    float total = 0;
    for (int m = 0; m < NumModules; ++m)
    {
        total += kModuleWeights[(size_t) m] * M[(size_t) m].score;
        M[(size_t) m].priority = (100.0f - M[(size_t) m].score) * kModuleWeights[(size_t) m];
        if (M[(size_t) m].status != MatchStatus::Close)
            out.todo.push_back ({ juce::String (m) + ":" + M[(size_t) m].title, M[(size_t) m].title,
                                  M[(size_t) m].difference, M[(size_t) m].action, M[(size_t) m].priority });
    }
    out.matchPercent = total;

    if (out.monoWarning)
        out.todo.push_back ({ "mono", "Check your mix in mono",
                              "Some of your stereo parts cancel out when played on one speaker (phone, club, radio), especially in the bass.",
                              "Keep everything below 120 Hz centred (mono) and check wide effects with a mono button.", 30.0f });

    std::stable_sort (out.todo.begin(), out.todo.end(), [] (const TodoItem& a, const TodoItem& b) { return a.priority > b.priority; });
}
} // namespace tf
