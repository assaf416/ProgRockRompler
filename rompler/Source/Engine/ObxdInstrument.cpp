// Must be first: the vendored engine headers expect the JUCE helpers from this shim.
#include "third_party/obxd/Engine/SynthEngine.h"
#include "third_party/obxd/Engine/ParamsEnum.h"

#include "ObxdInstrument.h"
#include <array>
#include <atomic>
#include <utility>

namespace
{
    struct PresetDef
    {
        const char* name;
        std::initializer_list<std::pair<int, float>> values;   // overrides on top of the defaults
    };

    // Starting points, not tuned by ear. Edit freely.
    const PresetDef presets[] = {
        { "Brass",     { {OSC1Saw,1},{OSC2Saw,1},{CUTOFF,.35f},{RESONANCE,.10f},{ENVELOPE_AMT,.45f},
                         {LATK,.25f},{LDEC,.50f},{LSUS,.80f},{LREL,.30f},
                         {FATK,.30f},{FDEC,.45f},{FSUS,.30f},{FREL,.30f},{UDET,.25f} } },
        { "Poly Pad",  { {OSC1Saw,1},{OSC2Saw,1},{CUTOFF,.45f},{RESONANCE,.15f},{ENVELOPE_AMT,.20f},
                         {LATK,.60f},{LDEC,.60f},{LSUS,1},{LREL,.65f},
                         {FATK,.55f},{FDEC,.60f},{FSUS,.60f},{FREL,.60f},{UDET,.40f},{OSC2_DET,.5f} } },
        { "Strings",   { {OSC1Saw,1},{OSC2Saw,1},{CUTOFF,.60f},{RESONANCE,.05f},{ENVELOPE_AMT,.10f},
                         {LATK,.45f},{LDEC,.50f},{LSUS,1},{LREL,.50f},{UDET,.35f} } },
        { "Mono Lead", { {VOICE_COUNT,0},{UNISON,1},{OSC1Saw,1},{OSC2Saw,1},{CUTOFF,.55f},{RESONANCE,.30f},
                         {ENVELOPE_AMT,.30f},{LATK,.05f},{LDEC,.40f},{LSUS,.90f},{LREL,.20f},{UDET,.30f} } },
        { "Sync Bass", { {OSC1Saw,1},{OSC2Saw,1},{OSC2HS,1},{OSC2P,.10f},{OCTAVE,.25f},{CUTOFF,.25f},
                         {RESONANCE,.40f},{ENVELOPE_AMT,.60f},{LATK,.02f},{LDEC,.30f},{LSUS,.60f},{LREL,.10f},
                         {FATK,.02f},{FDEC,.30f},{FSUS,0},{FREL,.10f} } },
        { "Sweep Pad", { {OSC1Saw,1},{OSC2Saw,1},{CUTOFF,.20f},{RESONANCE,.35f},{ENVELOPE_AMT,.70f},
                         {LATK,.60f},{LDEC,.60f},{LSUS,1},{LREL,.70f},
                         {FATK,.70f},{FDEC,.80f},{FSUS,.50f},{FREL,.70f},{UDET,.45f} } },
    };
    constexpr int numPresets = (int) (sizeof (presets) / sizeof (presets[0]));

    int paramIndex (const juce::String& id)
    {
        if (id == "cutoff")        return CUTOFF;
        if (id == "resonance")     return RESONANCE;
        if (id == "envAmount")     return ENVELOPE_AMT;
        if (id == "attack")        return LATK;
        if (id == "decay")         return LDEC;
        if (id == "sustain")       return LSUS;
        if (id == "release")       return LREL;
        if (id == "filterAttack")  return FATK;
        if (id == "filterDecay")   return FDEC;
        if (id == "filterSustain") return FSUS;
        if (id == "filterRelease") return FREL;
        if (id == "detune")        return UDET;
        if (id == "fourPole")      return FOURPOLE;
        return -1;
    }
}

const juce::StringArray& ObxdInstrument::presetNames()
{
    static const juce::StringArray names = [] { juce::StringArray a; for (auto& p : presets) a.add (p.name); return a; }();
    return names;
}

float ObxdInstrument::presetParameter (int index, const juce::String& id, float fallback)
{
    const int p = paramIndex (id);
    if (p < 0 || index < 0 || index >= numPresets) return fallback;
    for (auto& kv : presets[index].values)
        if (kv.first == p) return kv.second;
    ObxdParams defaults;
    return defaults.values[p];
}

