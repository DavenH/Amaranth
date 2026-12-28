#pragma once

#include "JuceHeader.h"

namespace HSliderInput {

// JUCE's original linear-slider wheel recipe. The toolkit supplies wheel units;
// the range retains its original mapping, minimum interval and legal-value snap.
double wheelValue(double value, const juce::NormalisableRange<double>& range,
                  float deltaX, float deltaY, bool reversed);

}
