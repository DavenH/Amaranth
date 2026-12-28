#include <UI/Widgets/Knob.h>

#include "DelayUI.h"
#include "../../Audio/Effects/Delay.h"
#include "../Presentation/DelayPresentation.h"

DelayUI::DelayUI(SingletonRepo* repo, CycDelay* effect) :
        DirectEffectUI("DelayUI", "Delay", repo, *effect, effect->parameters(), EffectTypes::TypeDelay) {
    for (int index = 0; index < CycDelay::numDelayParams; ++index) {
        const auto spec = DelayPresentation::knob(index, getWidth());
        auto* control = new Knob(repo, index, spec.hint, parameterDefault(index));
        control->setStringFunctions(spec.display, spec.console);
        paramGroup->addSlider(control);
    }
}

String DelayUI::getKnobName(int index) const {
    return DelayPresentation::knob(index, getWidth()).caption;
}
