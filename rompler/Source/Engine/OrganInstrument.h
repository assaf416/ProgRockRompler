#pragma once
#include "Instrument.h"
#include <array>
#include <atomic>
#include <memory>

/** Hammond tonewheel organ with Leslie, using the setBfree core.
    Without ROMPLER_WITH_SETBFREE it plays a sine so the app still runs.

    Parameters (value01):
      "leslie"      0 = stop, 0.5 = slow, 1 = fast (any value is snapped to the nearest)
      "drawbar0".."drawbar8"   16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'  (0..1 -> 0..8)
      "percussion"   0 = off, 1 = on  (percussion also mutes the 1' drawbar, like a real B3)
      "percHarmonic" 0 = 3rd harmonic, 1 = 2nd harmonic
      "percDecay"    0 = slow, 1 = fast
      "percVolume"   0 = normal, 1 = soft
      "vibrato"      0 = off, 1 = on (vibrato/chorus on the manual)
      "vibratoType"  0..1 -> V1, C1, V2, C2, V3, C3 (six steps)
      "overdrive"    0 = clean, 1 = tube preamp overdrive
      "level"       output level
    All MIDI channels are rewritten to channel 1 (the upper manual). */
class OrganInstrument : public Instrument
{
public:
    OrganInstrument();
    ~OrganInstrument() override;

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override;
    void setParameter (const juce::String& id, float value01) override;
    juce::String getName() const override { return "Hammond B3 + Leslie"; }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;

    // Pending control values (0..127, -1 = none). Written from the MIDI thread,
    // applied at the start of the next audio block.
    static constexpr int numControls = 17;           // 9 drawbars, leslie, 4 percussion, vibrato type + on/off, overdrive
    std::array<std::atomic<int>, numControls> pending;
    std::atomic<float> level { 0.7f };
};
