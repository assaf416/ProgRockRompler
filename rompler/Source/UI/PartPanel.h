#pragma once
#include "Widgets.h"
#include "Services.h"

/** One row on the Perform screen – rack-strip style (56 px tall, full width).
    Shows: KB activity dot + name  |  < sound/preset name >  |  PAN  |  VOL  */
class PartPanel : public juce::Component
{
public:
    PartPanel (Services& services, int partIndex);

    void refresh();
    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    bool learnShown = false;
    void rebuild();
    Part& part() { return services.engine.getPart (index); }

    // Sound / preset navigation (direction: -1 or +1)
    void stepSound (int delta);

    Services& services;
    const int index;
    int builtVersion = -1;
    PartDescriptor desc;

    // Nav buttons
    TouchButton navPrev { "<" }, navNext { ">" };

    // Per-strip sliders
    HSlider volSlider, panSlider;

    // FX slots (type cycle button + depth slider)
    TouchButton fxBtn[2]  { TouchButton ("---"), TouchButton ("---") };
    HSlider     fxSlider[2];

    // Geometry
    juce::Rectangle<int> kbArea, navTextArea;

    juce::String navText;
};
