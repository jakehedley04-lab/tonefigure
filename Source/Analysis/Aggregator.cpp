#include "Aggregator.h"
#include <algorithm>
#include <numeric>
#include <cmath>

namespace tf
{
namespace
{
    inline float toDb (double ms) { return (float) (10.0 * std::log10 (ms + 1.0e-12)); }
    inline double fromDb (double db) { return std::pow (10.0, db / 10.0); }
    inline float lufsOf (double kEnergy) { return -0.691f + toDb (kEnergy); }

    float percentile (std::vector<float> v, float p)
    {
        if (v.empty()) return 0;
        std::sort (v.begin(), v.end());
        const float pos = p * (float) (v.size() - 1);
        const size_t i = (size_t) pos;
        const float fr = pos - (float) i;
        return i + 1 < v.size() ? v[i] * (1 - fr) + v[i + 1] * fr : v[i];
    }

    float meanOf (const std::vector<float>& v)
    {
        return v.empty() ? 0.0f : std::accumulate (v.begin(), v.end(), 0.0f) / (float) v.size();
    }

    float stdOf (const std::vector<float>& v)
    {
        if (v.size() < 2) return 0;
        const float m = meanOf (v);
        double s = 0;
        for (auto x : v) s += (x - m) * (x - m);
        return (float) std::sqrt (s / (double) (v.size() - 1));
    }

