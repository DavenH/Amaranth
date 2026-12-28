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
        state.addParameterListener(control.id, this);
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
    auto previous = snapshot();
    sideB = !sideB;
    recall(other.isValid() ? other : programs.front().createCopy());
    other = previous;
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
    for (auto& control : controls) {
        if (!tree.getChildWithProperty("id", control.id).hasProperty("value")) {
            return false;
        }
    }
    recall(tree);
    return true;
}

void Processor::getStateInformation(MemoryBlock& data) {
    copyXmlToBinary(*snapshot().createXml(), data);
}

void Processor::setStateInformation(const void* data, int length) {
    auto xml = getXmlFromBinary(data, length);
    if (xml && xml->hasTagName(state.state.getType())) {
        other = {};
        sideB = false;
        recall(ValueTree::fromXml(*xml));
    }
}

}
