#pragma once

#include <array>

#include "EffectKnobPresentation.h"
#include "../../Audio/Effects/Equalizer.h"

namespace EqualizerPresentation {

inline constexpr int minTitleSize = 45;

// remaining is already reduced by EffectRowPresentation::knobLayout(..., 10).
// Results retain parameter order: gains 0..4, frequencies 5..9.
std::array<juce::Rectangle<int>, Equalizer::numParams> knobRects(
        juce::Rectangle<int> remaining, int rowHeight);

// Captions consume the source band's DSP targets, not normalized or smoothed view values.
EffectKnobPresentation::Spec knob(int index, int rowWidth, double gainTarget,
                                  double frequencyTarget, double frequencyTension);

}
