#pragma once
#include "Part.h"
#include <array>

/** Three parts (one per keyboard) mixed to a stereo output. */
class AudioEngine
{
public:
    static constexpr int numParts = 3;

    void prepare (double sampleRate, int maxBlockSize);
    void process (juce::AudioBuffer<float>& buffer);

    Part& getPart (int index) { return parts[(size_t) index]; }
    void panic() { for (auto& p : parts) p.panic(); }

private:
    std::array<Part, numParts> parts;
};
