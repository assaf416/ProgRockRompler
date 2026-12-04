#pragma once
#include "Instrument.h"
#include <memory>

/** Analog polysynth: the Obxd engine (Oberheim OB-X emulation, 8 voices).

    Parameters (value01):
      "preset"      selects a built-in sound: 0..1 spread over the preset list
      "cutoff", "resonance", "envAmount"   filter
      "attack", "decay", "sustain", "release"   amp envelope
      "filterAttack", "filterDecay", "filterSustain", "filterRelease"
      "detune"      voice detune
      "fourPole"    0 = 12 dB multimode, 1 = 24 dB
      "level"       output level
    Pitch bend, mod wheel (CC1) and sustain (CC64) arrive as MIDI. */
class ObxdInstrument : public Instrument
{
public:
    static const juce::StringArray& presetNames();

    /** The value a preset gives to a named parameter ("cutoff", "resonance", "detune"...), for the UI. */
    static float presetParameter (int presetIndex, const juce::String& id, float fallback);

    ObxdInstrument();
    ~ObxdInstrument() override;

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override;
    void setParameter (const juce::String& id, float value01) override;
    juce::String getName() const override { return "Analog Poly (Obxd)"; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
