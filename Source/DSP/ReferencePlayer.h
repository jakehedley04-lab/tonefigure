#pragma once
#include <atomic>
#include <juce_audio_basics/juce_audio_basics.h>

namespace tf
{
/** Decoded reference audio, already resampled to the session rate. Immutable once published. */
struct RefAudio
{
    juce::AudioBuffer<float> buffer;  // always 2 channels
    double sampleRate = 0;
};

/**
    A/B listening: plays the selected section of the reference (looped,
    loudness matched) in place of the mix. Follows the DAW's transport
    position when it is playing, otherwise free-runs. Audio thread only.
*/
class ReferencePlayer
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        mix.reset (fs, 0.03);
        gain.reset (fs, 0.05);
        mix.setCurrentAndTargetValue (0.0f);
        gain.setCurrentAndTargetValue (1.0f);
        freePos = 0;
    }

    /** sectionStart/End in samples of the RefAudio buffer. hostPos < 0 = unknown/stopped. */
    void process (float* L, float* R, int n, const RefAudio* src, bool listen, float gainLin,
                  juce::int64 sectionStart, juce::int64 sectionEnd, juce::int64 hostPos) noexcept
    {
        const bool ok = src != nullptr && std::abs (src->sampleRate - fs) < 1.0 && src->buffer.getNumSamples() > 0;
        mix.setTargetValue (listen && ok ? 1.0f : 0.0f);
        gain.setTargetValue (gainLin);
        if (! ok) { mix.setCurrentAndTargetValue (0.0f); return; }
        if (! mix.isSmoothing() && mix.getTargetValue() == 0.0f) { gain.skip (n); return; }

        const juce::int64 total = src->buffer.getNumSamples();
        const juce::int64 s0 = juce::jlimit<juce::int64> (0, total - 1, sectionStart);
        const juce::int64 s1 = juce::jlimit<juce::int64> (s0 + 1, total, sectionEnd > s0 ? sectionEnd : total);
        const juce::int64 len = s1 - s0;
        const float* rl = src->buffer.getReadPointer (0);
        const float* rr = src->buffer.getReadPointer (1);

        juce::int64 pos;
        if (hostPos >= 0) pos = s0 + (hostPos % len);
        else              pos = s0 + (freePos % len);

        for (int i = 0; i < n; ++i)
        {
            const float a = mix.getNextValue();
            const float g = gain.getNextValue();
            L[i] = L[i] * (1.0f - a) + rl[pos] * g * a;
            R[i] = R[i] * (1.0f - a) + rr[pos] * g * a;
            if (++pos >= s1) pos = s0;
        }
        freePos = (pos - s0);
    }

private:
    double fs = 48000.0;
    juce::LinearSmoothedValue<float> mix, gain;
    juce::int64 freePos = 0;
};
} // namespace tf
