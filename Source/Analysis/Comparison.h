#pragma once
#include "AnalysisSnapshot.h"

namespace tf
{
/** Meter scales: turn fingerprint numbers into 0..1 dial positions. */
namespace Scales
{
    float tiltDb (const Fingerprint&);          // highs minus lows (dB)
    float brightnessPos (const Fingerprint&);
    float squash (const Fingerprint&);          // 0 loose .. 1 squashed
    float bandSquash (const Fingerprint&, int band);
    float hits (const Fingerprint&);            // 0 soft .. 1 sharp
    float widthPos (const Fingerprint&, int band);
    float widthOverall (const Fingerprint&);
    float warmth (const Fingerprint&);          // 0 clean .. 1 warm/gritty
    float room (const Fingerprint&);            // 0 dry .. 1 wet
    float movement (const Fingerprint&);        // 0 steady .. 1 pumping
}

/** Module weights for the overall Match %. */
inline constexpr std::array<float, NumModules> kModuleWeights { 0.25f, 0.15f, 0.10f, 0.10f, 0.15f, 0.10f, 0.10f, 0.05f };

/** Mix minus reference per 1/3-octave band, with the overall offset removed. */
std::array<float, kNumThirdOct> spectralDifference (const Fingerprint& mix, const Fingerprint& ref);

/** Compares the two fingerprints and fills modules, match %, area columns and the to-do list. */
void compareFingerprints (const Fingerprint& mix, const Fingerprint& ref, AnalysisSnapshot& out);

/** Fills only the reference markers (used when no mix signal is playing yet). */
void fillReferenceOnly (const Fingerprint& ref, AnalysisSnapshot& out);
} // namespace tf
