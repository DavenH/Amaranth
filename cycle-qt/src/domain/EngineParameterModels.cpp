#include <App/CycleOscillatorDocument.h>
#include <Audio/Effects/EffectParameterState.h>
#include <Audio/Effects/IrModellerState.h>
#include <Audio/Effects/WaveshaperState.h>
#include <Audio/ModulationService.h>
#include <Audio/SynthAudioSource.h>

#include "EngineParameterModels.h"

namespace CycleQt::EngineParameterModels {

ParameterEdits::Model directEffectParameters(EffectParameterState& owner, juce::CriticalSection& audioLock) {
    return {
        owner.parameterCount(),
        [&owner](int index) { return owner.commandValue(index); },
        [&owner, &audioLock](int index, double value) {
            const juce::ScopedLock command(audioLock);
            const auto change = owner.setParameter(index, value, true);
            return ParameterEdits::Change { change.accepted, change.targetChanged };
        }
    };
}

ParameterEdits::Model waveshaperParameters(WaveshaperState& owner, juce::CriticalSection& audioLock) {
    return {
        owner.parameterCount(),
        [&owner](int index) { return owner.commandValue(index); },
        [&owner, &audioLock](int index, double value) {
            const juce::ScopedLock command(audioLock);
            const double before = owner.commandValue(index);
            // The owner's bool is DSP significance, not command acceptance.
            owner.setParameter(index, value, true);
            const double after = owner.commandValue(index);
            const bool accepted = index >= 0 && index < owner.parameterCount() && after == value;
            return ParameterEdits::Change { accepted, accepted && after != before };
        }
    };
}

ParameterEdits::Model irModellerParameters(IrModellerState& owner, juce::CriticalSection& audioLock) {
    return {
        owner.parameterCount(),
        [&owner](int index) { return owner.commandValue(index); },
        [&owner, &audioLock](int index, double value) {
            const juce::ScopedLock command(audioLock);
            const auto change = owner.setParameter(index, value, true);
            return ParameterEdits::Change { change.accepted, change.targetChanged };
        }
    };
}

ParameterEdits::Model oscillatorParameters(CycleOscillatorDocument& owner, SynthAudioSource& source) {
    return {
        CycleOscillatorDocument::numParameters,
        [&owner](int index) { return owner.commandValue(index); },
        [&owner, &source](int index, double value) {
            const bool accepted = owner.setParameter(index, value);
            if (accepted && index == CycleOscillatorDocument::Speed) {
                source.updateTempoScale();
            }
            return ParameterEdits::Change { accepted, accepted };
        }
    };
}

ParameterEdits::Model utilityParameters(ModulationService& owner) {
    return {
        ModulationService::utilityCount,
        [&owner](int index) { return owner.utilityValue(index); },
        [&owner](int index, double value) {
            // ParameterEdits validates UI input; inverse/replay preserves the
            // real command, including a restored value outside the UI range.
            owner.setUtilityValue(index, value);
            return ParameterEdits::Change { true, true };
        }
    };
}

ParameterEdits::Model sourceLayerParameters(OscillatorLayerState& owner, std::function<int()> currentGroup,
        std::function<void(const OscillatorLayerState::Target&)> bound,
        std::function<void(const OscillatorLayerState::Target&)> assigned) {
    return { 2, {}, {},
        [&owner, currentGroup, bound, assigned](int index) -> std::optional<ParameterEdits::Binding> {
            const auto state = owner.snapshot(currentGroup());
            if (!state.valid() || index < 0 || index > 1 || (index == 1 && !state.rangeApplicable)) {
                return {};
            }
            const auto target = state.target;
            const auto parameter = index == 0 ? OscillatorLayerState::Parameter::Pan : OscillatorLayerState::Parameter::Range;
            bound(target);
            return ParameterEdits::Binding {
                [&owner, target, parameter] { return owner.parameterValue(target, parameter); },
                [&owner, target, parameter, assigned](double value) {
                    const auto change = owner.setParameter(target, parameter, value);
                    if (change.accepted && change.targetChanged) {
                        assigned(target);
                    }
                    return ParameterEdits::Change { change.accepted, change.targetChanged };
                },
                [&owner, target, currentGroup] { return target.group == currentGroup() && owner.isCurrentTarget(target); }
            };
        }
    };
}

}
