#include "PartPanel.h"
#include "Engine/InstrumentFactory.h"
#include "Engine/ObxdInstrument.h"

PartPanel::PartPanel (Services& s, int i) : services (s), index (i) {}

TouchButton* PartPanel::addButton (const juce::String& text)
{
    auto* b = buttons.add (new TouchButton (text));
    addAndMakeVisible (b);
    return b;
}

VFader* PartPanel::addFader (const juce::String& label, const juce::String& param, juce::Colour c)
{
    auto* f = faders.add (new VFader());
    f->label = label;
    f->colour = c;
    faderParams.add (param);
    f->onChange = [this, param] (float v) { part().setParameter (param, v); };
    addAndMakeVisible (f);
    return f;
}

void PartPanel::rebuild()
{
    removeAllChildren();
    buttons.clear();
    faders.clear();
    faderParams.clear();
    leslie.clear();
    pianoLeslie.clear();
    toggles.clear();
    percBtn = harmBtn = decayBtn = volBtn = vibBtn = vibTypeBtn = odBtn = nullptr;
    changeA = changeB = octDown = octUp = nullptr;
    navPrev = navNext = nullptr;
    drawbarCount = 0;

    desc = part().getDescriptor();
    builtVersion = part().getVersion();
    learnShown = false;

    // Prev/next navigation buttons appear in every header
    navPrev = addButton ("<");
    navPrev->upperCase = false;
    navNext = addButton (">");
    navNext->upperCase = false;

    if      (desc.kind == "organ")     setupOrgan();
    else if (desc.kind == "farfisa")   setupFarfisa();
    else if (desc.kind == "mellotron") setupMellotron();
    else if (desc.kind == "synth")     setupSynth();
    else                               setupSampler();

    resized();
    repaint();
}

// ---- per-kind setup --------------------------------------------------------------------------

void PartPanel::setupOrgan()
{
    navPrev->onClick = [this] { stepOrganPreset (-1); };
    navNext->onClick = [this] { stepOrganPreset (+1); };

    static const char* bars[9] = { "16", "5⅓", "8", "4", "2⅔", "2", "1⅗", "1⅓", "1" };
    drawbarCount = 9;
    for (int i = 0; i < 9; ++i)
    {
        addFader (bars[i], "drawbar" + juce::String (i),
                  i < 2 ? juce::Colour (0xffb24a3d)
                        : (i < 6 ? juce::Colour (0xffe9e5d6)
                                 : juce::Colour (0xff6c7380)));
    }

    const char* ls[3] = { "Stop", "Slow", "Fast" };
    const float lv[3] = { 0.0f, 0.5f, 1.0f };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = addButton (ls[i]);
        b->upperCase = false;
        leslie.push_back (b);
        b->onClick = [this, v = lv[i]] { part().setParameter ("leslie", v); };
    }

    auto sw = [this] (TouchButton*& handle, const juce::String& param)
    {
        handle = addButton (param);
        handle->upperCase = false;
        handle->onClick = [this, param] { toggleParam (param); };
        toggles.push_back ({ handle, param });
    };
    sw (percBtn,    "percussion");
    sw (harmBtn,    "percHarmonic");
    sw (decayBtn,   "percDecay");
    sw (volBtn,     "percVolume");
    sw (vibBtn,     "vibrato");
    vibTypeBtn = addButton ("C3");
    vibTypeBtn->upperCase = false;
    vibTypeBtn->onClick = [this] { stepVibratoType(); };
    toggles.push_back ({ vibTypeBtn, "vibratoType" });
    sw (odBtn, "overdrive");

    addFader ("VOL", "level", Theme::green);    // always added last → placed rightmost
    refreshOrganButtons();
}

void PartPanel::setupFarfisa()
{
    navPrev->setVisible (false);
    navNext->setVisible (false);

    struct Tab { const char* label; const char* param; };
    static const Tab tabs[7] = {
        { "Bass 16'", "flute16" }, { "Flute 8'", "flute8" }, { "Flute 4'", "flute4" },
        { "Strings",  "strings"  }, { "Trumpet", "trumpet" }, { "Oboe", "oboe" },
        { "Vibrato",  "vibrato"  }
    };
    for (auto& t : tabs)
    {
        auto* b = addButton (t.label);
        b->upperCase = false;
        const juce::String param (t.param);
        b->onClick = [this, param] { part().setParameter (param, part().getParameter (param, 0.0f) < 0.5f ? 1.0f : 0.0f); refresh(); };
        toggles.push_back ({ b, param });
    }
    addFader ("BRILL", "brilliance", Theme::blue);
    addFader ("VOL", "level", Theme::green);
}

