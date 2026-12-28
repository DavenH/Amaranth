#include <stdexcept>

#include <App/SingletonRepo.h>
#include <UI/Widgets/Knob.h>

#include "EqualizerUI.h"
#include "../../Audio/Effects/AudioEffect.h"
#include "../../Audio/Effects/Equalizer.h"
#include "../Presentation/EqualizerPresentation.h"

EqualizerUI::EqualizerUI(SingletonRepo* repo, Equalizer* effect) :
        DirectEffectUI("EqualizerUI", "EQ", repo, *effect, effect->parameters(),
                       EffectTypes::TypeEqualizer, UpdateSources::SourceEqualizer)
    ,   equalizer(effect) {
    for (int index = 0; index < Equalizer::numParams; ++index) {
        const auto spec = knobPresentation(index);
        auto* control = new Knob(repo, index, spec.hint, parameterDefault(index));
        control->setStringFunctions(spec.display, spec.console);
        paramGroup->addSlider(control);
    }

    minTitleSize = EqualizerPresentation::minTitleSize;
}

void EqualizerUI::layoutKnobs(Rectangle<int> rect, Array<int>&, int, int) {
    const auto bounds = EqualizerPresentation::knobRects(rect, getHeight());
    for (int band = 0; band < Equalizer::numPartitions; ++band) {
        const int frequencyIndex = band + Equalizer::Band1Freq;
        paramGroup->getKnob<Knob>(band)->setBounds(bounds[band]);
        paramGroup->getKnob<Knob>(frequencyIndex)->setBounds(bounds[frequencyIndex]);
    }
}

String EqualizerUI::getKnobName(int index) const {
    return knobPresentation(index).caption;
}

EffectKnobPresentation::Spec EqualizerUI::knobPresentation(int index) const {
    if (!isPositiveAndBelow(index, Equalizer::numParams)) {
        throw std::out_of_range("EqualizerUI::getKnobName");
    }
    const int band = index % Equalizer::numPartitions;
    return EqualizerPresentation::knob(index, getWidth(), equalizer->getGainTarget(band),
                                      equalizer->getFrequencyTarget(band), getConstant(FreqTensionScale));
}

void EqualizerUI::doLocalUIUpdate() {
    repaint();
}

void EqualizerUI::performUpdate(UpdateType updateType) {
    repaint();
}
