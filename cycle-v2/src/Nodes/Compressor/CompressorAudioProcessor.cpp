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
        detector.prepare({ spec.sampleRate, (uint32) spec.maximumFrameCount, 1 });
        leftPeaks.resize(spec.maximumFrameCount);
        rightPeaks.resize(spec.maximumFrameCount);
    }

    void adoptConfiguration(const PublishedNodeConfiguration& published) override {
        const auto configuration = std::dynamic_pointer_cast<const CompressorConfiguration>(published.value);
        const bool nextEnabled = configuration != nullptr && configuration->enabled;
        if (enabled != nextEnabled) {
            detector.reset();
        }
        enabled = nextEnabled;
        if (configuration == nullptr) {
            return;
        }
        detector.setThreshold(configuration->threshold);
        detector.setRatio(configuration->ratio);
        detector.setAttack(configuration->attack);
        detector.setRelease(configuration->release);
        makeup = Decibels::decibelsToGain(configuration->makeup);
    }

    void process(AudioProcessContext& context) override {
        auto* input = inputAt(context, 0);
        if (!enabled || input == nullptr) {
            if (input == nullptr) {
                detector.reset();
            }
            processPassthrough(context);
            return;
        }
        auto output = makeOutputPayload(context, 0);
        output.channelLayout = input->channelLayout;
        output.domain = input->domain;
        copyPayloadBlockExpandingScalars(output, *input, context.frameCount);
        compress(output, context.frameCount);
        publishSingleOutput(context, std::move(output));
    }

private:
    void compress(SignalPayload& output, size_t frameCount) {
        auto* left = output.block.samples.data();
        auto* right = output.isStereo() ? output.secondaryBlock.samples.data() : nullptr;
        jassert(frameCount <= leftPeaks.size());
        Buffer<float> leftLevels(leftPeaks.data(), (int) frameCount);
        Buffer<float>(left, (int) frameCount).copyTo(leftLevels);
        leftLevels.abs();
        if (right != nullptr) {
            Buffer<float> rightLevels(rightPeaks.data(), (int) frameCount);
            Buffer<float>(right, (int) frameCount).copyTo(rightLevels);
            rightLevels.abs();
        }
        for (size_t frame = 0; frame < frameCount; ++frame) {
            // One peak detector drives both channels, preserving the stereo image.
            const float peak = jmax(leftPeaks[frame], right != nullptr ? rightPeaks[frame] : 0.f);
            const float compressed = detector.processSample(0, peak);
            const float gain = (peak > 0.f ? compressed / peak : 1.f) * makeup;
            left[frame] *= gain;
            if (right != nullptr) {
                right[frame] *= gain;
            }
        }
    }

    bool enabled { true };
    float makeup { 1.f };
    dsp::Compressor<float> detector;
    std::vector<float> leftPeaks;
    std::vector<float> rightPeaks;
};

}

std::unique_ptr<NodeAudioProcessor> createCompressorAudioProcessor() {
    return std::make_unique<CompressorAudioProcessor>();
}

}
