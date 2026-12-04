#pragma once
#include "Instrument.h"
#include <atomic>
#include <array>
#include <memory>

/** Plays an .sfz file through sfizz (pianos, e-pianos, Mellotron layers, sampled synths).
    Without ROMPLER_WITH_SFIZZ it falls back to a sine so the app still runs.

    Parameters (value01):
      "level"       output level
      "octave"      0..1 -> -2..+2 octave shift (0.5 = no shift)
      "drive"       tanh preamp (0 = bypass)
      "tremDepth"   tremolo depth (0 = bypass)
      "tremRate"    tremolo rate 0..1 -> 0.5..8 Hz
      "phaserDepth" 4-stage phaser mix (0 = bypass)
      "phaserRate"  phaser LFO rate 0..1 -> 0.1..4 Hz
      "leslie"      0 = stop, 0.5 = slow (0.8 Hz), 1 = fast (7 Hz) rotary speaker */
class SfzInstrument : public Instrument
{
public:
    explicit SfzInstrument (const juce::File& sfzFile);
    ~SfzInstrument() override;

    void prepare (double sampleRate, int maxBlockSize) override;
    void process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi) override;
    void setParameter (const juce::String& id, float value01) override;
    juce::String getName() const override { return file.getFileNameWithoutExtension(); }

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
    juce::File file;
    std::atomic<float> level { 0.8f };

    // Effects: drive (tanh preamp) → tremolo → phaser → leslie
    std::atomic<float> drive { 0.0f }, tremDepth { 0.0f }, tremRate { 0.4f };
    std::atomic<float> phaserDepth { 0.0f }, phaserRate { 0.3f };
    std::atomic<float> leslieSpeed { 0.0f };   // 0 = stop, 0.5 = slow, 1 = fast
    std::atomic<float> octave { 0.5f };

    int noteShift[128] = {};
    double sampleRate = 44100.0;

    // Tremolo state (audio thread only)
    double tremPhase = 0.0;
    float driveSmoothed = 0.0f, depthSmoothed = 0.0f;

    // Phaser: 4 first-order all-pass stages per channel
    struct AllPass {
        float a = 0.0f, x1 = 0.0f, y1 = 0.0f;
        float process (float x) noexcept
        {
            const float y = a * x + x1 - a * y1;
            x1 = x; y1 = y;
            return y;
        }
    };
    std::array<AllPass, 4> phaserL, phaserR;
    double phaserPhase = 0.0;
    float phaserDepthSmoothed = 0.0f;

    // Leslie (rotary speaker): chorus delay + amplitude tremolo
    static constexpr int kLeslieDelayBuf = 2048;
    std::array<float, kLeslieDelayBuf> leslieDelayL {}, leslieDelayR {};
    int leslieWritePos = 0;
    double lesliePhase = 0.0;
    double leslieCurrentHz = 0.0;
    float leslieSmoothed = 0.0f;
};
