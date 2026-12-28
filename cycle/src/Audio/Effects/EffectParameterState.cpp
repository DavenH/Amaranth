#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <utility>

#include <App/Doc/PresetJson.h>

#include "EffectParameterState.h"

namespace {
    class EffectRestoreTarget : public ParameterValueCodec::Target {
    public:
        EffectRestoreTarget(EffectParameterState& state, double productVersion) :
                state           (state)
            ,   productVersion  (productVersion) {
        }

        int parameterCount() const override {
            return state.parameterCount();
        }

        double parameterValue(int index) const override {
            return state.parameterValue(index);
        }

        void restoreParameter(int index, double value) override {
            state.overrideRestoredValue(index, value, productVersion);
            state.setParameter(index, value, index == parameterCount() - 1);
        }

        void finishedRestoringParameters() override {
            state.finishRestore();
        }

    private:
        EffectParameterState& state;
        const double productVersion;
    };
}

EffectParameterState::Snapshot::Snapshot(int parameterCount) : count(parameterCount) {
}

int EffectParameterState::Snapshot::parameterCount() const {
    return count;
}

double EffectParameterState::Snapshot::parameterValue(int index) const {
    return juce::isPositiveAndBelow(index, count) ? unitValue(commands[static_cast<size_t>(index)]) : 0.0;
}

juce::var EffectParameterState::Snapshot::writeJSON() const {
    auto object = PresetJson::object();
    object->setProperty("enabled", isEnabled());
    object->setProperty("knobs", ParameterValueCodec::writeJSON(*this));
    return PresetJson::toVar(object);
}

void EffectParameterState::Snapshot::writeXML(juce::XmlElement& effect) const {
    ParameterValueCodec::writeXML(effect, *this);
    effect.setAttribute("enabled", isEnabled());
}

EffectParameterState::EffectParameterState(Sink& sink, juce::String xmlName,
                                           std::vector<double> defaults,
                                           std::vector<double> resetDefaults) :
        sink        (sink)
    ,   xmlName     (std::move(xmlName))
    ,   commands    (std::move(defaults))
    ,   resetValues (resetDefaults.empty() ? commands : std::move(resetDefaults)) {
    if (commands.size() > Snapshot::capacity) {
        throw std::invalid_argument("Direct effect state supports at most ten parameters");
    }
    jassert(resetValues.size() == commands.size());
}

int EffectParameterState::parameterCount() const {
    return static_cast<int>(commands.size());
}

double EffectParameterState::unitValue(double value) {
    return juce::jlimit(0.0, 1.0, value);
}

double EffectParameterState::parameterValue(int index) const {
    return unitValue(commandValue(index));
}

double EffectParameterState::resetValue(int index) const {
    return juce::isPositiveAndBelow(index, parameterCount()) ? resetValues[static_cast<size_t>(index)] : 0.0;
}

double EffectParameterState::commandValue(int index) const {
    const juce::ScopedLock lock(stateMutex);
    return juce::isPositiveAndBelow(index, parameterCount()) ? commands[static_cast<size_t>(index)] : 0.0;
}

std::uint64_t EffectParameterState::revision() const {
    const juce::ScopedLock lock(stateMutex);
    return stateRevision;
}

bool EffectParameterState::isEnabled() const {
    return enabled.load(std::memory_order_relaxed);
}

bool EffectParameterState::setEnabled(bool value) {
    const juce::ScopedLock lock(stateMutex);
    if (enabled.exchange(value, std::memory_order_relaxed) == value) {
        return false;
    }
    ++stateRevision;
    return true;
}

EffectParameterState::Change EffectParameterState::setParameter(int index, double value,
                                                               bool doFurtherUpdate) {
    if (!juce::isPositiveAndBelow(index, parameterCount()) || !std::isfinite(value)) {
        return {};
    }

    const juce::ScopedLock lock(stateMutex);
    auto& command = commands[static_cast<size_t>(index)];
    const bool changed = command != value;
    command = value;
    if (changed) {
        ++stateRevision;
    }
    return { true, changed, sink.applyParameter(index, value, doFurtherUpdate) };
}

EffectParameterState::Snapshot EffectParameterState::snapshot() const {
    Snapshot result(parameterCount());
    {
        const juce::ScopedLock lock(stateMutex);
        std::copy(commands.begin(), commands.end(), result.commands.begin());
        result.enabled = isEnabled();
        result.stateRevision = stateRevision;
    }
    return result;
}

juce::var EffectParameterState::writeJSON() const {
    return snapshot().writeJSON();
}

bool EffectParameterState::readJSON(const juce::var& object, double productVersion) {
    if (PresetJson::getObject(object) == nullptr) {
        return false;
    }

    EffectRestoreTarget target(*this, productVersion);
    (void) ParameterValueCodec::readJSON(PresetJson::property(object, "knobs"), target);
    setEnabled(PresetJson::boolProperty(object, "enabled", false));
    return true;
}

void EffectParameterState::writeXML(juce::XmlElement* registry) const {
    const auto values = snapshot();
    auto* effect = registry->createNewChildElement(xmlName);
    values.writeXML(*effect);
}

bool EffectParameterState::readXML(const juce::XmlElement* registry, double productVersion) {
    EffectRestoreTarget target(*this, productVersion);
    if (const auto* effect = registry->getChildByName(xmlName)) {
        (void) ParameterValueCodec::readXML(*effect, target);
        setEnabled(effect->getBoolAttribute("enabled"));
    } else {
        // Legacy XML resets values, retains enablement and does not finalize a restore.
        for (int index = 0; index < parameterCount(); ++index) {
            setParameter(index, 0.5, index == parameterCount() - 1);
        }
    }
    return true;
}

void EffectParameterState::overrideRestoredValue(int index, double& value, double productVersion) const {
    sink.overrideRestoredParameter(index, value, productVersion);
}

void EffectParameterState::finishRestore() {
    const juce::ScopedLock lock(stateMutex);
    sink.finishedRestoringEffect();
}
