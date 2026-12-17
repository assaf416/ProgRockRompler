#pragma once
#include "Instrument.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <map>
#include <memory>
#include <mutex>

/** What a part is playing; enough to rebuild the instrument and to draw its controls. */
struct PartDescriptor
{
    juce::String kind;                 // "organ", "mellotron", "sampler", "synth"
    juce::File sfz;                    // sampler
    juce::File layerA, layerB;         // mellotron
    int preset = 0;                    // synth starting preset
};

/** One keyboard's voice: receives that keyboard's MIDI, owns the active instrument. */
class Part
{
public:
    Part();

    void prepare (double sampleRate, int maxBlockSize);

    /** Called from the MIDI thread. */
    void addMidi (const juce::MidiMessage& m);

    /** Called from the audio thread. Adds this part's sound to buffer. */
    void process (juce::AudioBuffer<float>& buffer);

    /** Called from the message thread (scene change, sound browser). Clears the remembered parameters. */
    void setInstrument (std::unique_ptr<Instrument> newInstrument, const PartDescriptor& descriptor);

    /** Forwards to the instrument and remembers the value so the UI can show it. Any thread. */
    void setParameter (const juce::String& id, float value01);
    float getParameter (const juce::String& id, float defaultValue) const;
    void forgetParameter (const juce::String& id);         // UI falls back to the instrument's own value
    std::map<juce::String, float> getAllParameters() const;   // for saving scenes

    /** Releases every sounding note. */
    void panic();

    PartDescriptor getDescriptor() const;
    juce::String getInstrumentName() const;
    int getVersion() const { return version.load(); }     // changes whenever the instrument is replaced

private:
    juce::MidiMessageCollector collector;
    std::unique_ptr<Instrument> instrument;
    PartDescriptor descriptor;
    mutable std::mutex lock;          // swap only; try_lock in audio thread
    mutable juce::CriticalSection paramLock;
    std::map<juce::String, float> params;
    std::atomic<int> version { 0 };
    std::atomic<float> pan { 0.5f };  // 0=hard left, 0.5=centre, 1=hard right
    double sampleRate = 48000.0;
    int blockSize = 512;
    juce::AudioBuffer<float> partBuf;  // instrument renders here; Part applies pan to main mix
};
