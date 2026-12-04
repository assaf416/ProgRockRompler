#include "MidiRouter.h"

MidiRouter::MidiRouter (AudioEngine& e) : engine (e)
{
    for (auto& a : lastActivityMs) a = -1.0e9;
}

juce::String MidiRouter::getDeviceName (int i) const
{
    return (i >= 0 && i < (int) deviceNames.size()) ? deviceNames[(size_t) i] : juce::String();
}

double MidiRouter::millisecondsSinceActivity (int i) const
{
    if (i < 0 || i >= (int) lastActivityMs.size()) return 1.0e9;
    return juce::Time::getMillisecondCounterHiRes() - lastActivityMs[(size_t) i].load();
}

void MidiRouter::setLearnMode (bool on)
{
    const juce::ScopedLock sl (learnLock);
    learning = on;
    learnPart = -1; learnParam = {}; learnMessage = {};
}

void MidiRouter::setLearnTarget (int part, const juce::String& parameter)
{
    const juce::ScopedLock sl (learnLock);
    learnPart = part; learnParam = parameter; learnMessage = {};
}

bool MidiRouter::isLearnTarget (int part, const juce::String& parameter) const
{
    const juce::ScopedLock sl (learnLock);
    return learning.load() && learnPart == part && learnParam == parameter;
}

juce::String MidiRouter::getLearnStatus() const
{
    if (! learning.load()) return {};
    const juce::ScopedLock sl (learnLock);
    if (learnPart >= 0) return "Move a knob or fader on a keyboard  >  part" + juce::String (learnPart + 1) + "." + learnParam;
    if (learnMessage.isNotEmpty()) return learnMessage;
    return "MIDI LEARN: tap a control on Perform";
}

MidiRouter::~MidiRouter()
{
    for (auto& in : inputs) in->stop();
}

void MidiRouter::openAllDevices()
{
    for (auto& d : juce::MidiInput::getAvailableDevices())
    {
        if ((int) inputs.size() >= AudioEngine::numParts) break;     // max three keyboards
        if (auto in = juce::MidiInput::openDevice (d.identifier, this))
        {
            in->start();
            deviceIds.push_back (d.identifier);
            deviceNames.push_back (d.name);
            inputs.push_back (std::move (in));
        }
    }
}

void MidiRouter::handleIncomingMidiMessage (juce::MidiInput* source, const juce::MidiMessage& m)
{
    // Which keyboard is this? Its position in the opened-device list.
    int device = 0;
    for (size_t i = 0; i < deviceIds.size(); ++i)
        if (source != nullptr && source->getIdentifier() == deviceIds[i]) { device = (int) i; break; }

    if (device < (int) lastActivityMs.size() && ! m.isActiveSense() && ! m.isMidiClock())
        lastActivityMs[(size_t) device] = juce::Time::getMillisecondCounterHiRes();

    if (m.isProgramChange())
    {
        const int pc = m.getProgramChangeNumber();
        juce::MessageManager::callAsync ([this, pc] { if (onProgramChange) onProgramChange (pc); });
        return;
    }

    if (m.isController() && learning.load() && m.getControllerNumber() < 120)
    {
        int part = -1; juce::String param;
        {
            const juce::ScopedLock sl (learnLock);
            if (learnPart >= 0) { part = learnPart; param = learnParam; learnPart = -1; learnParam = {}; }
        }
        if (part >= 0)
        {
            const int cc = m.getControllerNumber();
            // bind on the message thread: it rewrites and saves the mappings file
            juce::MessageManager::callAsync ([this, device, cc, part, param]
            {
                mappings.learn (device, cc, part, param);
                const juce::ScopedLock sl (learnLock);
                learnMessage = "Mapped KB" + juce::String (device + 1) + " CC" + juce::String (cc)
                             + "  >  part" + juce::String (part + 1) + "." + param + "   -   tap another control";
            });
            return;
        }
    }

    if (m.isController())
    {
        if (auto r = mappings.apply (device, m.getControllerNumber(), m.getControllerValue()))
        {
            if (r->part < AudioEngine::numParts)
                engine.getPart (r->part).setParameter (r->parameter, r->value);

            if (onActivity)
            {
                auto text = "KB" + juce::String (device + 1) + " CC" + juce::String (m.getControllerNumber())
                          + " -> part" + juce::String (r->part + 1) + "." + r->parameter
                          + " = " + juce::String (r->value, 2);
                juce::MessageManager::callAsync ([this, text] { if (onActivity) onActivity (text); });
            }
            return;                                  // consumed by the mapping
        }
    }

    // Notes, pitch bend, unmapped CCs (sustain...) go straight to the keyboard's part.
    if (device < AudioEngine::numParts)
        engine.getPart (device).addMidi (m);
}
