#pragma once
#include "Engine/AudioEngine.h"
#include <map>
#include <vector>

/** A scene = which sound each part plays, and how its controls are set. Recalled by MIDI program change. */
class SceneManager
{
public:
    struct PartSetup
    {
        juce::String instrument;                      // "organ", "synth", "mellotron", or empty for an SFZ sampler
        juce::String preset;                          // synth only: preset name, e.g. "Poly Pad"
        juce::String layerA, layerB;                  // mellotron only: two SFZ paths
        float levelA = 0.85f, levelB = 0.4f;          // mellotron only: starting fader levels
        juce::String sfz;                             // path relative to the samples root
        std::map<juce::String, float> params;         // every control value (drawbars, faders, effects...)
    };
    struct Scene     { juce::String name; int program = 0; PartSetup parts[AudioEngine::numParts]; };

    explicit SceneManager (AudioEngine& engine) : engine (engine) {}

    bool loadFromFile (const juce::File& scenesJson, const juce::File& samplesRoot);
    /** Where save() writes; set it to a user-writable place. */
    void setSaveFile (const juce::File& f) { saveFile = f; }
    bool save();

    void recallProgram (int program);
    void recallIndex (int index);

    /** Overwrites a scene with what the parts are playing right now, and saves. */
    void captureInto (int index);
    /** Copies a scene ("name copy", next free program number) right after it, selects it and saves. Returns its index. */
    int duplicate (int index);
    /** Renames a scene and saves. */
    void rename (int index, const juce::String& newName);
    /** Removes a scene (the last one cannot be removed) and saves. */
    void remove (int index);

    int getCurrentIndex() const { return current; }
    const std::vector<Scene>& getScenes() const { return scenes; }
    int getVersion() const { return version; }        // changes whenever the list changes

private:
    AudioEngine& engine;
    juce::File samplesRoot, saveFile;
    std::vector<Scene> scenes;
    int current = -1;
    int version = 0;
};
