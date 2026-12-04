#pragma once
#include "Instrument.h"
#include <atomic>
#include <memory>

/** Plays an .sfz file through sfizz (pianos, e-pianos, Mellotron layers, sampled synths).
    Without ROMPLER_WITH_SFIZZ it falls back to a sine so the app still runs. */
class SfzInstrument : public Instrument
{
public:
    explicit SfzInstrument (const juce::File& sfzFile);
    ~SfzInstrument() override;

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override;
    void setParameter (const juce::String& id, float value01) override;
    juce::String getName() const override { return file.getFileNameWithoutExtension(); }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    juce::File file;
    std::atomic<float> level { 0.8f };

    // Electric-piano effects: drive (tanh preamp) then tremolo. All 0..1; 0 = bypassed.
    std::atomic<float> drive { 0.0f }, tremDepth { 0.0f }, tremRate { 0.4f };
    std::atomic<float> octave { 0.5f };       // 0..1 -> -2..+2 octaves (0.5 = none)
    int noteShift[128] = {};                  // semitones applied at note-on, so note-off matches (audio thread)
    double sampleRate = 44100.0;
    double tremPhase = 0.0;                   // audio thread only
    float  driveSmoothed = 0.0f, depthSmoothed = 0.0f;
};
