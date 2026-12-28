#include <Array/Buffer.h>

#include <algorithm>
#include <cmath>

#include "Runtime/AudioProcessContextUtils.h"
#include "Runtime/AudioProcessorFactories.h"
#include "Runtime/BinarySignalProcessor.h"
#include "Runtime/NodeAudioProcessorSupport.h"

namespace CycleV2 {

namespace {

constexpr size_t kDefaultTraversalColumns = 8;

void publishImageTraversalGrid(
        SignalPayload& payload,
        size_t columns,
        float level,
        const AudioProcessWorkArena* arena) {
    if (payload.block.samples.empty()) {
        clearTraversalGrid(payload.traversalGrid);
        return;
    }

    const size_t rows = payload.block.samples.size();
    configureTraversalGrid(
            payload.traversalGrid,
            columns,
            rows,
            makeTraversalGridMetadata(
                    payload.domain,
                    columns,
                    rows,
                    TraversalGridAxis::ImageX,
                    TraversalGridAxis::ImageY),
            arena);

    const float rowDenominator = rows > 1 ? (float) (rows - 1) : 1.f;
    const float columnDenominator = columns > 1
            ? (float) (columns - 1)
            : 1.f;

    for (size_t column = 0; column < columns; ++column) {
        const float columnPosition = (float) column / columnDenominator;

        for (size_t row = 0; row < rows; ++row) {
            const float rowPosition = (float) row / rowDenominator;
            payload.traversalGrid.values[column * rows + row]
                    = level * (0.65f * columnPosition + 0.35f * rowPosition);
        }
    }
}

class ImageSourceAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::ImageSource; }

    void adoptConfiguration(const PublishedNodeConfiguration& published) override {
        configuration = std::dynamic_pointer_cast<const SourceNodeConfiguration>(published.value);
    }

    void process(AudioProcessContext& context) override {
        auto output = makeOutputPayload(context, 0);
        if (context.frameCount == 0) {
            publishSingleOutput(context, std::move(output));
            return;
        }

        const float denominator = context.frameCount > 1
                ? (float) (context.frameCount - 1)
                : 1.f;
        const float level = configuration != nullptr
                ? configuration->level
                : 1.f;
        payloadBuffer(output, context.frameCount).ramp(0.f, level / denominator);
        if (output.isStereo()) {
            VecOps::copy(
                    output.block.samples.data(),
                    output.secondaryBlock.samples.data(),
                    (int) context.frameCount);
        }

        if (context.captureTraversalGrid) {
            publishImageTraversalGrid(
                    output,
                    context.traversalColumnCount > 0
                            ? context.traversalColumnCount
                            : std::max(kDefaultTraversalColumns, context.frameCount),
                    level,
                    context.workArena);
            if (output.isStereo()) {
                output.secondaryTraversalGrid = output.traversalGrid;
            }
        }

        publishSingleOutput(context, std::move(output));
    }

private:
    std::shared_ptr<const SourceNodeConfiguration> configuration;
};

class BinaryAudioProcessor final : public NodeAudioProcessor {
public:
    BinaryAudioProcessor(AudioModuleRole role, BinarySignalOperation operation) :
            processorRole(role), operation(operation) {}

    AudioModuleRole role() const override { return processorRole; }

    void prepareExecution(const AudioExecutionSpec& spec) override {
        processor.prepare(spec.maximumFrameCount);
    }

    void process(AudioProcessContext& context) override {
        auto output = makeOutputPayload(context, 0);
        SignalPayload* left = inputAt(context, 0);
        SignalPayload* right = inputAt(context, 1);

        if (operation == BinarySignalOperation::Multiply
                && (left == nullptr || right == nullptr)) {
            clearOutput(context);
            return;
        }

        const SpectralMagnitudeTransfer* leftTransfer = context.magnitudeTransfers.size() > 0
                ? &context.magnitudeTransfers[0]
                : nullptr;
        const SpectralMagnitudeTransfer* rightTransfer = context.magnitudeTransfers.size() > 1
                ? &context.magnitudeTransfers[1]
                : nullptr;
        processor.process(
                output,
                left,
                right,
                operation,
                context.frameCount,
                context.workArena,
                leftTransfer,
                rightTransfer);
        publishSingleOutput(context, std::move(output));
    }

private:
    AudioModuleRole processorRole {};
    BinarySignalOperation operation { BinarySignalOperation::Add };
    BinarySignalProcessor processor;
};

class PassthroughAudioProcessor final : public NodeAudioProcessor {
public:
    explicit PassthroughAudioProcessor(AudioModuleRole role) : processorRole(role) {}

    AudioModuleRole role() const override { return processorRole; }
    void process(AudioProcessContext& context) override { processPassthrough(context); }

private:
    AudioModuleRole processorRole {};
};

class GlobalInputAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::GlobalInput; }
    void process(AudioProcessContext&) override {}
};

class GainAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::Gain; }

    void prepareExecution(const AudioExecutionSpec& spec) override {
        rampMemory.resize((int) spec.maximumFrameCount + 1);
    }

    void adoptConfiguration(const PublishedNodeConfiguration& published) override {
        const auto configuration = std::dynamic_pointer_cast<const GainNodeConfiguration>(
                published.value);
        liveGain = configuration != nullptr ? configuration->liveGain : nullptr;
        const float nextGain = configuration != nullptr ? configuration->gain : 1.f;
        if (!initialized) {
            currentGain = nextGain;
            initialized = true;
        }
        setTarget(nextGain);
    }

    void process(AudioProcessContext& context) override {
        SignalPayload* input = inputAt(context, 0);
        if (input == nullptr) {
            clearOutput(context);
            return;
        }

        auto output = makeOutputPayload(context, 0);
        if (context.outputPorts.empty()) {
            output.domain = input->domain;
            output.channelLayout = input->channelLayout;
        }

        copyPayloadBlockExpandingScalars(output, *input, context.frameCount);
        copyPayloadTraversalGrids(output, *input);
        if (liveGain != nullptr) {
            setTarget(liveGain->load(std::memory_order_acquire));
        }
        const auto ramp = renderGain((int) context.frameCount);

        const size_t channelCount = payloadChannelCount(output);
        for (size_t channel = 0; channel < channelCount; ++channel) {
            auto samples = payloadBuffer(output, channel, context.frameCount);
            if (ramp.empty()) {
                samples.mul(targetGain);
            } else {
                samples.mul(ramp);
            }
            auto& grid = payloadTraversalGrid(output, channel);
            if (grid.isValid()) {
                Buffer<float>(grid.values.data(), (int) grid.values.size())
                        .mul(targetGain);
            }
        }

        publishSingleOutput(context, std::move(output));
    }

private:
    void setTarget(float value) {
        if (targetGain != value) {
            rampStart = currentGain;
            targetGain = value;
            elapsed = 0;
        }
    }

    Buffer<float> renderGain(int frames) {
        if (currentGain == targetGain) {
            return {};
        }

        // Preserve the 128-sample half-life. Evaluate from the last event so
        // neither interpolation nor retargeting accumulates per-block rounding.
        auto values = rampMemory.withSize(frames + 1);
        values.ramp((float) elapsed, 1.f).mul(-std::log(2.f) / 128.f).exp()
                .mul(rampStart - targetGain).add(targetGain);
        values[0] = currentGain;
        elapsed += frames;
        currentGain = values[frames];
        return values.withSize(frames);
    }

    std::shared_ptr<std::atomic<float>> liveGain;
    bool initialized {};
    float currentGain { 1.f };
    float targetGain { 1.f };
    float rampStart { 1.f };
    int elapsed {};
    ScopedAlloc<float> rampMemory;
};

class SilentAudioProcessor final : public NodeAudioProcessor {
public:
    explicit SilentAudioProcessor(AudioModuleRole role) : processorRole(role) {}

    AudioModuleRole role() const override { return processorRole; }
    void process(AudioProcessContext& context) override { clearOutput(context); }

private:
    AudioModuleRole processorRole {};
};

class StereoSplitAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::StereoSplit; }

    void process(AudioProcessContext& context) override {
        SignalPayload* input = inputAt(context, 0);
        if (input == nullptr) {
            clearOutput(context);
            return;
        }

        auto left = makeOutputPayload(context, 0);
        auto right = makeOutputPayload(context, 1);
        copyBlockExpandingScalars(left.block.samples, input->block, context.frameCount);
        const SignalBlock& rightInput = input->isStereo()
                ? input->secondaryBlock
                : input->block;
        copyBlockExpandingScalars(right.block.samples, rightInput, context.frameCount);
        left.traversalGrid = input->traversalGrid;
        right.traversalGrid = input->isStereo()
                ? input->secondaryTraversalGrid
                : input->traversalGrid;
        publishOutputs(context, std::move(left), std::move(right));
    }
};

class StereoJoinAudioProcessor final : public NodeAudioProcessor {
public:
    AudioModuleRole role() const override { return AudioModuleRole::StereoJoin; }

    void process(AudioProcessContext& context) override {
        SignalPayload* left = inputAt(context, 0);
        SignalPayload* right = inputAt(context, 1);
        if (left == nullptr || right == nullptr) {
            clearOutput(context);
            return;
        }

        auto output = makeOutputPayload(context, 0);
        copyBlockExpandingScalars(output.block.samples, left->block, context.frameCount);
        copyBlockExpandingScalars(output.secondaryBlock.samples, right->block, context.frameCount);
        output.traversalGrid = left->traversalGrid;
        output.secondaryTraversalGrid = right->traversalGrid;
        publishSingleOutput(context, std::move(output));
    }
};

}

std::unique_ptr<NodeAudioProcessor> createImageSourceAudioProcessor() {
    return std::make_unique<ImageSourceAudioProcessor>();
}

std::unique_ptr<NodeAudioProcessor> createAddAudioProcessor() {
    return std::make_unique<BinaryAudioProcessor>(
            AudioModuleRole::Add,
            BinarySignalOperation::Add);
}

std::unique_ptr<NodeAudioProcessor> createMultiplyAudioProcessor() {
    return std::make_unique<BinaryAudioProcessor>(
            AudioModuleRole::Multiply,
            BinarySignalOperation::Multiply);
}

std::unique_ptr<NodeAudioProcessor> createStereoJoinAudioProcessor() {
    return std::make_unique<StereoJoinAudioProcessor>();
}

std::unique_ptr<NodeAudioProcessor> createStereoSplitAudioProcessor() {
    return std::make_unique<StereoSplitAudioProcessor>();
}

std::unique_ptr<NodeAudioProcessor> createGainAudioProcessor() {
    return std::make_unique<GainAudioProcessor>();
}

std::unique_ptr<NodeAudioProcessor> createGlobalOutputAudioProcessor() {
    return std::make_unique<PassthroughAudioProcessor>(AudioModuleRole::GlobalOutput);
}

std::unique_ptr<NodeAudioProcessor> createGenericAudioProcessor() {
    return std::make_unique<PassthroughAudioProcessor>(AudioModuleRole::GenericProcessor);
}

std::unique_ptr<NodeAudioProcessor> createGlobalInputAudioProcessor() {
    return std::make_unique<GlobalInputAudioProcessor>();
}

std::unique_ptr<NodeAudioProcessor> createVoiceContextAudioProcessor() {
    return std::make_unique<SilentAudioProcessor>(AudioModuleRole::VoiceContext);
}

}
