#include "Fingerprint.h"

namespace tf
{
namespace
{
    template <size_t N>
    juce::String arrayToString (const std::array<float, N>& a)
    {
        juce::StringArray s;
        for (auto v : a) s.add (juce::String (v, 3));
        return s.joinIntoString (" ");
    }

    template <size_t N>
    void stringToArray (const juce::String& text, std::array<float, N>& a)
    {
        auto tokens = juce::StringArray::fromTokens (text, " ", "");
        for (size_t i = 0; i < N && (int) i < tokens.size(); ++i)
            a[i] = tokens[(int) i].getFloatValue();
    }
}

#define TF_SCALARS(X) \
    X(durationSec) X(integratedLufs) X(lra) X(shortTermStd) X(crestDb) X(peakDb) \
    X(transientStrengthDb) X(attackMs) X(onsetRate) X(overallCorrelation) X(correlationLow5) \
    X(flatness) X(hfDensityDb) X(decayDbPerSec) X(gapToPeakDb) X(pumpDb)

#define TF_ARRAYS(X) \
    X(spectrum) X(bandCrestDb) X(bandVariationDb) X(sideToMid) X(correlation) \
    X(decayCurve) X(bandMovementDb) X(kickCurve)

juce::ValueTree Fingerprint::toValueTree() const
{
    juce::ValueTree t ("Fingerprint");
    t.setProperty ("valid", valid, nullptr);
    t.setProperty ("kickCount", kickCount, nullptr);
   #define W(n) t.setProperty (#n, n, nullptr);
    TF_SCALARS (W)
   #undef W
   #define WA(n) t.setProperty (#n, arrayToString (n), nullptr);
    TF_ARRAYS (WA)
   #undef WA
    return t;
}

Fingerprint Fingerprint::fromValueTree (const juce::ValueTree& t)
{
    Fingerprint f;
    if (! t.hasType ("Fingerprint"))
        return f;
    f.valid = (bool) t.getProperty ("valid", false);
    f.kickCount = (int) t.getProperty ("kickCount", 0);
   #define R(n) f.n = (float) t.getProperty (#n, f.n);
    TF_SCALARS (R)
   #undef R
   #define RA(n) stringToArray (t.getProperty (#n).toString(), f.n);
    TF_ARRAYS (RA)
   #undef RA
    return f;
}
} // namespace tf
