#pragma once
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>
#include "FixSettings.h"
#include "Common/Biquad.h"

namespace tf
{
struct ChainParams
{
    bool active = false;    // Apply on and not bypassed
    float amount = 0.6f;    // 0..1
    bool eq = true, width = true, comp = true;
};

/**
    The "Apply" processing chain. Everything here is minimum phase (IIR), so
    latency is zero. Runs sample by sample on the audio thread: no allocation,
    no locks. Every on/off and Amount change is smoothed, so nothing clicks.

        Match EQ (up to 10 biquads) -> Width per band (M/S, 4 LR4 bands)
        -> Glue compressor (stereo linked) -> Auto output gain
*/
class ToneChain
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    /** Audio thread: copy in new settings (plain data). */
    void setFixSettings (const FixSettings& f) noexcept;

    void process (float* L, float* R, int numSamples, const ChainParams& p) noexcept;

    float getGainReductionDb() const noexcept { return grMeter.load (std::memory_order_relaxed); }
    float getAutoGainDb() const noexcept { return autoGainMeter.load (std::memory_order_relaxed); }

    /** True while any processed signal is reaching the output. */
    bool isWet() const noexcept { return wetMix.getCurrentValue() > 0.0f || wetMix.isSmoothing(); }

private:
    void updateEq (float scale) noexcept;

    double fs = 48000.0;
    FixSettings fix;

    juce::LinearSmoothedValue<float> wetMix, amountS, eqOnS, widthOnS, compOnS;

    std::array<Biquad, FixSettings::maxEqBands> eqL, eqR;
    float lastEqScale = -1.0f;
    std::uint32_t lastSerial = 0xffffffff;

    Crossover4 xM, xS;

    float grFast = 0, grSlow = 0;
    float attCoef = 0, relFastCoef = 0, slowAttCoef = 0, slowRelCoef = 0;

    KWeighting kDryL, kDryR, kWetL, kWetR;
    double msDry = 0, msWet = 0;
    float msCoef = 0, agCoef = 0;
    float autoGainDb = 0, autoGainTargetDb = 0, autoGainLin = 1.0f;

    int counter = 0;
    bool wasIdle = true;

    std::atomic<float> grMeter { 0.0f }, autoGainMeter { 0.0f };
};
} // namespace tf