    float medianOf (std::vector<float> v) { return percentile (std::move (v), 0.5f); }
}

Fingerprint aggregateFeatures (const FeatureStore& store, const AnalyserTiming& t, double maxSeconds)
{
    Fingerprint fp;

    const auto [blocks, nB] = FeatureStore::tail (store.blocks, maxSeconds > 0 ? (size_t) (maxSeconds / t.blockSec + 0.5) : 0);
    const auto [hops, nH]   = FeatureStore::tail (store.hops,   maxSeconds > 0 ? (size_t) (maxSeconds / t.hopSec + 0.5) : 0);
    const auto [frames, nF] = FeatureStore::tail (store.frames, maxSeconds > 0 ? (size_t) (maxSeconds / t.frameHopSec + 0.5) : 0);

    fp.durationSec = (float) (nB * t.blockSec);
    if (nB < 4)
        return fp;

    // =====================================================================
    // LOUDNESS (ITU-R BS.1770-4 / EBU R128)
    // 400 ms gating blocks with 75% overlap (= 4 of our 100 ms blocks, step 1).
    // Absolute gate -70 LUFS, relative gate -10 LU. Short-term = 3 s windows.
    // =====================================================================
    std::vector<double> momentary;
    for (size_t j = 0; j + 4 <= nB; ++j)
        momentary.push_back ((blocks[j].kEnergy + blocks[j + 1].kEnergy + blocks[j + 2].kEnergy + blocks[j + 3].kEnergy) * 0.25);

    auto gatedMean = [] (const std::vector<double>& z, double relGateLU, double& result) -> bool
    {
        double sum = 0; int cnt = 0;
        for (auto e : z) if (lufsOf (e) > -70.0f) { sum += e; ++cnt; }
        if (cnt == 0) return false;
        const double relThresh = lufsOf (sum / cnt) + relGateLU;
        sum = 0; cnt = 0;
        for (auto e : z) if (lufsOf (e) > -70.0f && lufsOf (e) > relThresh) { sum += e; ++cnt; }
        if (cnt == 0) return false;
        result = sum / cnt;
        return true;
    };

    double integratedEnergy = 0;
    if (! gatedMean (momentary, -10.0, integratedEnergy))
        return fp; // silence
    fp.integratedLufs = lufsOf (integratedEnergy);

    {
        const size_t win = std::min<size_t> (30, nB);
        std::vector<double> st;
        for (size_t j = 0; j + win <= nB; ++j)
        {
            double s = 0;
            for (size_t k = 0; k < win; ++k) s += blocks[j + k].kEnergy;
            st.push_back (s / (double) win);
        }
        // EBU Tech 3342: absolute gate -70 LUFS, relative gate -20 LU,
        // LRA = 95th minus 10th percentile of the remaining short-term values.
        double absSum = 0; int absCnt = 0;
        for (auto e : st) if (lufsOf (e) > -70.0f) { absSum += e; ++absCnt; }
        if (absCnt > 0)
        {
            const float rel = lufsOf (absSum / absCnt) - 20.0f;
            std::vector<float> stL;
            for (auto e : st) if (lufsOf (e) > -70.0f && lufsOf (e) > rel) stL.push_back (lufsOf (e));
            fp.lra = percentile (stL, 0.95f) - percentile (stL, 0.10f);
            fp.shortTermStd = stdOf (stL);
        }
    }

    // =====================================================================
    // Block gating for the other level-based measures: ignore near-silent
    // blocks (more than 25 dB under the integrated loudness).
    // =====================================================================
    std::vector<size_t> gated;
    for (size_t j = 0; j < nB; ++j)
    {
        const float lvl = toDb (blocks[j].meanSq);
        if (lvl > -70.0f && lvl > fp.integratedLufs - 25.0f)
            gated.push_back (j);
    }
    if (gated.size() < 3)
        return fp;

    // ---- 2. Punch: crest factor (typical peak vs average level) ----
    {
        std::vector<float> peaks;
        double ms = 0;
        for (auto j : gated) { peaks.push_back (20.0f * std::log10 (blocks[j].peak + 1.0e-9f)); ms += blocks[j].meanSq; }
        fp.peakDb = percentile (peaks, 0.95f);
        fp.crestDb = fp.peakDb - toDb (ms / (double) gated.size());
    }

    // ---- 3. Punch per area + 5. Width per band ----
    {
        double LL = 0, RR = 0, LR = 0;
        std::array<double, kNumBands> bLL {}, bRR {}, bLR {};
        std::array<std::vector<float>, kNumBands> bandPeaks;
        for (auto j : gated)
        {
            const auto& b = blocks[j];
            LL += b.LL; RR += b.RR; LR += b.LR;
            for (size_t k = 0; k < kNumBands; ++k)
            {
                bLL[k] += b.bLL[k]; bRR[k] += b.bRR[k]; bLR[k] += b.bLR[k];
                bandPeaks[k].push_back (20.0f * std::log10 (b.bPeak[k] + 1.0e-9f));
            }
        }
        const double gN = (double) gated.size();
        fp.overallCorrelation = (float) (LR / std::sqrt (LL * RR + 1.0e-20));

        for (size_t k = 0; k < kNumBands; ++k)
        {
            const double mid  = (bLL[k] + bRR[k] + 2.0 * bLR[k]) * 0.25;
            const double side = (bLL[k] + bRR[k] - 2.0 * bLR[k]) * 0.25;
            fp.sideToMid[k] = (float) std::clamp (side / (mid + 1.0e-12), 0.0, 4.0);
            fp.correlation[k] = (float) std::clamp (bLR[k] / std::sqrt (bLL[k] * bRR[k] + 1.0e-20), -1.0, 1.0);

            const double bandMs = (bLL[k] + bRR[k]) * 0.5 / gN;
            fp.bandCrestDb[k] = percentile (bandPeaks[k], 0.95f) - toDb (bandMs);

            // level variation: std of 400 ms band levels
            std::vector<float> lv;
            for (size_t j = 0; j + 4 <= nB; j += 4)
            {
                double s = 0;
                for (size_t q = 0; q < 4; ++q) s += (blocks[j + q].bLL[k] + blocks[j + q].bRR[k]) * 0.5;
                const float db = toDb (s / 4.0);
                if (db > toDb (bandMs) - 30.0f) lv.push_back (db);
            }
            fp.bandVariationDb[k] = stdOf (lv);
        }

        // short-window correlation (400 ms) for the mono-safety check
        std::vector<float> corr;
        for (size_t j = 0; j + 4 <= nB; j += 2)
        {
            double a = 0, b = 0, c = 0;
            for (size_t q = 0; q < 4; ++q) { a += blocks[j + q].LL; b += blocks[j + q].RR; c += blocks[j + q].LR; }
            if (toDb ((a + b) / 8.0) > fp.integratedLufs - 25.0f)
                corr.push_back ((float) (c / std::sqrt (a * b + 1.0e-20)));
        }
        fp.correlationLow5 = corr.empty() ? fp.overallCorrelation : percentile (corr, 0.05f);
    }

    // =====================================================================
    // 1. Spectrum (1/3 octave, averaged power of loud frames, relative to LUFS)
    // 6. Flatness + HF density, 8. spectral balance movement
    // =====================================================================
    if (nF > 0)
    {
        float maxTotal = -200;
        for (size_t i = 0; i < nF; ++i) maxTotal = std::max (maxTotal, toDb (frames[i].total));

        std::array<double, kNumThirdOct> acc {};
        std::vector<float> flat;
        std::array<std::vector<float>, kNumBands> coarse;
        int used = 0;
        for (size_t i = 0; i < nF; ++i)
        {
            const auto& f = frames[i];
            const float tdb = toDb (f.total);
            if (tdb < -70.0f || tdb < maxTotal - 40.0f) continue;
            ++used;
            for (size_t b = 0; b < (size_t) kNumThirdOct; ++b) acc[b] += f.band[b];
            flat.push_back (f.flatness);

            std::array<double, kNumBands> cb {};
            for (int b = 0; b < kNumThirdOct; ++b)
            {
                const float fc = thirdOctaveCentre (b);
                const int k = fc < 120 ? 0 : fc < 800 ? 1 : fc < 5000 ? 2 : 3;
                cb[(size_t) k] += f.band[(size_t) b];
            }
            for (size_t k = 0; k < kNumBands; ++k) coarse[k].push_back (toDb (cb[k]) - tdb);
        }
        if (used > 0)
        {
            for (size_t b = 0; b < (size_t) kNumThirdOct; ++b)
                fp.spectrum[b] = toDb (acc[b] / used) - fp.integratedLufs;
            fp.flatness = meanOf (flat);
            for (size_t k = 0; k < kNumBands; ++k) fp.bandMovementDb[k] = stdOf (coarse[k]);

            // HF harmonic density: fit the tilt over 200 Hz - 2 kHz, then see how
            // much energy above 4 kHz sits over that tilt (saturation adds harmonics).
            double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
            for (int b = 0; b < kNumThirdOct; ++b)
            {
                const float fc = thirdOctaveCentre (b);
                if (fc < 190 || fc > 2100) continue;
                const double x = std::log2 (fc / 1000.0), y = fp.spectrum[(size_t) b];
                sx += x; sy += y; sxx += x * x; sxy += x * y; ++n;
            }
            const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx + 1e-9);
            const double icpt = (sy - slope * sx) / n;
            std::vector<float> excess;
            for (int b = 0; b < kNumThirdOct; ++b)
            {
                const float fc = thirdOctaveCentre (b);
                if (fc < 3900 || fc > 16500 || fc > t.sampleRate * 0.45) continue;
                excess.push_back (fp.spectrum[(size_t) b] - (float) (icpt + slope * std::log2 (fc / 1000.0)));
            }
            fp.hfDensityDb = meanOf (excess);
        }
    }

