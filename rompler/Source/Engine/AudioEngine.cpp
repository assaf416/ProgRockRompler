#include "AudioEngine.h"

void AudioEngine::prepare (double sr, int block)
{
    for (auto& p : parts) p.prepare (sr, block);
}

void AudioEngine::process (juce::AudioBuffer<float>& buffer)
{
    buffer.clear();
    for (auto& p : parts) p.process (buffer);
    buffer.applyGain (0.7f);   // headroom for 3 parts
}
