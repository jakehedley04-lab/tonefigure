#include "StreamingAnalyser.h"

namespace tf
{
namespace
{
    inline float toDb (double ms) { return (float) (10.0 * std::log10 (ms + 1.0e-12)); }
}

void StreamingAnalyser::prepare (double sampleRate)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;

    blockLen = juce::jmax (1, juce::roundToInt (fs * 0.1));

    // Small FFT ~21 ms window, hop = half of it (~10.7 ms at 48 kHz, at every rate).
    smallOrder = 6;
    while ((1 << smallOrder) < (int) (fs * 0.0213)) ++smallOrder;
    smallSize = 1 << smallOrder;
    hopLen = smallSize / 2;
    subLen = hopLen / 4;

    timing.sampleRate = fs;
    timing.blockSec = blockLen / fs;
    timing.hopSec = hopLen / fs;
    timing.frameHopSec = bigHop / fs;

    kwL.prepare (fs); kwR.prepare (fs);
    xL.prepare (fs);  xR.prepare (fs);

    smallFft = std::make_unique<juce::dsp::FFT> (smallOrder);
    smallRing.assign ((size_t) smallSize, 0.0f);
    smallWork.assign ((size_t) smallSize * 2, 0.0f);
    smallWin.resize ((size_t) smallSize);
    juce::dsp::WindowingFunction<float>::fillWindowingTables (smallWin.data(), (size_t) smallSize,
                                                              juce::dsp::WindowingFunction<float>::hann, false);
    prevLogMag.assign ((size_t) smallSize / 2 + 1, -4.0f);
    {
        const double df = fs / smallSize;
        fluxBinLo = juce::jmax (1, (int) (30.0 / df));
        fluxBinHi = juce::jmin (smallSize / 2, (int) (16000.0 / df));
    }

    bigFft = std::make_unique<juce::dsp::FFT> (bigOrder);
    bigRing.assign ((size_t) bigSize, 0.0f);
    bigWork.assign ((size_t) bigSize * 2, 0.0f);
    bigWin.resize ((size_t) bigSize);
    juce::dsp::WindowingFunction<float>::fillWindowingTables (bigWin.data(), (size_t) bigSize,
                                                              juce::dsp::WindowingFunction<float>::hann, false);
    double sumW2 = 0;
    for (auto w : bigWin) sumW2 += (double) w * w;
    bigNorm = 2.0 / ((double) bigSize * sumW2);

    // Map FFT bins onto 1/3-octave bands with fractional overlap, so even the
    // narrow 20-30 Hz bands get a correct share at high sample rates.
    const double df = fs / bigSize;
    for (int b = 0; b < kNumThirdOct; ++b)
    {
        bandBins[(size_t) b].clear();
        const double fc = thirdOctaveCentre (b);
        const double lo = fc * std::pow (2.0, -1.0 / 6.0), hi = std::min (fc * std::pow (2.0, 1.0 / 6.0), fs * 0.5);
        if (lo >= hi) continue;
        for (int k = juce::jmax (1, (int) std::floor (lo / df)); k <= juce::jmin (bigSize / 2, (int) std::ceil (hi / df) + 1); ++k)
        {
            const double bLo = (k - 0.5) * df, bHi = (k + 0.5) * df;
            const double ov = std::min (bHi, hi) - std::max (bLo, lo);
            if (ov > 0)
                bandBins[(size_t) b].push_back ({ k, (float) (ov / df) });
        }
    }
    flatLo = juce::jmax (1, (int) (200.0 / df));
    flatHi = juce::jmin (bigSize / 2, (int) (10000.0 / df));

    reset();
}

void StreamingAnalyser::reset()
{
    kwL.reset(); kwR.reset(); xL.reset(); xR.reset();
    bK = bSq = bLL = bRR = bLR = 0; bPeak = 0;
    bbLL.fill (0); bbRR.fill (0); bbLR.fill (0); bbPeak.fill (0);
    bCount = 0;
    hE = hLow = 0; hSub.fill (0); hCount = 0;
    std::fill (smallRing.begin(), smallRing.end(), 0.0f);
    std::fill (prevLogMag.begin(), prevLogMag.end(), -4.0f);
    smallPos = 0;
    std::fill (bigRing.begin(), bigRing.end(), 0.0f);
    bigPos = bigSinceLast = bigFilled = 0;
    recentK.fill (0); recentKPos = recentKCount = 0;
    liveFluxMean = 0; lastJumpDb = 0; hopsSinceOnset = 100;
    for (auto& v : lowHistory) v = -100.0f;
}

