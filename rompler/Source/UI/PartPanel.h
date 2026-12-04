#pragma once
#include "Widgets.h"
#include "Services.h"

/** The controls for one keyboard's part on the Perform screen. The layout follows whatever the part
    is playing (organ, mellotron, sampler, synth) and rebuilds when the instrument changes. */
class PartPanel : public juce::Component
{
public:
    PartPanel (Services& services, int partIndex);

    void refresh();                  // called ~30 times a second: follows MIDI-driven changes
    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;       // MIDI learn: picks the control under the finger

private:
    bool learnShown = false;
    juce::Rectangle<int> leslieBounds() const;
    void rebuild();
    Part& part() { return services.engine.getPart (index); }

    void setupOrgan();
    void setupFarfisa();
    void setupMellotron();
    void setupSampler();
    void setupSynth();

    void changeMellotronLayer (bool layerA);
    void stepSampler (int delta);
    void stepOctave (int delta);
    void stepSynthPreset (int delta);

    TouchButton* addButton (const juce::String& text);
    VFader* addFader (const juce::String& label, const juce::String& param, juce::Colour c = Theme::amber);

    Services& services;
    const int index;
    int builtVersion = -1;
    PartDescriptor desc;

    juce::OwnedArray<TouchButton> buttons;
    juce::OwnedArray<VFader> faders;
    juce::StringArray faderParams;                // parameter id for each fader, same order

    // named handles into the arrays above, per kind
    std::vector<TouchButton*> leslie;
    TouchButton *changeA = nullptr, *changeB = nullptr, *prev = nullptr, *next = nullptr,
                *octDown = nullptr, *octUp = nullptr;
    int drawbarCount = 0;

    // Hammond percussion / vibrato switches: (button, parameter) so MIDI learn can find them
    std::vector<std::pair<TouchButton*, juce::String>> toggles;
    TouchButton *percBtn = nullptr, *harmBtn = nullptr, *decayBtn = nullptr, *volBtn = nullptr,
                *vibBtn = nullptr, *vibTypeBtn = nullptr, *odBtn = nullptr;
    juce::Rectangle<int> sectionC;
    void toggleParam (const juce::String& id);
    void stepVibratoType();
    void refreshOrganButtons();

    // geometry computed in resized() for painting
    juce::Rectangle<int> headerArea, sectionA, sectionB, blendBar, nameArea, nameAreaB, octaveLabel;
    int octaveShown();                // -2..+2, from the "octave" parameter
    juce::String titleText, sectionAText, sectionBText, sectionCText;
};
