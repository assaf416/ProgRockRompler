#pragma once
#include "Instrument.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <map>
#include <memory>
#include <mutex>
#include <vector>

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
    // --- Per-strip effect types ---
    static constexpr int kFxNone    = 0;
    static constexpr int kFxTremolo = 1;
    static constexpr int kFxChorus  = 2;
    static constexpr int kFxPhaser  = 3;
    static constexpr int kFxDelay   = 4;
    static constexpr int kFxReverb  = 5;
    static constexpr int kFxCount   = 6;
    static const char* fxTypeName (int t);  // "---","TREM","CHO","PHA","DLY","VERB"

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
    mutable std::mutex lock;
    mutable juce::CriticalSection paramLock;
    std::map<juce::String, float> params;
    std::atomic<int> version { 0 };
    std::atomic<float> pan { 0.5f };
    double sampleRate = 48000.0;
    int blockSize = 512;
    juce::AudioBuffer<float> partBuf;

    // FX slots -----------------------------------------------------------------
    struct FxCtrl {
        std::atomic<int>   type  { 0 };
        std::atomic<float> depth { 0.0f };
    } fxCtrl[2];

    struct AP {
        float a = 0, x1 = 0, y1 = 0;
        float process (float x) noexcept {
            const float y = a * (x - y1) + x1; x1 = x; y1 = y; return y;
        }
        void reset() noexcept { x1 = 0; y1 = 0; }
    };

    struct FxState {
        double phase = 0.0;
        float  depthSmoothed = 0.0f;
        int    writePos = 0;
        std::vector<float> bufL, bufR;
        std::array<AP, 4>  apL, apR;
        juce::Reverb       reverb;
        int    lastType = -1;
    } fxState[2];

    void applyFx (int slot, juce::AudioBuffer<float>& buf, int n);
};
