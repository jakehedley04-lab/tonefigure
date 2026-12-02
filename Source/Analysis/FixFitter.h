#pragma once
#include "Fingerprint.h"
#include "DSP/FixSettings.h"
#include <juce_data_structures/juce_data_structures.h>

namespace tf
{
/**
    Works out the "safe fixes" from the comparison:
      - Match EQ: up to 10 peaking / shelf filters fitted to the difference
        curve (30 Hz - 18 kHz only, each band clamped to +/-6 dB).
      - Width per band: side gain towards the reference, +/-30%, never wider
        than the reference below 120 Hz.
      - Glue compression: threshold/ratio/attack chosen to move the crest
        factor towards the reference's (ratio 1.5-3:1, max 4 dB reduction).
*/
FixSettings fitFixes (const Fingerprint& dryMix, const Fingerprint& ref);

juce::ValueTree fixToValueTree (const FixSettings&);
FixSettings fixFromValueTree (const juce::ValueTree&);
} // namespace tf
