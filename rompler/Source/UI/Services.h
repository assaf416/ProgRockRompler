#pragma once
#include "Engine/AudioEngine.h"
#include "Midi/MidiRouter.h"
#include "Scenes/SceneManager.h"
#include "Scenes/SoundLibrary.h"

/** What the screens need from the app. All references outlive the UI. */
struct Services
{
    AudioEngine& engine;
    MidiRouter& router;
    SceneManager& scenes;
    SoundLibrary& library;
    juce::AudioDeviceManager& devices;
};
