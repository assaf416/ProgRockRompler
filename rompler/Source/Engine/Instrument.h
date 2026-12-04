#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

/** Anything that turns MIDI into audio: a sampler, the organ, the analog synth.
    setParameter() is called from the MIDI thread, so implementations must store
    values atomically and read them in process(). */
class Instrument
{
public:
    virtual ~Instrument() = default;

    virtual void prepare (double sampleRate, int maxBlockSize) = 0;

    /** Add this instrument's output to buffer (it does not clear it). */
    virtual void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) = 0;

    /** id examples: "level", "leslie", "layerA", "cutoff". value01 is 0..1. */
    virtual void setParameter (const juce::String& id, float value01) = 0;

    virtual juce::String getName() const = 0;
};
