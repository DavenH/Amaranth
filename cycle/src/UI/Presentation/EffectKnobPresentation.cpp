#include "EffectKnobPresentation.h"

namespace EffectKnobPresentation {

juce::String Spec::displayText(double value) {
    return hint.isEmpty() ? juce::String() : display.toString(value);
}

juce::String Spec::consoleText(double value) {
    return hint.isEmpty() ? juce::String() : console.toString(value);
}

juce::String Spec::description(double value) {
    return hint.isEmpty() ? juce::String() : consoleText(value) + " - " + hint;
}

}
