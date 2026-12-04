#include "InstrumentFactory.h"
#include "OrganInstrument.h"
#include "ObxdInstrument.h"
#include "MellotronInstrument.h"
#include "SfzInstrument.h"
#include "FarfisaInstrument.h"

namespace InstrumentFactory
{
    // ---- Synth presets --------------------------------------------------

    int synthPresetCount() { return ObxdInstrument::presetNames().size(); }
    float synthPresetValue (int i) { return ((float) i + 0.5f) / (float) synthPresetCount(); }
    juce::String synthPresetName (int i) { return ObxdInstrument::presetNames()[juce::jlimit (0, synthPresetCount() - 1, i)]; }

    // ---- Organ presets --------------------------------------------------

    struct OrganPreset
    {
        const char* name;
        int bars[9];           // drawbar level 0..8  (16', 5⅓', 8', 4', 2⅔', 2', 1⅗', 1⅓', 1')
        bool percussion, vibrato, overdrive;
        float leslie;          // 0 = stop, 0.5 = slow, 1 = fast
        int vibratoType;       // 0..5 → V1,C1,V2,C2,V3,C3
    };

    static const OrganPreset kOrganPresets[] =
    {
        { "Jimmy Smith",   {8,8,8,0,0,0,0,0,0}, true,  false, false, 0.5f, 5 },
        { "Gospel",        {8,8,8,0,0,0,0,0,8}, true,  false, false, 1.0f, 5 },
        { "Jazz Combo",    {8,6,8,6,8,0,0,0,0}, false, true,  false, 0.5f, 5 },
        { "Full Organ",    {8,8,8,8,8,8,8,8,8}, false, false, false, 1.0f, 5 },
        { "Church",        {0,0,8,6,0,7,0,0,0}, false, false, false, 0.5f, 5 },
        { "Ballad",        {8,0,8,6,0,0,0,0,0}, false, true,  false, 0.5f, 3 },
        { "Lead",          {0,0,8,8,8,8,8,8,8}, false, false, false, 1.0f, 5 },
        { "Soft Pad",      {0,0,5,3,2,3,0,0,0}, false, true,  false, 0.5f, 3 },
        { "Classic Rock",  {8,8,6,8,8,6,0,8,8}, false, false, true,  1.0f, 5 },
        { "Cathedral",     {0,0,8,8,0,4,0,0,4}, false, false, false, 0.0f, 5 },
        { "Pearly Gates",  {8,8,8,0,0,0,0,0,8}, true,  false, true,  1.0f, 5 },
        { "Spooky",        {0,8,0,0,8,0,0,0,0}, false, true,  false, 0.5f, 1 },
    };

    static constexpr int kNumOrganPresets = (int) (sizeof (kOrganPresets) / sizeof (kOrganPresets[0]));

    int organPresetCount() { return kNumOrganPresets; }

    juce::String organPresetName (int i)
    {
        return kOrganPresets[juce::jlimit (0, kNumOrganPresets - 1, i)].name;
    }

    void applyOrganPreset (Part& part, int index)
    {
        const auto& p = kOrganPresets[juce::jlimit (0, kNumOrganPresets - 1, index)];
        for (int i = 0; i < 9; ++i)
            part.setParameter ("drawbar" + juce::String (i), p.bars[i] / 8.0f);
        part.setParameter ("leslie",      p.leslie);
        part.setParameter ("percussion",  p.percussion  ? 1.0f : 0.0f);
        part.setParameter ("vibrato",     p.vibrato     ? 1.0f : 0.0f);
        part.setParameter ("overdrive",   p.overdrive   ? 1.0f : 0.0f);
        part.setParameter ("vibratoType", (float) p.vibratoType / 5.0f);
        part.setParameter ("percHarmonic", 0.0f);   // 3rd
        part.setParameter ("percDecay",    1.0f);   // fast
        part.setParameter ("percVolume",   0.0f);   // normal
        // Store preset index so the UI can display it
        part.setParameter ("organPreset", ((float) index + 0.5f) / (float) kNumOrganPresets);
    }

    int organPresetIndex (const Part& part)
    {
        const float v = part.getParameter ("organPreset", -1.0f);
        if (v < 0.0f) return 0;
        return juce::jlimit (0, kNumOrganPresets - 1, (int) (v * (float) kNumOrganPresets));
    }

    // ---- configure ------------------------------------------------------

    void configure (Part& part, const PartDescriptor& d, float la, float lb)
    {
        std::unique_ptr<Instrument> inst;

        if      (d.kind == "organ")     inst = std::make_unique<OrganInstrument>();
        else if (d.kind == "farfisa")   inst = std::make_unique<FarfisaInstrument>();
        else if (d.kind == "synth")     inst = std::make_unique<ObxdInstrument>();
        else if (d.kind == "mellotron") inst = std::make_unique<MellotronInstrument> (d.layerA, d.layerB, la, lb);
        else                            inst = std::make_unique<SfzInstrument> (d.sfz);

        part.setInstrument (std::move (inst), d);

        if (d.kind == "organ")
        {
            applyOrganPreset (part, 0);    // Jimmy Smith as default
            part.setParameter ("level", 0.7f);
        }
        else if (d.kind == "farfisa")
        {
            const float tabs[6] = { 0, 1, 0, 0, 0, 1 };
            const char* names[6] = { "flute16", "flute8", "flute4", "strings", "trumpet", "oboe" };
            for (int i = 0; i < 6; ++i) part.setParameter (names[i], tabs[i]);
            part.setParameter ("vibrato",    1.0f);
            part.setParameter ("brilliance", 0.6f);
            part.setParameter ("level",      0.7f);
        }
        else if (d.kind == "synth")
        {
            part.setParameter ("preset", synthPresetValue (d.preset));
            part.setParameter ("level",  0.8f);
        }
        else if (d.kind == "mellotron")
        {
            part.setParameter ("layerA", la);
            part.setParameter ("layerB", lb);
            part.setParameter ("level",  0.8f);
        }
        else
        {
            part.setParameter ("level",    0.8f);
            part.setParameter ("tremRate", 0.4f);
        }
    }
}
