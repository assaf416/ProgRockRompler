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
    f->onChange = [this, param] (float v)
    {
        part().setParameter (param, v);
    };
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
    toggles.clear();
    percBtn = harmBtn = decayBtn = volBtn = vibBtn = vibTypeBtn = odBtn = nullptr;
    changeA = changeB = prev = next = octDown = octUp = nullptr;

    desc = part().getDescriptor();
    builtVersion = part().getVersion();
    learnShown = false;                       // refresh() re-applies learn mode to the new controls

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
    titleText = "Hammond B3";
    static const char* names[9] = { "16", "5 1/3", "8", "4", "2 2/3", "2", "1 3/5", "1 1/3", "1" };
    drawbarCount = 9;
    for (int i = 0; i < 9; ++i)
    {
        auto* f = addFader (names[i], "drawbar" + juce::String (i), i < 2 ? juce::Colour (0xffb24a3d) : juce::Colour (0xffe9e5d6));
        if (i >= 6) f->colour = juce::Colour (0xff6c7380);
    }
    const char* ls[3] = { "Stop", "Slow", "Fast" };
    const float lv[3] = { 0.0f, 0.5f, 1.0f };
    for (int i = 0; i < 3; ++i)
    {
        auto* b = addButton (ls[i]);
        leslie.push_back (b);
        b->onClick = [this, v = lv[i]] { part().setParameter ("leslie", v); };
    }
    sectionAText = "Drawbars";
    sectionBText = "Leslie   (mod wheel)";

    auto sw = [this] (TouchButton*& handle, const juce::String& param)
    {
        handle = addButton (param);
        handle->upperCase = false;
        handle->onClick = [this, param] { toggleParam (param); };
        toggles.push_back ({ handle, param });
    };
    sw (percBtn, "percussion");
    sw (harmBtn, "percHarmonic");
    sw (decayBtn, "percDecay");
    sw (volBtn, "percVolume");
    sw (vibBtn, "vibrato");
    vibTypeBtn = addButton ("C3");
    vibTypeBtn->upperCase = false;
    vibTypeBtn->onClick = [this] { stepVibratoType(); };
    toggles.push_back ({ vibTypeBtn, "vibratoType" });
    sw (odBtn, "overdrive");
    sectionCText = "Perc / Vibrato / Overdrive";
    refreshOrganButtons();
}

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
    auto on = [this] (const char* id, float def) { return part().getParameter (id, def) >= 0.5f; };
    auto set = [] (TouchButton* b, const juce::String& text, bool lit)
    {
        b->setButtonText (text);
        b->setToggleState (lit, juce::dontSendNotification);
    };
    set (percBtn,  "Perc",                         on ("percussion", 0.0f));
    set (harmBtn,  on ("percHarmonic", 0.0f) ? "2nd" : "3rd",   on ("percHarmonic", 0.0f));
    set (decayBtn, on ("percDecay", 1.0f) ? "Fast" : "Slow",    ! on ("percDecay", 1.0f));
    set (volBtn,   on ("percVolume", 0.0f) ? "Soft" : "Norm",   on ("percVolume", 0.0f));
    set (vibBtn,   "Vibrato",                      on ("vibrato", 0.0f));
    set (odBtn,    "Drive",                        on ("overdrive", 0.0f));
    static const char* types[6] = { "V1", "C1", "V2", "C2", "V3", "C3" };
    const int idx = juce::jlimit (0, 5, juce::roundToInt (part().getParameter ("vibratoType", 1.0f) * 5.0f));
    set (vibTypeBtn, types[idx], false);
}

void PartPanel::setupFarfisa()
{
    titleText = "Farfisa Compact";
    struct Tab { const char* label; const char* param; };
    static const Tab tabsDef[7] = { { "Bass 16'", "flute16" }, { "Flute 8'", "flute8" }, { "Flute 4'", "flute4" },
                                    { "Strings", "strings" }, { "Trumpet", "trumpet" }, { "Oboe", "oboe" },
                                    { "Vibrato", "vibrato" } };
    for (auto& t : tabsDef)
    {
        auto* b = addButton (t.label);
        b->upperCase = false;
        const juce::String param (t.param);
        b->onClick = [this, param] { part().setParameter (param, part().getParameter (param, 0.0f) < 0.5f ? 1.0f : 0.0f); refresh(); };
        toggles.push_back ({ b, param });
    }
    addFader ("BRILL", "brilliance", Theme::blue);
    addFader ("LEVEL", "level", Theme::green);
    sectionAText = "Voices";
}

