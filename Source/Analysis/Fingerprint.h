#pragma once
#include <array>
#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>

namespace tf
{
constexpr int kNumThirdOct = 31;   // 1/3-octave bands, 20 Hz .. 20 kHz
constexpr int kNumBands    = 4;    // crossover bands: <120, 120-800, 800-5k, >5k
constexpr int kDecayPoints = 25;   // room decay curve: 0..480 ms in 20 ms steps
constexpr int kKickPoints  = 32;   // bass level around kicks: -100..+520 ms in 20 ms steps
constexpr float kDecayStepSec = 0.02f;
constexpr float kKickStartSec = -0.1f, kKickStepSec = 0.02f;

/** Centre frequency of 1/3-octave band i (exact base-2 series, 1 kHz at index 17). */
inline float thirdOctaveCentre (int i) { return 1000.0f * std::pow (2.0f, (float) (i - 17) / 3.0f); }

/**
    A "fingerprint" holds every measurement ToneFigure makes on a piece of audio.
    The reference track gets one (calculated once), and the mix gets one every
    300 ms from the last ~10 seconds (or from the whole captured section).
    Everything is level independent or normalised to the integrated loudness,
    so comparing two fingerprints is automatically loudness-matched.
*/
struct Fingerprint
{
    bool valid = false;
    float durationSec = 0;

    // --- Loudness (BS.1770-4) ---
    float integratedLufs = -70.0f;  // gated integrated loudness
    float lra = 0;                  // loudness range (LU)
    float shortTermStd = 0;         // how much short-term loudness wobbles (LU)
    float crestDb = 0;              // peak-to-RMS (dB)
    float peakDb = -100.0f;         // typical (95th percentile) peak level, dBFS

    // --- 1. Brightness / fullness: 1/3-octave spectrum, dB relative to loudness ---
    std::array<float, kNumThirdOct> spectrum {};

    // --- 3. Punch per area ---
    std::array<float, kNumBands> bandCrestDb {};
    std::array<float, kNumBands> bandVariationDb {};

    // --- 4. Hits ---
    float transientStrengthDb = 0;  // average energy jump at an onset
    float attackMs = 0;             // average rise time onset -> peak
    float onsetRate = 0;            // onsets per second

    // --- 5. Width ---
    std::array<float, kNumBands> sideToMid {};    // side energy / mid energy
    std::array<float, kNumBands> correlation {};  // -1 .. +1
    float overallCorrelation = 1.0f;
    float correlationLow5 = 1.0f;   // 5th percentile of short-window correlation

    // --- 6. Warmth / grit (estimate) ---
    float flatness = 0;             // spectral flatness 0..1
    float hfDensityDb = 0;          // HF energy above the tilt-predicted level

    // --- 7. Room (estimate) ---
    float decayDbPerSec = 0;
    float gapToPeakDb = -40.0f;
    std::array<float, kDecayPoints> decayCurve {};

    // --- 8. Movement ---
    float pumpDb = 0;               // how far the bass dips after kicks
    int kickCount = 0;
    std::array<float, kNumBands> bandMovementDb {};
    std::array<float, kKickPoints> kickCurve {};

    juce::ValueTree toValueTree() const;
    static Fingerprint fromValueTree (const juce::ValueTree&);
};
} // namespace tf