void PartPanel::setupMellotron()
{
    navPrev->onClick = [this] { changeMellotronLayer (true, -1); };
    navNext->onClick = [this] { changeMellotronLayer (true, +1); };

    addFader ("A", "layerA", Theme::blue);
    changeA = addButton ("Change A");
    changeA->upperCase = false;
    changeA->onClick = [this] { changeMellotronLayer (true, +1); };
    changeB = addButton ("Change B");
    changeB->upperCase = false;
    changeB->onClick = [this] { changeMellotronLayer (false, +1); };
    addFader ("B", "layerB", Theme::amber);
    addFader ("VOL", "level", Theme::green);
}

void PartPanel::setupSampler()
{
    navPrev->onClick = [this] { stepSampler (-1); };
    navNext->onClick = [this] { stepSampler (+1); };

    // Leslie rotary buttons
    const char* ls[3] = { "Stop", "Slow", "Fast" };
    const float lv[3] = { 0.0f, 0.5f, 1.0f };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = addButton (ls[i]);
        b->upperCase = false;
        pianoLeslie.push_back (b);
        b->onClick = [this, v = lv[i]] { part().setParameter ("leslie", v); };
    }

    addFader ("DRIVE", "drive", Theme::red);
    addFader ("TREM",  "tremDepth", Theme::amber);
    addFader ("T.RT",  "tremRate",  Theme::amber);
    addFader ("PHAS",  "phaserDepth", Theme::blue);
    addFader ("P.RT",  "phaserRate",  Theme::blue);
    addFader ("VOL",   "level", Theme::green);

    octDown = addButton ("-");
    octUp   = addButton ("+");
    octDown->upperCase = false;
    octUp->upperCase   = false;
    octDown->onClick = [this] { stepOctave (-1); };
    octUp->onClick   = [this] { stepOctave (+1); };
}

void PartPanel::setupSynth()
{
    navPrev->onClick = [this] { stepSynthPreset (-1); };
    navNext->onClick = [this] { stepSynthPreset (+1); };

    addFader ("CUTOFF",  "cutoff",    Theme::blue);
    addFader ("RESO",    "resonance", Theme::blue);
    addFader ("ATTACK",  "attack");
    addFader ("RELEASE", "release");
    addFader ("DETUNE",  "detune",    Theme::green);
    addFader ("VOL",     "level",     Theme::green);
}

// ---- actions ---------------------------------------------------------------------------------

void PartPanel::toggleParam (const juce::String& id)
{
    part().setParameter (id, part().getParameter (id, 0.0f) < 0.5f ? 1.0f : 0.0f);
    refreshOrganButtons();
}

void PartPanel::stepVibratoType()
{
    const int idx = juce::roundToInt (part().getParameter ("vibratoType", 1.0f) * 5.0f);
    part().setParameter ("vibratoType", (float) ((idx + 1) % 6) / 5.0f);
    refreshOrganButtons();
}

void PartPanel::refreshOrganButtons()
{
    if (percBtn == nullptr) return;
    auto on  = [this] (const char* id, float def) { return part().getParameter (id, def) >= 0.5f; };
    auto set = [] (TouchButton* b, const juce::String& text, bool lit)
    {
        b->setButtonText (text);
        b->setToggleState (lit, juce::dontSendNotification);
    };
    set (percBtn,  "Perc",     on ("percussion",   0.0f));
    set (harmBtn,  on ("percHarmonic", 0.0f) ? "2nd" : "3rd", on ("percHarmonic", 0.0f));
    set (decayBtn, on ("percDecay",    1.0f) ? "Fast" : "Slow", ! on ("percDecay", 1.0f));
    set (volBtn,   on ("percVolume",   0.0f) ? "Soft" : "Norm",  on ("percVolume", 0.0f));
    set (vibBtn,   "Vibrato",  on ("vibrato",      0.0f));
    set (odBtn,    "Drive",    on ("overdrive",    0.0f));
    static const char* types[6] = { "V1", "C1", "V2", "C2", "V3", "C3" };
    const int idx = juce::jlimit (0, 5, juce::roundToInt (part().getParameter ("vibratoType", 1.0f) * 5.0f));
    set (vibTypeBtn, types[idx], false);
}

