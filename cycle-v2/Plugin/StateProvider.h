#pragma once

#include "JuceHeader.h"

namespace CycleV2 {

class PluginParameters;
class GraphDocument;

// Only the service is reference-counted by foreign callers. The processor
// disconnects it before destroying any state it can read.
class StateProvider final : public juce::VST3ClientExtensions {
public:
    struct Snapshot {
        juce::var state;
        juce::var position;
    };
    using Capture = std::function<Snapshot(bool lastCapture)>;
    using Document = std::function<std::shared_ptr<const GraphDocument>()>;

    StateProvider(PluginParameters&, Capture, Document);
    ~StateProvider() override;
    int32_t queryIAudioProcessor(const Steinberg::TUID, void**) override;

private:
    class Service;
    Service* service;
    JUCE_DECLARE_NON_COPYABLE(StateProvider)
};

}
