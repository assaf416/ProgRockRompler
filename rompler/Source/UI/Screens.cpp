#include "Screens.h"
#include "Engine/InstrumentFactory.h"

// ============================== Perform ======================================================

PerformScreen::PerformScreen (Services& s)
{
    for (int i = 0; i < AudioEngine::numParts; ++i)
    {
        auto* p = panels.add (new PartPanel (s, i));
        addAndMakeVisible (p);
    }
}

void PerformScreen::refresh() { for (auto* p : panels) p->refresh(); }

void PerformScreen::resized()
{
    auto r = getLocalBounds().reduced (8);
    const int gap = 8;
    // the first part is wider: it holds the nine drawbars
    const int unit = (r.getWidth() - gap * 2) * 100 / 325;
    panels[0]->setBounds (r.removeFromLeft (unit * 125 / 100));
    r.removeFromLeft (gap);
    panels[1]->setBounds (r.removeFromLeft (unit));
    r.removeFromLeft (gap);
    panels[2]->setBounds (r);
}

// ============================== Sounds =======================================================

SoundsScreen::SoundsScreen (Services& s) : services (s)
{
    auto& cats = s.library.categories();
    for (int i = 0; i < cats.size(); ++i)
    {
        auto* b = categoryButtons.add (new TouchButton (cats[i]));
        b->upperCase = false;
        b->onClick = [this, i] { showCategory (i); };
        addAndMakeVisible (b);
    }
    for (int i = 0; i < AudioEngine::numParts; ++i)
    {
        auto* b = targetButtons.add (new TouchButton ("KB" + juce::String (i + 1)));
        b->onClick = [this, i]
        {
            target = i;
            for (int k = 0; k < targetButtons.size(); ++k) targetButtons[k]->setToggleState (k == i, juce::dontSendNotification);
            loadButton.setButtonText ("Load to KB" + juce::String (i + 1));
        };
        addAndMakeVisible (b);
    }
    targetButtons[0]->setToggleState (true, juce::dontSendNotification);

    list.onSelect = [this] (int) { repaint(); };
    addAndMakeVisible (list);
    loadButton.onColour = Theme::amber;
    loadButton.setToggleState (true, juce::dontSendNotification);
    loadButton.onClick = [this] { loadSelected(); };
    addAndMakeVisible (loadButton);
    showCategory (3);       // Organs first: the Hammond is the headline sound
}

void SoundsScreen::showCategory (int index)
{
    category = juce::jlimit (0, categoryButtons.size() - 1, index);
    for (int i = 0; i < categoryButtons.size(); ++i)
        categoryButtons[i]->setToggleState (i == category, juce::dontSendNotification);

    shown = services.library.entriesIn (services.library.categories()[category]);
    std::vector<ItemList::Item> items;
    for (auto* e : shown) items.push_back ({ e->name, e->detail });
    list.setItems (std::move (items));
    list.setSelected (shown.empty() ? -1 : 0);
    repaint();
}

void SoundsScreen::loadSelected()
{
    const int i = list.getSelected();
    if (i < 0 || i >= (int) shown.size()) return;
    auto& part = services.engine.getPart (target);
    auto d = shown[(size_t) i]->descriptor;

    if (d.kind == "mellotron")
    {
        // the chosen tape becomes layer A; keep the current layer B if this part already is a Mellotron
        auto current = part.getDescriptor();
        auto all = services.library.siblingsOf (d.layerA);
        if (current.kind == "mellotron" && current.layerB.existsAsFile()) d.layerB = current.layerB;
        else if (! all.isEmpty()) d.layerB = all[(all.indexOf (d.layerA) + 1) % all.size()];
        InstrumentFactory::configure (part, d,
                                      current.kind == "mellotron" ? part.getParameter ("layerA", 0.85f) : 0.85f,
                                      current.kind == "mellotron" ? part.getParameter ("layerB", 0.4f) : 0.4f);
    }
    else InstrumentFactory::configure (part, d);
    repaint();
}

void SoundsScreen::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto cats = r.removeFromLeft (170);
    const int n = juce::jmax (1, categoryButtons.size());
    const int bh = juce::jmin (52, (cats.getHeight() - 6 * (n - 1)) / n);
    for (int i = 0; i < categoryButtons.size(); ++i)
        categoryButtons[i]->setBounds (cats.getX(), cats.getY() + i * (bh + 6), cats.getWidth(), bh);

    r.removeFromLeft (8);
    auto right = r.removeFromRight (230);
    r.removeFromRight (8);
    list.setBounds (r);

    targetArea = right.removeFromTop (76);
    auto row = targetArea.reduced (8, 0).withTrimmedTop (28).withTrimmedBottom (8);
    const int bw = (row.getWidth() - 12) / 3;
    for (int i = 0; i < targetButtons.size(); ++i)
        targetButtons[i]->setBounds (row.getX() + i * (bw + 6), row.getY(), bw, row.getHeight());
    right.removeFromTop (8);
    loadButton.setBounds (right.removeFromBottom (52));
    right.removeFromBottom (8);
    infoArea = right;
}