    // =====================================================================
    // 4. Hits: onset detection by spectral flux with an adaptive threshold
    // =====================================================================
    std::vector<int> onsets;
    std::vector<float> eDb (nH), lowDb (nH);
    if (nH > 20)
    {
        float maxE = -200, maxLow = -200;
        std::vector<float> flux (nH);
        for (size_t i = 0; i < nH; ++i)
        {
            eDb[i] = toDb (hops[i].energy);
            lowDb[i] = toDb (hops[i].low);
            flux[i] = hops[i].flux;
            maxE = std::max (maxE, eDb[i]);
            maxLow = std::max (maxLow, lowDb[i]);
        }
        const float globalStd = stdOf (flux);
        const int minGap = std::max (2, (int) std::lround (0.05 / t.hopSec));
        std::vector<float> win;
        int last = -1000;
        for (int i = 2; i < (int) nH - 2; ++i)
        {
            if (eDb[(size_t) i] < maxE - 45.0f || eDb[(size_t) i] < -70.0f) continue;
            const float f = flux[(size_t) i];
            bool isMax = true;
            for (int d = -2; d <= 2 && isMax; ++d) if (d != 0 && flux[(size_t) (i + d)] > f) isMax = false;
            if (! isMax) continue;
            win.clear();
            for (int d = -10; d <= 10; ++d)
            {
                const int q = std::clamp (i + d, 0, (int) nH - 1);
                win.push_back (flux[(size_t) q]);
            }
            const float med = medianOf (win);
            const float thr = std::max (1.5f * med, med + 0.5f * globalStd);
            if (f > thr && f > 0.01f && i - last >= minGap)
            {
                onsets.push_back (i);
                last = i;
            }
        }

        const int look = std::max (2, (int) std::lround (0.05 / t.hopSec));
        std::vector<float> strengths, attacks;
        const double subSec = t.hopSec / 4.0;
        for (int i : onsets)
        {
            float pre = 1000, pk = -1000;
            for (int q = std::max (0, i - look); q < i; ++q) pre = std::min (pre, eDb[(size_t) q]);
            for (int q = i; q < std::min ((int) nH, i + look + 1); ++q) pk = std::max (pk, eDb[(size_t) q]);
            if (pre < 999 && pk > -999) strengths.push_back (pk - pre);

            // attack (10% -> 90% rise time) on the fine envelope
            const int s0 = std::max (0, (i - 2) * 4);
            const int sEnd = std::min ((int) nH * 4, s0 + (int) std::ceil (0.06 / subSec));
            auto sub = [&] (int s) { return hops[(size_t) (s / 4)].sub[(size_t) (s % 4)]; };
            float m = 0, base = 1e9f;
            for (int s = s0; s < sEnd; ++s) m = std::max (m, sub (s));
            for (int s = std::max (0, s0 - 8); s < std::min (sEnd, s0 + 4); ++s) base = std::min (base, sub (s));
            if (m > base * 1.25f && m > 1.0e-4f)
            {
                int t10 = -1, t90 = -1;
                for (int s = s0; s < sEnd; ++s)
                {
                    const float v = sub (s);
                    if (t10 < 0 && v >= base + 0.1f * (m - base)) t10 = s;
                    if (t90 < 0 && v >= base + 0.9f * (m - base)) { t90 = s; break; }
                }
                if (t10 >= 0 && t90 >= t10)
                    attacks.push_back ((float) (std::max (1, t90 - t10) * subSec * 1000.0));
            }
        }
        fp.transientStrengthDb = meanOf (strengths);
        fp.attackMs = attacks.empty() ? 0.0f : medianOf (attacks);
        fp.onsetRate = (float) (onsets.size() / std::max (0.5, nH * t.hopSec));

        // =================================================================
        // 7. Room: decay rate after each hit, and energy in the gaps
        // =================================================================
        std::vector<float> decays, gaps;
        std::array<double, kDecayPoints> dSum {};
        std::array<int, kDecayPoints> dCnt {};
        for (size_t k = 0; k < onsets.size(); ++k)
        {
            const int i = onsets[k];
            const int next = k + 1 < onsets.size() ? onsets[k + 1] : (int) nH;
            int p = i;
            for (int q = i; q < std::min (next, i + look + 1); ++q) if (eDb[(size_t) q] > eDb[(size_t) p]) p = q;

            const int fitEnd = std::min (next, p + (int) std::lround (0.3 / t.hopSec));
            if (fitEnd - p >= 6)
            {
                double sx = 0, sy = 0, sxx = 0, sxy = 0; const int n = fitEnd - p;
                for (int q = p; q < fitEnd; ++q)
                {
                    const double x = (q - p) * t.hopSec, y = eDb[(size_t) q];
                    sx += x; sy += y; sxx += x * x; sxy += x * y;
                }
                const double slope = (n * sxy - sx * sy) / (n * sxx - sx * sx + 1e-12);
                if (slope < 0) decays.push_back ((float) -slope);
            }

            const int gapStart = p + (int) std::lround (0.15 / t.hopSec);
            if ((next - p) * t.hopSec >= 0.2 && gapStart < next)
            {
                double s = 0;
                for (int q = gapStart; q < next; ++q) s += hops[(size_t) q].energy;
                gaps.push_back (toDb (s / (next - gapStart)) - eDb[(size_t) p]);
            }

            for (int j = 0; j < kDecayPoints; ++j)
            {
                const int q = p + (int) std::lround (j * kDecayStepSec / t.hopSec);
                if (q >= next || q >= (int) nH) break;
                dSum[(size_t) j] += std::max (-60.0f, eDb[(size_t) q] - eDb[(size_t) p]);
                ++dCnt[(size_t) j];
            }
        }
        fp.decayDbPerSec = decays.empty() ? 0.0f : medianOf (decays);
        fp.gapToPeakDb = gaps.empty() ? -40.0f : meanOf (gaps);
        float prev = 0;
        for (size_t j = 0; j < (size_t) kDecayPoints; ++j)
        {
            fp.decayCurve[j] = dCnt[j] > 0 ? (float) (dSum[j] / dCnt[j]) : std::max (-60.0f, prev - 3.0f);
            prev = fp.decayCurve[j];
        }

        // =================================================================
        // 8. Movement: kicks = sudden jumps in the bass envelope. Average the
        // bass level around each kick to see if it ducks (sidechain pumping).
        // =================================================================
        std::vector<int> kicks;
        const int kGap = std::max (2, (int) std::lround (0.12 / t.hopSec));
        int lastKick = -1000;
        for (int i = 4; i < (int) nH; ++i)
        {
            if (lowDb[(size_t) i] < maxLow - 30.0f || lowDb[(size_t) i] < -70.0f) continue;
            float mn = 1000;
            for (int q = i - 4; q < i; ++q) mn = std::min (mn, lowDb[(size_t) q]);
            if (lowDb[(size_t) i] - mn >= 6.0f && i - lastKick >= kGap)
            {
                kicks.push_back (i);
                lastKick = i;
            }
        }
        fp.kickCount = (int) kicks.size();
        std::array<double, kKickPoints> kSum {};
        std::array<int, kKickPoints> kCnt {};
        for (int i : kicks)
        {
            const int a = i + (int) std::lround (-0.1 / t.hopSec), b = i + (int) std::lround (-0.02 / t.hopSec);
            if (a < 0) continue;
            double pre = 0; int pc = 0;
            for (int q = a; q <= b; ++q) { pre += hops[(size_t) q].low; ++pc; }
            const float preDb = toDb (pre / std::max (1, pc));
            for (int j = 0; j < kKickPoints; ++j)
            {
                const int q = i + (int) std::lround ((kKickStartSec + j * kKickStepSec) / t.hopSec);
                if (q < 0 || q >= (int) nH) continue;
                kSum[(size_t) j] += std::clamp (lowDb[(size_t) q] - preDb, -30.0f, 30.0f);
                ++kCnt[(size_t) j];
            }
        }
        for (size_t j = 0; j < (size_t) kKickPoints; ++j)
            fp.kickCurve[j] = kCnt[j] > 0 ? (float) (kSum[j] / kCnt[j]) : 0.0f;

        if (kicks.size() >= 3)
        {
            auto curveAt = [&] (float sec) { return fp.kickCurve[(size_t) std::clamp ((int) std::lround ((sec - kKickStartSec) / kKickStepSec), 0, kKickPoints - 1)]; };
            float dip = 1000, rec = 0; int rc = 0;
            for (float s = 0.08f; s <= 0.30f; s += kKickStepSec) dip = std::min (dip, curveAt (s));
            for (float s = 0.30f; s <= 0.45f; s += kKickStepSec) { rec += curveAt (s); ++rc; }
            fp.pumpDb = std::max (0.0f, rec / std::max (1, rc) - dip);
        }
    }

    fp.valid = true;
    return fp;
}
} // namespace tf
