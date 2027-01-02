#include <Array/VecOps.h>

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

Processor::Processor(int count, std::vector<Control> specs, std::vector<DialGroup> groups) :
        AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                .withOutput("Output", AudioChannelSet::stereo(), true))
    ,   columns(count)
    ,   controls(std::move(specs))
    ,   dialGroups(std::move(groups))
    ,   state(*this, nullptr, Identifier(AMARANTH_EFFECT_STATE_TYPE), layout(controls)) {
    for (auto& control : controls) {
        state.addParameterListener(control.id, this);
        parameters.push_back(state.getRawParameterValue(control.id));
    }
}

bool Processor::isBusesLayoutSupported(const BusesLayout& buses) const {
    return buses.getMainInputChannelSet() == AudioChannelSet::stereo()
            && buses.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void Processor::prepareLatency(int frames, int latency) {
    delayed.setSize(2, latency + jmax(1, frames));
    delayed.clear();
    setLatencySamples(latency);
}

dsp::AudioBlock<const float> Processor::delayedInput(int frames) const {
    return dsp::AudioBlock<const float>(delayed).getSubBlock(0, frames);
}

void Processor::processBlockBypassed(AudioBuffer<float>& audio, MidiBuffer&) {
    if (getLatencySamples() > 0) {
        processBlocks(audio, true);
    }
}

void Processor::processBlock(AudioBuffer<float>& audio, MidiBuffer&) {
    ScopedNoDenormals guard;
    if (audio.getNumSamples() == 0) {
        return;
    }
    processBlocks(audio, false);
    const float measured = audio.getMagnitude(0, audio.getNumSamples());
    peak.store(jmax(measured, peak.load()));
}

void Processor::processBlocks(AudioBuffer<float>& audio, bool bypassed) {
    const int latency = getLatencySamples();
    const int capacity = latency > 0 ? delayed.getNumSamples() - latency : jmax(1, getBlockSize());
    for (int offset = 0; offset < audio.getNumSamples(); offset += capacity) {
        const int frames = jmin(capacity, audio.getNumSamples() - offset);
        AudioBuffer<float> part(audio.getArrayOfWritePointers(), 2, offset, frames);
        if (latency == 0) {
            process(part);
            continue;
        }

        // The same integer delay supplies host bypass and the insert's dry mix.
        for (int ch : { 0, 1 }) {
            delayed.copyFrom(ch, latency, part, ch, 0, frames);
        }
        if (bypassed) {
            dsp::AudioBlock<float>(part).copyFrom(delayedInput(frames));
        } else {
            process(part);
        }
        for (int ch : { 0, 1 }) {
            Buffer<float> history(delayed, ch);
            VecOps::move(history.section(frames, latency), history.withSize(latency));
        }
    }
}

Processor::~Processor() {
    for (auto& control : controls) {
        state.removeParameterListener(control.id, this);
    }
}

void Processor::program(String name, SettingsList values, std::initializer_list<ValueTree> models) {
    auto tree = state.copyState();
    for (const auto& [id, value] : values) {
        auto item = tree.getChildWithProperty("id", id);
        jassert(item.isValid());
        item.setProperty("value", value, nullptr);
    }
    for (auto& model : models) {
        tree.appendChild(model.createCopy(), nullptr);
    }
    tree.setProperty("program", getNumPrograms(), nullptr);
    tree.setProperty("preset", name, nullptr);
    programs.push_back(tree);
}

const String Processor::getProgramName(int index) {
    return isPositiveAndBelow(index, getNumPrograms()) ? programs[index]["preset"].toString() : String();
}

String Processor::presetTitle() const {
    return state.state.getProperty("preset", "Default").toString() + (modified ? " *" : "");
}

void Processor::modelChanged() {
    modified = true;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
}

ValueTree Processor::snapshot() {
    auto tree = state.copyState();
    tree.setProperty("modified", modified.load(), nullptr);
    appendState(tree);
    return tree;
}

void Processor::recall(ValueTree tree) {
    migrateState(tree);
    restoreState(tree);
    current = jlimit(0, getNumPrograms() - 1, (int) tree["program"]);
    state.replaceState(tree);
    modified = (bool) tree["modified"];
    updateHostDisplay(ChangeDetails().withProgramChanged(true).withNonParameterStateChanged(true));
}

void Processor::setCurrentProgram(int index) {
    if (isPositiveAndBelow(index, getNumPrograms())) {
        recall(programs[index].createCopy());
    }
}

void Processor::compare() {
    auto target = other;
    other = snapshot();
    sideB = !sideB;
    if (target.isValid()) {
        recall(target);
    } else {
        updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    }
}

bool Processor::savePreset(const File& file) {
    auto tree = snapshot();
    tree.setProperty("preset", file.getFileNameWithoutExtension(), nullptr);
    tree.setProperty("modified", false, nullptr);
    if (!tree.createXml()->writeTo(file)) {
        return false;
    }
    state.state.setProperty("preset", tree["preset"], nullptr);
    modified = false;
    updateHostDisplay(ChangeDetails().withNonParameterStateChanged(true));
    return true;
}

bool Processor::loadPreset(const File& file) {
    auto xml = parseXML(file);
    if (!xml || !xml->hasTagName(state.state.getType())) {
        return false;
    }
    auto tree = ValueTree::fromXml(*xml);
    migrateState(tree);
    for (auto& control : controls) {
        if (!tree.getChildWithProperty("id", control.id).hasProperty("value")) {
            return false;
        }
    }
    recall(tree);
    return true;
}

void Processor::getStateInformation(MemoryBlock& data) {
    auto tree = snapshot();
    if (other.isValid()) {
        ValueTree comparison("Comparison", { {"sideB", sideB} });
        comparison.appendChild(other.createCopy(), nullptr);
        tree.appendChild(comparison, nullptr);
    }
    copyXmlToBinary(*tree.createXml(), data);
}

void Processor::setStateInformation(const void* data, int length) {
    auto xml = getXmlFromBinary(data, length);
    if (xml && xml->hasTagName(state.state.getType())) {
        auto tree = ValueTree::fromXml(*xml);
        auto comparison = tree.getChildWithName("Comparison");
        other = comparison.getChildWithName(tree.getType()).createCopy();
        sideB = other.isValid() && (bool) comparison["sideB"];
        tree.removeChild(comparison, nullptr);
        recall(tree);
    }
}

}
