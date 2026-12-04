#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <vector>
#include <optional>

/** Maps incoming MIDI (device, CC) to a "partN.parameter" target.
    Loaded from data/mappings.json; MIDI learn edits it at runtime and saves it again.
    Thread-safe: apply() runs on the MIDI thread, everything else on the message thread. */
class MappingTable
{
public:
    enum class Curve { linear, log, stepped, toggle };

    struct Mapping
    {
        int device = -1;               // -1 = any keyboard, else 0..2
        int cc = 0;
        int part = 0;                  // 0-based
        juce::String parameter;
        Curve curve = Curve::linear;
        float minValue = 0.0f, maxValue = 1.0f;
        int steps = 3;                 // stepped: number of zones
        int hysteresis = 3;            // stepped: CC units of dead band at a boundary
        int lastStep = -1;             // runtime state
    };

    struct Result { int part; juce::String parameter; float value; };

    bool loadFromFile (const juce::File& file);

    /** Where save() writes (set it to a user-writable place). */
    void setSaveFile (const juce::File& f) { const juce::ScopedLock sl (lock); saveFile = f; }
    bool save();

    /** Returns a parameter change if a mapping matches, else nothing. */
    std::optional<Result> apply (int device, int cc, int value);

    /** MIDI learn: bind (device, cc) to the target, replacing any mapping of the same target or the same CC. */
    void learn (int device, int cc, int part, const juce::String& parameter);
    void removeAt (int index);

    std::vector<Mapping> snapshot() const;
    /** Increases whenever the list changes, so the UI knows to refresh. */
    int getVersion() const { return version.load(); }

    static juce::String curveName (Curve c);

private:
    mutable juce::CriticalSection lock;
    std::vector<Mapping> mappings;
    juce::File saveFile;
    std::atomic<int> version { 0 };
};
