#pragma once

#include <JuceHeader.h>

#include "Graph/NodeGraph.h"

namespace CycleV2 {

class OutputScaleControlRenderer {
public:
    static juce::String valueText(PortDomain domain, float value);
    static void draw(juce::Graphics& graphics, juce::Rectangle<float> bounds, PortDomain domain, float value);
};

}
