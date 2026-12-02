#pragma once
#include <juce_dsp/juce_dsp.h>
#include "FeatureStore.h"
#include "Common/Biquad.h"

namespace tf
{
/** A light-weight per-hop summary sent to the UI for the live, moving meters. */
struct LiveFrame
{
    float energyDb = -100;   // broadband level of this ~10 ms hop
    float lowDb = -100;      // bass (<120 Hz) level
    float jumpDb = 0;        // momentary minus short-term loudness ("loudness jumps")
    float hitStrength = 0;   // 0..1 when an onset was detected in this hop
    bool onset = false;
    bool kick = false;
};

/**
    Turns a stream of stereo samples into feature streams. Every sample is
    processed exactly once, so analysing a rolling 10 second window every
    300 ms costs almost nothing: the window is just a list of features.

      - 100 ms blocks: K-weighted loudness, peaks, per-band stereo energies
      - ~10 ms hops:   spectral flux (onsets/hits), level and bass envelopes
      - 8192 FFT frames with 50% overlap (Hann): 1/3-octave spectrum, flatness
*/
class StreamingAnalyser
{
public:
    void prepare (double sampleRate);
    void reset();

    /** liveOut may be null (reference analysis). Returns number of live frames written. */
    void process (const float* L, const float* R, int numSamples, FeatureStore& store,
                  std::vector<LiveFrame>* liveOut = nullptr);

    const AnalyserTiming& getTiming() const noexcept { return timing; }

private:
    void finishBlock (FeatureStore&);
    void finishHop (FeatureStore&, std::vector<LiveFrame>*);
    void finishFrame (FeatureStore&);

    AnalyserTiming timing;
    double fs = 48000.0;
    int blockLen = 4800, hopLen = 512, subLen = 128;

    KWeighting kwL, kwR;
    Crossover4 xL, xR;

    // block accumulators
    double bK = 0, bSq = 0, bLL = 0, bRR = 0, bLR = 0;
    float bPeak = 0;
    std::array<double, kNumBands> bbLL {}, bbRR {}, bbLR {};
    std::array<float, kNumBands> bbPeak {};
    int bCount = 0;

    // hop accumulators
    double hE = 0, hLow = 0;
    std::array<float, 4> hSub {};
    int hCount = 0;

    // small FFT (onsets)
    int smallOrder = 10, smallSize = 1024;
    std::unique_ptr<juce::dsp::FFT> smallFft;
    std::vector<float> smallRing, smallWin, smallWork, prevLogMag;
    int smallPos = 0, fluxBinLo = 1, fluxBinHi = 100;

    // big FFT (spectrum)
    static constexpr int bigOrder = 13, bigSize = 1 << bigOrder, bigHop = bigSize / 2;
    std::unique_ptr<juce::dsp::FFT> bigFft;
    std::vector<float> bigRing, bigWin, bigWork;
    int bigPos = 0, bigSinceLast = 0, bigFilled = 0;
    double bigNorm = 1.0;
    struct BinWeight { int bin; float w; };
    std::array<std::vector<BinWeight>, kNumThirdOct> bandBins;
    int flatLo = 1, flatHi = 2;

    // live helpers
    std::array<float, 30> recentK {};   // last 3 s of block loudness energies
    int recentKPos = 0, recentKCount = 0;
    float liveFluxMean = 0, lastJumpDb = 0;
    int hopsSinceOnset = 100;
    float lowHistory[4] {};
};
} // namespace tf
