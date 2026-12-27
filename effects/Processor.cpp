#include "Processor.h"

namespace Effects {

static AudioProcessorValueTreeState::ParameterLayout layout(const std::vector<Control>& controls) {
    AudioProcessorValueTreeState::ParameterLayout result;
    for (auto& c : controls) {
        if (!c.choices.isEmpty()) {
            result.add(std::make_unique<AudioParameterChoice>(ParameterID(c.id, 1), c.name,
                    c.choices, (int) c.initial));
            continue;
        }
        NormalisableRange<float> range(c.low, c.high, c.step, c.skew);
        result.add(std::make_unique<AudioParameterFloat>(ParameterID(c.id, 1), c.name, range,
                c.initial, AudioParameterFloatAttributes().withLabel(c.unit)));
    }
    return result;
}

Processor::Processor(int count, std::vector<Control> specs) :
        AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                .withOutput("Output", AudioChannelSet::stereo(), true))
    ,   columns(count)
    ,   controls(std::move(specs))
    ,   state(*this, nullptr, Identifier(String(JucePlugin_Name).removeCharacters(" ")), layout(controls)) {
    for (auto& control : controls) {
        parameters.push_back(state.getRawParameterValue(control.id));
    }
}

bool Processor::isBusesLayoutSupported(const BusesLayout& buses) const {
    return buses.getMainInputChannelSet() == AudioChannelSet::stereo()
            && buses.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void Processor::processBlock(AudioBuffer<float>& audio, MidiBuffer&) {
    ScopedNoDenormals guard;
    const int frames = audio.getNumSamples();
    if (frames == 0) {
        return;
    }
    const int capacity = jmax(1, getBlockSize());
    for (int offset = 0; offset < frames; offset += capacity) {
        AudioBuffer<float> part(audio.getArrayOfWritePointers(), 2, offset, jmin(capacity, frames - offset));
        process(part);
    }
    const float measured = audio.getMagnitude(0, frames);
    peak.store(jmax(measured, peak.load()));
}

void Processor::getStateInformation(MemoryBlock& data) {
    auto tree = state.copyState();
    appendState(tree);
    copyXmlToBinary(*tree.createXml(), data);
}

void Processor::setStateInformation(const void* data, int length) {
    auto xml = getXmlFromBinary(data, length);
    if (xml && xml->hasTagName(state.state.getType())) {
        auto tree = ValueTree::fromXml(*xml);
        restoreState(tree);
        state.replaceState(tree);
    }
}

}
