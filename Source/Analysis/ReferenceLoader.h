#pragma once
#include <functional>
#include <memory>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Fingerprint.h"
#include "DSP/ReferencePlayer.h"

namespace tf
{
struct RefJob
{
    juce::File file;            // file to decode (ignored when decode == false)
    bool decode = true;         // false = re-analyse the already decoded audio (new section)
    bool analyse = true;        // false = only decode/resample for A/B playback
    double targetRate = 0;      // 0 = keep the file's sample rate
    double sectionStart = 0, sectionEnd = 0; // seconds; end <= start means whole file
};

struct RefResult
{
    bool ok = false;
    juce::String error;
    juce::File file;
    std::shared_ptr<RefAudio> audio;  // null when decode was not requested
    double durationSec = 0;           // whole file
    double sectionStart = 0, sectionEnd = 0;
    bool analysed = false;
    Fingerprint fingerprint;
};

/**
    Background thread that decodes a reference file (WAV/AIFF/FLAC/MP3/OGG),
    resamples it to the session rate and analyses the selected section.
    Only the newest request matters: a new request cancels the running one.
*/
class ReferenceLoader : private juce::Thread
{
public:
    explicit ReferenceLoader (std::function<void (const RefResult&)> onDone);
    ~ReferenceLoader() override;

    void submit (const RefJob& job);
    float getProgress() const noexcept { return progress.load(); }
    bool isBusy() const noexcept { return busy.load(); }

    static juce::String supportedWildcard() { return "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg"; }

private:
    void run() override;
    RefResult execute (const RefJob& job, int generation);
    bool cancelled (int generation) const { return threadShouldExit() || generation != jobGeneration.load(); }

    std::function<void (const RefResult&)> callback;
    juce::CriticalSection jobLock;
    RefJob pendingJob;
    bool hasJob = false;
    std::atomic<int> jobGeneration { 0 };
    std::atomic<float> progress { 0.0f };
    std::atomic<bool> busy { false };
    std::shared_ptr<RefAudio> lastAudio;  // used for section re-scans
    juce::AudioFormatManager formats;
};
} // namespace tf