void PartPanel::stepOrganPreset (int delta)
{
    const int n   = InstrumentFactory::organPresetCount();
    const int cur = InstrumentFactory::organPresetIndex (part());
    InstrumentFactory::applyOrganPreset (part(), (cur + delta + n) % n);
    refreshOrganButtons();
}

void PartPanel::changeMellotronLayer (bool layerA, int delta)
{
    auto d = part().getDescriptor();
    auto& file = layerA ? d.layerA : d.layerB;
    auto all = services.library.siblingsOf (file);
    if (all.isEmpty()) return;
    const int i = all.indexOf (file);
    file = all[(i + delta + (int) all.size()) % (int) all.size()];
    InstrumentFactory::configure (part(), d,
                                  part().getParameter ("layerA", 0.85f),
                                  part().getParameter ("layerB", 0.4f));
}

void PartPanel::stepSampler (int delta)
{
    auto d = part().getDescriptor();
    auto all = services.library.siblingsOf (d.sfz);
    if (all.isEmpty()) return;
    const int i = all.indexOf (d.sfz);
    d.sfz = all[(i + delta + (int) all.size()) % (int) all.size()];
    InstrumentFactory::configure (part(), d);
}

void PartPanel::stepSynthPreset (int delta)
{
    const int n   = InstrumentFactory::synthPresetCount();
    const int cur = juce::jlimit (0, n - 1, (int) (part().getParameter ("preset", 0.0f) * (float) n));
    const int nxt = (cur + delta + n) % n;
    part().setParameter ("preset", InstrumentFactory::synthPresetValue (nxt));
    for (auto* id : { "cutoff", "resonance", "attack", "release", "detune" })
        part().forgetParameter (id);
}

int PartPanel::octaveShown()
{
    return juce::roundToInt (part().getParameter ("octave", 0.5f) * 4.0f) - 2;
}

void PartPanel::stepOctave (int delta)
{
    const int o = juce::jlimit (-2, 2, octaveShown() + delta);
    part().setParameter ("octave", (float) (o + 2) / 4.0f);
    repaint (octaveLabel);
}

// ---- state → controls ------------------------------------------------------------------------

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

    if (desc.kind == "farfisa")
        for (auto& t : toggles)
            t.first->setToggleState (part().getParameter (t.second, 0.0f) >= 0.5f, juce::dontSendNotification);

    if (desc.kind == "organ" && ! leslie.empty())
    {
        const float v = part().getParameter ("leslie", 0.5f);
        const int sel = v < 0.25f ? 0 : (v < 0.75f ? 1 : 2);
        for (int i = 0; i < 3; ++i)
            leslie[(size_t) i]->setToggleState (i == sel, juce::dontSendNotification);
        refreshOrganButtons();
    }

    if (! pianoLeslie.empty())
    {
        const float v = part().getParameter ("leslie", 0.0f);
        const int sel = v < 0.25f ? 0 : (v < 0.75f ? 1 : 2);
        for (int i = 0; i < 3; ++i)
            pianoLeslie[(size_t) i]->setToggleState (i == sel, juce::dontSendNotification);
    }

    // Update nav text (preset or sound name shown in the header)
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
    if (newNav != navText) { navText = newNav; repaint (navTextArea); }

    // Sync fader positions from part parameters
    const int preset = juce::jlimit (0, InstrumentFactory::synthPresetCount() - 1,
                                     (int) (part().getParameter ("preset", 0.0f) * (float) InstrumentFactory::synthPresetCount()));
    for (int i = 0; i < faders.size(); ++i)
    {
        auto* f = faders[i];
        if (f->isDragging()) continue;
        const auto& id = faderParams[i];
        float fallback = 0.0f;
        if (desc.kind == "synth") fallback = ObxdInstrument::presetParameter (preset, id, 0.0f);
        else if (id == "level")    fallback = 0.8f;
        else if (id == "tremRate") fallback = 0.4f;
        f->setValue (part().getParameter (id, fallback));
    }

    if (desc.kind == "mellotron") repaint (blendBar);
    if (octDown) repaint (octaveLabel);

    // Keep activity dot current
    repaint (kbArea);
}

// ---- layout ----------------------------------------------------------------------------------

