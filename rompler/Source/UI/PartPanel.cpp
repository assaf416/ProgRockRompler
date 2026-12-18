#include "PartPanel.h"
#include "Engine/InstrumentFactory.h"

PartPanel::PartPanel (Services& s, int i) : services (s), index (i)
{
    navPrev.upperCase = false;
    navNext.upperCase = false;
    navPrev.onClick = [this] { stepSound (-1); };
    navNext.onClick = [this] { stepSound (+1); };
    addAndMakeVisible (navPrev);
    addAndMakeVisible (navNext);

    volSlider.label   = "VOL";
    volSlider.colour  = Theme::green;
    volSlider.onChange = [this] (float v) { part().setParameter ("level", v); };
    addAndMakeVisible (volSlider);

    panSlider.label   = "PAN";
    panSlider.colour  = Theme::blue;
    panSlider.centred = true;
    panSlider.onChange = [this] (float v) { part().setParameter ("pan", v); };
    addAndMakeVisible (panSlider);

    for (int slot = 0; slot < 2; ++slot)
    {
        fxBtn[slot].upperCase = false;
        fxBtn[slot].onClick = [this, slot]
        {
            const int cur  = juce::roundToInt (part().getParameter ("fx" + juce::String (slot) + "Type", 0.0f));
            const int next = (cur + 1) % Part::kFxCount;
            part().setParameter ("fx" + juce::String (slot) + "Type", (float) next);
            refresh();
        };
        addAndMakeVisible (fxBtn[slot]);

        fxSlider[slot].colour = Theme::amber.withAlpha (0.75f);
        fxSlider[slot].onChange = [this, slot] (float v)
        {
            part().setParameter ("fx" + juce::String (slot) + "Depth", v);
        };
        addAndMakeVisible (fxSlider[slot]);
    }

    rebuild();
}

void PartPanel::rebuild()
{
    desc = part().getDescriptor();
    builtVersion = part().getVersion();
    learnShown = false;
    resized();
    repaint();
}

// ---- sound navigation -----------------------------------------------------------------------

void PartPanel::stepSound (int delta)
{
    if (desc.kind == "organ")
    {
        const int n   = InstrumentFactory::organPresetCount();
        const int cur = InstrumentFactory::organPresetIndex (part());
        InstrumentFactory::applyOrganPreset (part(), (cur + delta + n) % n);
    }
    else if (desc.kind == "synth")
    {
        const int n   = InstrumentFactory::synthPresetCount();
        const int cur = juce::jlimit (0, n - 1, (int) (part().getParameter ("preset", 0.0f) * (float) n));
        const int nxt = (cur + delta + n) % n;
        part().setParameter ("preset", InstrumentFactory::synthPresetValue (nxt));
        for (auto* id : { "cutoff", "resonance", "attack", "release", "detune" })
            part().forgetParameter (id);
    }
    else if (desc.kind == "mellotron")
    {
        auto d = part().getDescriptor();
        auto all = services.library.siblingsOf (d.layerA);
        if (all.isEmpty()) return;
        d.layerA = all[(all.indexOf (d.layerA) + delta + (int) all.size()) % (int) all.size()];
        InstrumentFactory::configure (part(), d,
                                      part().getParameter ("layerA", 0.85f),
                                      part().getParameter ("layerB", 0.4f));
    }
    else   // sampler
    {
        auto d = part().getDescriptor();
        auto all = services.library.siblingsOf (d.sfz);
        if (all.isEmpty()) return;
        d.sfz = all[(all.indexOf (d.sfz) + delta + (int) all.size()) % (int) all.size()];
        InstrumentFactory::configure (part(), d);
    }
}

// ---- refresh ---------------------------------------------------------------------------------

void PartPanel::refresh()
{
    if (builtVersion != part().getVersion()) rebuild();

    const bool learning = services.router.isLearning();
    if (learning != learnShown)
    {
        learnShown = learning;
        for (auto* c : getChildren()) c->setInterceptsMouseClicks (! learning, ! learning);
        repaint();
    }
    if (learning) repaint();

    // Sync sliders
    if (! volSlider.isDragging()) volSlider.setValue (part().getParameter ("level", 0.8f));
    if (! panSlider.isDragging()) panSlider.setValue (part().getParameter ("pan",   0.5f));

    // Sync FX slots
    for (int slot = 0; slot < 2; ++slot)
    {
        const int type = juce::roundToInt (part().getParameter ("fx" + juce::String (slot) + "Type", 0.0f));
        fxBtn[slot].setButtonText (juce::String (Part::fxTypeName (type)));
        fxBtn[slot].setToggleState (type != Part::kFxNone, juce::dontSendNotification);
        if (! fxSlider[slot].isDragging())
            fxSlider[slot].setValue (part().getParameter ("fx" + juce::String (slot) + "Depth", 0.0f));
    }

    // Nav text
    juce::String newNav;
    if (desc.kind == "organ")
        newNav = InstrumentFactory::organPresetName (InstrumentFactory::organPresetIndex (part()));
    else if (desc.kind == "mellotron")
        newNav = SoundLibrary::cleanName (desc.layerA);
    else if (desc.kind == "synth")
    {
        const int n = InstrumentFactory::synthPresetCount();
        newNav = InstrumentFactory::synthPresetName (juce::jlimit (0, n - 1, (int) (part().getParameter ("preset", 0.0f) * (float) n)));
    }
    else if (desc.kind == "farfisa")
        newNav = "Farfisa Compact";
    else
        newNav = SoundLibrary::cleanName (desc.sfz);

    if (newNav != navText) { navText = newNav; repaint(); }

    // Activity dot
    repaint (kbArea);
}

