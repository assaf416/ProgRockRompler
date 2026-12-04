#pragma once
#include "MappingTable.h"
#include "Engine/AudioEngine.h"
#include <juce_audio_devices/juce_audio_devices.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

/** Opens every MIDI input (up to three are routed), sends notes to the matching
    part, and runs controller messages through the mapping table. */
class MidiRouter : private juce::MidiInputCallback
{
public:
    explicit MidiRouter (AudioEngine& engine);
    ~MidiRouter() override;

    void openAllDevices();
    MappingTable& getMappings() { return mappings; }

    int getNumDevices() const { return (int) inputs.size(); }
    juce::String getDeviceName (int index) const;
    /** Milliseconds since this keyboard last sent anything (large if never). */
    double millisecondsSinceActivity (int index) const;

    // ---- MIDI learn (message thread) ----
    // Arm it, tap a control (setLearnTarget), then move a knob: the next CC from any keyboard is bound to it.
    void setLearnMode (bool on);
    bool isLearning() const { return learning.load(); }
    void setLearnTarget (int part, const juce::String& parameter);
    bool isLearnTarget (int part, const juce::String& parameter) const;
    /** One line for the top bar; empty when learn mode is off. */
    juce::String getLearnStatus() const;

    /** Message-thread callbacks for the UI and scene manager. */
    std::function<void (const juce::String& text)> onActivity;
    std::function<void (int programNumber)> onProgramChange;

private:
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

    AudioEngine& engine;
    MappingTable mappings;
    std::vector<std::unique_ptr<juce::MidiInput>> inputs;
    std::vector<juce::String> deviceIds;
    std::vector<juce::String> deviceNames;
    std::array<std::atomic<double>, 3> lastActivityMs {};

    std::atomic<bool> learning { false };
    mutable juce::CriticalSection learnLock;
    int learnPart = -1;                  // -1 = no control picked yet
    juce::String learnParam, learnMessage;
};
