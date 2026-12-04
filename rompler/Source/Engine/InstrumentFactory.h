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

    /** Classic Hammond drawbar registrations. */
    int organPresetCount();
    juce::String organPresetName (int index);
    /** Apply a preset to the part (sets drawbars, leslie, percussion, vibrato). */
    void applyOrganPreset (Part& part, int index);
    /** Return the index of the currently loaded organ preset (-1 if unknown / custom). */
    int organPresetIndex (const Part& part);
}
