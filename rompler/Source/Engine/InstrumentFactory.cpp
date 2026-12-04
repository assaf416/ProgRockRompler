#include "InstrumentFactory.h"
#include "OrganInstrument.h"
#include "ObxdInstrument.h"
#include "MellotronInstrument.h"
#include "SfzInstrument.h"
#include "FarfisaInstrument.h"

namespace InstrumentFactory
{
    int synthPresetCount() { return ObxdInstrument::presetNames().size(); }
    float synthPresetValue (int i) { return ((float) i + 0.5f) / (float) synthPresetCount(); }
    juce::String synthPresetName (int i) { return ObxdInstrument::presetNames()[juce::jlimit (0, synthPresetCount() - 1, i)]; }

    void configure (Part& part, const PartDescriptor& d, float la, float lb)
    {
        std::unique_ptr<Instrument> inst;

        if (d.kind == "organ")          inst = std::make_unique<OrganInstrument>();
        else if (d.kind == "farfisa")   inst = std::make_unique<FarfisaInstrument>();
        else if (d.kind == "synth")     inst = std::make_unique<ObxdInstrument>();
        else if (d.kind == "mellotron") inst = std::make_unique<MellotronInstrument> (d.layerA, d.layerB, la, lb);
        else                            inst = std::make_unique<SfzInstrument> (d.sfz);

        part.setInstrument (std::move (inst), d);

        if (d.kind == "organ")
        {
            part.setParameter ("leslie", 0.5f);                        // slow
            const float bars[9] = { 1.0f, 1.0f, 0.75f, 0, 0, 0, 0, 0, 0 };   // 88 8000 000
            for (int i = 0; i < 9; ++i) part.setParameter ("drawbar" + juce::String (i), bars[i]);
            part.setParameter ("percussion", 0.0f);
            part.setParameter ("percHarmonic", 0.0f);                  // 3rd
            part.setParameter ("percDecay", 1.0f);                     // fast
            part.setParameter ("percVolume", 0.0f);                    // normal
            part.setParameter ("vibrato", 0.0f);
            part.setParameter ("overdrive", 0.0f);
            part.setParameter ("vibratoType", 1.0f);                   // C3
        }
        else if (d.kind == "farfisa")
        {
            const float tabs[6] = { 0, 1, 0, 0, 0, 1 };                // flute 8' + oboe
            const char* names[6] = { "flute16", "flute8", "flute4", "strings", "trumpet", "oboe" };
            for (int i = 0; i < 6; ++i) part.setParameter (names[i], tabs[i]);
            part.setParameter ("vibrato", 1.0f);
            part.setParameter ("brilliance", 0.6f);
            part.setParameter ("level", 0.7f);
        }
        else if (d.kind == "synth")
        {
            part.setParameter ("preset", synthPresetValue (d.preset));
        }
        else if (d.kind == "mellotron")
        {
            part.setParameter ("layerA", la);
            part.setParameter ("layerB", lb);
        }
        else
        {
            part.setParameter ("level", 0.8f);
        }
    }
}
