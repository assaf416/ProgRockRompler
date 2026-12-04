#include "OrganInstrument.h"
#include <cstring>

#if ROMPLER_HAS_SETBFREE

extern "C" {
 #include "sb_glue.h"
}

namespace
{
    // setBfree control names, in the order of OrganInstrument::pending
    const char* const controlNames[17] = {
        "upper.drawbar16",  "upper.drawbar513", "upper.drawbar8",
        "upper.drawbar4",   "upper.drawbar223", "upper.drawbar2",
        "upper.drawbar135", "upper.drawbar113", "upper.drawbar1",
        "rotary.speed-preset",                                          // 9
        "percussion.enable", "percussion.harmonic",                     // 10, 11
        "percussion.decay",  "percussion.volume",                       // 12, 13
        "vibrato.knob",      "vibrato.upper",                           // 14, 15
        "overdrive.enable" };                                           // 16  (63 or less = clean, 64+ = overdriven)

    // setBfree "rotary.speed-preset" picks the mode with value / 43:
    // 0 = slow, 1 = stop, 2 = fast.
    int leslieToControl (float v01)
    {
        if (v01 < 0.25f) return 50;     // stop
        if (v01 < 0.75f) return 10;     // slow
        return 100;                     // fast
    }
}

struct OrganInstrument::Impl
{
    sb_synth* synth = nullptr;
    double sampleRate = 48000.0;
    juce::AudioBuffer<float> scratch;

    ~Impl() { if (synth) sb_destroy (synth); }
};

OrganInstrument::OrganInstrument() : impl (new Impl)
{
    for (auto& p : pending) p = -1;
}

OrganInstrument::~OrganInstrument() = default;

void OrganInstrument::prepare (double sr, int maxBlock)
{
    if (impl->synth != nullptr) sb_destroy (impl->synth);
    impl->sampleRate = sr;
    impl->synth = sb_create (sr);
    impl->scratch.setSize (2, maxBlock);
    pending[9] = 10;                            // start with Leslie on slow
}

void OrganInstrument::setParameter (const juce::String& id, float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (id == "level") { level = v; return; }
    if (id == "leslie") { pending[9] = leslieToControl (v); return; }

    // switches: setBfree treats a controller value of 64 or more as "on"
    const int sw = v >= 0.5f ? 127 : 0;
    if (id == "percussion")   { pending[10] = sw; return; }
    if (id == "percHarmonic") { pending[11] = sw; return; }       // 127 = 2nd harmonic, 0 = 3rd
    if (id == "percDecay")    { pending[12] = sw; return; }       // 127 = fast
    if (id == "percVolume")   { pending[13] = sw; return; }       // 127 = soft
    if (id == "vibrato")      { pending[15] = sw; return; }
    if (id == "overdrive")    { pending[16] = sw; return; }
    if (id == "vibratoType")  { pending[14] = (int) std::lround (v * 5.0f) * 23; return; }   // knob position = value / 23
    if (id.startsWith ("drawbar"))
    {
        const int i = id.substring (7).getIntValue();
        // setBfree's drawbar controllers are inverted like real drawbars: CC 0 = fully out (8), 127 = in (0).
        if (i >= 0 && i < 9) pending[(size_t) i] = 127 - (int) std::lround (v * 127.0f);
    }
}

void OrganInstrument::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    if (impl->synth == nullptr) return;
    const int n = buffer.getNumSamples();
    impl->scratch.setSize (2, n, false, false, true);
    float* L = impl->scratch.getWritePointer (0);
    float* R = impl->scratch.getWritePointer (1);

    // Apply parameter changes made since the last block.
    for (int i = 0; i < numControls; ++i)
        if (int v = pending[(size_t) i].exchange (-1); v >= 0)
            sb_control (impl->synth, controlNames[i], (unsigned char) v);

    // Render in segments so notes start at their sample position.
    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (pos, n, meta.samplePosition);
        if (t > pos) { sb_render (impl->synth, L + pos, R + pos, (unsigned) (t - pos)); pos = t; }

        const auto m = meta.getMessage();
        const int len = m.getRawDataSize();
        if (len >= 1 && len <= 3 && ! m.isSysEx())
        {
            unsigned char bytes[3] = { 0, 0, 0 };
            std::memcpy (bytes, m.getRawData(), (size_t) len);
            bytes[0] = (unsigned char) (bytes[0] & 0xF0);      // force channel 1
            sb_midi (impl->synth, bytes, (unsigned long) len);
        }
    }
    if (pos < n) sb_render (impl->synth, L + pos, R + pos, (unsigned) (n - pos));

    const float g = level.load();
    buffer.addFrom (0, 0, impl->scratch, 0, 0, n, g);
    if (buffer.getNumChannels() > 1) buffer.addFrom (1, 0, impl->scratch, 1, 0, n, g);
}

#else  // ---- fallback without setBfree --------------------------------
 #include "SineInstrument.h"

struct OrganInstrument::Impl { SineInstrument sine; };

OrganInstrument::OrganInstrument() : impl (new Impl) { for (auto& p : pending) p = -1; }
OrganInstrument::~OrganInstrument() = default;
void OrganInstrument::prepare (double sr, int b) { impl->sine.prepare (sr, b); }
void OrganInstrument::process (juce::AudioBuffer<float>& b, const juce::MidiBuffer& m) { impl->sine.process (b, m); }
void OrganInstrument::setParameter (const juce::String& id, float v) { if (id == "level") impl->sine.setParameter (id, v); }
#endif
