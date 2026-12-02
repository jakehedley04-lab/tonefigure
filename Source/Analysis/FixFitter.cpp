#include "FixFitter.h"
#include "Comparison.h"
#include "Common/Biquad.h"

namespace tf
{
namespace
{
    constexpr double fitFs = 96000.0; // design rate for fitting (little warping below 18 kHz)

    BiquadCoeffs designBand (const EqBand& b, double fs)
    {
        switch (b.type)
        {
            case EqBand::LowShelf:  return BiquadCoeffs::lowShelf (fs, b.freq, b.q, b.gainDb);
            case EqBand::HighShelf: return BiquadCoeffs::highShelf (fs, b.freq, b.q, b.gainDb);
            default:                return BiquadCoeffs::peak (fs, b.freq, b.q, b.gainDb);
        }
    }

    bool inRange (int b) { const float fc = thirdOctaveCentre (b); return fc >= 30.0f && fc <= 18000.0f; }
}

FixSettings fitFixes (const Fingerprint& mix, const Fingerprint& ref)
{
    FixSettings fx;
    if (! (mix.valid && ref.valid))
        return fx;
    fx.valid = true;

    // ----- Match EQ -----
    // target = what we need to ADD to the mix = reference minus mix
    auto diff = spectralDifference (mix, ref);
    std::array<float, kNumThirdOct> target {};
    for (int b = 0; b < kNumThirdOct; ++b) target[(size_t) b] = inRange (b) ? -diff[(size_t) b] : 0.0f;

    // light smoothing so we fit the trend, not every wiggle
    {
        auto t = target;
        for (int b = 1; b < kNumThirdOct - 1; ++b)
            if (inRange (b))
                target[(size_t) b] = 0.25f * t[(size_t) b - 1] + 0.5f * t[(size_t) b] + 0.25f * t[(size_t) b + 1];
    }

    auto residual = target;
    auto responseOf = [] (const EqBand& e)
    {
        std::array<float, kNumThirdOct> r {};
        const auto c = designBand (e, fitFs);
        for (int b = 0; b < kNumThirdOct; ++b) r[(size_t) b] = inRange (b) ? (float) c.magnitudeDb (fitFs, thirdOctaveCentre (b)) : 0.0f;
        return r;
    };

    for (int k = 0; k < FixSettings::maxEqBands; ++k)
    {
        int best = -1; float bestAbs = 0.5f;
        for (int b = 0; b < kNumThirdOct; ++b)
            if (inRange (b) && std::abs (residual[(size_t) b]) > bestAbs) { bestAbs = std::abs (residual[(size_t) b]); best = b; }
        if (best < 0) break;

        const float g = residual[(size_t) best];
        const float fc = thirdOctaveCentre (best);
        EqBand e;
        if (fc <= 45.0f)
        {
            e.type = EqBand::LowShelf; e.freq = fc * 1.6f; e.q = 0.707f;
        }
        else if (fc >= 12000.0f)
        {
            e.type = EqBand::HighShelf; e.freq = fc / 1.5f; e.q = 0.707f;
        }
        else
        {
            // width of the bump: neighbouring bands with the same sign and at least half the size
            int lo = best, hi = best;
            while (lo > 0 && inRange (lo - 1) && residual[(size_t) lo - 1] * g > 0 && std::abs (residual[(size_t) lo - 1]) >= std::abs (g) * 0.5f) --lo;
            while (hi < kNumThirdOct - 1 && inRange (hi + 1) && residual[(size_t) hi + 1] * g > 0 && std::abs (residual[(size_t) hi + 1]) >= std::abs (g) * 0.5f) ++hi;
            const double octaves = std::max (1.0, (double) (hi - lo + 1)) / 3.0;
            const double p = std::pow (2.0, octaves);
            e.type = EqBand::Peak;
            e.freq = fc;
            e.q = (float) std::clamp (std::sqrt (p) / (p - 1.0), 0.4, 4.0);
        }
        e.gainDb = std::clamp (g, -6.0f, 6.0f);
        fx.eq[(size_t) fx.numEq++] = e;
        const auto r = responseOf (e);
        for (int b = 0; b < kNumThirdOct; ++b) residual[(size_t) b] -= r[(size_t) b];
    }

    // two refinement passes: re-solve each band's gain against the others
    for (int pass = 0; pass < 2; ++pass)
    {
        for (int k = 0; k < fx.numEq; ++k)
        {
            auto& e = fx.eq[(size_t) k];
            auto others = target;
            for (int j = 0; j < fx.numEq; ++j)
                if (j != k)
                {
                    const auto r = responseOf (fx.eq[(size_t) j]);
                    for (int b = 0; b < kNumThirdOct; ++b) others[(size_t) b] -= r[(size_t) b];
                }
            // least squares gain on the unit-gain shape (shape scales ~linearly in dB)
            EqBand unit = e; unit.gainDb = 1.0f;
            const auto shape = responseOf (unit);
            double num = 0, den = 0;
            for (int b = 0; b < kNumThirdOct; ++b) { num += shape[(size_t) b] * others[(size_t) b]; den += shape[(size_t) b] * shape[(size_t) b]; }
            if (den > 1e-6) e.gainDb = (float) std::clamp (num / den, -6.0, 6.0);
        }
    }

    // ----- Width per band -----
    for (int b = 0; b < 4; ++b)
    {
        const float m = mix.sideToMid[(size_t) b], r = ref.sideToMid[(size_t) b];
        float g = 1.0f;
        if (m > 1.0e-4f)
            g = std::sqrt (r / m);
        g = std::clamp (g, 0.7f, 1.3f);
        if (b == 0) g = std::min (g, 1.0f); // never widen the bass
        fx.sideGain[(size_t) b] = g;
    }

    // ----- Glue compression -----
    const float crestDiff = mix.crestDb - ref.crestDb;
    if (crestDiff > 0.75f)
    {
        fx.compActive = true;
        fx.compRatio = std::clamp (1.5f + 0.25f * crestDiff, 1.5f, 3.0f);
        const float wantGr = std::clamp (crestDiff * 0.8f, 1.0f, 4.0f);
        fx.compThresholdDb = mix.peakDb - wantGr / (1.0f - 1.0f / fx.compRatio);
        fx.compAttackMs = std::clamp (30.0f - 3.0f * crestDiff, 10.0f, 30.0f);
    }
    return fx;
}

juce::ValueTree fixToValueTree (const FixSettings& f)
{
    juce::ValueTree t ("Fix");
    t.setProperty ("valid", f.valid, nullptr);
    t.setProperty ("numEq", f.numEq, nullptr);
    juce::StringArray eq;
    for (int i = 0; i < f.numEq; ++i)
    {
        const auto& e = f.eq[(size_t) i];
        eq.add (juce::String (e.type) + "," + juce::String (e.freq) + "," + juce::String (e.gainDb) + "," + juce::String (e.q));
    }
    t.setProperty ("eq", eq.joinIntoString (";"), nullptr);
    t.setProperty ("side", juce::String (f.sideGain[0]) + "," + juce::String (f.sideGain[1]) + "," + juce::String (f.sideGain[2]) + "," + juce::String (f.sideGain[3]), nullptr);
    t.setProperty ("compActive", f.compActive, nullptr);
    t.setProperty ("compThr", f.compThresholdDb, nullptr);
    t.setProperty ("compRatio", f.compRatio, nullptr);
    t.setProperty ("compAttack", f.compAttackMs, nullptr);
    return t;
}

FixSettings fixFromValueTree (const juce::ValueTree& t)
{
    FixSettings f;
    if (! t.hasType ("Fix")) return f;
    f.valid = (bool) t.getProperty ("valid", false);
    auto bands = juce::StringArray::fromTokens (t.getProperty ("eq").toString(), ";", "");
    for (auto& b : bands)
    {
        auto p = juce::StringArray::fromTokens (b, ",", "");
        if (p.size() != 4 || f.numEq >= FixSettings::maxEqBands) continue;
        EqBand e;
        e.type = std::clamp (p[0].getIntValue(), 0, 2);
        e.freq = std::clamp (p[1].getFloatValue(), 20.0f, 20000.0f);
        e.gainDb = std::clamp (p[2].getFloatValue(), -6.0f, 6.0f);
        e.q = std::clamp (p[3].getFloatValue(), 0.3f, 6.0f);
        f.eq[(size_t) f.numEq++] = e;
    }
    auto s = juce::StringArray::fromTokens (t.getProperty ("side").toString(), ",", "");
    for (int i = 0; i < 4 && i < s.size(); ++i) f.sideGain[(size_t) i] = std::clamp (s[i].getFloatValue(), 0.7f, 1.3f);
    f.compActive = (bool) t.getProperty ("compActive", false);
    f.compThresholdDb = (float) t.getProperty ("compThr", 0.0f);
    f.compRatio = std::clamp ((float) t.getProperty ("compRatio", 1.0f), 1.0f, 3.0f);
    f.compAttackMs = std::clamp ((float) t.getProperty ("compAttack", 20.0f), 10.0f, 30.0f);
    return f;
}
} // namespace tf
