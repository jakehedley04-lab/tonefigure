#include "ToneChain.h"

namespace tf
{
namespace
{
    inline float onePole (double fs, double seconds) { return (float) (1.0 - std::exp (-1.0 / (seconds * fs))); }
}

void ToneChain::prepare (double sampleRate)
{
    fs = sampleRate > 0 ? sampleRate : 48000.0;
    for (auto* s : { &wetMix, &amountS, &eqOnS, &widthOnS, &compOnS })
        s->reset (fs, 0.03);
    wetMix.setCurrentAndTargetValue (0.0f);
    amountS.setCurrentAndTargetValue (0.6f);
    eqOnS.setCurrentAndTargetValue (1.0f);
    widthOnS.setCurrentAndTargetValue (1.0f);
    compOnS.setCurrentAndTargetValue (1.0f);

    xM.prepare (fs); xS.prepare (fs);
    kDryL.prepare (fs); kDryR.prepare (fs); kWetL.prepare (fs); kWetR.prepare (fs);

    slowAttCoef = onePole (fs, 0.5);
    slowRelCoef = onePole (fs, 1.2);
    relFastCoef = onePole (fs, 0.08);
    attCoef = onePole (fs, fix.compAttackMs * 0.001);
    msCoef = onePole (fs, 1.0);
    agCoef = onePole (fs, 0.3);
    lastEqScale = -1.0f;
    reset();
}

void ToneChain::reset() noexcept
{
    for (auto& b : eqL) b.reset();
    for (auto& b : eqR) b.reset();
    xM.reset(); xS.reset();
    kDryL.reset(); kDryR.reset(); kWetL.reset(); kWetR.reset();
    grFast = grSlow = 0;
    msDry = msWet = 0;
    autoGainDb = autoGainTargetDb = 0; autoGainLin = 1.0f;
    counter = 0;
}

void ToneChain::setFixSettings (const FixSettings& f) noexcept
{
    fix = f;
    attCoef = onePole (fs, std::clamp (fix.compAttackMs, 10.0f, 30.0f) * 0.001);
    lastEqScale = -1.0f; // force redesign
}

void ToneChain::updateEq (float scale) noexcept
{
    for (int k = 0; k < fix.numEq; ++k)
    {
        const auto& e = fix.eq[(size_t) k];
        const double g = (double) e.gainDb * scale;
        BiquadCoeffs c;
        switch (e.type)
        {
            case EqBand::LowShelf:  c = BiquadCoeffs::lowShelf (fs, e.freq, e.q, g); break;
            case EqBand::HighShelf: c = BiquadCoeffs::highShelf (fs, e.freq, e.q, g); break;
            default:                c = BiquadCoeffs::peak (fs, e.freq, e.q, g); break;
        }
        eqL[(size_t) k].c = c;
        eqR[(size_t) k].c = c;
    }
    lastEqScale = scale;
    lastSerial = fix.serial;
}

void ToneChain::process (float* L, float* R, int n, const ChainParams& p) noexcept
{
    const bool usable = fix.valid;
    wetMix.setTargetValue (p.active && usable ? 1.0f : 0.0f);
    amountS.setTargetValue (std::clamp (p.amount, 0.0f, 1.0f));
    eqOnS.setTargetValue (p.eq ? 1.0f : 0.0f);
    widthOnS.setTargetValue (p.width ? 1.0f : 0.0f);
    compOnS.setTargetValue (p.comp && fix.compActive ? 1.0f : 0.0f);

    // Fully dry and settled: nothing to do (and keep CPU at zero).
    if (! wetMix.isSmoothing() && wetMix.getTargetValue() == 0.0f)
    {
        wasIdle = true;
        grMeter.store (0.0f, std::memory_order_relaxed);
        autoGainMeter.store (0.0f, std::memory_order_relaxed);
        amountS.skip (n); eqOnS.skip (n); widthOnS.skip (n); compOnS.skip (n);
        return;
    }
    if (wasIdle)
    {
        reset();
        lastEqScale = -1.0f;
        wasIdle = false;
    }

    const float ratio = std::max (1.0f, fix.compRatio);
    const float slope = 1.0f - 1.0f / ratio;
    float maxGr = 0;
    float b[4], mb[4], sb[4];
    juce::ignoreUnused (b);

    for (int i = 0; i < n; ++i)
    {
        const float wm = wetMix.getNextValue();
        const float amt = amountS.getNextValue();
        const float eqScale = amt * eqOnS.getNextValue();
        const float widthScale = amt * widthOnS.getNextValue();
        const float compScale = amt * compOnS.getNextValue();

        if ((counter & 31) == 0)
        {
            if (std::abs (eqScale - lastEqScale) > 1.0e-4f || lastSerial != fix.serial)
                updateEq (eqScale);

            // auto output gain: compare K-weighted loudness before vs after
            if (msDry > 1.0e-7)
                autoGainTargetDb = std::clamp ((float) (10.0 * std::log10 ((msDry + 1e-12) / (msWet + 1e-12))), -12.0f, 12.0f);
        }
        ++counter;

        const float dl = L[i], dr = R[i];
        float x = dl, y = dr;

        // ---- 1. Match EQ ----
        for (int k = 0; k < fix.numEq; ++k)
        {
            x = eqL[(size_t) k].process (x);
            y = eqR[(size_t) k].process (y);
        }

        // ---- 2. Width per band (mid/side) ----
        {
            const float m = 0.5f * (x + y), s = 0.5f * (x - y);
            xM.process (m, mb);
            xS.process (s, sb);
            float mo = 0, so = 0;
            for (int k = 0; k < 4; ++k)
            {
                mo += mb[k];
                so += sb[k] * (1.0f + (fix.sideGain[(size_t) k] - 1.0f) * widthScale);
            }
            x = mo + so;
            y = mo - so;
        }

        // ---- 3. Glue compressor (stereo linked, soft knee, auto release) ----
        if (compScale > 0.0f)
        {
            const float det = std::max (std::abs (x), std::abs (y));
            const float over = 20.0f * std::log10 (det + 1.0e-9f) - fix.compThresholdDb;
            float target = 0;
            if (over > 3.0f)       target = slope * over;
            else if (over > -3.0f) target = slope * (over + 3.0f) * (over + 3.0f) / 12.0f;
            target = std::min (target, 4.0f); // never more than 4 dB

            grFast += (target - grFast) * (target > grFast ? attCoef : relFastCoef);
            grSlow += (grFast - grSlow) * (grFast > grSlow ? slowAttCoef : slowRelCoef);
            const float gr = std::min (4.0f, std::max (grFast, grSlow)) * compScale;
            maxGr = std::max (maxGr, gr);
            const float g = juce::Decibels::decibelsToGain (-gr);
            x *= g; y *= g;
        }
        else
        {
            grFast *= 0.999f; grSlow *= 0.999f;
        }

        // ---- 4. Auto output gain (keeps loudness the same) ----
        {
            const float kdl = kDryL.process (dl), kdr = kDryR.process (dr);
            const float kwl = kWetL.process (x), kwr = kWetR.process (y);
            msDry += ((double) kdl * kdl + (double) kdr * kdr - msDry) * msCoef;
            msWet += ((double) kwl * kwl + (double) kwr * kwr - msWet) * msCoef;
            autoGainDb += (autoGainTargetDb - autoGainDb) * agCoef;
            autoGainLin = juce::Decibels::decibelsToGain (autoGainDb);
        }

        L[i] = dl + (x * autoGainLin - dl) * wm;
        R[i] = dr + (y * autoGainLin - dr) * wm;
    }

    grMeter.store (maxGr, std::memory_order_relaxed);
    autoGainMeter.store (autoGainDb, std::memory_order_relaxed);
}
} // namespace tf
