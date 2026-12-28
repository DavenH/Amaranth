#include <cmath>

#include <App/Doc/PresetJson.h>
#include <Audio/CycleDsp/IrModel.h>

#include "IrModellerState.h"

class IrModellerState::RestoreTarget : public ParameterValueCodec::Target {
public:
    explicit RestoreTarget(IrModellerState& state) : state(state) {
    }

    int parameterCount() const override { return parameterSize; }
    double parameterValue(int index) const override { return state.parameterValue(index); }

    void restoreParameter(int index, double value) override {
        state.setParameter(index, value, index == parameterSize - 1);
    }

    void finishedRestoringParameters() override {
    }

private:
    IrModellerState& state;
};

IrModellerState::Snapshot::Snapshot() :
        commands { resetValue(Length), resetValue(Postamp), resetValue(Highpass) } {
}

double IrModellerState::Snapshot::parameterValue(int index) const {
    return juce::isPositiveAndBelow(index, parameterSize)
            ? juce::jlimit(0.0, 1.0, commands[static_cast<size_t>(index)]) : 0.0;
}

juce::var IrModellerState::Snapshot::writeJSON() const {
    auto object = PresetJson::object();
    object->setProperty("enabled", enabled);
    object->setProperty("waveLoaded", waveLoaded);
    object->setProperty("wavePath", wavePath);
    object->setProperty("knobs", ParameterValueCodec::writeJSON(*this));
    return PresetJson::toVar(object);
}

void IrModellerState::Snapshot::writeXML(juce::XmlElement* registry) const {
    auto* effect = registry->createNewChildElement("IrModellerUI");
    ParameterValueCodec::writeXML(*effect, *this);
    effect->setAttribute("enabled", enabled);
    effect->setAttribute("waveLoaded", waveLoaded);
    effect->setAttribute("wavePath", wavePath);
}

IrModellerState::IrModellerState(Sink& sink, juce::CriticalSection& commandLock) :
        sink        (sink)
    ,   commandLock (&commandLock) {
}

void IrModellerState::bindCommandLock(juce::CriticalSection& lock) {
    commandLock = &lock;
}

IrModellerState::Change IrModellerState::setParameter(int index, double value, bool doFurtherUpdate) {
    if (!juce::isPositiveAndBelow(index, parameterSize) || !std::isfinite(value)) {
        return {};
    }
    const juce::ScopedLock command(*commandLock);
    bool changed;
    {
        const juce::ScopedLock state(stateMutex);
        auto& stored = values.commands[static_cast<size_t>(index)];
        changed = stored != value;
        stored = value;
        if (changed) {
            ++values.revision;
        }
    }
    // Preparation may allocate. Only the accepted command belongs to the snapshot gate;
    // applied resources remain ordered by the audio/command lock.
    return { true, changed, sink.applyParameter(index, value, doFurtherUpdate) };
}

bool IrModellerState::setEnabled(bool value) {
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

void IrModellerState::setWavePath(const juce::String& path) {
    const juce::ScopedLock command(*commandLock);
    const juce::ScopedLock state(stateMutex);
    if (values.wavePath != path) {
        values.wavePath = path;
        ++values.revision;
    }
}

void IrModellerState::setWaveLoaded(bool loaded) {
    const juce::ScopedLock state(stateMutex);
    if (values.waveLoaded != loaded) {
        values.waveLoaded = loaded;
        waveLoaded.store(loaded, std::memory_order_relaxed);
        ++values.revision;
    }
}

bool IrModellerState::desiredEnabled() const {
    return enabled.load(std::memory_order_relaxed);
}

bool IrModellerState::isWaveLoaded() const {
    return waveLoaded.load(std::memory_order_relaxed);
}

double IrModellerState::commandValue(int index) const {
    const juce::ScopedLock state(stateMutex);
    return juce::isPositiveAndBelow(index, parameterSize)
            ? values.commands[static_cast<size_t>(index)] : 0.0;
}

double IrModellerState::parameterValue(int index) const {
    return juce::jlimit(0.0, 1.0, commandValue(index));
}

double IrModellerState::resetValue(int index) {
    return index == Length ? CycleDsp::irImpulseLengthValue(256) : 0.0;
}

IrModellerState::Snapshot IrModellerState::snapshot() const {
    // Fixed values and a ref-counted String copy; codecs allocate after this gate.
    const juce::ScopedLock state(stateMutex);
    return values;
}

juce::var IrModellerState::writeJSON() const {
    return snapshot().writeJSON();
}

bool IrModellerState::readJSON(const juce::var& object) {
    if (PresetJson::getObject(object) == nullptr) {
        return false;
    }
    setParameter(Highpass, 0.0);
    setEnabled(PresetJson::boolProperty(object, "enabled", false));
    RestoreTarget target(*this);
    (void) ParameterValueCodec::readJSON(PresetJson::property(object, "knobs"), target);
    if (PresetJson::boolProperty(object, "waveLoaded", false)) {
        const auto path = PresetJson::stringProperty(object, "wavePath");
        if (juce::File(path).existsAsFile()) {
            (void) sink.restoreWaveFile(path);
        }
    }
    return true;
}

void IrModellerState::writeXML(juce::XmlElement* registry) const {
    snapshot().writeXML(registry);
}

bool IrModellerState::readXML(const juce::XmlElement* registry) {
    if (const auto* effect = registry->getChildByName("IrModellerUI")) {
        setParameter(Highpass, 0.0);
        setEnabled(effect->getBoolAttribute("enabled"));
        RestoreTarget target(*this);
        (void) ParameterValueCodec::readXML(*effect, target);
        if (effect->getBoolAttribute("waveLoaded", false)) {
            const auto path = effect->getStringAttribute("wavePath");
            if (!juce::File(path).existsAsFile() || sink.restoreWaveFile(path) < 0) {
                juce::Logger::writeToLog("Failed to load impulse response file: " + path);
            }
        }
    }
    return true;
}