void StreamingAnalyser::process (const float* L, const float* R, int n, FeatureStore& store,
                                 std::vector<LiveFrame>* liveOut)
{
    float bl[kNumBands], br[kNumBands];

    for (int i = 0; i < n; ++i)
    {
        const float l = L[i], r = R[i];

        const float kl = kwL.process (l), kr = kwR.process (r);
        bK += (double) kl * kl + (double) kr * kr;
        bSq += 0.5 * ((double) l * l + (double) r * r);
        bLL += (double) l * l; bRR += (double) r * r; bLR += (double) l * r;
        bPeak = std::max (bPeak, std::max (std::abs (l), std::abs (r)));

        xL.process (l, bl);
        xR.process (r, br);
        for (int b = 0; b < kNumBands; ++b)
        {
            bbLL[(size_t) b] += (double) bl[b] * bl[b];
            bbRR[(size_t) b] += (double) br[b] * br[b];
            bbLR[(size_t) b] += (double) bl[b] * br[b];
            bbPeak[(size_t) b] = std::max (bbPeak[(size_t) b], std::max (std::abs (bl[b]), std::abs (br[b])));
        }

        const float m = 0.5f * (l + r);
        const float lowM = 0.5f * (bl[0] + br[0]);
        hE += (double) m * m;
        hLow += (double) lowM * lowM;
        auto& sub = hSub[(size_t) juce::jmin (3, hCount / subLen)];
        sub = std::max (sub, std::abs (m));

        smallRing[(size_t) smallPos] = m;
        if (++smallPos == smallSize) smallPos = 0;

        bigRing[(size_t) bigPos] = m;
        if (++bigPos == bigSize) bigPos = 0;
        if (bigFilled < bigSize) ++bigFilled;
        ++bigSinceLast;

        if (++bCount == blockLen) finishBlock (store);
        if (++hCount == hopLen)   finishHop (store, liveOut);
        if (bigSinceLast >= bigHop && bigFilled >= bigSize) finishFrame (store);
    }
}

void StreamingAnalyser::finishBlock (FeatureStore& store)
{
    const double inv = 1.0 / bCount;
    BlockFeature f;
    f.kEnergy = (float) (bK * inv);
    f.meanSq = (float) (bSq * inv);
    f.peak = bPeak;
    f.LL = (float) (bLL * inv); f.RR = (float) (bRR * inv); f.LR = (float) (bLR * inv);
    for (size_t b = 0; b < kNumBands; ++b)
    {
        f.bLL[b] = (float) (bbLL[b] * inv);
        f.bRR[b] = (float) (bbRR[b] * inv);
        f.bLR[b] = (float) (bbLR[b] * inv);
        f.bPeak[b] = bbPeak[b];
    }
    store.add (f);

    // live "loudness jump" = momentary (400 ms) minus short-term (3 s) loudness
    recentK[(size_t) recentKPos] = f.kEnergy;
    recentKPos = (recentKPos + 1) % (int) recentK.size();
    recentKCount = juce::jmin (recentKCount + 1, (int) recentK.size());
    double mom = 0, st = 0;
    for (int i = 0; i < recentKCount; ++i)
    {
        const double v = recentK[(size_t) ((recentKPos - 1 - i + 30 * 2) % 30)];
        st += v;
        if (i < 4) mom += v;
    }
    mom /= juce::jmin (4, recentKCount);
    st /= recentKCount;
    lastJumpDb = (st > 1e-9 && mom > 1e-10) ? toDb (mom) - toDb (st) : 0.0f;

    bK = bSq = bLL = bRR = bLR = 0; bPeak = 0;
    bbLL.fill (0); bbRR.fill (0); bbLR.fill (0); bbPeak.fill (0);
    bCount = 0;
}

