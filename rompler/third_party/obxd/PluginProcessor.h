#pragma once
// Compatibility shim: Obxd's engine headers include "../PluginProcessor.h" only to
// get JUCE's helper functions (jmin, roundToInt, Random...) and the old float_Pi constant.
// This replaces the original plugin processor, which we do not use.
#include <juce_core/juce_core.h>
#include <cmath>
using namespace juce;
static constexpr float ObxdPi = 3.14159265358979323846f;