void SoundsScreen::paint (juce::Graphics& g)
{
    drawPanel (g, targetArea);
    drawSectionLabel (g, targetArea.reduced (10, 0).removeFromTop (26), "Assign to");
    drawPanel (g, infoArea);
    drawSectionLabel (g, infoArea.reduced (10, 0).removeFromTop (26), "Selected");
    const int i = list.getSelected();
    if (i >= 0 && i < (int) shown.size())
    {
        g.setColour (Theme::fg);
        g.setFont (Theme::font (24.0f));
        g.drawFittedText (shown[(size_t) i]->name, infoArea.reduced (10, 0).withTrimmedTop (28), juce::Justification::topLeft, 3);
        g.setColour (Theme::dim);
        g.setFont (Theme::mono (11.0f));
        g.drawText (shown[(size_t) i]->detail, infoArea.reduced (10, 8).removeFromBottom (18), juce::Justification::centredLeft);
    }
}

// ============================== MIDI =========================================================

MidiScreen::MidiScreen (Services& s) : services (s)
{
    rebuildList();
    addAndMakeVisible (list);
    deleteButton.onClick = [this]
    {
        const int i = list.getSelected();
        if (i >= 0) services.router.getMappings().removeAt (i);
    };
    addAndMakeVisible (deleteButton);
}

void MidiScreen::rebuildList()
{
    auto& table = services.router.getMappings();
    shownVersion = table.getVersion();
    std::vector<ItemList::Item> items;
    for (auto& m : table.snapshot())
    {
        juce::String src = (m.device < 0 ? juce::String ("any") : "KB" + juce::String (m.device + 1)) + " - CC" + juce::String (m.cc);
        items.push_back ({ src + "  >  part" + juce::String (m.part + 1) + "." + m.parameter, MappingTable::curveName (m.curve) });
    }
    list.setItems (std::move (items));
}

void MidiScreen::refresh()
{
    if (shownVersion != services.router.getMappings().getVersion()) rebuildList();
    repaint (zonesArea);
}

void MidiScreen::resized()
{
    auto r = getLocalBounds().reduced (8);
    auto right = r.removeFromRight (290);
    r.removeFromRight (8);
    list.setBounds (r.withTrimmedTop (22));
    zonesArea = right.removeFromTop (110);
    right.removeFromTop (8);
    deleteButton.setBounds (right.removeFromBottom (44));
    right.removeFromBottom (8);
    devicesArea = right;
}

void MidiScreen::paint (juce::Graphics& g)
{
    drawSectionLabel (g, getLocalBounds().reduced (10, 8).removeFromTop (14).withWidth (400), "CC map  (use Learn to add)");

    // Leslie zones, following the Hammond on KB1 (also shows what the mod wheel did)
    drawPanel (g, zonesArea);
    drawSectionLabel (g, zonesArea.reduced (10, 6).removeFromTop (16), "Leslie  KB1 mod wheel");
    auto& p0 = services.engine.getPart (0);
    const bool organ = p0.getDescriptor().kind == "organ";
    const float v = p0.getParameter ("leslie", 0.5f);
    const int sel = organ ? (v < 0.25f ? 0 : (v < 0.75f ? 1 : 2)) : -1;
    auto z = zonesArea.reduced (10, 0).withTrimmedTop (34).withHeight (34);
    const int zw = z.getWidth() / 3;
    const char* names[3] = { "STOP", "SLOW", "FAST" };
    for (int i = 0; i < 3; ++i)
    {
        auto box = juce::Rectangle<int> (z.getX() + i * zw, z.getY(), zw, z.getHeight());
        g.setColour (i == sel ? Theme::amber : Theme::panel2);
        g.fillRect (box);
        g.setColour (Theme::line);
        g.drawRect (box);
        g.setColour (i == sel ? Theme::onAmber : Theme::dim);
        g.setFont (Theme::mono (12.0f));
        g.drawText (names[i], box, juce::Justification::centred);
    }
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (10.5f));
    g.drawText ("CC1 0-42 stop - 43-84 slow - 85-127 fast", zonesArea.reduced (10, 6).removeFromBottom (16), juce::Justification::centredLeft);

    drawPanel (g, devicesArea);
    drawSectionLabel (g, devicesArea.reduced (10, 6).removeFromTop (16), "MIDI inputs");
    g.setColour (Theme::fg);
    g.setFont (Theme::mono (12.0f));
    auto lines = devicesArea.reduced (10, 0).withTrimmedTop (28);
    const int n = services.router.getNumDevices();
    if (n == 0)
    {
        g.setColour (Theme::dim);
        g.drawFittedText ("No MIDI keyboard found. Plug one in and restart.", lines.removeFromTop (40), juce::Justification::topLeft, 3);
    }
    for (int i = 0; i < n; ++i)
    {
        g.setColour (services.router.millisecondsSinceActivity (i) < 200.0 ? Theme::green : Theme::fg);
        g.drawText ("KB" + juce::String (i + 1) + "  " + services.router.getDeviceName (i), lines.removeFromTop (22), juce::Justification::centredLeft);
    }
}

