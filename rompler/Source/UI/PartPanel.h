#pragma once
#include "Widgets.h"
#include "Services.h"

/** One horizontal row on the Perform screen – one per keyboard/part.
    Layout: [KB dot + name | 100px] [< nav prev] [preset/sound name] [nav next >] [type] [KB-CH]
            ─── separator ───────────────────────────────────────────────────────────────────────
            [instrument-specific controls ............. ] [VOL fader | 54px]
*/
class PartPanel : public juce::Component
{
public:
    PartPanel (Services& services, int partIndex);

    void refresh();                  // ~30 Hz: follows MIDI-driven changes
    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;  // MIDI learn tap

private:
    bool learnShown = false;
    void rebuild();
    Part& part() { return services.engine.getPart (index); }

    void setupOrgan();
    void setupFarfisa();
    void setupMellotron();
    void setupSampler();
    void setupSynth();

    void changeMellotronLayer (bool layerA, int delta = 1);
    void stepSampler (int delta);
    void stepOctave (int delta);
    void stepSynthPreset (int delta);
    void stepOrganPreset (int delta);

    TouchButton* addButton (const juce::String& text);
    VFader* addFader (const juce::String& label, const juce::String& param, juce::Colour c = Theme::amber);

    Services& services;
    const int index;
    int builtVersion = -1;
    PartDescriptor desc;

    juce::OwnedArray<TouchButton> buttons;
    juce::OwnedArray<VFader> faders;
    juce::StringArray faderParams;    // parallel to faders

    // Named handles — per kind
    std::vector<TouchButton*> leslie;        // organ: Stop/Slow/Fast
    std::vector<TouchButton*> pianoLeslie;   // piano/sampler: Stop/Slow/Fast
    TouchButton *changeA = nullptr, *changeB = nullptr;  // mellotron layer cycling
    TouchButton *navPrev = nullptr, *navNext = nullptr;  // header preset/sound navigation
    TouchButton *octDown = nullptr, *octUp = nullptr;    // sampler octave shift
    int drawbarCount = 0;

    // Hammond organ switches
    std::vector<std::pair<TouchButton*, juce::String>> toggles;
    TouchButton *percBtn = nullptr, *harmBtn = nullptr, *decayBtn = nullptr, *volBtn = nullptr,
                *vibBtn = nullptr, *vibTypeBtn = nullptr, *odBtn = nullptr;
    void toggleParam (const juce::String& id);
    void stepVibratoType();
    void refreshOrganButtons();

    // Geometry – set in resized(), read in paint()
    juce::Rectangle<int> kbArea;          // KB dot + name (left of header)
    juce::Rectangle<int> navTextArea;     // preset/sound name text (centre of header)
    juce::Rectangle<int> typeArea;        // instrument-kind label (right of nav)
    juce::Rectangle<int> chArea;          // "KB1-CH1" (far right of header)
    juce::Rectangle<int> controlsArea;    // everything below the header separator
    juce::Rectangle<int> organLeslieLabel;// "mod wheel  CC1" caption below organ leslie buttons
    juce::Rectangle<int> blendBar;        // mellotron A/B mix bar
    juce::Rectangle<int> nameArea;        // mellotron layer A name text
    juce::Rectangle<int> nameAreaB;       // mellotron layer B name text
    juce::Rectangle<int> octaveLabel;     // sampler octave display text

    int octaveShown();
    juce::String navText;        // current header label (organ preset, sound name, …)
};
