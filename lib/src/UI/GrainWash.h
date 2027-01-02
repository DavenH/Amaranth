#pragma once

#include <JuceHeader.h>

namespace Amaranth {

juce::Image makeGrainWash();
// Clip to the plot or trace before painting. Small bounds retain the native pigment scale.
void paintPigmentWash(juce::Graphics&, juce::Rectangle<float> bounds, float opacity);
juce::Colour effectPlotAccent(float level);
juce::ColourGradient effectPlotFill(juce::Rectangle<float> area);

}
