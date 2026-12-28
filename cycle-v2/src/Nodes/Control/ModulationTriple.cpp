#include "Nodes/Control/ModulationTriple.h"

#include "Graph/GraphCompiler.h"
#include "Runtime/AudioProcessContextUtils.h"

namespace CycleV2 {

const ModulationSourceConfiguration* modulationSourceFor(
        const GraphExecutionPlan& plan,
        const GraphStepInput& input) {
    if (isPositiveAndBelow(input.sourceBufferIndex, (int) plan.buffers.size())) {
        const auto& buffer = plan.buffers[(size_t) input.sourceBufferIndex];
        const int slot = (int) buffer.defaultModulationSlot - 1;
        const auto triple = std::dynamic_pointer_cast<
                const ModulationTripleConfiguration>(buffer.defaultModulation);
        if (triple != nullptr && isPositiveAndBelow(slot, (int) triple->sources.size())) {
            return &triple->source((size_t) slot, buffer.envelopeModulationProfile);
        }
    }
    if (!isPositiveAndBelow(input.sourceStepIndex, (int) plan.steps.size())) {
        return nullptr;
    }
    const auto& sourceStep = plan.steps[(size_t) input.sourceStepIndex];
    const auto direct = std::dynamic_pointer_cast<
            const ModulationSourceConfiguration>(sourceStep.configuration.value);
    if (direct != nullptr) {
        return direct.get();
    }
    const auto triple = std::dynamic_pointer_cast<
            const ModulationTripleConfiguration>(sourceStep.configuration.value);
    return triple != nullptr
            && isPositiveAndBelow(input.sourceOutputIndex, (int) triple->sources.size())
            ? &triple->sources[(size_t) input.sourceOutputIndex]
            : nullptr;
}

namespace {

class ModulationTripleAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::ModulationTriple; }

    void adoptConfiguration(const PublishedNodeConfiguration& published) override {
        configuration = std::dynamic_pointer_cast<const ModulationTripleConfiguration>(
                published.value);
    }

    void process(AudioProcessContext& context) override {
        context.outputs.clear();
        if (context.workArena != nullptr) {
            context.outputs.reserve(context.workArena->outputCapacity);
        }

        const AudioVoiceContext& voice = processVoice(context);
        for (size_t index = 0; index < 3; ++index) {
            if (!context.captureTraversalGrid
                    && index < context.outputViews.size()
                    && context.outputViews[index] == nullptr) {
                context.outputs.push_back({});
                continue;
            }
            auto output = makeOutputPayload(context, index);
            auto values = payloadBuffer(output, context.frameCount);
            if (configuration == nullptr) {
                values.zero();
            } else {
                ModulationSource::renderAudioBlock(
                        configuration->sources[index],
                        voice,
                        values);
            }
            context.outputs.push_back(std::move(output));
        }
    }

private:
    std::shared_ptr<const ModulationTripleConfiguration> configuration;
};

}

std::shared_ptr<const ModulationTripleConfiguration> buildModulationTripleConfiguration(
        const std::vector<NodeParameter>& parameters) {
    auto configuration = std::make_shared<ModulationTripleConfiguration>();
    configuration->sources = {
            ModulationSource::buildConfiguration(parameters, "yellow", "voiceTime"),
            ModulationSource::buildConfiguration(parameters, "red", "keyScale"),
            ModulationSource::buildConfiguration(parameters, "blue", "modWheel")
    };
    configuration->envelopeSources = {
            ModulationSource::buildConfiguration(parameters, "envelopeYellow", "unmapped"),
            ModulationSource::buildConfiguration(parameters, "envelopeRed", "keyScale"),
            ModulationSource::buildConfiguration(parameters, "envelopeBlue", "modWheel")
    };
    return configuration;
}

std::unique_ptr<NodeAudioProcessor> createModulationTripleAudioProcessor() {
    return std::make_unique<ModulationTripleAudioProcessor>();
}

}