struct ObxdInstrument::Impl
{
    SynthEngine engine;
    std::array<float, PARAM_COUNT> current {};            // audio-thread copy

    // Written by the MIDI thread, applied at the start of the next block.
    std::array<std::atomic<float>, PARAM_COUNT> pendingValue;
    std::array<std::atomic<bool>, PARAM_COUNT>  pendingDirty;
    std::atomic<int> pendingPreset { -1 };
    std::atomic<float> level { 0.8f };

    juce::AudioBuffer<float> scratch;

    Impl() { for (auto& d : pendingDirty) d = false; for (auto& v : pendingValue) v = 0.0f; }

    // Mirrors ObxdAudioProcessor::setParameter() in the original plugin.
    void apply (int i, float v)
    {
        current[(size_t) i] = v;
        switch (i)
        {
            case SELF_OSC_PUSH: engine.processSelfOscPush (v); break;
            case PW_ENV_BOTH: engine.processPwEnvBoth (v); break;
            case PW_OSC2_OFS: engine.processPwOfs (v); break;
            case ENV_PITCH_BOTH: engine.processPitchModBoth (v); break;
            case FENV_INVERT: engine.processInvertFenv (v); break;
            case LEVEL_DIF: engine.processLoudnessDetune (v); break;
            case PW_ENV: engine.processPwEnv (v); break;
            case LFO_SYNC: engine.procLfoSync (v); break;
            case ECONOMY_MODE: engine.procEconomyMode (v); break;
            case VAMPENV: engine.procAmpVelocityAmount (v); break;
            case VFLTENV: engine.procFltVelocityAmount (v); break;
            case ASPLAYEDALLOCATION: engine.procAsPlayedAlloc (v); break;
            case BENDLFORATE: engine.procModWheelFrequency (v); break;
            case FOURPOLE: engine.processFourPole (v); break;
            case LEGATOMODE: engine.processLegatoMode (v); break;
            case ENVPITCH: engine.processEnvelopeToPitch (v); break;
            case OSCQuantize: engine.processPitchQuantization (v); break;
            case VOICE_COUNT: engine.setVoiceCount (v); break;
            case BANDPASS: engine.processBandpassSw (v); break;
            case FILTER_WARM: engine.processOversampling (v); break;
            case BENDOSC2: engine.procPitchWheelOsc2Only (v); break;
            case BENDRANGE: engine.procPitchWheelAmount (v); break;
            case NOISEMIX: engine.processNoiseMix (v); break;
            case OCTAVE: engine.processOctave (v); break;
            case TUNE: engine.processTune (v); break;
            case BRIGHTNESS: engine.processBrightness (v); break;
            case MULTIMODE: engine.processMultimode (v); break;
            case LFOFREQ: engine.processLfoFrequency (v); break;
            case LFO1AMT: engine.processLfoAmt1 (v); break;
            case LFO2AMT: engine.processLfoAmt2 (v); break;
            case LFOSINWAVE: engine.processLfoSine (v); break;
            case LFOSQUAREWAVE: engine.processLfoSquare (v); break;
            case LFOSHWAVE: engine.processLfoSH (v); break;
            case LFOFILTER: engine.processLfoFilter (v); break;
            case LFOOSC1: engine.processLfoOsc1 (v); break;
            case LFOOSC2: engine.processLfoOsc2 (v); break;
            case LFOPW1: engine.processLfoPw1 (v); break;
            case LFOPW2: engine.processLfoPw2 (v); break;
            case PORTADER: engine.processPortamentoDetune (v); break;
            case FILTERDER: engine.processFilterDetune (v); break;
            case ENVDER: engine.processEnvelopeDetune (v); break;
            case XMOD: engine.processOsc2Xmod (v); break;
            case OSC2HS: engine.processOsc2HardSync (v); break;
            case OSC2P: engine.processOsc2Pitch (v); break;
            case OSC1P: engine.processOsc1Pitch (v); break;
            case PORTAMENTO: engine.processPortamento (v); break;
            case UNISON: engine.processUnison (v); break;
            case FLT_KF: engine.processFilterKeyFollow (v); break;
            case OSC1MIX: engine.processOsc1Mix (v); break;
            case OSC2MIX: engine.processOsc2Mix (v); break;
            case PW: engine.processPulseWidth (v); break;
            case OSC1Saw: engine.processOsc1Saw (v); break;
            case OSC2Saw: engine.processOsc2Saw (v); break;
            case OSC1Pul: engine.processOsc1Pulse (v); break;
            case OSC2Pul: engine.processOsc2Pulse (v); break;
            case VOLUME: engine.processVolume (v); break;
            case UDET: engine.processDetune (v); break;
            case OSC2_DET: engine.processOsc2Det (v); break;
            case CUTOFF: engine.processCutoff (v); break;
            case RESONANCE: engine.processResonance (v); break;
            case ENVELOPE_AMT: engine.processFilterEnvelopeAmt (v); break;
            case LATK: engine.processLoudnessEnvelopeAttack (v); break;
            case LDEC: engine.processLoudnessEnvelopeDecay (v); break;
            case LSUS: engine.processLoudnessEnvelopeSustain (v); break;
            case LREL: engine.processLoudnessEnvelopeRelease (v); break;
            case FATK: engine.processFilterEnvelopeAttack (v); break;
            case FDEC: engine.processFilterEnvelopeDecay (v); break;
            case FSUS: engine.processFilterEnvelopeSustain (v); break;
            case FREL: engine.processFilterEnvelopeRelease (v); break;
            case PAN1: case PAN2: case PAN3: case PAN4:
            case PAN5: case PAN6: case PAN7: case PAN8:
                engine.processPan (v, i - PAN1 + 1); break;
            default: break;
        }
    }