void PartPanel::setupMellotron()
{
    titleText = "Mellotron";
    addFader ("FADER 1", "layerA", Theme::blue);
    addFader ("FADER 2", "layerB", Theme::amber);
    changeA = addButton ("Change >");
    changeB = addButton ("Change >");
    changeA->onClick = [this] { changeMellotronLayer (true); };
    changeB->onClick = [this] { changeMellotronLayer (false); };
}

void PartPanel::setupSampler()
{
    titleText = desc.sfz.getParentDirectory().getFileName().replace ("_", " ");
    prev = addButton ("<");
    next = addButton (">");
    prev->onClick = [this] { stepSampler (-1); };
    next->onClick = [this] { stepSampler (+1); };
    addFader ("LEVEL", "level", Theme::green);
    addFader ("TREM", "tremDepth", Theme::amber);
    addFader ("RATE", "tremRate", Theme::amber);
    addFader ("DRIVE", "drive", Theme::red);
    octDown = addButton ("-");
    octUp   = addButton ("+");
    octDown->onClick = [this] { stepOctave (-1); };
    octUp->onClick   = [this] { stepOctave (+1); };
    sectionAText = "Sound";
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

void PartPanel::setupSynth()
{
    titleText = "Analog Poly";
    prev = addButton ("<");
    next = addButton (">");
    prev->onClick = [this] { stepSynthPreset (-1); };
    next->onClick = [this] { stepSynthPreset (+1); };
    addFader ("CUTOFF", "cutoff", Theme::blue);
    addFader ("RESO", "resonance", Theme::blue);
    addFader ("ATTACK", "attack");
    addFader ("RELEASE", "release");
    addFader ("DETUNE", "detune", Theme::green);
    sectionAText = "Obxd preset";
}

// ---- actions ---------------------------------------------------------------------------------

void PartPanel::changeMellotronLayer (bool layerA)
{
    auto d = part().getDescriptor();
    auto& file = layerA ? d.layerA : d.layerB;
    auto all = services.library.siblingsOf (file);
    if (all.isEmpty()) return;
    int i = all.indexOf (file);
    file = all[(i + 1) % all.size()];
    InstrumentFactory::configure (part(), d, part().getParameter ("layerA", 0.85f), part().getParameter ("layerB", 0.4f));
}

void PartPanel::stepSampler (int delta)
{
    auto d = part().getDescriptor();
    auto all = services.library.siblingsOf (d.sfz);
    if (all.isEmpty()) return;
    int i = all.indexOf (d.sfz);
    d.sfz = all[(i + delta + all.size()) % all.size()];
    InstrumentFactory::configure (part(), d);
}

void PartPanel::stepSynthPreset (int delta)
{
    const int n = InstrumentFactory::synthPresetCount();
    const int cur = juce::jlimit (0, n - 1, (int) (part().getParameter ("preset", 0.0f) * (float) n));
    const int nxt = (cur + delta + n) % n;
    part().setParameter ("preset", InstrumentFactory::synthPresetValue (nxt));
    // the preset replaces every sound parameter, so the faders go back to its values
    for (auto* id : { "cutoff", "resonance", "attack", "release", "detune" })
        part().forgetParameter (id);
}

// ---- state -> controls -----------------------------------------------------------------------

void PartPanel::refresh()
{
    if (builtVersion != part().getVersion()) rebuild();

    // MIDI learn: while armed, taps select a control instead of operating it.
    const bool learning = services.router.isLearning();
    if (learning != learnShown)
    {
        learnShown = learning;
        for (auto* c : getChildren()) c->setInterceptsMouseClicks (! learning, ! learning);
        repaint();
    }
    if (learning) repaint();                  // the selected control / status can change from MIDI

    if (desc.kind == "farfisa")
        for (auto& t : toggles)
            t.first->setToggleState (part().getParameter (t.second, 0.0f) >= 0.5f, juce::dontSendNotification);

    if (desc.kind == "organ" && ! leslie.empty())
    {
        const float v = part().getParameter ("leslie", 0.5f);
        const int sel = v < 0.25f ? 0 : (v < 0.75f ? 1 : 2);
        for (int i = 0; i < 3; ++i) leslie[(size_t) i]->setToggleState (i == sel, juce::dontSendNotification);
        refreshOrganButtons();                // follows MIDI-driven changes too
    }

    const int preset = juce::jlimit (0, InstrumentFactory::synthPresetCount() - 1,
                                     (int) (part().getParameter ("preset", 0.0f) * (float) InstrumentFactory::synthPresetCount()));
    for (int i = 0; i < faders.size(); ++i)
    {
        auto* f = faders[i];
        if (f->isDragging()) continue;
        const auto& id = faderParams[i];
        float fallback = 0.0f;
        if (desc.kind == "synth") fallback = ObxdInstrument::presetParameter (preset, id, 0.0f);
        else if (id == "level") fallback = 0.8f;
        else if (id == "tremRate") fallback = 0.4f;
        f->setValue (part().getParameter (id, fallback));
    }

    if (desc.kind == "mellotron")
        repaint (blendBar);
    if (desc.kind == "synth")
        repaint (nameArea);
    if (octDown)
        repaint (octaveLabel);
}

// ---- layout and painting ---------------------------------------------------------------------

void PartPanel::resized()
{
    auto r = getLocalBounds().reduced (8);
    headerArea = r.removeFromTop (30);
    r.removeFromTop (4);

    if (desc.kind == "organ")
    {
        sectionA = r.removeFromTop (16);
        auto bottom = r.removeFromBottom (44);
        sectionB = r.removeFromBottom (16);
        r.removeFromBottom (3);
        // percussion row (4 switches) and vibrato row (on/off + type)
        auto vibRow = r.removeFromBottom (30);
        r.removeFromBottom (4);
        auto percRow = r.removeFromBottom (30);
        sectionC = r.removeFromBottom (16);
        r.removeFromBottom (3);
        if (percBtn)
        {
            TouchButton* pb[4] = { percBtn, harmBtn, decayBtn, volBtn };
            const int pw = (percRow.getWidth() - 3 * 4) / 4;
            for (int i = 0; i < 4; ++i) pb[i]->setBounds (percRow.getX() + i * (pw + 4), percRow.getY(), pw, percRow.getHeight());
            const int vw = (vibRow.getWidth() - 8) / 3;
            TouchButton* vb[3] = { vibBtn, vibTypeBtn, odBtn };
            for (int i = 0; i < 3; ++i) vb[i]->setBounds (vibRow.getX() + i * (vw + 4), vibRow.getY(), vw, vibRow.getHeight());
        }
        // drawbars
        const int n = juce::jmax (1, drawbarCount);
        const int gap = 5;
        const int w = (r.getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < faders.size() && i < n; ++i)
            faders[i]->setBounds (r.getX() + i * (w + gap), r.getY(), w, r.getHeight());
        const int bw = (bottom.getWidth() - 12) / 3;
        for (int i = 0; i < (int) leslie.size(); ++i)
            leslie[(size_t) i]->setBounds (bottom.getX() + i * (bw + 6), bottom.getY() + 4, bw, bottom.getHeight() - 4);
    }
    else if (desc.kind == "farfisa")
    {
        sectionA = r.removeFromTop (16);
        auto fad = r.removeFromRight (116);                         // two faders on the right
        r.removeFromRight (8);
        for (int i = 0; i < faders.size(); ++i)
            faders[i]->setBounds (fad.getX() + i * 62, fad.getY(), 54, fad.getHeight());
        // six voicing tabs in two columns, vibrato across the bottom
        const int rows = 4, gap = 6;
        const int bh = (r.getHeight() - gap * (rows - 1)) / rows;
        const int bw = (r.getWidth() - gap) / 2;
        for (size_t i = 0; i < toggles.size(); ++i)
        {
            const int row = (int) i / 2, col = (int) i % 2;
            if (i == 6) toggles[i].first->setBounds (r.getX(), r.getY() + 3 * (bh + gap), r.getWidth(), bh);
            else        toggles[i].first->setBounds (r.getX() + col * (bw + gap), r.getY() + row * (bh + gap), bw, bh);
        }
    }
    else if (desc.kind == "mellotron")
    {
        blendBar = r.removeFromBottom (24);
        r.removeFromBottom (6);
        const int h = (r.getHeight() - 8) / 2;
        auto a = r.removeFromTop (h);
        r.removeFromTop (8);
        auto b = r;
        sectionA = a; sectionB = b;
        auto layout = [] (juce::Rectangle<int> area, VFader* f, TouchButton* btn, juce::Rectangle<int>& nameOut)
        {
            auto inner = area.reduced (8, 6);
            f->setBounds (inner.removeFromRight (54));
            inner.removeFromRight (8);
            btn->setBounds (inner.removeFromBottom (36));
            nameOut = inner;
        };
        if (faders.size() >= 2 && buttons.size() >= 2)
        {
            layout (a, faders[0], buttons[0], nameArea);
            layout (b, faders[1], buttons[1], nameAreaB);
        }
    }
    else   // sampler and synth
    {
        auto nav = r.removeFromTop (46);
        if (prev && next)
        {
            prev->setBounds (nav.removeFromLeft (46));
            next->setBounds (nav.removeFromRight (46));
        }
        nameArea = nav.reduced (6, 0);
        r.removeFromTop (6);
        if (octDown && octUp)
        {
            auto row = r.removeFromBottom (34);
            r.removeFromBottom (6);
            octDown->setBounds (row.removeFromLeft (46));
            octUp->setBounds (row.removeFromRight (46));
            octaveLabel = row;
        }
        const int n = juce::jmax (1, faders.size());
        const int gap = 6;
        const int w = (r.getWidth() - gap * (n - 1)) / n;
        for (int i = 0; i < faders.size(); ++i)
            faders[i]->setBounds (r.getX() + i * (w + gap), r.getY(), w, r.getHeight());
        sectionA = {};
    }
}

juce::Rectangle<int> PartPanel::leslieBounds() const
{
    juce::Rectangle<int> r;
    for (auto* b : leslie) r = r.isEmpty() ? b->getBounds() : r.getUnion (b->getBounds());
    return r;
}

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
    if (leslieBounds().contains (e.getPosition()))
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
    if (! leslie.empty()) mark (leslieBounds(), "leslie");
}

