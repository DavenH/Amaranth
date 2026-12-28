#include <stdexcept>

#include "ReverbPresentation.h"
#include "../../Audio/Effects/Reverb.h"

namespace ReverbPresentation {

EffectKnobPresentation::Spec knob(int index, int rowWidth) {
    if (!juce::isPositiveAndBelow(index, ReverbEffect::numReverbParams)) {
        throw std::out_of_range("ReverbUI::getKnobName");
    }

    const bool little = rowWidth < 300;
    const bool superSmall = rowWidth < 200;
    const char* captions[] {
        little ? "sz" : "Size",
        superSmall ? "dmp" : "Damp",
        little ? "wdth" : "Width",
        "HP",
        "Wet"
    };
    const char* hints[] { "Reverb Length", "Damp", "Stereo Width", "Highpass", "Wet Amount" };
    EffectKnobPresentation::Spec result { captions[index], hints[index] };
    if (index == ReverbEffect::Size) {
        result.display = StringFunction().mul(6.f).add(12.f).powRev(2.f).mul(1.f / 44100.f);
        result.console = result.display.withPostString(" seconds").withPrecision(2);
    }
    return result;
}

}