// ============================== Scenes =======================================================

ScenesScreen::ScenesScreen (Services& s) : services (s)
{
    rebuildList();
    list.onSelect = [this] (int i) { services.scenes.recallIndex (i); status = {}; repaint (infoArea); };
    addAndMakeVisible (list);

    saveButton.onClick = [this]
    {
        auto& sm = services.scenes;
        const int i = sm.getCurrentIndex();
        if (i < 0) return;
        sm.captureInto (i);
        status = "Saved to \"" + sm.getScenes()[(size_t) i].name + "\".";
        repaint (infoArea);
    };
    duplicateButton.onClick = [this]
    {
        auto& sm = services.scenes;
        const int i = sm.duplicate (sm.getCurrentIndex());
        if (i >= 0) status = "Duplicated as \"" + sm.getScenes()[(size_t) i].name + "\" (PC "
                             + juce::String (sm.getScenes()[(size_t) i].program).paddedLeft ('0', 2)
                             + "). Change the sound, then Save current.";
        repaint (infoArea);
    };
    deleteButton.onClick = [this]
    {
        const auto now = juce::Time::getMillisecondCounter();
        if (deleteArmedAt != 0 && now - (juce::uint32) deleteArmedAt < 3000)
        {
            deleteArmedAt = 0;
            deleteButton.setButtonText ("Delete");
            services.scenes.remove (services.scenes.getCurrentIndex());
            status = "Scene deleted.";
        }
        else
        {
            deleteArmedAt = (juce::int64) now;
            deleteButton.setButtonText ("Tap again to delete");
        }
        repaint (infoArea);
    };
    renameButton.onClick = [this]
    {
        const int i = services.scenes.getCurrentIndex();
        if (i < 0) return;
        nameEntry.open ("Rename scene", services.scenes.getScenes()[(size_t) i].name);
    };
    nameEntry.onDone = [this] (const juce::String& name)
    {
        services.scenes.rename (services.scenes.getCurrentIndex(), name);
        status = "Renamed to \"" + name + "\".";
        repaint (infoArea);
    };
    for (auto* b : { &saveButton, &duplicateButton, &renameButton, &deleteButton }) { b->upperCase = false; addAndMakeVisible (b); }
    saveButton.onColour = Theme::green;
    addChildComponent (nameEntry);              // on top of everything while it is open
}

void ScenesScreen::rebuildList()
{
    shownVersion = services.scenes.getVersion();
    std::vector<ItemList::Item> items;
    for (auto& sc : services.scenes.getScenes())
        items.push_back ({ sc.name, "PC " + juce::String (sc.program).paddedLeft ('0', 2) });
    list.setItems (std::move (items));
}

void ScenesScreen::refresh()
{
    if (shownVersion != services.scenes.getVersion()) rebuildList();
    list.setSelected (services.scenes.getCurrentIndex());
    if (deleteArmedAt != 0 && juce::Time::getMillisecondCounter() - (juce::uint32) deleteArmedAt >= 3000)
    {
        deleteArmedAt = 0;
        deleteButton.setButtonText ("Delete");
    }
}

void ScenesScreen::resized()
{
    auto r = getLocalBounds().reduced (8);
    infoArea = r.removeFromRight (250);
    r.removeFromRight (8);
    list.setBounds (r);

    auto b = infoArea.reduced (10, 10);
    for (auto* btn : { &deleteButton, &renameButton, &duplicateButton, &saveButton })
    {
        btn->setBounds (b.removeFromBottom (40));
        b.removeFromBottom (6);
    }
    nameEntry.setBounds (getLocalBounds());
}

void ScenesScreen::paint (juce::Graphics& g)
{
    drawPanel (g, infoArea);
    drawSectionLabel (g, infoArea.reduced (10, 6).removeFromTop (16), "Scenes");
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (11.5f));
    g.drawFittedText ("Tap a scene to load it. A program change on any keyboard recalls the scene with that PC number.\n\n"
                      "Save current stores the sounds and every control.",
                      infoArea.reduced (10, 0).withTrimmedTop (28).withHeight (84), juce::Justification::topLeft, 7);
    if (status.isNotEmpty())
    {
        g.setColour (Theme::amber);
        g.drawFittedText (status, infoArea.reduced (10, 0).withTrimmedTop (118).withHeight (60), juce::Justification::topLeft, 4);
    }
}

