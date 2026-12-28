#pragma once

#include <Audio/OscillatorLayerState.h>

#include "ParameterEdits.h"

class CycleOscillatorDocument;
class EffectParameterState;
class IrModellerState;
class ModulationService;
class SynthAudioSource;
class WaveshaperState;

namespace juce {
    class CriticalSection;
}

namespace CycleQt::EngineParameterModels {

// Literal owner-to-scalar bindings. Owners retain acceptance, DSP and locking
// policy; setters return after releasing command locks, before session publication.
ParameterEdits::Model directEffectParameters(EffectParameterState& owner, juce::CriticalSection& audioLock);
ParameterEdits::Model waveshaperParameters(WaveshaperState& owner, juce::CriticalSection& audioLock);
ParameterEdits::Model irModellerParameters(IrModellerState& owner, juce::CriticalSection& audioLock);
ParameterEdits::Model oscillatorParameters(CycleOscillatorDocument& owner, SynthAudioSource& source);
ParameterEdits::Model utilityParameters(ModulationService& owner);
ParameterEdits::Model sourceLayerParameters(OscillatorLayerState& owner, std::function<int()> currentGroup,
        std::function<void(const OscillatorLayerState::Target&)> bound,
        std::function<void(const OscillatorLayerState::Target&)> assigned);

}
