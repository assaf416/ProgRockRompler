#pragma once
#include "Engine/Part.h"
#include <vector>

/** Everything the Sounds screen can offer: the converted SFZ folders, the live organ and the synth presets. */
struct SoundEntry
{
    juce::String category;      // "Pianos", "Electric Pianos", "Mellotron", "Organs", "Synths"
    juce::String name;
    juce::String detail;
    PartDescriptor descriptor;
};

class SoundLibrary
{
public:
    void scan (const juce::File& samplesRoot);

    const juce::StringArray& categories() const { return categoryNames; }
    std::vector<const SoundEntry*> entriesIn (const juce::String& category) const;

    /** The SFZ files in the same folder as `file`, sorted. Used by the Change and prev/next buttons. */
    juce::Array<juce::File> siblingsOf (const juce::File& file) const;

    /** "000-010 MKII Flute.sfz" becomes "MKII Flute". */
    static juce::String cleanName (const juce::File& sfz);

private:
    juce::StringArray categoryNames;
    std::vector<SoundEntry> entries;
};
