#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/AudioEngine.h"
#include "Midi/MidiRouter.h"
#include "Scenes/SceneManager.h"
#include "Scenes/SoundLibrary.h"
#include "UI/Screens.h"

/** The Pi touch UI (see pi-ui.html): top bar, four screens and a bottom navigation bar. */
class MainComponent : public juce::AudioAppComponent, private juce::Timer
{
public:
    MainComponent();
    ~MainComponent() override;

    void prepareToPlay (int samplesPerBlock, double sampleRate) override;
    void getNextAudioBlock (const juce::AudioSourceChannelInfo&) override;
    void releaseResources() override {}

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void showScreen (int index);

    AudioEngine engine;
    MidiRouter router { engine };
    SceneManager scenes { engine };
    SoundLibrary library;
    Services services { engine, router, scenes, library, deviceManager };

    // Built in the constructor body, after the scenes, mappings and sound library are loaded.
    std::unique_ptr<TopBar> topBar;
    std::unique_ptr<PerformScreen> perform;
    std::unique_ptr<SoundsScreen> sounds;
    std::unique_ptr<MidiScreen> midiScreen;
    std::unique_ptr<ScenesScreen> scenesScreen;
    juce::Component* screens[4] = {};

    juce::OwnedArray<TouchButton> navButtons;
    TouchButton panicButton { "Panic" }, learnButton { "Learn" };
    int currentScreen = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