void PartPanel::paint (juce::Graphics& g)
{
    drawPanel (g, getLocalBounds());

    // header
    g.setColour (Theme::fg);
    g.setFont (Theme::font (22.0f));
    g.drawFittedText (titleText.toUpperCase(), headerArea.withTrimmedRight (70), juce::Justification::centredLeft, 1, 0.7f);
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (10.0f));
    g.drawText ("KB" + juce::String (index + 1) + " - CH" + juce::String (index + 1), headerArea, juce::Justification::centredRight);
    g.setColour (Theme::line);
    g.fillRect (headerArea.getX(), headerArea.getBottom() + 1, headerArea.getWidth(), 1);

    if (desc.kind == "organ")
    {
        drawSectionLabel (g, sectionA, sectionAText);
        drawSectionLabel (g, sectionB, sectionBText);
        drawSectionLabel (g, sectionC, sectionCText);
    }
    else if (desc.kind == "farfisa")
    {
        drawSectionLabel (g, sectionA, sectionAText);
    }
    else if (desc.kind == "mellotron")
    {
        auto paintLayer = [&] (juce::Rectangle<int> area, juce::Rectangle<int> nameRect, const juce::String& title, const juce::File& f)
        {
            drawPanel (g, area, Theme::panel2);
            g.setColour (Theme::dim);
            g.setFont (Theme::mono (10.0f));
            g.drawText (title, nameRect.removeFromTop (14), juce::Justification::centredLeft);
            g.setColour (Theme::fg);
            g.setFont (Theme::font (22.0f));
            g.drawFittedText (SoundLibrary::cleanName (f).toUpperCase(), nameRect, juce::Justification::topLeft, 2);
        };
        paintLayer (sectionA, nameArea, "LAYER A", desc.layerA);
        paintLayer (sectionB, nameAreaB, "LAYER B", desc.layerB);

        const float a = part().getParameter ("layerA", 0.85f), b = part().getParameter ("layerB", 0.4f);
        const float sum = juce::jmax (0.001f, a + b);
        const int pa = juce::roundToInt (a / sum * 100.0f);
        auto bar = blendBar.toFloat();
        g.setColour (juce::Colour (0xff0e1013));
        g.fillRoundedRectangle (bar, 4.0f);
        g.setColour (Theme::blue.withAlpha (0.8f));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * pa / 100.0f), 4.0f);
        g.setColour (Theme::line);
        g.drawRoundedRectangle (bar, 4.0f, 1.0f);
        g.setColour (Theme::fg);
        g.setFont (Theme::mono (11.0f));
        g.drawText ("BLEND A " + juce::String (pa) + "% / B " + juce::String (100 - pa) + "%", blendBar, juce::Justification::centred);
    }
    else
    {
        // sound name between the arrows
        juce::String name;
        if (desc.kind == "synth")
        {
            const int n = InstrumentFactory::synthPresetCount();
            name = InstrumentFactory::synthPresetName (juce::jlimit (0, n - 1, (int) (part().getParameter ("preset", 0.0f) * (float) n)));
        }
        else name = SoundLibrary::cleanName (desc.sfz);
        g.setColour (Theme::fg);
        g.setFont (Theme::font (20.0f));
        g.drawFittedText (name.toUpperCase(), nameArea, juce::Justification::centred, 2);
        if (octDown)
        {
            const int o = octaveShown();
            g.setColour (o == 0 ? Theme::dim : Theme::amber);
            g.setFont (Theme::mono (13.0f));
            g.drawText ("OCTAVE " + juce::String (o > 0 ? "+" : "") + juce::String (o), octaveLabel, juce::Justification::centred);
        }
    }
}
