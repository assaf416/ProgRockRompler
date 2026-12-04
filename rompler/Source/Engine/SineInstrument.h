#pragma once
#include "Instrument.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <atomic>

/** Placeholder instrument so the app makes sound before sfizz/setBfree are wired in. */
class SineInstrument : public Instrument
{
public:
    SineInstrument()
    {
        for (int i = 0; i < 16; ++i) synth.addVoice (new Voice());
        synth.addSound (new Sound());
    }

    void prepare (double sr, int) override { synth.setCurrentPlaybackSampleRate (sr); }

    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override
    {
        juce::AudioBuffer<float> tmp (buffer.getNumChannels(), buffer.getNumSamples());
        tmp.clear();
        synth.renderNextBlock (tmp, midi, 0, tmp.getNumSamples());
        const float g = level.load();
        for (int c = 0; c < buffer.getNumChannels(); ++c)
            buffer.addFrom (c, 0, tmp, c, 0, tmp.getNumSamples(), g);
    }

    void setParameter (const juce::String& id, float v) override { if (id == "level") level = v; }
    juce::String getName() const override { return "Sine (placeholder)"; }

private:
    struct Sound : juce::SynthesiserSound
    {
        bool appliesToNote (int) override    { return true; }
        bool appliesToChannel (int) override { return true; }
    };

    struct Voice : juce::SynthesiserVoice
    {
        bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<Sound*> (s) != nullptr; }

        void startNote (int note, float vel, juce::SynthesiserSound*, int) override
        {
            phase = 0.0; gain = vel * 0.2f; releasing = false;
            delta = juce::MathConstants<double>::twoPi * juce::MidiMessage::getMidiNoteInHertz (note) / getSampleRate();
        }

        void stopNote (float, bool allowTailOff) override
        {
            if (allowTailOff) releasing = true; else { clearCurrentNote(); delta = 0; }
        }

        void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
        {
            if (delta == 0.0) return;
            while (--num >= 0)
            {
                auto s = (float) std::sin (phase) * gain;
                for (int c = 0; c < out.getNumChannels(); ++c) out.addSample (c, start, s);
                phase += delta; ++start;
                if (releasing && (gain *= 0.999f) < 0.0005f) { clearCurrentNote(); delta = 0; break; }
            }
        }

        void pitchWheelMoved (int) override {}
        void controllerMoved (int, int) override {}

        double phase = 0, delta = 0; float gain = 0; bool releasing = false;
    };

    juce::Synthesiser synth;
    std::atomic<float> level { 0.8f };
};
