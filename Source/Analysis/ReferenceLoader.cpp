#include "ReferenceLoader.h"
#include "StreamingAnalyser.h"
#include "Aggregator.h"

namespace tf
{
ReferenceLoader::ReferenceLoader (std::function<void (const RefResult&)> onDone)
    : juce::Thread ("ToneFigure reference loader"), callback (std::move (onDone))
{
    formats.registerBasicFormats();
    startThread (juce::Thread::Priority::low);
}

ReferenceLoader::~ReferenceLoader()
{
    signalThreadShouldExit();
    notify();
    stopThread (5000);
}

void ReferenceLoader::submit (const RefJob& job)
{
    {
        const juce::ScopedLock sl (jobLock);
        pendingJob = job;
        hasJob = true;
        ++jobGeneration;
    }
    busy = true;
    progress = 0.0f;
    notify();
}

void ReferenceLoader::run()
{
    while (! threadShouldExit())
    {
        RefJob job;
        int gen = 0;
        {
            const juce::ScopedLock sl (jobLock);
            if (hasJob) { job = pendingJob; hasJob = false; gen = jobGeneration.load(); }
            else gen = -1;
        }
        if (gen < 0)
        {
            busy = false;
            wait (-1);
            continue;
        }

        juce::ScopedNoDenormals noDenormals;
        auto result = execute (job, gen);
        if (! cancelled (gen) && callback)
            callback (result);
        progress = 1.0f;
    }
}

RefResult ReferenceLoader::execute (const RefJob& job, int gen)
{
    RefResult res;
    res.file = job.file;
    std::shared_ptr<RefAudio> audio;

    if (job.decode)
    {
        std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (job.file));
        if (reader == nullptr)
        {
            res.error = job.file.existsAsFile() ? "Can't read this file type" : "Reference file not found";
            return res;
        }

        const double fileRate = reader->sampleRate > 0 ? reader->sampleRate : 44100.0;
        const auto maxLen = (juce::int64) (fileRate * 60.0 * 15.0); // 15 minutes max
        const int len = (int) std::min<juce::int64> (reader->lengthInSamples, maxLen);
        if (len <= 0) { res.error = "The file is empty"; return res; }

        juce::AudioBuffer<float> raw (2, len);
        const int chunk = 1 << 16;
        for (int pos = 0; pos < len; pos += chunk)
        {
            if (cancelled (gen)) return res;
            const int n = std::min (chunk, len - pos);
            reader->read (&raw, pos, n, pos, true, true);
            progress = 0.35f * (float) (pos + n) / (float) len;
        }
        if (reader->numChannels == 1)
            raw.copyFrom (1, 0, raw, 0, 0, len);

        audio = std::make_shared<RefAudio>();
        const double outRate = job.targetRate > 0 ? job.targetRate : fileRate;
        if (std::abs (outRate - fileRate) < 0.5)
        {
            audio->buffer = std::move (raw);
            audio->sampleRate = fileRate;
        }
        else
        {
            // High quality windowed-sinc resampling to the session rate.
            const double ratio = fileRate / outRate;
            const int outLen = (int) std::floor ((double) len / ratio);
            audio->buffer.setSize (2, outLen);
            audio->sampleRate = outRate;
            juce::AudioBuffer<float> padded (1, len + 256);
            for (int ch = 0; ch < 2; ++ch)
            {
                padded.clear();
                padded.copyFrom (0, 0, raw, ch, 0, len);
                juce::WindowedSincInterpolator interp;
                interp.reset();
                const float* in = padded.getReadPointer (0);
                float* out = audio->buffer.getWritePointer (ch);
                int done = 0;
                const int oChunk = 1 << 15;
                while (done < outLen)
                {
                    if (cancelled (gen)) return res;
                    const int n = std::min (oChunk, outLen - done);
                    in += interp.process (ratio, in, out + done, n);
                    done += n;
                    progress = 0.35f + 0.2f * ((float) ch + (float) done / (float) outLen) / 2.0f;
                }
            }
        }
        lastAudio = audio;
        res.audio = audio;
    }
    else
    {
        audio = lastAudio;
        if (audio == nullptr) { res.error = "No reference audio loaded"; return res; }
    }

    const double sr = audio->sampleRate;
    const int total = audio->buffer.getNumSamples();
    res.durationSec = total / sr;
    double s0 = juce::jlimit (0.0, res.durationSec, job.sectionStart);
    double s1 = job.sectionEnd > s0 ? juce::jmin (job.sectionEnd, res.durationSec) : res.durationSec;
    if (s1 - s0 < 0.5) { s0 = 0; s1 = res.durationSec; }
    res.sectionStart = s0;
    res.sectionEnd = s1;

    if (job.analyse)
    {
        StreamingAnalyser analyser;
        analyser.prepare (sr);
        FeatureStore store;
        const int a = (int) (s0 * sr), b = std::min (total, (int) (s1 * sr));
        const float* L = audio->buffer.getReadPointer (0);
        const float* R = audio->buffer.getReadPointer (1);
        const int chunk = 8192;
        for (int pos = a; pos < b; pos += chunk)
        {
            if (cancelled (gen)) return res;
            const int n = std::min (chunk, b - pos);
            analyser.process (L + pos, R + pos, n, store, nullptr);
            progress = 0.55f + 0.43f * (float) (pos - a + n) / (float) std::max (1, b - a);
        }
        res.fingerprint = aggregateFeatures (store, analyser.getTiming(), 0);
        res.analysed = true;
        if (! res.fingerprint.valid)
            res.error = "The reference section is silent";
    }

    res.ok = true;
    return res;
}
} // namespace tf
