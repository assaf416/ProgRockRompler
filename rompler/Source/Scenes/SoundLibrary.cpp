#include "SoundLibrary.h"
#include "Engine/InstrumentFactory.h"

namespace
{
    struct FolderMap { const char* folder; const char* category; const char* label; };

    const FolderMap folders[] = {
        { "NewSoundFont",          "Pianos",          "Grand Piano" },
        { "Bright_Upright_S",      "Pianos",          "Upright" },
        { "Cyberpunk_Upright",     "Pianos",          "Upright" },
        { "Rhodes_MKII_Piano",     "Electric Pianos", "Rhodes" },
        { "434.V5-RhodesMarkII",   "Electric Pianos", "Rhodes" },
        { "431.V2-Wurlitzer210",   "Electric Pianos", "Wurlitzer" },
        { "mdaEPiano_Raw",         "Electric Pianos", "EP" },
        { "Mellotron",             "Mellotron",       "tape" },
        { "drawbar-organ",         "Organs",          "sampled organ" },
        { "synthsect",             "Synths",          "sampled" },
        { "80s_okmoog_bass",       "Synths",          "sampled" },
        { "ARP_ProSoloist",        "ARP Pro Soloist", "ARP Pro Soloist" },
    };
}

juce::String SoundLibrary::cleanName (const juce::File& sfz)
{
    auto n = sfz.getFileNameWithoutExtension();
    // strip a leading "000-010 " (bank-program) prefix
    if (n.length() > 8 && n[3] == '-' && n.substring (0, 3).containsOnly ("0123456789")
        && n.substring (4, 7).containsOnly ("0123456789") && n[7] == ' ')
        n = n.substring (8);
    return n;
}

void SoundLibrary::scan (const juce::File& root)
{
    entries.clear();
    categoryNames = { "Pianos", "Electric Pianos", "Mellotron", "Organs", "Synths", "ARP Pro Soloist" };

    // Live organ (setBfree) and synth presets (Obxd) first in their categories.
    {
        SoundEntry e; e.category = "Organs"; e.name = "Hammond B3 + Leslie"; e.detail = "live"; e.descriptor.kind = "organ";
        entries.push_back (e);
    }
    {
        SoundEntry e; e.category = "Organs"; e.name = "Farfisa Compact"; e.detail = "live"; e.descriptor.kind = "farfisa";
        entries.push_back (e);
    }
    for (int i = 0; i < InstrumentFactory::synthPresetCount(); ++i)
    {
        SoundEntry e; e.category = "Synths"; e.name = "Analog Poly: " + InstrumentFactory::synthPresetName (i);
        e.detail = "live"; e.descriptor.kind = "synth"; e.descriptor.preset = i;
        entries.push_back (e);
    }

    for (auto& f : folders)
    {
        juce::Array<juce::File> files;
        root.getChildFile (f.folder).findChildFiles (files, juce::File::findFiles, false, "*.sfz");
        files.sort();
        for (auto& file : files)
        {
            SoundEntry e;
            e.category = f.category;
            e.name = cleanName (file);
            e.detail = f.label;
            e.descriptor.kind = juce::String (f.category) == "Mellotron" ? "mellotron" : "sampler";
            e.descriptor.sfz = file;
            e.descriptor.layerA = file;
            entries.push_back (e);
        }
    }
}

std::vector<const SoundEntry*> SoundLibrary::entriesIn (const juce::String& category) const
{
    std::vector<const SoundEntry*> out;
    for (auto& e : entries) if (e.category == category) out.push_back (&e);
    return out;
}

juce::Array<juce::File> SoundLibrary::siblingsOf (const juce::File& file) const
{
    juce::Array<juce::File> files;
    file.getParentDirectory().findChildFiles (files, juce::File::findFiles, false, "*.sfz");
    files.sort();
    return files;
}
