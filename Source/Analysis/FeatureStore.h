#pragma once
#include <vector>
#include <array>
#include "Fingerprint.h"

namespace tf
{
/** Features of one 100 ms block (loudness, peaks, per-band stereo energy). */
struct BlockFeature
{
    float kEnergy = 0;          // sum over channels of mean-square K-weighted signal
    float peak = 0;             // max |sample|
    float meanSq = 0;           // mean square (L,R averaged)
    float LL = 0, RR = 0, LR = 0;
    std::array<float, kNumBands> bLL {}, bRR {}, bLR {}, bPeak {};
};

/** Features of one ~10 ms hop (onset detection, envelopes). */
struct HopFeature
{
    float energy = 0;           // mean square of mono signal
    float low = 0;              // mean square of the low band (<120 Hz) mono
    float flux = 0;             // spectral flux (onset strength)
    std::array<float, 4> sub {}; // peak |mono| in each quarter of the hop (fine envelope)
};

/** Features of one 8192-point FFT frame (spectral balance). */
struct SpecFrame
{
    std::array<float, kNumThirdOct> band {}; // mean square per 1/3 octave
    float total = 0;
    float flatness = 0;
};

/** Timing info needed to turn feature indices back into seconds. */
struct AnalyserTiming
{
    double sampleRate = 48000.0;
    double blockSec = 0.1;
    double hopSec = 0.01;
    double frameHopSec = 0.085;
};

/**
    Ordered history of features. With a maximum length it behaves as a rolling
    window (old entries are dropped in chunks so erasing is cheap); with 0 it
    keeps everything (used for the reference and for Capture mode).
    Only ever touched by the analysis / loader threads.
*/
class FeatureStore
{
public:
    void setMaxSeconds (double seconds, const AnalyserTiming& t)
    {
        maxBlocks = seconds > 0 ? (size_t) (seconds / t.blockSec + 0.5) : 0;
        maxHops   = seconds > 0 ? (size_t) (seconds / t.hopSec + 0.5) : 0;
        maxFrames = seconds > 0 ? (size_t) (seconds / t.frameHopSec + 0.5) : 0;
        if (maxBlocks > 0)
        {
            blocks.reserve (maxBlocks * 2 + 8);
            hops.reserve (maxHops * 2 + 8);
            frames.reserve (maxFrames * 2 + 8);
        }
    }

    void clear() { blocks.clear(); hops.clear(); frames.clear(); }

    void add (const BlockFeature& b) { blocks.push_back (b); trim (blocks, maxBlocks); }
    void add (const HopFeature& h)   { hops.push_back (h);   trim (hops, maxHops); }
    void add (const SpecFrame& f)    { frames.push_back (f); trim (frames, maxFrames); }

    /** Returns views of the newest maxN items (all if maxN==0). */
    template <typename T>
    static std::pair<const T*, size_t> tail (const std::vector<T>& v, size_t maxN)
    {
        const size_t n = (maxN == 0 || v.size() <= maxN) ? v.size() : maxN;
        return { v.data() + (v.size() - n), n };
    }

    std::vector<BlockFeature> blocks;
    std::vector<HopFeature> hops;
    std::vector<SpecFrame> frames;
    size_t maxBlocks = 0, maxHops = 0, maxFrames = 0;

private:
    template <typename T>
    static void trim (std::vector<T>& v, size_t maxN)
    {
        if (maxN > 0 && v.size() >= maxN * 2)
            v.erase (v.begin(), v.begin() + (std::ptrdiff_t) (v.size() - maxN));
    }
};
} // namespace tf
