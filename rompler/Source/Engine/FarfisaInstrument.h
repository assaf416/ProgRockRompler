#pragma once
#include "Instrument.h"
#include <array>
#include <atomic>
#include <vector>

/** A synthesised transistor combo organ in the style of the Farfisa Compact: every key is a divider-style
    oscillator that is routed through the voicing tabs, plus a vibrato and a brilliance (tone) control.
    This is original DSP (no samples, no third-party code).

    Parameters (value01):
      "flute16" "flute8" "flute4" "strings" "trumpet" "oboe"   voicing tabs, 0 = off, 1 = on
      "vibrato"      0 = off, 1 = on
      "brilliance"   0 = dark .. 1 = bright
      "level"        output level
    Notes ignore velocity, like a real organ; the sustain pedal (CC64) holds notes. */
class FarfisaInstrument : public Instrument
{
public:
    FarfisaInstrument();

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override;
    void setParameter (const juce::String& id, float value01) override;
    juce::String getName() const override { return "Farfisa Compact"; }

    static constexpr int numTabs = 6;

private:
    struct Voice
    {
        int note = -1;
        bool gate = false, held = false;       // held = key is up but the sustain pedal is down
        float env = 0.0f;
        double phase = 0.0, phaseSub = 0.0, phaseDetune = 0.0;
        double baseDt = 0.0;                   // phase increment per sample at the key's pitch
        bool active() const { return note >= 0; }
    };

    /** Two-pole state variable filter (trapezoidal), used for the trumpet and oboe formants. */
    struct Svf
    {
        float ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
        void set (double sr, double hz, double q);
        float bandpass (float x);
    };

    void noteOn (int note);
    void noteOff (int note);
    void allOff();
    void render (float* out, int start, int end);

    std::array<Voice, 24> voices;
    std::array<std::atomic<float>, numTabs> tabs;
    std::atomic<float> vibrato { 1.0f }, brilliance { 0.6f }, level { 0.7f };

    std::vector<float> scratch;
    double sampleRate = 48000.0;
    bool sustain = false;
    double lfoPhase = 0.0;
    float vibDepth = 0.0f;                     // smoothed 0..1
    float stringsLp = 0.0f, brightLp = 0.0f, brightCoef = 0.5f;
    Svf trumpetFilter, oboeFilter;
};