void PartPanel::resized()
{
    auto full = getLocalBounds().reduced (4, 2);

    // ---- Header strip -------------------------------------------------------
    auto hdr = full.removeFromTop (34);
    full.removeFromTop (3);
    controlsArea = full;

    kbArea = hdr.removeFromLeft (108);
    if (navPrev) navPrev->setBounds (hdr.removeFromLeft (28).withSizeKeepingCentre (28, 28));
    chArea   = hdr.removeFromRight (62);
    typeArea = hdr.removeFromRight (84);
    hdr.removeFromRight (4);
    if (navNext) navNext->setBounds (hdr.removeFromRight (28).withSizeKeepingCentre (28, 28));
    navTextArea = hdr;

    // ---- Controls per kind --------------------------------------------------
    auto ctrl = controlsArea;

    if (desc.kind == "organ")
    {
        // Far right: VOL fader (always last in faders array)
        if (! faders.isEmpty()) faders.getLast()->setBounds (ctrl.removeFromRight (54));
        ctrl.removeFromRight (5);

        // Right side: 7 organ switches in a 2-row grid
        auto toggleArea = ctrl.removeFromRight (232);
        ctrl.removeFromRight (5);
        {
            const int bh = (toggleArea.getHeight() - 4) / 2;
            auto row1 = toggleArea.removeFromTop (bh);
            toggleArea.removeFromTop (4);
            auto row2 = toggleArea;
            TouchButton* pb[4] = { percBtn, harmBtn, decayBtn, volBtn };
            const int pw = (row1.getWidth() - 3 * 4) / 4;
            for (int i = 0; i < 4; ++i)
                if (pb[i]) pb[i]->setBounds (row1.getX() + i * (pw + 4), row1.getY(), pw, row1.getHeight());
            TouchButton* vb[3] = { vibBtn, vibTypeBtn, odBtn };
            const int vw = (row2.getWidth() - 2 * 4) / 3;
            for (int i = 0; i < 3; ++i)
                if (vb[i]) vb[i]->setBounds (row2.getX() + i * (vw + 4), row2.getY(), vw, row2.getHeight());
        }

        // Centre-right: 3 Leslie buttons (leave 14px at bottom for "mod wheel" label)
        auto leslieArea = ctrl.removeFromRight (162);
        ctrl.removeFromRight (5);
        organLeslieLabel = leslieArea.removeFromBottom (14);
        {
            const int bw = (leslieArea.getWidth() - 2 * 5) / 3;
            for (int i = 0; i < (int) leslie.size(); ++i)
                leslie[(size_t) i]->setBounds (leslieArea.getX() + i * (bw + 5), leslieArea.getY(), bw, leslieArea.getHeight());
        }

        // Remaining: 9 drawbars
        {
            const int n   = juce::jmax (1, drawbarCount);
            const int gap = 4;
            const int w   = (ctrl.getWidth() - gap * (n - 1)) / n;
            for (int i = 0; i < drawbarCount && i < faders.size() - 1; ++i)
                faders[i]->setBounds (ctrl.getX() + i * (w + gap), ctrl.getY(), w, ctrl.getHeight());
        }
    }
    else if (desc.kind == "farfisa")
    {
        // Right: VOL + BRILL faders
        if (faders.size() >= 2)
        {
            faders.getLast()->setBounds (ctrl.removeFromRight (54));
            ctrl.removeFromRight (4);
            faders[faders.size() - 2]->setBounds (ctrl.removeFromRight (54));
            ctrl.removeFromRight (8);
        }
        // 7 toggle buttons in 2 rows
        const int n = (int) toggles.size();
        if (n > 0)
        {
            const int rows = 2, cols = (n + 1) / 2;
            const int bw = (ctrl.getWidth() - (cols - 1) * 4) / cols;
            const int bh = (ctrl.getHeight() - 4) / rows;
            for (int i = 0; i < n; ++i)
            {
                const int row = i / cols, col = i % cols;
                toggles[(size_t) i].first->setBounds (ctrl.getX() + col * (bw + 4),
                                                      ctrl.getY() + row * (bh + 4), bw, bh);
            }
        }
    }
    else if (desc.kind == "mellotron")
    {
        // faders: [0]=layerA  [1]=layerB  [2]=VOL
        // Right: VOL fader
        if (faders.size() >= 3) faders[2]->setBounds (ctrl.removeFromRight (54));
        ctrl.removeFromRight (6);

        const int layerW = (ctrl.getWidth() - 100) / 2;
        auto layerAreaA = ctrl.removeFromLeft (layerW);
        blendBar        = ctrl.removeFromLeft (100).reduced (0, ctrl.getHeight() / 4);
        auto layerAreaB = ctrl;

        // Layer A: fader on left, name + change button on the rest
        if (faders.size() >= 1) faders[0]->setBounds (layerAreaA.removeFromLeft (54));
        layerAreaA.removeFromLeft (6);
        if (changeA) changeA->setBounds (layerAreaA.removeFromBottom (34).reduced (0, 2));
        nameArea = layerAreaA;

        // Layer B: fader on right, name + change button on the rest
        if (faders.size() >= 2) faders[1]->setBounds (layerAreaB.removeFromRight (54));
        layerAreaB.removeFromRight (6);
        if (changeB) changeB->setBounds (layerAreaB.removeFromBottom (34).reduced (0, 2));
        nameAreaB = layerAreaB;
    }
    else  // sampler or synth
    {
        // Far right: VOL fader (always last)
        if (! faders.isEmpty()) faders.getLast()->setBounds (ctrl.removeFromRight (54));
        ctrl.removeFromRight (6);

        // Sampler: octave controls and piano leslie
        if (desc.kind != "synth")
        {
            if (octDown && octUp)
            {
                auto octArea = ctrl.removeFromRight (110);
                ctrl.removeFromRight (6);
                octDown->setBounds (octArea.removeFromLeft (36));
                octUp->setBounds   (octArea.removeFromRight (36));
                octaveLabel = octArea;
            }
            if (! pianoLeslie.empty())
            {
                auto leslieArea = ctrl.removeFromLeft (192);
                ctrl.removeFromLeft (8);
                const int bw = (leslieArea.getWidth() - 2 * 6) / 3;
                for (int i = 0; i < (int) pianoLeslie.size(); ++i)
                    pianoLeslie[(size_t) i]->setBounds (leslieArea.getX() + i * (bw + 6),
                                                        leslieArea.getY(), bw, leslieArea.getHeight());
            }
        }

        // Remaining faders (all except the last VOL)
        const int n   = juce::jmax (1, faders.size() - 1);
        const int gap = 6;
        const int w   = (ctrl.getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < faders.size() - 1; ++i)
            faders[i]->setBounds (ctrl.getX() + i * (w + gap), ctrl.getY(), w, ctrl.getHeight());
    }
}

