#pragma once

#include <JuceHeader.h>

namespace Amaranth {

juce::Image makeGrainWash();
juce::Colour effectPlotAccent(float level);
juce::ColourGradient effectPlotFill(juce::Rectangle<float> area);

}
