#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Graph/NodeDefinition.h"
#include "Runtime/AudioProcessContextUtils.h"
#include "Runtime/NodeAudioProcessor.h"

using namespace CycleV2;

namespace {

std::unique_ptr<NodeAudioProcessor> compressor(double rate, size_t blockSize,
        float ratio = 4.f, float makeup = 0.f, bool enabled = true) {
    auto processor = NodeAudioProcessorFactory().create(AudioModuleRole::Compressor);
    const std::vector<NodeParameter> values {
            { "threshold", "Threshold", "-20" },
            { "ratio", "Ratio", String(ratio) },
            { "attack", "Attack", "0.1" },
            { "release", "Release", "100" },
            { "makeup", "Makeup", String(makeup) },
            { "enabled", "Enabled", enabled ? "true" : "false" }
    };
    AudioExecutionSpec spec;
    spec.sampleRate = rate;
    spec.maximumFrameCount = blockSize;
    auto configuration = NodeDspConfigurationFactory().create(AudioModuleRole::Compressor, values, {}, spec);
    REQUIRE(configuration != nullptr);
    processor->adoptConfiguration({ 1, "compressor", configuration });
    processor->prepareExecution(spec);
    return processor;
}

AudioProcessContext stereo(size_t count, float left = 1.f, float right = -0.25f) {
    AudioProcessContext context;
    context.frameCount = count;
    SignalPayload input;
    input.domain = PortDomain::TimeSignal;
    input.channelLayout = ChannelLayout::LinkedStereo;
    input.block.samples.assign(count, left);
    input.secondaryBlock.samples.assign(count, right);
    context.inputs.push_back(std::move(input));
    return context;
}

}

TEST_CASE("Compressor applies its transfer law with linked stereo gain at native rates",
        "[cycle-v2][compressor]") {
    for (const auto rate : { 44100.0, 48000.0, 96000.0 }) {
        auto processor = compressor(rate, 4096);
        auto context = stereo(4096);
        processor->process(context);
        const auto& output = context.outputs.front();
        REQUIRE(output.isStereo());
        REQUIRE(output.block.samples.back() == Catch::Approx(Decibels::decibelsToGain(-15.f)).epsilon(0.001));
        for (size_t i = 0; i < context.frameCount; ++i) {
            REQUIRE(output.secondaryBlock.samples[i] == Catch::Approx(output.block.samples[i] * -0.25f));
        }
        REQUIRE(output.block.samples.front() > output.block.samples.back());
    }
}

TEST_CASE("Compressor bypass is exact and unity ratio permits explicit makeup",
        "[cycle-v2][compressor]") {
    auto bypass = compressor(48000.0, 128, 4.f, 12.f, false);
    auto context = stereo(128);
    bypass->process(context);
    REQUIRE(context.outputs.front().block.samples.front() == 1.f);
    REQUIRE(context.outputs.front().secondaryBlock.samples.front() == -0.25f);

    auto unity = compressor(48000.0, 128, 1.f, 6.f);
    unity->process(context);
    REQUIRE(context.outputs.front().block.samples.back() == Catch::Approx(Decibels::decibelsToGain(6.f)));
    auto silence = stereo(128, 0.f, 0.f);
    unity->process(silence);
    REQUIRE(silence.outputs.front().block.samples.back() == 0.f);
}

TEST_CASE("Compressor envelope persists across block boundaries and releases after peaks",
        "[cycle-v2][compressor]") {
    auto whole = compressor(48000.0, 4096);
    auto split = compressor(48000.0, 128);
    auto context = stereo(4096);
    whole->process(context);
    for (size_t offset = 0; offset < 4096; offset += 128) {
        auto part = stereo(128);
        split->process(part);
        for (size_t i = 0; i < 128; ++i) {
            REQUIRE(part.outputs.front().block.samples[i]
                    == Catch::Approx(context.outputs.front().block.samples[offset + i]));
        }
    }
    auto quiet = stereo(4096, 0.01f, 0.f);
    whole->process(quiet);
    REQUIRE(quiet.outputs.front().block.samples.front() < 0.005f);
    REQUIRE(quiet.outputs.front().block.samples.back() > quiet.outputs.front().block.samples.front());
}

TEST_CASE("Compressor catalogue owns global stereo scope and physical defaults",
        "[cycle-v2][compressor]") {
    const auto* definition = NodeDefinitionRegistry::instance().find(NodeKind::Compressor);
    REQUIRE(definition != nullptr);
    REQUIRE(definition->processingScope == AudioProcessingScope::Global);
    REQUIRE(definition->processingCapability == AudioProcessingCapability::GlobalOnly);
    auto node = GraphNodeFactory().createNode(NodeKind::Compressor, "compressor", {});
    REQUIRE(node.inputs.front().channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(node.outputs.front().channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(NodeDefinitionRegistry::instance().kindForTypeId("compressor") == NodeKind::Compressor);
    NodeGraph graph;
    graph.addNode(node);
    const auto restored = GraphSerializer().readJSON(GraphSerializer().writeJSON(graph));
    REQUIRE(restored.succeeded());
    REQUIRE(restored.graph.findNode("compressor") != nullptr);
    REQUIRE(restored.graph.findNode("compressor")->kind == NodeKind::Compressor);
}
