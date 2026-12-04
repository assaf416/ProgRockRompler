#pragma once
#include "Part.h"

namespace InstrumentFactory
{
    /** Builds the instrument a descriptor describes, installs it in the part and sets its
        starting parameters (so the UI can read them back). Message thread only. */
    void configure (Part& part, const PartDescriptor& descriptor,
                    float mellotronLevelA = 0.85f, float mellotronLevelB = 0.4f);

    /** Number of Obxd presets, and the 0..1 value that selects preset `index`. */
    int synthPresetCount();
    float synthPresetValue (int index);
    juce::String synthPresetName (int index);
}
