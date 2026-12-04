#include "SceneManager.h"
#include "Engine/InstrumentFactory.h"
#include "Engine/ObxdInstrument.h"
#include <algorithm>

bool SceneManager::loadFromFile (const juce::File& file, const juce::File& root)
{
    samplesRoot = root;
    scenes.clear();
    ++version;

    auto json = juce::JSON::parse (file);
    auto* list = json["scenes"].getArray();
    if (list == nullptr) return false;

    for (auto& item : *list)
    {
        Scene s;
        s.name    = item.getProperty ("name", "Scene").toString();
        s.program = (int) item.getProperty ("program", (int) scenes.size());
        if (auto* parts = item["parts"].getArray())
            for (int i = 0; i < juce::jmin (AudioEngine::numParts, parts->size()); ++i)
            {
                const auto& p = (*parts)[i];
                s.parts[i].instrument = p.getProperty ("instrument", "").toString();
                s.parts[i].preset     = p.getProperty ("preset", "").toString();
                s.parts[i].layerA     = p.getProperty ("layerA", "").toString();
                s.parts[i].layerB     = p.getProperty ("layerB", "").toString();
                s.parts[i].levelA     = (float) (double) p.getProperty ("levelA", 0.85);
                s.parts[i].levelB     = (float) (double) p.getProperty ("levelB", 0.4);
                s.parts[i].sfz        = p.getProperty ("sfz", "").toString();
                if (auto* obj = p["params"].getDynamicObject())
                    for (auto& prop : obj->getProperties())
                        s.parts[i].params[prop.name.toString()] = (float) (double) prop.value;
            }
        scenes.push_back (s);
    }
    return ! scenes.empty();
}

bool SceneManager::save()
{
    if (saveFile == juce::File()) return false;

    juce::Array<juce::var> sceneList;
    for (auto& s : scenes)
    {
        auto* so = new juce::DynamicObject();
        so->setProperty ("name", s.name);
        so->setProperty ("program", s.program);
        juce::Array<juce::var> partList;
        for (auto& p : s.parts)
        {
            auto* po = new juce::DynamicObject();
            if (p.instrument.isNotEmpty()) po->setProperty ("instrument", p.instrument);
            if (p.instrument == "synth")   po->setProperty ("preset", p.preset);
            if (p.instrument == "mellotron")
            {
                po->setProperty ("layerA", p.layerA);
                po->setProperty ("layerB", p.layerB);
                po->setProperty ("levelA", (double) p.levelA);
                po->setProperty ("levelB", (double) p.levelB);
            }
            if (p.instrument.isEmpty() && p.sfz.isNotEmpty()) po->setProperty ("sfz", p.sfz);
            auto* params = new juce::DynamicObject();
            for (auto& kv : p.params) params->setProperty (kv.first, (double) kv.second);
            po->setProperty ("params", juce::var (params));
            partList.add (juce::var (po));
        }
        so->setProperty ("parts", partList);
        sceneList.add (juce::var (so));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("scenes", sceneList);

    saveFile.getParentDirectory().createDirectory();
    return saveFile.replaceWithText (juce::JSON::toString (juce::var (root)));
}

void SceneManager::recallProgram (int program)
{
    for (size_t i = 0; i < scenes.size(); ++i)
        if (scenes[i].program == program) { recallIndex ((int) i); return; }
}

void SceneManager::recallIndex (int index)
{
    if (index < 0 || index >= (int) scenes.size()) return;
    current = index;

    for (int p = 0; p < AudioEngine::numParts; ++p)
    {
        const auto& setup = scenes[(size_t) index].parts[p];
        PartDescriptor d;

        if (setup.instrument == "organ")
        {
            d.kind = "organ";
        }
        else if (setup.instrument == "farfisa")
        {
            d.kind = "farfisa";
        }
        else if (setup.instrument == "synth")
        {
            d.kind = "synth";
            d.preset = juce::jmax (0, ObxdInstrument::presetNames().indexOf (setup.preset));
        }
        else if (setup.instrument == "mellotron")
        {
            d.kind = "mellotron";
            d.layerA = samplesRoot.getChildFile (setup.layerA);
            d.layerB = samplesRoot.getChildFile (setup.layerB);
            if (! d.layerA.existsAsFile() || ! d.layerB.existsAsFile()) continue;
        }
        else
        {
            if (setup.sfz.isEmpty()) continue;
            d.kind = "sampler";
            d.sfz = samplesRoot.getChildFile (setup.sfz);
            if (! d.sfz.existsAsFile()) continue;
        }
        InstrumentFactory::configure (engine.getPart (p), d, setup.levelA, setup.levelB);
        for (auto& kv : setup.params)                 // saved control values on top of the defaults
            engine.getPart (p).setParameter (kv.first, kv.second);
    }
}

void SceneManager::captureInto (int index)
{
    if (index < 0 || index >= (int) scenes.size()) return;
    auto rel = [this] (const juce::File& f) { return f.getRelativePathFrom (samplesRoot).replaceCharacter ('\\', '/'); };

    auto& scene = scenes[(size_t) index];
    for (int p = 0; p < AudioEngine::numParts; ++p)
    {
        auto& part = engine.getPart (p);
        const auto d = part.getDescriptor();
        PartSetup s;
        s.params = part.getAllParameters();

        if (d.kind == "organ")          s.instrument = "organ";
        else if (d.kind == "farfisa")   s.instrument = "farfisa";
        else if (d.kind == "synth")
        {
            s.instrument = "synth";
            const int n = InstrumentFactory::synthPresetCount();
            s.preset = InstrumentFactory::synthPresetName ((int) (part.getParameter ("preset", 0.0f) * (float) n));
        }
        else if (d.kind == "mellotron")
        {
            s.instrument = "mellotron";
            s.layerA = rel (d.layerA);
            s.layerB = rel (d.layerB);
            s.levelA = part.getParameter ("layerA", 0.85f);
            s.levelB = part.getParameter ("layerB", 0.4f);
        }
        else if (d.sfz != juce::File())
        {
            s.sfz = rel (d.sfz);
        }
        else
        {
            s = scene.parts[p];                       // part is empty: keep what the scene had
        }
        scene.parts[p] = s;
    }
    ++version;
    save();
}

int SceneManager::duplicate (int index)
{
    if (index < 0 || index >= (int) scenes.size()) return -1;

    Scene copy = scenes[(size_t) index];
    copy.name += " copy";
    int program = 0;
    for (; program < 128; ++program)                  // first program number nobody uses
        if (std::none_of (scenes.begin(), scenes.end(), [program] (const Scene& s) { return s.program == program; }))
            break;
    copy.program = program;

    scenes.insert (scenes.begin() + index + 1, copy);
    ++version;
    save();
    recallIndex (index + 1);
    return index + 1;
}

void SceneManager::rename (int index, const juce::String& newName)
{
    if (index < 0 || index >= (int) scenes.size() || newName.trim().isEmpty()) return;
    scenes[(size_t) index].name = newName.trim();
    ++version;
    save();
}

void SceneManager::remove (int index)
{
    if (scenes.size() <= 1 || index < 0 || index >= (int) scenes.size()) return;
    scenes.erase (scenes.begin() + index);
    ++version;
    save();
    recallIndex (juce::jmin (index, (int) scenes.size() - 1));
}
