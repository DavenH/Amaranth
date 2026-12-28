#include <stdexcept>

#include "UnisonPresentation.h"
#include "../../Audio/Effects/Unison.h"

namespace UnisonPresentation {

EffectKnobPresentation::Spec knob(int index, int rowWidth, int maxOrder, int maxDetune) {
    if (!juce::isPositiveAndBelow(index, Unison::numParams)) {
        throw std::out_of_range("UnisonUI::getKnobName");
    }

    const bool little = rowWidth < 300;
    const bool superSmall = rowWidth < 250;
    const char* captions[] {
        superSmall ? "wth" : little ? "wdth" : "Width",
        superSmall ? "pn" : "Pan",
        little ? "phs" : "Phase",
        little ? "ord" : "Order",
        superSmall ? "jtr" : little ? "jttr" : "Jitter",
        "pan",
        superSmall ? "dtn%" : little ? "dtn %" : "dtune %"
    };
    const char* hints[] {
        "Detune Width", "Pan Spread", "Phase", "Unison Order", "Detune/Phase Jitter", "Voice Pan", "Fine Tune"
    };
    EffectKnobPresentation::Spec result { captions[index], hints[index] };
    if (index == Unison::Width) {
        result.display = StringFunction(1).mul(maxDetune);
        result.console = result.display.withPostString(" cents");
    } else if (index == Unison::Order) {
        result.display = StringFunction(0).mul(maxOrder).add(1).min(maxOrder);
        result.console = result.display.withPostString(" voice(s)");
    } else if (index == Unison::Fine) {
        result.display = StringFunction(1).mul(2.f).sub(1.f);
        result.console = result.display.clone().withPrecision(2);
    }
    return result;
}

std::vector<int> parameterIds(bool group) {
    if (group) {
        return { Unison::Width, Unison::PanSpread, Unison::Phase, Unison::Order, Unison::Jitter };
    }
    return { Unison::Width, Unison::Fine, Unison::Pan, Unison::Phase };
}

juce::Colour widthColour(bool group) {
    return group ? juce::Colour::greyLevel(0.65f) : juce::Colour(0.11f, 0.5f, 0.95f, 1.f);
}

juce::Rectangle<int> modeBounds(juce::Rectangle<int>& extraTitle) {
    return extraTitle.removeFromBottom(24).removeFromRight(juce::jmin(68, extraTitle.getWidth()));
}

ExtraRight extraRight(juce::Rectangle<int> remaining, bool group) {
    ExtraRight result { remaining, {}, {} };
    auto& r = result.remaining;
    r.reduce(0, juce::jmax(0, r.getHeight() - 36) / 2);
    if (!group) {
        r.removeFromRight(11);
        result.addRemove = r.removeFromRight(24);
        r.removeFromRight(7);
        result.selector = r.removeFromRight(24);
        // The original negative strip gives 3/6 pixels back to the knobs.
        r.removeFromRight(r.getWidth() < 150 ? -3 : -6);
    }
    return result;
}

}
