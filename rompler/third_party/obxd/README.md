# Obxd engine (vendored)

The synthesis engine of Obxd by Filatov Vadim (2DaT), https://github.com/2DaT/Obxd (GPL, see LICENSE.txt),
copied from the `Source/Engine` folder of commit 5f8fb31c.

Changes from upstream:
- `juce::float_Pi` / `float_Pi` replaced by `ObxdPi` (the constant no longer exists in JUCE 8).
- `PluginProcessor.h` here is a small shim that supplies the JUCE helpers the engine headers use,
  in place of the original plugin processor and GUI.
