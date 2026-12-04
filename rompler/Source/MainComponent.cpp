#include "MainComponent.h"

static juce::File dataDir()
{
    return juce::File::getSpecialLocation (juce::File::currentExecutableFile)
               .getParentDirectory().getChildFile ("data");
}

MainComponent::MainComponent()
{
    setSize (800, 480);
    setAudioChannels (0, 2);                          // stereo out, no input

    // MIDI learn saves to the user's app-data folder, so it survives rebuilds; that copy wins when present.
    auto userMappings = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                            .getChildFile ("ProgRompler").getChildFile ("mappings.json");
    router.getMappings().loadFromFile (userMappings.existsAsFile() ? userMappings : dataDir().getChildFile ("mappings.json"));
    router.getMappings().setSaveFile (userMappings);

    // The SFZ files made from the SF2 banks live in <repo>/sf2_sfz. Use ROMPLER_SAMPLES, or find it
    // in a parent folder of the executable (the development layout).
    auto samples = juce::File (juce::SystemStats::getEnvironmentVariable ("ROMPLER_SAMPLES", ""));
    if (! samples.isDirectory())
    {
        auto exeDir = juce::File::getSpecialLocation (juce::File::currentExecutableFile).getParentDirectory();
        for (auto d = exeDir; d != d.getParentDirectory(); d = d.getParentDirectory())
            if (d.getChildFile ("sf2_sfz").isDirectory()) { samples = d.getChildFile ("sf2_sfz"); break; }
    }
    library.scan (samples);
    auto userScenes = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                          .getChildFile ("ProgRompler").getChildFile ("scenes.json");
    scenes.loadFromFile (userScenes.existsAsFile() ? userScenes : dataDir().getChildFile ("scenes.json"), samples);
    scenes.setSaveFile (userScenes);
    scenes.recallIndex (0);

    router.onProgramChange = [this] (int pc) { scenes.recallProgram (pc); };
    router.openAllDevices();

    topBar       = std::make_unique<TopBar> (services);
    perform      = std::make_unique<PerformScreen> (services);
    sounds       = std::make_unique<SoundsScreen> (services);
    midiScreen   = std::make_unique<MidiScreen> (services);
    scenesScreen = std::make_unique<ScenesScreen> (services);
    screens[0] = perform.get(); screens[1] = sounds.get(); screens[2] = midiScreen.get(); screens[3] = scenesScreen.get();

    addAndMakeVisible (*topBar);
    for (auto* s : screens) addChildComponent (s);

    const char* names[4] = { "Perform", "Sounds", "MIDI", "Scenes" };
    for (int i = 0; i < 4; ++i)
    {
        auto* b = navButtons.add (new TouchButton (names[i]));
        b->onClick = [this, i] { showScreen (i); };
        addAndMakeVisible (b);
    }
    panicButton.onColour = Theme::red;
    panicButton.onClick = [this] { engine.panic(); };
    addAndMakeVisible (panicButton);

    learnButton.onClick = [this]
    {
        const bool on = ! router.isLearning();
        router.setLearnMode (on);
        learnButton.setToggleState (on, juce::dontSendNotification);
        if (on) showScreen (0);                       // learn works by tapping controls on Perform
    };
    addAndMakeVisible (learnButton);

    showScreen (0);
    resized();
    startTimerHz (30);
}

MainComponent::~MainComponent()
{
    stopTimer();
    shutdownAudio();
}

void MainComponent::showScreen (int index)
{
    currentScreen = index;
    for (int i = 0; i < 4; ++i)
    {
        screens[i]->setVisible (i == index);
        navButtons[i]->setToggleState (i == index, juce::dontSendNotification);
    }
}

void MainComponent::timerCallback()
{
    topBar->refresh();
    switch (currentScreen)
    {
        case 0: perform->refresh(); break;
        case 1: sounds->refresh(); break;
        case 2: midiScreen->refresh(); break;
        case 3: scenesScreen->refresh(); break;
        default: break;
    }
}

void MainComponent::prepareToPlay (int block, double sr) { engine.prepare (sr, block); }

void MainComponent::getNextAudioBlock (const juce::AudioSourceChannelInfo& info)
{
    juce::AudioBuffer<float> view (info.buffer->getArrayOfWritePointers(),
                                   info.buffer->getNumChannels(),
                                   info.startSample, info.numSamples);
    engine.process (view);
}

void MainComponent::paint (juce::Graphics& g)
{
    g.fillAll (Theme::bg);
    auto nav = getLocalBounds().removeFromBottom (50);
    g.setColour (Theme::panel);
    g.fillRect (nav);
    g.setColour (Theme::line);
    g.fillRect (nav.removeFromTop (1));
}

void MainComponent::resized()
{
    if (topBar == nullptr) return;                    // called by setSize() before the UI is built
    auto r = getLocalBounds();
    topBar->setBounds (r.removeFromTop (38));

    auto nav = r.removeFromBottom (50);
    auto navInner = nav.reduced (8, 6);
    const int panicW = 84;
    auto panicArea = navInner.removeFromRight (panicW);
    navInner.removeFromRight (6);
    learnButton.setBounds (navInner.removeFromRight (panicW));
    navInner.removeFromRight (6);
    const int n = navButtons.size();
    const int bw = (navInner.getWidth() - 6 * (n - 1)) / n;
    for (int i = 0; i < n; ++i)
        navButtons[i]->setBounds (navInner.getX() + i * (bw + 6), navInner.getY(), bw, navInner.getHeight());
    panicButton.setBounds (panicArea);

    for (auto* s : screens) s->setBounds (r);
}
