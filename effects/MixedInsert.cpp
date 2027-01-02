#include "MixedInsert.h"

namespace Effects {

static std::vector<Control> withWetMix(std::initializer_list<Control> settings) {
    std::vector<Control> specs(settings);
    specs.push_back({ "wet", "Wet mix", "%", 0, 100, 50 });
    return specs;
}

MixedInsert::MixedInsert(std::initializer_list<Control> settings) :
        Processor((int) settings.size() + 1, withWetMix(settings))
    ,   wet(*state.getRawParameterValue("wet")) {}

void MixedInsert::prepareToPlay(double rate, int frames) {
    frames = jmax(1, frames);
    mixer.prepare({ rate, (uint32) frames, 2 });
    prepareWet(rate, frames);
    reset();
}

void MixedInsert::reset() {
    mixer.setWetMixProportion(wet.load() * 0.01f);
    mixer.reset();
    resetWet();
}

void MixedInsert::process(AudioBuffer<float>& audio) {
    dsp::AudioBlock<float> block(audio);
    mixer.setWetMixProportion(wet.load() * 0.01f);
    mixer.pushDrySamples(block);
    processWet(audio);
    mixer.mixWetSamples(block);
}

}
