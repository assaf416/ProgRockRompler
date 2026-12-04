#include "Part.h"
#include "SineInstrument.h"

Part::Part()
{
    instrument = std::make_unique<SineInstrument>();
    descriptor.kind = "sampler";
}

void Part::prepare (double sr, int block)
{
    sampleRate = sr; blockSize = block;
    collector.reset (sr);
    std::lock_guard<std::mutex> g (lock);
    if (instrument) instrument->prepare (sr, block);
}

void Part::addMidi (const juce::MidiMessage& m)
{
    auto copy = m;
    copy.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    collector.addMessageToQueue (copy);
}

void Part::process (juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    collector.removeNextBlockOfMessages (midi, buffer.getNumSamples());

    std::unique_lock<std::mutex> g (lock, std::try_to_lock);
    if (g.owns_lock() && instrument)
        instrument->process (buffer, midi);
}

void Part::setInstrument (std::unique_ptr<Instrument> inst, const PartDescriptor& d)
{
    if (inst) inst->prepare (sampleRate, blockSize);
    {
        std::lock_guard<std::mutex> g (lock);
        instrument = std::move (inst);
        descriptor = d;
    }
    {
        const juce::ScopedLock sl (paramLock);
        params.clear();
    }
    ++version;
}

void Part::setParameter (const juce::String& id, float v)
{
    {
        const juce::ScopedLock sl (paramLock);
        params[id] = v;
    }
    // Instrument::setParameter is atomic-only, so no lock is needed here.
    if (instrument) instrument->setParameter (id, v);
}

float Part::getParameter (const juce::String& id, float def) const
{
    const juce::ScopedLock sl (paramLock);
    auto it = params.find (id);
    return it != params.end() ? it->second : def;
}

void Part::forgetParameter (const juce::String& id)
{
    const juce::ScopedLock sl (paramLock);
    params.erase (id);
}

std::map<juce::String, float> Part::getAllParameters() const
{
    const juce::ScopedLock sl (paramLock);
    return params;
}

void Part::panic()
{
    for (int ch = 1; ch <= 16; ++ch)
    {
        addMidi (juce::MidiMessage::allNotesOff (ch));
        addMidi (juce::MidiMessage::allSoundOff (ch));
    }
}

PartDescriptor Part::getDescriptor() const
{
    std::lock_guard<std::mutex> g (lock);
    return descriptor;
}

juce::String Part::getInstrumentName() const
{
    std::lock_guard<std::mutex> g (lock);
    return instrument ? instrument->getName() : juce::String();
}
