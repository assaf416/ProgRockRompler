#pragma once
#include "Instrument.h"
#include "SfzInstrument.h"
#include <atomic>
#include <memory>

/** Two Mellotron sounds played together, each with its own level.
    Both layers receive every MIDI message, so they sound as one instrument.

    Parameters (value01):
      "layerA", "layerB"   level of each layer (the keyboard faders)
      "level"              overall level
    The SFZ files hold non-looping tape samples, so a held note runs out like real tape. */
class MellotronInstrument : public Instrument
{
public:
    MellotronInstrument (const juce::File& layerA, const juce::File& layerB,
                         float levelA = 0.85f, float levelB = 0.4f);

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override;
    void setParameter (const juce::String& id, float value01) override;
    juce::String getName() const override { return a.getName() + " + " + b.getName(); }

private:
    void updateLevels();

    SfzInstrument a, b;
    std::atomic<float> levelA, levelB, master { 1.0f };
    std::atomic<bool> dirty { true };
};
