#pragma once
#include <array>
#include <cstdint>

namespace tf
{
/** One minimum-phase EQ band of the Match EQ. */
struct EqBand
{
    enum Type : int { Peak = 0, LowShelf = 1, HighShelf = 2 };
    int type = Peak;
    float freq = 1000.0f;
    float gainDb = 0.0f;  // at Amount = 100%
    float q = 0.707f;
};

/**
    The "safe fixes" calculated when Apply is pressed. Plain data only, so it
    can be passed to the audio thread through a lock-free TripleBuffer.
*/
struct FixSettings
{
    static constexpr int maxEqBands = 10;

    bool valid = false;
    std::uint32_t serial = 0;

    int numEq = 0;
    std::array<EqBand, maxEqBands> eq {};

    std::array<float, 4> sideGain { 1, 1, 1, 1 };  // per band side (stereo) gain

    bool compActive = false;
    float compThresholdDb = 0;
    float compRatio = 1.0f;
    float compAttackMs = 20.0f;
};
} // namespace tf
