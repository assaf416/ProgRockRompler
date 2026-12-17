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
    partBuf.setSize (2, block);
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
    const int n = buffer.getNumSamples();
    collector.removeNextBlockOfMessages (midi, n);

    std::unique_lock<std::mutex> g (lock, std::try_to_lock);
    if (! g.owns_lock() || ! instrument) return;

    // Render instrument into an isolated buffer, then mix with pan applied.
    partBuf.setSize (2, n, false, false, true);
    partBuf.clear();
    instrument->process (partBuf, midi);

    const float p = pan.load();
    const float lGain = std::cos (p * juce::MathConstants<float>::halfPi) * juce::MathConstants<float>::sqrt2;
    const float rGain = std::sin (p * juce::MathConstants<float>::halfPi) * juce::MathConstants<float>::sqrt2;
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        const float gain = (c == 0) ? lGain : rGain;
        buffer.addFrom (c, 0, partBuf, juce::jmin (c, 1), 0, n, gain);
    }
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
    if (id == "pan") { pan = v; return; }   // handled in Part::process, not instrument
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
