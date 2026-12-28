#include <Audio/CycleDsp/LinkedCompressor.h>

#include "Nodes/Compressor/CompressorConfiguration.h"

#include "Graph/NodeParameterMap.h"
#include "Runtime/AudioProcessorFactories.h"
#include "Runtime/AudioProcessContextUtils.h"
#include "Runtime/NodeAudioProcessorSupport.h"

namespace CycleV2 {

CompressorConfiguration::CompressorConfiguration(const std::vector<NodeParameter>& values) {
    const NodeParameterMap parameters(values);
    enabled = parameters.boolValue("enabled", true);
    threshold = jlimit(-60.f, 0.f, parameters.floatValue("threshold", -18.f));
    ratio = jlimit(1.f, 20.f, parameters.floatValue("ratio", 4.f));
    attack = jlimit(0.1f, 100.f, parameters.floatValue("attack", 10.f));
    release = jlimit(10.f, 1000.f, parameters.floatValue("release", 150.f));
    makeup = jlimit(0.f, 24.f, parameters.floatValue("makeup", 0.f));
}

namespace {

class CompressorAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::Compressor; }

    void prepareExecution(const AudioExecutionSpec& spec) override {
        compressor.prepare(spec.sampleRate, (int) spec.maximumFrameCount);
    }

    void adoptConfiguration(const PublishedNodeConfiguration& published) override {
        const auto configuration = std::dynamic_pointer_cast<const CompressorConfiguration>(published.value);
        const bool nextEnabled = configuration != nullptr && configuration->enabled;
        if (enabled != nextEnabled) {
            compressor.reset();
        }
        enabled = nextEnabled;
        if (configuration == nullptr) {
            return;
        }
        compressor.configure(configuration->threshold, configuration->ratio, configuration->attack,
                configuration->release, configuration->makeup);
    }

    void process(AudioProcessContext& context) override {
        auto* input = inputAt(context, 0);
        if (!enabled || input == nullptr) {
            if (input == nullptr) {
                compressor.reset();
            }
            processPassthrough(context);
            return;
        }
        auto output = makeOutputPayload(context, 0);
        output.channelLayout = input->channelLayout;
        output.domain = input->domain;
        copyPayloadBlockExpandingScalars(output, *input, context.frameCount);
        compressor.process(output.block.samples.data(),
                output.isStereo() ? output.secondaryBlock.samples.data() : nullptr, (int) context.frameCount);
        publishSingleOutput(context, std::move(output));
    }

private:
    bool enabled { true };
    CycleDsp::LinkedCompressor compressor;
};

}

std::unique_ptr<NodeAudioProcessor> createCompressorAudioProcessor() {
    return std::make_unique<CompressorAudioProcessor>();
}

}
