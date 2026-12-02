#include "AnalysisEngine.h"
#include "Aggregator.h"
#include "Comparison.h"
#include "FixFitter.h"

namespace tf
{
namespace
{
    constexpr double kWindowSec = 10.0;      // rolling window for live analysis
    constexpr double kPublishMs = 300.0;     // analysis update interval
    constexpr double kMaxCaptureSec = 900.0; // 15 minutes
}

AnalysisEngine::AnalysisEngine()
    : juce::Thread ("ToneFigure analysis"),
      loader ([this] (const RefResult& r) { onReferenceResult (r); })
{
    startThread (juce::Thread::Priority::low);
}

AnalysisEngine::~AnalysisEngine()
{
    stopThread (4000);
}

void AnalysisEngine::prepare (double sampleRate)
{
    bool needDecode = false;
    {
        const juce::ScopedLock sl (analysisLock);
        sessionRate = sampleRate;
        analyser.prepare (sampleRate);
        const auto& t = analyser.getTiming();
        pending.clear(); liveStore.clear(); captureStore.clear();
        pending.setMaxSeconds (0, t);
        liveStore.setMaxSeconds (kWindowSec, t);
        captureStore.setMaxSeconds (0, t);
        captureState = 0;

        const int cap = juce::nextPowerOfTwo ((int) (sampleRate * 2.0)); // 2 s of headroom
        if (fifoBuffer.getNumSamples() != cap)
        {
            fifoBuffer.setSize (2, cap);
            fifo.setTotalSize (cap);
        }
        fifo.reset();
        drainBuffer.setSize (2, 4096);
        liveScratch.reserve (512);
        scopeDecimation = juce::jmax (1, (int) (sampleRate / 8000.0));
        analysedSamples = 0;
        pushedSamples = 0;
        lastWetSample = -1;
        prepared = true;
    }
    {
        const juce::ScopedLock sl (refLock);
        if (refFile.existsAsFile() && (pendingDecode || refAudio == nullptr || std::abs (refAudio->sampleRate - sampleRate) > 0.5))
            needDecode = true;
        pendingDecode = false;
    }
    if (needDecode)
    {
        RefJob job;
        { const juce::ScopedLock sl (refLock); job.file = refFile; job.sectionStart = sectionStart; job.sectionEnd = sectionEnd; job.analyse = ! refFp.valid; }
        job.targetRate = sampleRate;
        loader.submit (job);
    }
    updateSectionSamples();
}

// ===========================================================================
// Audio thread
// ===========================================================================
void AnalysisEngine::pushMix (const float* L, const float* R, int n, bool processed) noexcept
{
    const auto before = pushedSamples.load (std::memory_order_relaxed);
    pushedSamples.store (before + n, std::memory_order_relaxed);
    if (processed)
        lastWetSample.store (before + n, std::memory_order_relaxed);

    const auto scope = fifo.write (n); // takes as much as fits, drops the rest
    if (scope.blockSize1 > 0)
    {
        fifoBuffer.copyFrom (0, scope.startIndex1, L, scope.blockSize1);
        fifoBuffer.copyFrom (1, scope.startIndex1, R, scope.blockSize1);
    }
    if (scope.blockSize2 > 0)
    {
        fifoBuffer.copyFrom (0, scope.startIndex2, L + scope.blockSize1, scope.blockSize2);
        fifoBuffer.copyFrom (1, scope.startIndex2, R + scope.blockSize1, scope.blockSize2);
    }
}

void AnalysisEngine::setApplyState (bool on) noexcept
{
    const bool was = applyOn.exchange (on, std::memory_order_relaxed);
    if (on && ! was)
        fitRequested.store (true, std::memory_order_relaxed);
}

// ===========================================================================
// Analysis thread
// ===========================================================================
void AnalysisEngine::run()
{
    juce::ScopedNoDenormals noDenormals;
    while (! threadShouldExit())
    {
        wait (10);
        const juce::ScopedLock sl (analysisLock);

        if (prepared)
            drainFifo();

        // capture requests from the UI
        if (const int req = captureRequest.exchange (0); req != 0)
        {
            if (req == 2) { captureState = 0; captureStore.clear(); heldCapture = {}; }
            else if (captureState == 1)
            {
                heldCapture = aggregateFeatures (captureStore, analyser.getTiming(), 0);
                captureState = heldCapture.valid ? 2 : 0;
            }
            else
            {
                captureStore.clear();
                heldCapture = {};
                captureState = 1;
            }
        }
        if (captureState == 1 && captureStore.blocks.size() * analyser.getTiming().blockSec > kMaxCaptureSec)
        {
            heldCapture = aggregateFeatures (captureStore, analyser.getTiming(), 0);
            captureState = heldCapture.valid ? 2 : 0;
        }

        // drop old reference audio once the audio thread can no longer be using it
        {
            const juce::ScopedLock rl (refLock);
            const double now = juce::Time::getMillisecondCounterHiRes();
            garbage.erase (std::remove_if (garbage.begin(), garbage.end(),
                                           [now] (auto& g) { return now - g.first > 3000.0; }),
                           garbage.end());
        }

        const double now = juce::Time::getMillisecondCounterHiRes();
        if (now - lastPublishMs >= kPublishMs || fitRequested.load())
        {
            lastPublishMs = now;
            publishSnapshot();
        }
    }
}

void AnalysisEngine::drainFifo()
{
    const auto& t = analyser.getTiming();
    for (;;)
    {
        const int ready = fifo.getNumReady();
        if (ready <= 0) break;
        const int n = juce::jmin (ready, drainBuffer.getNumSamples());
        {
            const auto scope = fifo.read (n);
            if (scope.blockSize1 > 0)
                for (int ch = 0; ch < 2; ++ch)
                    drainBuffer.copyFrom (ch, 0, fifoBuffer, ch, scope.startIndex1, scope.blockSize1);
            if (scope.blockSize2 > 0)
                for (int ch = 0; ch < 2; ++ch)
                    drainBuffer.copyFrom (ch, scope.blockSize1, fifoBuffer, ch, scope.startIndex2, scope.blockSize2);
        }

        const float* L = drainBuffer.getReadPointer (0);
        const float* R = drainBuffer.getReadPointer (1);

        liveScratch.clear();
        pending.clear();
        analyser.process (L, R, n, pending, &liveScratch);
        analysedSamples += n;

        for (auto& b : pending.blocks) { liveStore.add (b); if (captureState == 1) captureStore.add (b); }
        for (auto& h : pending.hops)   { liveStore.add (h); if (captureState == 1) captureStore.add (h); }
        for (auto& f : pending.frames) { liveStore.add (f); if (captureState == 1) captureStore.add (f); }

        // live frames for the moving meters
        if (! liveScratch.empty())
        {
            const auto w = liveFifo.write ((int) liveScratch.size());
            for (int i = 0; i < w.blockSize1; ++i) liveBuffer[(size_t) (w.startIndex1 + i)] = liveScratch[(size_t) i];
            for (int i = 0; i < w.blockSize2; ++i) liveBuffer[(size_t) (w.startIndex2 + i)] = liveScratch[(size_t) (w.blockSize1 + i)];
        }

        // decimated L/R pairs for the vectorscope
        for (int i = 0; i < n; ++i)
        {
            if (++scopeCounter < scopeDecimation) continue;
            scopeCounter = 0;
            const auto w = scopeFifo.write (1);
            if (w.blockSize1 > 0) { scopeBuffer[(size_t) w.startIndex1 * 2] = L[i]; scopeBuffer[(size_t) w.startIndex1 * 2 + 1] = R[i]; }
            else if (w.blockSize2 > 0) { scopeBuffer[(size_t) w.startIndex2 * 2] = L[i]; scopeBuffer[(size_t) w.startIndex2 * 2 + 1] = R[i]; }
            else break;
        }
    }
    juce::ignoreUnused (t);
}

void AnalysisEngine::publishSnapshot()
{
    auto& s = snapshotChannel.backSlot();
    s.serial = ++serial;

    // ---- the mix ----
    Fingerprint mix;
    if (prepared)
    {
        const auto& t = analyser.getTiming();
        if (captureState == 1 && captureStore.blocks.size() * t.blockSec >= 3.0)
            mix = aggregateFeatures (captureStore, t, 0);
        else if (captureState == 2)
            mix = heldCapture;
        else
            mix = aggregateFeatures (liveStore, t, kWindowSec);

        // Remember the newest analysis of the *unprocessed* mix for fitting Apply.
        const auto wet = lastWetSample.load();
        if (captureState == 0 && mix.valid && mix.durationSec >= 3.0f
            && (wet < 0 || (double) (analysedSamples - wet) > kWindowSec * sessionRate.load()))
            lastDryMix = mix;

        s.captureState = captureState;
        s.captureSeconds = (float) (captureState == 0 ? 0.0 : captureState == 1 ? captureStore.blocks.size() * t.blockSec : heldCapture.durationSec);
    }
    s.mixValid = mix.valid && mix.durationSec >= 2.0f;
    if (! s.mixValid) mix.valid = false;

    // ---- the reference ----
    {
        const juce::ScopedLock rl (refLock);
        s.ref = refFp;
        s.hasReference = refFp.valid;
        s.refMissing = refMissing;
        s.refName = refName;
        s.refError = refError;
        s.refDuration = refDuration;
        s.sectionStart = sectionStart;
        s.sectionEnd = sectionEnd;
        s.refTooShort = refFp.valid && refFp.durationSec < 5.0f;
    }
    s.refLoading = loader.isBusy();
    s.refLoadProgress = loader.getProgress();

    s.mix = mix;
    s.mixLufs = mix.valid ? mix.integratedLufs : -70.0f;
    s.refLufs = s.ref.valid ? s.ref.integratedLufs : -70.0f;
    if (mix.valid && s.ref.valid)
        abGainDb = juce::jlimit (-30.0f, 30.0f, s.mixLufs - s.refLufs);

    compareFingerprints (mix, s.ref, s);

    // ---- Apply: fit the fixes when asked (or when Apply is on with no fix yet) ----
    bool haveFix;
    { const juce::ScopedLock fl (fixLock); haveFix = currentFix.valid; }
    if (fitRequested.load() || (applyOn.load() && ! haveFix))
    {
        // Fit only from audio that was NOT already processed by the fixes. With no fix
        // active the current mix is dry; with a saved fix (project reopened) and no dry
        // analysis yet, keep the saved fix.
        const Fingerprint* dry = lastDryMix.valid ? &lastDryMix : (! haveFix && mix.valid ? &mix : nullptr);
        if (dry != nullptr && s.ref.valid)
        {
            publishFix (fitFixes (*dry, s.ref));
            fitRequested = false;
        }
        else if (! s.ref.valid || haveFix)
            fitRequested = false;
    }

    snapshotChannel.publish();
}

void AnalysisEngine::publishFix (const FixSettings& f)
{
    const juce::ScopedLock fl (fixLock);
    currentFix = f;
    currentFix.serial = ++fixSerial;
    fixChannel.write (currentFix);
}

int AnalysisEngine::readLiveFrames (LiveFrame* dest, int maxFrames) noexcept
{
    const auto r = liveFifo.read (juce::jmin (maxFrames, liveFifo.getNumReady()));
    for (int i = 0; i < r.blockSize1; ++i) dest[i] = liveBuffer[(size_t) (r.startIndex1 + i)];
    for (int i = 0; i < r.blockSize2; ++i) dest[r.blockSize1 + i] = liveBuffer[(size_t) (r.startIndex2 + i)];
    return r.blockSize1 + r.blockSize2;
}

int AnalysisEngine::readScopePoints (float* xy, int maxPairs) noexcept
{
    const auto r = scopeFifo.read (juce::jmin (maxPairs, scopeFifo.getNumReady()));
    int k = 0;
    for (int i = 0; i < r.blockSize1; ++i, ++k) { xy[2 * k] = scopeBuffer[(size_t) (r.startIndex1 + i) * 2]; xy[2 * k + 1] = scopeBuffer[(size_t) (r.startIndex1 + i) * 2 + 1]; }
    for (int i = 0; i < r.blockSize2; ++i, ++k) { xy[2 * k] = scopeBuffer[(size_t) (r.startIndex2 + i) * 2]; xy[2 * k + 1] = scopeBuffer[(size_t) (r.startIndex2 + i) * 2 + 1]; }
    return k;
}

// ===========================================================================
// Reference handling
// ===========================================================================
void AnalysisEngine::loadReference (const juce::File& file)
{
    RefJob job;
    job.file = file;
    job.decode = true;
    job.analyse = true;
    job.targetRate = sessionRate.load();
    {
        const juce::ScopedLock rl (refLock);
        refError = {};
        sectionStart = sectionEnd = 0; // new file: whole file by default
    }
    loader.submit (job);
}

void AnalysisEngine::setSection (double startSec, double endSec)
{
    RefJob job;
    {
        const juce::ScopedLock rl (refLock);
        sectionStart = juce::jmax (0.0, startSec);
        sectionEnd = juce::jmax (sectionStart, endSec);
        if (refAudio == nullptr)
            return; // file missing: keep the saved fingerprint
        job.decode = false;
        job.analyse = true;
        job.sectionStart = sectionStart;
        job.sectionEnd = sectionEnd;
    }
    updateSectionSamples();
    loader.submit (job);
}

void AnalysisEngine::onReferenceResult (const RefResult& r)
{
    {
        const juce::ScopedLock rl (refLock);
        if (! r.ok)
        {
            refError = r.error;
            if (r.error == "Reference file not found") refMissing = true;
            return;
        }
        if (r.audio != nullptr)
        {
            refFile = r.file;
            refName = r.file.getFileName();
            refMissing = false;
            refDuration = r.durationSec;
        }
        sectionStart = r.sectionStart;
        sectionEnd = r.sectionEnd;
        if (r.analysed)
        {
            refError = r.error;
            if (r.fingerprint.valid)
                refFp = r.fingerprint;
        }
    }
    if (r.audio != nullptr)
        setRefAudio (r.audio);
    updateSectionSamples();
}

void AnalysisEngine::setRefAudio (std::shared_ptr<RefAudio> a)
{
    const juce::ScopedLock rl (refLock);
    if (refAudio != nullptr)
        garbage.push_back ({ juce::Time::getMillisecondCounterHiRes(), refAudio });
    refAudio = std::move (a);
    refAudioPtr.store (refAudio.get(), std::memory_order_release);
}

void AnalysisEngine::updateSectionSamples()
{
    const juce::ScopedLock rl (refLock);
    const double sr = refAudio != nullptr ? refAudio->sampleRate : 0.0;
    sectionStartSamples = (juce::int64) (sectionStart * sr);
    sectionEndSamples = sectionEnd > sectionStart ? (juce::int64) (sectionEnd * sr) : (refAudio ? refAudio->buffer.getNumSamples() : 0);
}

void AnalysisEngine::toggleCapture() { captureRequest = 1; }
void AnalysisEngine::clearCapture()  { captureRequest = 2; }

void AnalysisEngine::setTodoChecked (const juce::String& key, bool checked)
{
    const juce::ScopedLock sl (todoLock);
    if (checked) todoChecked.insert (key); else todoChecked.erase (key);
}

bool AnalysisEngine::isTodoChecked (const juce::String& key) const
{
    const juce::ScopedLock sl (todoLock);
    return todoChecked.count (key) > 0;
}

// ===========================================================================
// State
// ===========================================================================
juce::ValueTree AnalysisEngine::saveState() const
{
    juce::ValueTree t ("Reference");
    {
        const juce::ScopedLock rl (refLock);
        t.setProperty ("path", refFile.getFullPathName(), nullptr);
        t.setProperty ("name", refName, nullptr);
        t.setProperty ("duration", refDuration, nullptr);
        t.setProperty ("start", sectionStart, nullptr);
        t.setProperty ("end", sectionEnd, nullptr);
        t.appendChild (refFp.toValueTree(), nullptr);
    }
    {
        const juce::ScopedLock fl (fixLock);
        t.appendChild (fixToValueTree (currentFix), nullptr);
    }
    {
        const juce::ScopedLock sl (todoLock);
        juce::StringArray keys;
        for (auto& k : todoChecked) keys.add (k);
        t.setProperty ("todoChecked", keys.joinIntoString ("\n"), nullptr);
    }
    return t;
}

void AnalysisEngine::restoreState (const juce::ValueTree& t)
{
    if (! t.hasType ("Reference"))
        return;

    bool decodeNow = false;
    RefJob job;
    {
        const juce::ScopedLock rl (refLock);
        const auto path = t.getProperty ("path").toString();
        refFile = path.isNotEmpty() && juce::File::isAbsolutePath (path) ? juce::File (path) : juce::File();
        refName = t.getProperty ("name").toString();
        refDuration = (double) t.getProperty ("duration", 0.0);
        sectionStart = (double) t.getProperty ("start", 0.0);
        sectionEnd = (double) t.getProperty ("end", 0.0);
        refFp = Fingerprint::fromValueTree (t.getChildWithName ("Fingerprint"));
        refMissing = path.isNotEmpty() && ! refFile.existsAsFile();
        refError = refMissing ? "Reference file not found" : juce::String();

        if (refFile.existsAsFile())
        {
            if (sessionRate.load() > 0)
            {
                decodeNow = true;
                job.file = refFile;
                job.analyse = ! refFp.valid; // keep the saved fingerprint
                job.targetRate = sessionRate.load();
                job.sectionStart = sectionStart;
                job.sectionEnd = sectionEnd;
            }
            else
                pendingDecode = true;
        }
    }
    {
        auto fix = fixFromValueTree (t.getChildWithName ("Fix"));
        if (fix.valid) publishFix (fix);
    }
    {
        const juce::ScopedLock sl (todoLock);
        todoChecked.clear();
        for (auto& k : juce::StringArray::fromLines (t.getProperty ("todoChecked").toString()))
            if (k.isNotEmpty()) todoChecked.insert (k);
    }
    if (decodeNow)
        loader.submit (job);
}
} // namespace tf
