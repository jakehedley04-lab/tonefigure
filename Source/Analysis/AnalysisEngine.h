#pragma once
#include <atomic>
#include <memory>
#include <set>
#include <juce_audio_basics/juce_audio_basics.h>
#include "AnalysisSnapshot.h"
#include "StreamingAnalyser.h"
#include "ReferenceLoader.h"
#include "Common/TripleBuffer.h"
#include "DSP/FixSettings.h"

namespace tf
{
/**
    The brain of ToneFigure. Owns the background analysis thread.

    Audio thread  -> pushMix(): copies samples into a lock-free FIFO. Nothing else.
    Analysis thread (wakes every 10 ms):
        - drains the FIFO through the StreamingAnalyser (features + live frames)
        - every 300 ms aggregates the last 10 s (or the capture) into a
          fingerprint, compares it to the reference, and publishes a snapshot
        - fits the Apply fixes when asked
    UI thread     -> reads snapshots / live frames through lock-free channels.
*/
class AnalysisEngine : private juce::Thread
{
public:
    AnalysisEngine();
    ~AnalysisEngine() override;

    /** Message thread (prepareToPlay). Audio thread is guaranteed not running. */
    void prepare (double sampleRate);

    // ---------------- audio thread ----------------
    void pushMix (const float* L, const float* R, int numSamples, bool processed) noexcept;
    void setApplyState (bool applyOn) noexcept;
    const RefAudio* getRefAudioForAudioThread() const noexcept { return refAudioPtr.load (std::memory_order_acquire); }
    juce::int64 getSectionStartSamples() const noexcept { return sectionStartSamples.load(); }
    juce::int64 getSectionEndSamples() const noexcept { return sectionEndSamples.load(); }
    float getAbGainDb() const noexcept { return abGainDb.load(); }
    TripleBuffer<FixSettings>& getFixChannel() noexcept { return fixChannel; } // reader: audio thread

    // ---------------- message / UI thread ----------------
    void loadReference (const juce::File& file);
    void setSection (double startSec, double endSec);
    void toggleCapture();
    void clearCapture();
    void requestFit() noexcept { fitRequested = true; }

    /** UI: take the newest snapshot if there is one. Single reader (the editor). */
    bool fetchSnapshot() noexcept { return snapshotChannel.update(); }
    const AnalysisSnapshot& getSnapshot() const noexcept { return snapshotChannel.current(); }

    int readLiveFrames (LiveFrame* dest, int maxFrames) noexcept;
    int readScopePoints (float* xy, int maxPairs) noexcept;
    float getLoadProgress() const noexcept { return loader.getProgress(); }
    double getSampleRate() const noexcept { return sessionRate.load(); }

    void setTodoChecked (const juce::String& key, bool checked);
    bool isTodoChecked (const juce::String& key) const;

    juce::ValueTree saveState() const;
    void restoreState (const juce::ValueTree&);

private:
    void run() override;
    void drainFifo();
    void publishSnapshot();
    void onReferenceResult (const RefResult&);
    void setRefAudio (std::shared_ptr<RefAudio>);
    void updateSectionSamples();
    void publishFix (const FixSettings&);

    // ---- audio -> analysis FIFO ----
    juce::AbstractFifo fifo { 1 };
    juce::AudioBuffer<float> fifoBuffer;
    std::atomic<juce::int64> pushedSamples { 0 }, lastWetSample { -1 };
    std::atomic<bool> applyOn { false }, prevApplyOn { false };
    std::atomic<bool> fitRequested { false };

    // ---- analysis thread state (guarded by analysisLock) ----
    juce::CriticalSection analysisLock;
    std::atomic<double> sessionRate { 0.0 };
    bool prepared = false;
    StreamingAnalyser analyser;
    FeatureStore pending, liveStore, captureStore;
    std::vector<LiveFrame> liveScratch;
    juce::AudioBuffer<float> drainBuffer;
    juce::int64 analysedSamples = 0;
    Fingerprint lastDryMix, heldCapture;
    int captureState = 0;
    std::atomic<int> captureRequest { 0 }; // 1 toggle, 2 clear
    double lastPublishMs = 0;
    juce::uint32 serial = 0;
    int scopeDecimation = 6, scopeCounter = 0;

    // ---- reference (guarded by refLock) ----
    mutable juce::CriticalSection refLock;
    juce::File refFile;
    juce::String refName, refError;
    bool refMissing = false;
    double refDuration = 0, sectionStart = 0, sectionEnd = 0;
    Fingerprint refFp;
    std::shared_ptr<RefAudio> refAudio;
    bool pendingDecode = false;
    std::vector<std::pair<double, std::shared_ptr<RefAudio>>> garbage;
    std::atomic<const RefAudio*> refAudioPtr { nullptr };
    std::atomic<juce::int64> sectionStartSamples { 0 }, sectionEndSamples { 0 };
    std::atomic<float> abGainDb { 0.0f };

    // ---- fixes ----
    mutable juce::CriticalSection fixLock;
    FixSettings currentFix;
    juce::uint32 fixSerial = 0;
    TripleBuffer<FixSettings> fixChannel;

    // ---- to-do ticks ----
    mutable juce::CriticalSection todoLock;
    std::set<juce::String> todoChecked;

    // ---- to the UI ----
    TripleBuffer<AnalysisSnapshot> snapshotChannel;
    juce::AbstractFifo liveFifo { 1024 };
    std::vector<LiveFrame> liveBuffer = std::vector<LiveFrame> (1024);
    juce::AbstractFifo scopeFifo { 16384 };
    std::vector<float> scopeBuffer = std::vector<float> (16384 * 2);

    ReferenceLoader loader;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AnalysisEngine)
};
} // namespace tf
