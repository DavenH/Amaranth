#include "DelayPresentation.h"

#include "../../Audio/Effects/Delay.h"

namespace DelayPresentation {

KnobSpec knob(int index, int rowWidth) {
    if (!juce::isPositiveAndBelow(index, CycDelay::numDelayParams)) {
        return {};
    }

    const bool little = rowWidth < 300;
    const bool superSmall = rowWidth < 200;
    const char* captions[] {
        superSmall ? "tm" : "Time",
        superSmall ? "fb" : little ? "Fdbk" : "Feedbk",
        little ? "spn #" : "Spin Len",
        superSmall ? "spn" : "Spin",
        superSmall ? "wet" : "Wet"
    };
    const char* hints[] { "Delay time", "Feedback", "Spin revolution length", "Spin Amount", "Wet Amount" };
    KnobSpec result { captions[index], hints[index] };
    if (index == CycDelay::Time) {
        result.display = StringFunction(1).max(0.15).pow(2.0).mul(4.0);
        result.console = result.display.withPostString(" beats");
    } else if (index == CycDelay::SpinIters) {
        result.display = StringFunction(0).pow(2.0).mul(12).flr().max(1.0);
        result.console = result.display;
    }
    return result;
}

}
