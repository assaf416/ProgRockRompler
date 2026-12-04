#pragma once
#include "PartPanel.h"
#include "NameEntry.h"

class PerformScreen : public juce::Component
{
public:
    explicit PerformScreen (Services&);
    void refresh();
    void resized() override;
private:
    juce::OwnedArray<PartPanel> panels;
};

class SoundsScreen : public juce::Component
{
public:
    explicit SoundsScreen (Services&);
    void refresh() {}
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void showCategory (int index);
    void loadSelected();

    Services& services;
    juce::OwnedArray<TouchButton> categoryButtons;
    ItemList list;
    juce::OwnedArray<TouchButton> targetButtons;
    TouchButton loadButton { "Load to KB1" };
    std::vector<const SoundEntry*> shown;
    int category = 0, target = 0;
    juce::Rectangle<int> infoArea, targetArea;
};

class MidiScreen : public juce::Component
{
public:
    explicit MidiScreen (Services&);
    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void rebuildList();

    Services& services;
    ItemList list;
    TouchButton deleteButton { "Delete mapping" };
    int shownVersion = -1;
    juce::Rectangle<int> zonesArea, devicesArea;
};

class ScenesScreen : public juce::Component
{
public:
    explicit ScenesScreen (Services&);
    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    void rebuildList();

    Services& services;
    ItemList list;
    TouchButton saveButton { "Save current" }, duplicateButton { "Duplicate" },
                renameButton { "Rename" }, deleteButton { "Delete" };
    NameEntry nameEntry;
    juce::String status;
    int shownVersion = -1;
    juce::int64 deleteArmedAt = 0;            // second tap within 3 s confirms the delete
    juce::Rectangle<int> infoArea;
};

/** Scene name with previous/next, keyboard activity lights and audio stats. */
class TopBar : public juce::Component
{
public:
    explicit TopBar (Services&);
    void refresh();
    void resized() override;
    void paint (juce::Graphics&) override;
private:
    Services& services;
    TouchButton prev { "<" }, next { ">" };
    juce::Rectangle<int> nameArea, chipsArea, statArea;
    bool lit[3] = { false, false, false };
    juce::String cpuText, learnText;
};
