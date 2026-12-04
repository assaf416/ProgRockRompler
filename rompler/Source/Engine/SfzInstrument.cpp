#include "SfzInstrument.h"

#if ROMPLER_HAS_SFIZZ
 #include <sfizz.hpp>

struct SfzInstrument::Impl
{
    sfz::Sfizz synth;
    juce::AudioBuffer<float> scratch;
};

SfzInstrument::SfzInstrument (const juce::File& f) : impl (new Impl), file (f)
{
    impl->synth.loadSfzFile (f.getFullPathName().toStdString());
}

SfzInstrument::~SfzInstrument() = default;

void SfzInstrument::prepare (double sr, int maxBlock)
{
    sampleRate = sr;
    impl->synth.setSampleRate ((float) sr);
    impl->synth.setSamplesPerBlock (maxBlock);
    impl->scratch.setSize (2, maxBlock);
}

void SfzInstrument::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    const int octaveShift = (juce::roundToInt (octave.load() * 4.0f) - 2) * 12;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int  t = meta.samplePosition;
        if (m.isNoteOn())
        {
            const int k = m.getNoteNumber();
            const int shifted = juce::jlimit (0, 127, k + octaveShift);
            noteShift[k] = shifted - k;
            impl->synth.noteOn (t, shifted, (uint8_t) m.getVelocity());
        }
        else if (m.isNoteOff())
        {
            const int k = m.getNoteNumber();
            impl->synth.noteOff (t, juce::jlimit (0, 127, k + noteShift[k]), (uint8_t) m.getVelocity());
            noteShift[k] = 0;
        }
        else if (m.isController())      impl->synth.cc      (t, m.getControllerNumber(), (uint8_t) m.getControllerValue());
        else if (m.isPitchWheel())      impl->synth.pitchWheel (t, m.getPitchWheelValue() - 8192);
    }

    impl->scratch.setSize (2, n, false, false, true);
    float* out[2] = { impl->scratch.getWritePointer (0), impl->scratch.getWritePointer (1) };
    impl->synth.renderBlock (out, (size_t) n, 1);      // 1 = one stereo output pair

    // drive -> tremolo (skipped entirely when both are off and have settled)
    const float driveTarget = drive.load(), depthTarget = tremDepth.load();
    if (driveTarget > 0.0f || depthTarget > 0.0f || driveSmoothed > 0.001f || depthSmoothed > 0.001f)
    {
        const double rateHz = 0.5 + (double) tremRate.load() * 7.5;        // 0.5 .. 8 Hz
        const double inc = juce::MathConstants<double>::twoPi * rateHz / sampleRate;
        float* l = impl->scratch.getWritePointer (0);
        float* r = impl->scratch.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            driveSmoothed += (driveTarget - driveSmoothed) * 0.002f;
            depthSmoothed += (depthTarget - depthSmoothed) * 0.002f;
            if (driveSmoothed > 0.001f)
            {
                const float pre = 1.0f + driveSmoothed * 7.0f;
                const float norm = std::pow (pre, -0.7f);       // keeps the loudness roughly constant
                l[i] = std::tanh (l[i] * pre) * norm;
                r[i] = std::tanh (r[i] * pre) * norm;
            }
            const float lfo = 0.5f * (1.0f + (float) std::sin (tremPhase));     // 0..1
            const float gain = 1.0f - depthSmoothed * 0.8f * lfo;
            l[i] *= gain;
            r[i] *= gain;
            tremPhase += inc;
            if (tremPhase > juce::MathConstants<double>::twoPi) tremPhase -= juce::MathConstants<double>::twoPi;
        }
    }

    const float g = level.load();
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        buffer.addFrom (c, 0, impl->scratch, juce::jmin (c, 1), 0, n, g);
}

#else  // ---- fallback without sfizz --------------------------------------
 #include "SineInstrument.h"

struct SfzInstrument::Impl { SineInstrument sine; };

SfzInstrument::SfzInstrument (const juce::File& f) : impl (new Impl), file (f) {}
SfzInstrument::~SfzInstrument() = default;
void SfzInstrument::prepare (double sr, int b)  { impl->sine.prepare (sr, b); }
void SfzInstrument::process (juce::AudioBuffer<float>& b, const juce::MidiBuffer& m) { impl->sine.process (b, m); }
#endif

void SfzInstrument::setParameter (const juce::String& id, float v)
{
    if      (id == "level")     level = v;
    else if (id == "octave")    octave = v;
    else if (id == "drive")     drive = v;
    else if (id == "tremDepth") tremDepth = v;
    else if (id == "tremRate")  tremRate = v;
   #if ! ROMPLER_HAS_SFIZZ
    impl->sine.setParameter (id, v);
   #endif
}