void StreamingAnalyser::finishHop (FeatureStore& store, std::vector<LiveFrame>* liveOut)
{
    // ---- spectral flux on the last smallSize samples ----
    const int N = smallSize;
    for (int i = 0; i < N; ++i)
        smallWork[(size_t) i] = smallRing[(size_t) ((smallPos + i) % N)] * smallWin[(size_t) i];
    std::fill (smallWork.begin() + N, smallWork.end(), 0.0f);
    smallFft->performFrequencyOnlyForwardTransform (smallWork.data(), true);

    const float norm = 4.0f / (float) N; // full scale sine ~= 1
    double flux = 0;
    for (int k = fluxBinLo; k <= fluxBinHi; ++k)
    {
        const float lm = std::log10 (1.0e-4f + smallWork[(size_t) k] * norm);
        const float d = lm - prevLogMag[(size_t) k];
        if (d > 0) flux += d;
        prevLogMag[(size_t) k] = lm;
    }
    flux /= (double) (fluxBinHi - fluxBinLo + 1);

    HopFeature h;
    h.energy = (float) (hE / hCount);
    h.low = (float) (hLow / hCount);
    h.flux = (float) flux;
    h.sub = hSub;
    store.add (h);

    if (liveOut != nullptr)
    {
        LiveFrame lf;
        lf.energyDb = toDb (h.energy);
        lf.lowDb = toDb (h.low);
        lf.jumpDb = lastJumpDb;

        const float ratio = h.flux / (liveFluxMean + 1.0e-6f);
        if (ratio > 2.0f && h.flux > 0.02f && hopsSinceOnset > 5 && lf.energyDb > -60.0f)
        {
            lf.onset = true;
            lf.hitStrength = juce::jlimit (0.0f, 1.0f, (ratio - 1.0f) / 5.0f);
            hopsSinceOnset = 0;
        }
        else
            ++hopsSinceOnset;
        liveFluxMean = 0.95f * liveFluxMean + 0.05f * h.flux;

        const float minLow = std::min ({ lowHistory[0], lowHistory[1], lowHistory[2], lowHistory[3] });
        lf.kick = (lf.lowDb - minLow > 6.0f && lf.lowDb > -50.0f);
        for (int i = 3; i > 0; --i) lowHistory[i] = lowHistory[i - 1];
        lowHistory[0] = lf.lowDb;
        if (lf.kick) for (auto& v : lowHistory) v = lf.lowDb; // no re-trigger on the same kick

        liveOut->push_back (lf);
    }

    hE = hLow = 0; hSub.fill (0); hCount = 0;
}

void StreamingAnalyser::finishFrame (FeatureStore& store)
{
    bigSinceLast = 0;
    const int N = bigSize;
    for (int i = 0; i < N; ++i)
        bigWork[(size_t) i] = bigRing[(size_t) ((bigPos + i) % N)] * bigWin[(size_t) i];
    std::fill (bigWork.begin() + N, bigWork.end(), 0.0f);
    bigFft->performRealOnlyForwardTransform (bigWork.data(), true);

    auto power = [this] (int k)
    {
        const double re = bigWork[(size_t) (2 * k)], im = bigWork[(size_t) (2 * k + 1)];
        return (re * re + im * im) * bigNorm;
    };

    SpecFrame f;
    double total = 0;
    for (int k = 1; k <= N / 2; ++k) total += power (k);
    f.total = (float) total;

    for (size_t b = 0; b < (size_t) kNumThirdOct; ++b)
    {
        double s = 0;
        for (auto& bw : bandBins[b]) s += power (bw.bin) * bw.w;
        f.band[b] = (float) s;
    }

    double logSum = 0, linSum = 0;
    for (int k = flatLo; k <= flatHi; ++k)
    {
        const double p = power (k) + 1.0e-20;
        logSum += std::log (p);
        linSum += p;
    }
    const double cnt = flatHi - flatLo + 1;
    f.flatness = (float) (std::exp (logSum / cnt) / (linSum / cnt));
    store.add (f);
}
} // namespace tf
