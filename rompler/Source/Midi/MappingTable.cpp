#include "MappingTable.h"
#include <algorithm>
#include <cmath>

static MappingTable::Curve curveFromString (const juce::String& s)
{
    if (s == "log")     return MappingTable::Curve::log;
    if (s == "stepped") return MappingTable::Curve::stepped;
    if (s == "toggle")  return MappingTable::Curve::toggle;
    return MappingTable::Curve::linear;
}

juce::String MappingTable::curveName (Curve c)
{
    switch (c) { case Curve::log: return "log"; case Curve::stepped: return "stepped";
                 case Curve::toggle: return "toggle"; default: return "linear"; }
}

bool MappingTable::loadFromFile (const juce::File& file)
{
    const juce::ScopedLock sl (lock);
    ++version;
    mappings.clear();
    auto json = juce::JSON::parse (file);
    auto* list = json["mappings"].getArray();
    if (list == nullptr) return false;

    for (auto& item : *list)
    {
        Mapping m;
        m.device    = (int) item.getProperty ("device", -1);
        m.cc        = (int) item.getProperty ("cc", 0);
        m.curve     = curveFromString (item.getProperty ("curve", "linear").toString());
        m.minValue  = (float) (double) item.getProperty ("min", 0.0);
        m.maxValue  = (float) (double) item.getProperty ("max", 1.0);
        m.steps     = juce::jmax (2, (int) item.getProperty ("steps", 3));
        m.hysteresis = (int) item.getProperty ("hysteresis", 3);

        // target looks like "part1.leslie"
        auto target = item.getProperty ("target", "").toString();
        if (! target.startsWith ("part") || ! target.contains (".")) continue;
        m.part = target.fromFirstOccurrenceOf ("part", false, false).upToFirstOccurrenceOf (".", false, false).getIntValue() - 1;
        m.parameter = target.fromFirstOccurrenceOf (".", false, false);
        if (m.part < 0) continue;
        mappings.push_back (m);
    }
    return ! mappings.empty();
}

std::vector<MappingTable::Mapping> MappingTable::snapshot() const
{
    const juce::ScopedLock sl (lock);
    return mappings;
}

void MappingTable::learn (int device, int cc, int part, const juce::String& parameter)
{
    {
        const juce::ScopedLock sl (lock);
        mappings.erase (std::remove_if (mappings.begin(), mappings.end(), [&] (const Mapping& m)
        {
            return (m.part == part && m.parameter == parameter) || (m.device == device && m.cc == cc);
        }), mappings.end());

        Mapping m;
        m.device = device; m.cc = cc; m.part = part; m.parameter = parameter;
        if (parameter == "leslie") { m.curve = Curve::stepped; m.steps = 3; }   // stop / slow / fast
        else if (parameter == "vibratoType") { m.curve = Curve::stepped; m.steps = 6; }   // V1 C1 V2 C2 V3 C3
        else if (parameter == "percussion" || parameter == "percHarmonic" || parameter == "percDecay"
                 || parameter == "percVolume" || parameter == "vibrato" || parameter == "overdrive"
                 || parameter == "flute16" || parameter == "flute8" || parameter == "flute4"
                 || parameter == "strings" || parameter == "trumpet" || parameter == "oboe")
            m.curve = Curve::toggle;                                            // on/off switches
        mappings.insert (mappings.begin(), m);      // first match wins, so a learned CC beats older "any" rows
        ++version;
    }
    save();
}

void MappingTable::removeAt (int index)
{
    {
        const juce::ScopedLock sl (lock);
        if (index < 0 || index >= (int) mappings.size()) return;
        mappings.erase (mappings.begin() + index);
        ++version;
    }
    save();
}

bool MappingTable::save()
{
    const juce::ScopedLock sl (lock);
    if (saveFile == juce::File()) return false;

    juce::Array<juce::var> list;
    for (auto& m : mappings)
    {
        auto* o = new juce::DynamicObject();
        if (m.device >= 0) o->setProperty ("device", m.device);
        o->setProperty ("cc", m.cc);
        o->setProperty ("target", "part" + juce::String (m.part + 1) + "." + m.parameter);
        o->setProperty ("curve", curveName (m.curve));
        if (m.minValue != 0.0f) o->setProperty ("min", (double) m.minValue);
        if (m.maxValue != 1.0f) o->setProperty ("max", (double) m.maxValue);
        if (m.curve == Curve::stepped) { o->setProperty ("steps", m.steps); o->setProperty ("hysteresis", m.hysteresis); }
        list.add (juce::var (o));
    }
    auto* root = new juce::DynamicObject();
    root->setProperty ("mappings", list);

    saveFile.getParentDirectory().createDirectory();
    return saveFile.replaceWithText (juce::JSON::toString (juce::var (root)));
}

std::optional<MappingTable::Result> MappingTable::apply (int device, int cc, int value)
{
    const juce::ScopedLock sl (lock);
    for (auto& m : mappings)
    {
        if (m.cc != cc || (m.device >= 0 && m.device != device)) continue;

        float v01 = 0.0f;
        switch (m.curve)
        {
            case Curve::linear: v01 = value / 127.0f; break;
            case Curve::log:    v01 = std::pow (value / 127.0f, 2.0f); break;
            case Curve::toggle: v01 = value >= 64 ? 1.0f : 0.0f; break;

            case Curve::stepped:
            {
                // zone boundaries evenly split 0..127; the wheel must travel
                // `hysteresis` units past a boundary before the step changes.
                const float zone = 128.0f / (float) m.steps;
                int step = juce::jlimit (0, m.steps - 1, (int) (value / zone));
                if (m.lastStep >= 0 && step != m.lastStep)
                {
                    const float edge = (step > m.lastStep) ? (float) step * zone : (float) (m.lastStep) * zone;
                    const float dist = std::abs (value - edge);
                    if (dist < (float) m.hysteresis) step = m.lastStep;
                }
                if (step == m.lastStep) return std::nullopt;     // no change
                m.lastStep = step;
                v01 = (float) step / (float) (m.steps - 1);
                break;
            }
        }
        return Result { m.part, m.parameter, m.minValue + v01 * (m.maxValue - m.minValue) };
    }
    return std::nullopt;
}
