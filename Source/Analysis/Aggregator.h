#pragma once
#include "FeatureStore.h"

namespace tf
{
/**
    Turns a history of features into a Fingerprint.
    maxSeconds = 0 uses everything in the store; otherwise only the newest part
    (the rolling ~10 s window for live mix analysis).
*/
Fingerprint aggregateFeatures (const FeatureStore& store, const AnalyserTiming& timing, double maxSeconds = 0);
} // namespace tf
