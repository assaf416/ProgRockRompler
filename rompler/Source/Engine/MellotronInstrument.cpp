#include "MellotronInstrument.h"

MellotronInstrument::MellotronInstrument (const juce::File& fileA, const juce::File& fileB, float la, float lb)
    : a (fileA), b (fileB), levelA (la), levelB (lb)
{
}

void MellotronInstrument::prepare (double sr, int maxBlock)
{
    a.prepare (sr, maxBlock);
    b.prepare (sr, maxBlock);
    dirty = true;
}

void MellotronInstrument::setParameter (const juce::String& id, float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if      (id == "layerA") levelA = v;
    else if (id == "layerB") levelB = v;
    else if (id == "level")  master = v;
    else return;
    dirty = true;          // applied at the start of the next audio block
}

void MellotronInstrument::updateLevels()
{
    // Square the fader so the lower half of its travel is gentle, as on a mixer.
    const float m = master.load();
    a.setParameter ("level", levelA.load() * levelA.load() * m);
    b.setParameter ("level", levelB.load() * levelB.load() * m);
}

void MellotronInstrument::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    if (dirty.exchange (false)) updateLevels();
    a.process (buffer, midi);
    b.process (buffer, midi);
}