// ============================== Top bar ======================================================

TopBar::TopBar (Services& s) : services (s)
{
    prev.onClick = [this] { auto n = (int) services.scenes.getScenes().size(); if (n) services.scenes.recallIndex ((services.scenes.getCurrentIndex() + n - 1) % n); };
    next.onClick = [this] { auto n = (int) services.scenes.getScenes().size(); if (n) services.scenes.recallIndex ((services.scenes.getCurrentIndex() + 1) % n); };
    addAndMakeVisible (prev);
    addAndMakeVisible (next);
}

void TopBar::refresh()
{
    bool changed = false;
    for (int i = 0; i < 3; ++i)
    {
        const bool on = services.router.millisecondsSinceActivity (i) < 150.0;
        if (on != lit[i]) { lit[i] = on; changed = true; }
    }
    juce::String cpu = juce::String (juce::roundToInt (services.devices.getCpuUsage() * 100.0)) + "%";
    if (auto* dev = services.devices.getCurrentAudioDevice())
        cpu += "  -  " + juce::String (dev->getCurrentBufferSizeSamples() * 1000.0 / dev->getCurrentSampleRate(), 1) + " ms";
    if (cpu != cpuText) { cpuText = cpu; changed = true; }
    auto learn = services.router.getLearnStatus();
    if (learn != learnText)
    {
        learnText = learn; changed = true;
        prev.setVisible (learn.isEmpty());        // the learn banner takes their place
        next.setVisible (learn.isEmpty());
    }
    if (changed) repaint();
}

void TopBar::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    prev.setBounds (r.removeFromLeft (38));
    r.removeFromLeft (4);
    nameArea = r.removeFromLeft (270);
    next.setBounds (r.removeFromLeft (38));
    statArea = r.removeFromRight (130);
    chipsArea = r;
}

void TopBar::paint (juce::Graphics& g)
{
    g.fillAll (Theme::panel);
    g.setColour (Theme::line);
    g.fillRect (0, getHeight() - 1, getWidth(), 1);

    const int idx = services.scenes.getCurrentIndex();
    const auto& scenes = services.scenes.getScenes();
    g.setColour (Theme::fg);
    g.setFont (Theme::font (21.0f));
    g.drawText (idx >= 0 && idx < (int) scenes.size() ? scenes[(size_t) idx].name : "No scene",
                nameArea.withTrimmedBottom (10), juce::Justification::centred);
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (9.5f));
    if (idx >= 0 && idx < (int) scenes.size())
        g.drawText ("SCENE " + juce::String (idx + 1).paddedLeft ('0', 2) + " / " + juce::String ((int) scenes.size())
                        + "  PC " + juce::String (scenes[(size_t) idx].program).paddedLeft ('0', 2),
                    nameArea.withTrimmedTop (22), juce::Justification::centred);

    auto chips = chipsArea;
    for (int i = 0; i < 3; ++i)
    {
        auto c = chips.removeFromLeft (juce::jmax (80, chips.getWidth() / (3 - i))).reduced (2, 4);
        g.setColour (Theme::line);
        g.drawRoundedRectangle (c.toFloat(), 4.0f, 1.0f);
        g.setColour (lit[i] ? Theme::green : juce::Colour (0xff2a2e36));
        g.fillEllipse ((float) c.getX() + 7.0f, (float) c.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (Theme::dim);
        g.setFont (Theme::mono (10.5f));
        auto name = services.router.getDeviceName (i);
        g.drawFittedText ("KB" + juce::String (i + 1) + " " + (name.isEmpty() ? juce::String ("-") : name),
                          c.withTrimmedLeft (20).reduced (2, 0), juce::Justification::centredLeft, 1);
    }

    g.setColour (Theme::dim);
    g.setFont (Theme::mono (10.5f));
    g.drawText ("CPU " + cpuText, statArea, juce::Justification::centredRight);

    if (learnText.isNotEmpty())       // MIDI learn banner replaces the scene name and keyboard chips
    {
        auto banner = juce::Rectangle<int> (nameArea.getX(), 4, chipsArea.getRight() - nameArea.getX(), getHeight() - 9);
        g.setColour (Theme::amber);
        g.fillRoundedRectangle (banner.toFloat(), 5.0f);
        g.setColour (Theme::onAmber);
        g.setFont (Theme::font (15.0f));
        g.drawFittedText (learnText, banner.reduced (10, 0), juce::Justification::centred, 1, 0.75f);
    }
}
