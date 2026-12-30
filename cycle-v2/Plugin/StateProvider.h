#pragma once

#include "JuceHeader.h"

namespace CycleV2 {

class PluginParameters;

// Only the service is reference-counted by foreign callers. The processor
// disconnects it before destroying any state it can read.
class StateProvider final : public juce::VST3ClientExtensions {
public:
    using Capture = std::function<juce::var(bool lastCapture)>;

    StateProvider(PluginParameters&, Capture);
    ~StateProvider() override;
    int32_t queryIAudioProcessor(const Steinberg::TUID, void**) override;

private:
    class Service;
    Service* service;
    JUCE_DECLARE_NON_COPYABLE(StateProvider)
};

}