// ---- layout ----------------------------------------------------------------------------------

void PartPanel::resized()
{
    auto full = getLocalBounds().reduced (3, 2);

    // KB info on the left
    kbArea = full.removeFromLeft (120);

    // VOL + PAN on the far right
    auto sliderArea = full.removeFromRight (172);
    panSlider.setBounds (sliderArea.removeFromLeft (84));
    sliderArea.removeFromLeft (4);
    volSlider.setBounds (sliderArea);

    // FX slots to the left of the sliders
    // Each slot: type button (46px) + 2px + depth slider (60px) = 108px; gap 6px between slots
    auto fxArea = full.removeFromRight (228);   // 2×108 + 12px gaps
    fxBtn[0].setBounds (fxArea.removeFromLeft (46));
    fxArea.removeFromLeft (2);
    fxSlider[0].setBounds (fxArea.removeFromLeft (60));
    fxArea.removeFromLeft (12);
    fxBtn[1].setBounds (fxArea.removeFromLeft (46));
    fxArea.removeFromLeft (2);
    fxSlider[1].setBounds (fxArea.removeFromLeft (60));

    // Nav arrows + sound name in the remaining centre
    full.removeFromLeft (4);
    navPrev.setBounds (full.removeFromLeft (32));
    navNext.setBounds (full.removeFromRight (32));
    full.removeFromLeft (4);
    full.removeFromRight (4);
    navTextArea = full;
}

// ---- MIDI learn ------------------------------------------------------------------------------

void PartPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! services.router.isLearning()) return;
    if (volSlider.getBounds().contains (e.getPosition()))
        { services.router.setLearnTarget (index, "level"); return; }
    if (panSlider.getBounds().contains (e.getPosition()))
        { services.router.setLearnTarget (index, "pan"); return; }
    for (int slot = 0; slot < 2; ++slot)
        if (fxSlider[slot].getBounds().contains (e.getPosition()))
            { services.router.setLearnTarget (index, "fx" + juce::String (slot) + "Depth"); return; }
}

void PartPanel::paintOverChildren (juce::Graphics& g)
{
    if (! services.router.isLearning()) return;
    auto mark = [&] (juce::Rectangle<int> r, const juce::String& param)
    {
        const bool picked = services.router.isLearnTarget (index, param);
        if (picked) { g.setColour (Theme::amber.withAlpha (0.25f)); g.fillRoundedRectangle (r.toFloat(), 4.0f); }
        g.setColour (picked ? Theme::amber : Theme::amber.withAlpha (0.35f));
        g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 4.0f, picked ? 2.5f : 1.0f);
    };
    mark (volSlider.getBounds(), "level");
    mark (panSlider.getBounds(), "pan");
    for (int slot = 0; slot < 2; ++slot)
        mark (fxSlider[slot].getBounds(), "fx" + juce::String (slot) + "Depth");
}

// ---- Paint -----------------------------------------------------------------------------------

void PartPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());

    // Activity dot + KB/device name
    const bool active = services.router.millisecondsSinceActivity (index) < 150.0;
    g.setColour (active ? Theme::green : juce::Colour (0xff2a2e36));
    g.fillEllipse ((float) kbArea.getX() + 8.0f, (float) kbArea.getCentreY() - 5.0f, 10.0f, 10.0f);

    const juce::String kbName = services.router.getDeviceName (index);
    g.setColour (active ? Theme::fg : Theme::dim);
    g.setFont (Theme::mono (11.0f));
    g.drawFittedText ("KB" + juce::String (index + 1) + "  " + (kbName.isEmpty() ? "-" : kbName),
                      kbArea.withTrimmedLeft (22).reduced (2, 0), juce::Justification::centredLeft, 1);

    // Instrument type badge
    const auto typeStr = desc.kind == "mellotron" ? "MLTR"
                       : desc.kind == "organ"     ? "ORGAN"
                       : desc.kind == "farfisa"   ? "FARFSA"
                       : desc.kind == "synth"     ? "SYNTH"
                       : "PIANO";
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (9.5f));
    g.drawText (typeStr, kbArea.removeFromBottom (14).withTrimmedLeft (22), juce::Justification::centredLeft);

    // Sound/preset name between nav arrows
    g.setColour (Theme::fg);
    g.setFont (Theme::font (16.0f));
    g.drawFittedText (navText.toUpperCase(), navTextArea, juce::Justification::centred, 1, 0.75f);
}
