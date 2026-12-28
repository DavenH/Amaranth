#include <cmath>

#include <App/Doc/PresetJson.h>

#include "WaveshaperState.h"

class WaveshaperState::RestoreTarget : public ParameterValueCodec::Target {
public:
    explicit RestoreTarget(WaveshaperState& state) : state(state) {
    }

    int parameterCount() const override { return parameterSize; }
    double parameterValue(int index) const override { return state.parameterValue(index); }

    void restoreParameter(int index, double value) override {
        state.setParameter(index, value, index == parameterSize - 1);
    }

    void finishedRestoringParameters() override {
    }

private:
    WaveshaperState& state;
};

double WaveshaperState::Snapshot::parameterValue(int index) const {
    return juce::isPositiveAndBelow(index, parameterSize)
            ? juce::jlimit(0.0, 1.0, commands[static_cast<size_t>(index)]) : 0.0;
}

juce::var WaveshaperState::Snapshot::writeJSON() const {
    auto object = PresetJson::object();
    object->setProperty("enabled", enabled);
    object->setProperty("oversampleFactor", oversampleFactor);
    object->setProperty("knobs", ParameterValueCodec::writeJSON(*this));
    return PresetJson::toVar(object);
}

void WaveshaperState::Snapshot::writeXML(juce::XmlElement* registry) const {
    auto* effect = registry->createNewChildElement("WaveshaperUI");
    ParameterValueCodec::writeXML(*effect, *this);
    effect->setAttribute("enabled", enabled);
    effect->setAttribute("oversampleFactor", oversampleFactor);
}

WaveshaperState::WaveshaperState(Sink& sink, juce::CriticalSection& commandLock) :
        sink        (sink)
    ,   commandLock (&commandLock) {
}

void WaveshaperState::bindCommandLock(juce::CriticalSection& lock) {
    commandLock = &lock;
}

bool WaveshaperState::setParameter(int index, double value, bool doFurtherUpdate) {
    if (!juce::isPositiveAndBelow(index, parameterSize) || !std::isfinite(value)) {
        return false;
    }
    const juce::ScopedLock command(*commandLock);
    const juce::ScopedLock state(stateMutex);
    auto& stored = values.commands[static_cast<size_t>(index)];
    if (stored != value) {
        stored = value;
        ++values.revision;
    }
    return sink.applyParameter(index, value, doFurtherUpdate);
}

bool WaveshaperState::setEnabled(bool value) {
    const juce::ScopedLock command(*commandLock);
    const juce::ScopedLock state(stateMutex);
    if (values.enabled == value) {
        return false;
    }
    values.enabled = value;
    enabled.store(value, std::memory_order_relaxed);
    ++values.revision;
    return true;
}

bool WaveshaperState::setOversampleFactor(int factor) {
    const juce::ScopedLock command(*commandLock);
    const juce::ScopedLock state(stateMutex);
    if (values.oversampleFactor != factor) {
        values.oversampleFactor = factor;
        ++values.revision;
    }
    // Reapplying a stored factor retains the original filter-preparation cadence.
    sink.applyOversampleFactor(factor);
    return true;
}

bool WaveshaperState::isEnabled() const {
    return enabled.load(std::memory_order_relaxed);
}

int WaveshaperState::oversampleFactor() const {
    const juce::ScopedLock state(stateMutex);
    return values.oversampleFactor;
}

double WaveshaperState::parameterValue(int index) const {
    return juce::jlimit(0.0, 1.0, commandValue(index));
}

double WaveshaperState::commandValue(int index) const {
    const juce::ScopedLock state(stateMutex);
    return juce::isPositiveAndBelow(index, parameterSize)
            ? values.commands[static_cast<size_t>(index)] : 0.0;
}

double WaveshaperState::resetValue(int index) {
    return juce::isPositiveAndBelow(index, parameterSize) ? 0.5 : 0.0;
}

std::uint64_t WaveshaperState::revision() const {
    const juce::ScopedLock state(stateMutex);
    return values.revision;
}

WaveshaperState::Snapshot WaveshaperState::snapshot() const {
    const juce::ScopedLock state(stateMutex);
    return values;
}

juce::var WaveshaperState::writeJSON() const {
    return snapshot().writeJSON();
}

bool WaveshaperState::readJSON(const juce::var& object) {
    if (PresetJson::getObject(object) == nullptr) {
        return false;
    }
    setEnabled(PresetJson::boolProperty(object, "enabled", false));
    setOversampleFactor(PresetJson::intProperty(object, "oversampleFactor", 1));
    RestoreTarget target(*this);
    return ParameterValueCodec::readJSON(PresetJson::property(object, "knobs"), target);
}

void WaveshaperState::writeXML(juce::XmlElement* registry) const {
    snapshot().writeXML(registry);
}

bool WaveshaperState::readXML(const juce::XmlElement* registry) {
    const auto* effect = registry->getChildByName("WaveshaperUI");
    if (effect == nullptr) {
        return false;
    }
    setEnabled(effect->getBoolAttribute("enabled", false));
    setOversampleFactor(effect->getIntAttribute("oversampleFactor", 1));
    RestoreTarget target(*this);
    (void) ParameterValueCodec::readXML(*effect, target);
    return true;
}