    void loadPreset (int index)
    {
        ObxdParams defaults;                                // original plugin defaults
        for (auto& kv : presets[index].values) defaults.values[kv.first] = kv.second;
        for (int i = 1; i < PARAM_COUNT; ++i)               // skip UNDEFINED
            if (i != MIDILEARN && i != UNLEARN) apply (i, defaults.values[i]);
    }
};

ObxdInstrument::ObxdInstrument() : impl (new Impl) {}
ObxdInstrument::~ObxdInstrument() = default;

void ObxdInstrument::prepare (double sr, int maxBlock)
{
    impl->engine.setSampleRate ((float) sr);
    impl->scratch.setSize (2, maxBlock);
    impl->loadPreset (0);
}

void ObxdInstrument::setParameter (const juce::String& id, float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (id == "level")  { impl->level = v; return; }
    if (id == "preset") { impl->pendingPreset = juce::jlimit (0, numPresets - 1, (int) (v * (float) numPresets)); return; }

    const int i = paramIndex (id);
    if (i >= 0) { impl->pendingValue[(size_t) i] = v; impl->pendingDirty[(size_t) i] = true; }
}

void ObxdInstrument::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    auto& s = *impl;
    const int n = buffer.getNumSamples();

    if (int p = s.pendingPreset.exchange (-1); p >= 0) s.loadPreset (p);
    for (int i = 1; i < PARAM_COUNT; ++i)
        if (s.pendingDirty[(size_t) i].exchange (false)) s.apply (i, s.pendingValue[(size_t) i]);

    s.scratch.setSize (2, n, false, false, true);
    float* L = s.scratch.getWritePointer (0);
    float* R = s.scratch.getWritePointer (1);

    auto it = midi.begin();
    for (int pos = 0; pos < n; ++pos)
    {
        while (it != midi.end() && (*it).samplePosition <= pos)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOn())          s.engine.procNoteOn (m.getNoteNumber(), m.getFloatVelocity());
            else if (m.isNoteOff())    s.engine.procNoteOff (m.getNoteNumber());
            else if (m.isPitchWheel()) s.engine.procPitchWheel ((m.getPitchWheelValue() - 8192) / 8192.0f);
            else if (m.isController())
            {
                if (m.getControllerNumber() == 1)  s.engine.procModWheel (m.getControllerValue() / 127.0f);
                if (m.getControllerNumber() == 64) { if (m.getControllerValue() >= 64) s.engine.sustainOn(); else s.engine.sustainOff(); }
                if (m.getControllerNumber() == 123 || m.getControllerNumber() == 120) s.engine.allNotesOff();
            }
            ++it;
        }
        L[pos] = 0.0f; R[pos] = 0.0f;
        s.engine.processSample (L + pos, R + pos);
    }

    const float g = s.level.load();
    buffer.addFrom (0, 0, s.scratch, 0, 0, n, g);
    if (buffer.getNumChannels() > 1) buffer.addFrom (1, 0, s.scratch, 1, 0, n, g);
}