// ---- MIDI learn ------------------------------------------------------------------------------

void PartPanel::mouseDown (const juce::MouseEvent& e)
{
    if (! services.router.isLearning()) return;
    for (int i = 0; i < faders.size(); ++i)
        if (faders[i]->getBounds().contains (e.getPosition()))
        {
            services.router.setLearnTarget (index, faderParams[i]);
            return;
        }
    for (auto& t : toggles)
        if (t.first->getBounds().contains (e.getPosition()))
        {
            services.router.setLearnTarget (index, t.second);
            return;
        }
    // Combined leslie area
    juce::Rectangle<int> lr;
    for (auto* b : leslie)       lr = lr.isEmpty() ? b->getBounds() : lr.getUnion (b->getBounds());
    for (auto* b : pianoLeslie)  lr = lr.isEmpty() ? b->getBounds() : lr.getUnion (b->getBounds());
    if (! lr.isEmpty() && lr.contains (e.getPosition()))
        services.router.setLearnTarget (index, "leslie");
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
    for (int i = 0; i < faders.size(); ++i) mark (faders[i]->getBounds(), faderParams[i]);
    for (auto& t : toggles) mark (t.first->getBounds(), t.second);
    juce::Rectangle<int> lr;
    for (auto* b : leslie)      lr = lr.isEmpty() ? b->getBounds() : lr.getUnion (b->getBounds());
    for (auto* b : pianoLeslie) lr = lr.isEmpty() ? b->getBounds() : lr.getUnion (b->getBounds());
    if (! lr.isEmpty()) mark (lr, "leslie");
}

// ---- Painting --------------------------------------------------------------------------------

void PartPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());

    // Separator below header
    g.setColour (Theme::line);
    g.fillRect (getLocalBounds().getX() + 4, controlsArea.getY() - 2, getLocalBounds().getWidth() - 8, 1);

    // KB activity dot + name
    const bool active = services.router.millisecondsSinceActivity (index) < 150.0;
    g.setColour (active ? Theme::green : juce::Colour (0xff2a2e36));
    g.fillEllipse ((float) kbArea.getX() + 8.0f, (float) kbArea.getCentreY() - 5.0f, 10.0f, 10.0f);
    const juce::String kbName = services.router.getDeviceName (index);
    g.setColour (active ? Theme::fg : Theme::dim);
    g.setFont (Theme::mono (10.5f));
    g.drawFittedText ("KB" + juce::String (index + 1) + "  " + (kbName.isEmpty() ? "-" : kbName),
                      kbArea.withTrimmedLeft (22).reduced (2, 0), juce::Justification::centredLeft, 1);

    // Preset / sound name in the centre of the header
    if (navTextArea.getWidth() > 10)
    {
        g.setColour (Theme::fg);
        g.setFont (Theme::font (17.0f));
        g.drawFittedText (navText.toUpperCase(), navTextArea.reduced (4, 0), juce::Justification::centred, 1, 0.75f);
    }

    // Instrument type badge
    if (typeArea.getWidth() > 10)
    {
        const auto typeStr = desc.kind == "mellotron" ? "MELLOTRON"
                           : desc.kind == "organ"     ? "ORGAN"
                           : desc.kind == "farfisa"   ? "FARFISA"
                           : desc.kind == "synth"     ? "SYNTH"
                           : "PIANO";
        g.setColour (Theme::dim);
        g.setFont (Theme::mono (10.5f));
        g.drawText (typeStr, typeArea.reduced (4, 0), juce::Justification::centredLeft);
    }

    // KB/CH info
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (10.0f));
    g.drawText ("KB" + juce::String (index + 1) + " - CH" + juce::String (index + 1),
                chArea.reduced (2, 0), juce::Justification::centredRight);

    // ---- Instrument-specific overlay drawing ----------------------------

    if (desc.kind == "organ")
    {
        // "mod wheel  CC1" caption under the leslie buttons
        g.setColour (Theme::dim);
        g.setFont (Theme::mono (9.0f));
        g.drawText ("mod wheel  CC1", organLeslieLabel, juce::Justification::centred);
    }
    else if (desc.kind == "mellotron")
    {
        // Layer A name text
        {
            auto a = nameArea;
            g.setColour (Theme::dim);
            g.setFont (Theme::mono (9.5f));
            g.drawText ("LAYER A", a.removeFromTop (14), juce::Justification::centredLeft);
            g.setColour (Theme::fg);
            g.setFont (Theme::font (15.0f));
            g.drawFittedText (SoundLibrary::cleanName (desc.layerA).toUpperCase(), a, juce::Justification::topLeft, 2);
        }
        // Layer B name text
        {
            auto b = nameAreaB;
            g.setColour (Theme::dim);
            g.setFont (Theme::mono (9.5f));
            g.drawText ("LAYER B", b.removeFromTop (14), juce::Justification::centredLeft);
            g.setColour (Theme::fg);
            g.setFont (Theme::font (15.0f));
            g.drawFittedText (SoundLibrary::cleanName (desc.layerB).toUpperCase(), b, juce::Justification::topLeft, 2);
        }
        // Blend bar
        {
            const float a  = part().getParameter ("layerA", 0.85f);
            const float b  = part().getParameter ("layerB", 0.4f);
            const float sm = juce::jmax (0.001f, a + b);
            const int   pa = juce::roundToInt (a / sm * 100.0f);
            auto bar = blendBar.toFloat();
            g.setColour (juce::Colour (0xff0e1013));
            g.fillRoundedRectangle (bar, 4.0f);
            g.setColour (Theme::blue.withAlpha (0.8f));
            g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * pa / 100.0f), 4.0f);
            g.setColour (Theme::line);
            g.drawRoundedRectangle (bar, 4.0f, 1.0f);
            g.setColour (Theme::fg);
            g.setFont (Theme::mono (10.0f));
            g.drawText ("A " + juce::String (pa) + "% / B " + juce::String (100 - pa) + "%",
                        blendBar, juce::Justification::centred);
        }
    }
    else if (octDown)
    {
        const int o = octaveShown();
        g.setColour (o == 0 ? Theme::dim : Theme::amber);
        g.setFont (Theme::mono (11.0f));
        g.drawText ("OCT " + juce::String (o > 0 ? "+" : "") + juce::String (o),
                    octaveLabel, juce::Justification::centred);
    }
}
