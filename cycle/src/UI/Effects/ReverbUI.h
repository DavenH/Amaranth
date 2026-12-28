#pragma once

#include <UI/Widgets/Knob.h>

#include "GuilessEffect.h"
#include "../../Audio/Effects/Reverb.h"
#include "../Presentation/ReverbPresentation.h"

class ReverbUI : public DirectEffectUI {
public:
    ReverbUI(SingletonRepo* repo, ReverbEffect* effect) :
            DirectEffectUI("ReverbUI", "Reverb", repo, *effect, effect->parameters(),
                           EffectTypes::TypeReverb, UpdateSources::SourceNull) {
        for (int index = 0; index < ReverbEffect::numReverbParams; ++index) {
            const auto spec = ReverbPresentation::knob(index, getWidth());
            auto* control = new Knob(repo, index, spec.hint, parameterDefault(index));
            control->setStringFunctions(spec.display, spec.console);
            paramGroup->addSlider(control);
        }
    }

    String getKnobName(int index) const override {
        return ReverbPresentation::knob(index, getWidth()).caption;
    }
};
