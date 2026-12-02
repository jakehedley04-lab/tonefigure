#pragma once
#include <array>
#include <vector>
#include "Fingerprint.h"

namespace tf
{
enum class MatchStatus { Close, SlightlyOff, FarOff };

enum ModuleId { Brightness = 0, Punch, PunchPerArea, Hits, Width, Warmth, Room, Movement, NumModules };

/** One meter's worth of information: where the mix is, where the reference is. */
struct MeterReading
{
    float mixPos = 0.0f;     // 0..1 along the dial (needle)
    float refPos = 0.5f;     // 0..1 along the dial (brass reference marker)
    float zone = 0.06f;      // half width of the "matched" zone around refPos
    MatchStatus status = MatchStatus::Close;
    float direction = 0;     // +1 = move needle right, -1 = move left, 0 = fine
    float urgency = 0;       // 0..1, drives how bright the direction lamp glows
    bool valid = false;

    bool matched() const noexcept { return valid && status == MatchStatus::Close; }
};

struct ModuleResult
{
    float score = 0;         // 0..100
    MatchStatus status = MatchStatus::Close;
    MeterReading main;
    std::array<MeterReading, kNumBands> sub {};

    juce::String title;        // short to-do title
    juce::String difference;   // one sentence: what is different
    juce::String action;       // one sentence: what to do (with numbers)
    juce::String instruction;  // very short tape-label text under the meter
    juce::String mixValue, refValue, diffValue; // exact numbers for the focus view
    float priority = 0;
    bool approximate = false;
};

struct TodoItem
{
    juce::String key, title, difference, action;
    float priority = 0;
};

/** The 10 plain-word frequency areas shown on the Brightness column bank. */
struct FrequencyArea { const char* name; const char* friendly; float lo, hi; const char* hzLabel; };
inline const std::array<FrequencyArea, 10>& frequencyAreas()
{
    static const std::array<FrequencyArea, 10> a {{
        { "SUB",      "deep sub-bass",           20,    60,    "20-60" },
        { "BASS",     "bass",                    60,    120,   "60-120" },
        { "LOW-MID",  "low-mids (body)",         120,   250,   "120-250" },
        { "MUD",      "'muddy' area",            250,   500,   "250-500" },
        { "MID",      "middle",                  500,   1000,  "500-1K" },
        { "HONK",     "upper-mids ('honky' area)", 1000, 2000, "1K-2K" },
        { "PRESENCE", "presence (clarity)",      2000,  4000,  "2K-4K" },
        { "BITE",     "bite (edge)",             4000,  6000,  "4K-6K" },
        { "TOP",      "highs",                   6000,  10000, "6K-10K" },
        { "AIR",      "air (sparkle)",           10000, 20000, "10K-20K" },
    }};
    return a;
}

/** Everything the UI needs, published by the analysis thread every ~300 ms. */
struct AnalysisSnapshot
{
    juce::uint32 serial = 0;

    // reference status
    bool hasReference = false;      // a fingerprint exists
    bool refMissing = false;        // saved file not found on reload
    bool refTooShort = false;       // under 5 seconds
    bool refLoading = false;
    float refLoadProgress = 0;
    juce::String refName, refError;
    double refDuration = 0, sectionStart = 0, sectionEnd = 0;

    // mix status
    bool mixValid = false;
    int captureState = 0;           // 0 live, 1 capturing, 2 holding a capture
    float captureSeconds = 0;

    float mixLufs = -70, refLufs = -70;
    float matchPercent = 0;
    bool compared = false;          // both fingerprints valid
    bool monoWarning = false;

    std::array<ModuleResult, NumModules> modules {};
    std::array<float, 10> areaDiffDb {};  // mix minus reference per area (dB)
    std::vector<TodoItem> todo;

    Fingerprint mix, ref;
};

inline juce::String statusText (MatchStatus s)
{
    return s == MatchStatus::Close ? "Close" : s == MatchStatus::SlightlyOff ? "Slightly off" : "Far off";
}
} // namespace tf
