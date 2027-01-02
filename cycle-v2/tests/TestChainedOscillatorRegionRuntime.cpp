#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Util/LogRegionMapping.h>

#include "AudioPresetFixture.h"
#include "Runtime/ChainedOscillatorRecipeRenderer.h"
#include "Runtime/ChainedOscillatorRegionRuntime.h"
#include "Runtime/GraphAudioExecutor.h"
#include "Runtime/PreparedOscillatorRegion.h"
#include "Runtime/SpectralOscillatorFrameRenderer.h"
#include "Runtime/SpectralOscillatorRegionRuntime.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Nodes/Trimesh/Dsp/TrimeshOscillatorCycleRenderer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>

using namespace CycleV2;

namespace {

class ConstantCycleRenderer final : public OscillatorCycleRenderer {
public:
    void renderCycle(
            const ChainedCycleRenderRequest& request,
            Buffer<float> left,
            Buffer<float> right) override {
        left.set((float) request.laneIndex + 1.f);
        right.set((float) request.laneIndex + 1.f);
        ++renderCounts[(size_t) request.laneIndex];
        renderedPhases[(size_t) request.laneIndex] = request.voice.phaseCycles;
    }

    std::array<int, CycleDsp::maximumUnisonVoices> renderCounts {};
    std::array<float, CycleDsp::maximumUnisonVoices> renderedPhases {};
};

struct PartitionedRender {
    std::vector<float> left;
    std::vector<float> right;
    std::vector<float> scratch;
    size_t frameRenderCount {};
};

class ScratchCaptureObserver final : public GraphProcessObserver {
public:
    explicit ScratchCaptureObserver(PartitionedRender& render) : render(render) {}

    void nodeProcessed(
            const String& nodeId,
            const AudioProcessContext& context) override {
        if (nodeId != "scratchEnvelope1" || context.outputs.empty()) {
            return;
        }
        const auto& block = context.outputs.front().block.samples;
        render.scratch.insert(render.scratch.end(), block.begin(), block.end());
    }

private:
    PartitionedRender& render;
};

float maximumDifference(
        const std::vector<float>& left,
        const std::vector<float>& right) {
    REQUIRE(left.size() == right.size());
    float result = 0.f;
    for (size_t index = 0; index < left.size(); ++index) {
        result = std::max(result, std::abs(left[index] - right[index]));
    }
    return result;
}

NodeGraph loadOscillatorPresetGraph(const String& name) {
    NodeGraph graph = loadAudioPreset(name);
    for (const auto& node : graph.getNodes()) {
        const bool downstreamEffect = node.kind == NodeKind::ImpulseResponse
                || node.kind == NodeKind::Waveshaper
                || node.kind == NodeKind::Reverb
                || node.kind == NodeKind::Delay
                || node.kind == NodeKind::Equalizer;
        if (!downstreamEffect) {
            continue;
        }
        auto parameters = node.parameters;
        for (auto& parameter : parameters) {
            if (parameter.id == "enabled") {
                parameter.value = "0";
            }
        }
        REQUIRE(graph.replaceNodeParameters(node.id, std::move(parameters)));
    }
    return graph;
}

NodeGraph loadFilterSawGraph() {
    return loadAudioPreset("filter-saw");
}

GraphExecutionPlan loadFilterSawPlan() {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(loadFilterSawGraph());
    REQUIRE(compiled.succeeded());
    return compiled.plan;
#else
    return {};
#endif
}

TEST_CASE("Prepared trimesh morph binding preserves fractional voice position",
        "[cycle-v2][runtime][oscillator-region][voice-time][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadFilterSawPlan();
    const auto timeLayer = std::find_if(
            plan.steps.begin(),
            plan.steps.end(),
            [](const GraphExecutionStep& step) {
                return step.nodeId == "timeLayer1";
            });
    REQUIRE(timeLayer != plan.steps.end());

    PreparedTrimeshMorphBinding binding;
    binding.bind(plan, *timeLayer);
    AudioVoiceContext voice;
    voice.controls.normalizedVoiceTimeIncrement = 0.001f;
    PreparedOscillatorProcessContext context;
    context.voice = &voice;

    const auto inputs = binding.inputsFor(context, 0, 337.75);

    REQUIRE(inputs.hasAbsoluteOverride[0]);
    REQUIRE(inputs.absoluteOverrides[0] == Catch::Approx(0.33775f));
    REQUIRE(inputs.absoluteOverrides[0] != Catch::Approx(0.337f));
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Prepared Organ 2 time mesh inherits the attached Voice Time source",
        "[cycle-v2][runtime][oscillator-region][voice-time][organ-2][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(loadAudioPreset("organ-2"));
    REQUIRE(compiled.succeeded());
    const auto timeLayer = std::find_if(
            compiled.plan.steps.begin(),
            compiled.plan.steps.end(),
            [](const GraphExecutionStep& step) {
                return step.nodeId == "timeLayer1";
            });
    REQUIRE(timeLayer != compiled.plan.steps.end());

    PreparedTrimeshMorphBinding binding;
    binding.bind(compiled.plan, *timeLayer);
    AudioVoiceContext voice;
    voice.controls.normalizedVoiceTimeIncrement = 1.f / 55874.f;
    PreparedOscillatorProcessContext context;
    context.voice = &voice;

    const auto inputs = binding.inputsFor(context, 0, 5393.0);

    REQUIRE(inputs.hasAbsoluteOverride[0]);
    REQUIRE(inputs.absoluteOverrides[0] == Catch::Approx(5393.f / 55874.f));
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

PartitionedRender renderPreparedGraph(
        const GraphExecutionPlan& plan,
        int blockSize,
        int sampleCount,
        int controllerEventOffset = -1,
        int midiNote = 72,
        float voiceDurationSeconds = 1.f,
        CycleDsp::SpectralStageCaptureSink* stageCapture = nullptr,
        GraphAudioExecutor* preparedExecutor = nullptr) {
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 512;
    spec.sampleRate = 48000.0;
    GraphAudioExecutor localExecutor;
    auto& executor = preparedExecutor == nullptr ? localExecutor : *preparedExecutor;
    executor.prepareExecution(plan, spec);

    PartitionedRender result;
    result.left.reserve((size_t) sampleCount);
    result.right.reserve((size_t) sampleCount);
    AudioVoiceContext voice;
    voice.hasLifecycleSeed = true;
    voice.lifecycleSeed = 0x43594332u;
    voice.controls.noteNumber = midiNote;
    voice.controls.velocity = 1.f;
    voice.controls.normalizedVoiceTimeIncrement
            = 1.f / (48000.f * voiceDurationSeconds);
    voice.spectralStageCapture = stageCapture;
    voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    ScratchCaptureObserver observer(result);
    if (controllerEventOffset >= 0) {
        voice.controlEvents.push_back({
                ControlEventKind::Controller,
                (size_t) controllerEventOffset,
                74,
                1.f
        });
    }
    for (int start = 0; start < sampleCount; start += blockSize) {
        const int count = std::min(blockSize, sampleCount - start);
        voice.controls.normalizedVoiceTime
                = (float) start / (48000.f * voiceDurationSeconds);
        const auto output = executor.processRealtime(
                plan,
                (size_t) count,
                { 48000.0, 120.0, 4 },
                voice,
                &observer);
        REQUIRE(output.isValid());
        result.left.insert(
                result.left.end(),
                output.payload->block.samples.begin(),
                output.payload->block.samples.end());
        const SignalBlock& right = output.payload->isStereo()
                ? output.payload->secondaryBlock
                : output.payload->block;
        result.right.insert(
                result.right.end(),
                right.samples.begin(),
                right.samples.end());
        voice.events.clear();
        voice.controlEvents.clear();
    }
    result.frameRenderCount = executor.oscillatorFrameRenderCount(0);
    return result;
}

TEST_CASE("Blinding preserves its individual Unison stereo field",
        "[cycle-v2][runtime][oscillator-region][unison][preset][blinding]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(
            loadOscillatorPresetGraph("mind-blinding"));
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.size() == 1);
    const auto& lanes = compiled.plan.voiceContexts.front().lanes;
    REQUIRE(lanes.order == 10);
    for (int index = 0; index < lanes.order; ++index) {
        const float expectedPan = index % 2 == 0 ? 1.f : 0.f;
        REQUIRE(lanes[index].pan == expectedPan);
    }

    const PartitionedRender rendered = renderPreparedGraph(
            compiled.plan,
            512,
            8192,
            -1,
            72,
            1.f);
    REQUIRE(maximumDifference(rendered.left, rendered.right) > 0.01f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Prepared spectral Add preserves a lone connected operand",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][add][regression]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph referenceGraph = loadOscillatorPresetGraph("astral");
    NodeGraph graph = referenceGraph;
    GraphNodeFactory factory;
    graph.addNode(factory.createNode(NodeKind::Add, "singleInputAdd", {}));
    graph.removeEdgesToInput("magnitudeOp2", "left");
    REQUIRE(GraphEditor().connect(
            graph,
            { "magnitudeLayer1", "out", false },
            { "singleInputAdd", "right", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "singleInputAdd", "out", false },
            { "magnitudeOp2", "left", true }).succeeded());

    const auto reference = GraphCompiler().compile(referenceGraph);
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(reference.succeeded());
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.oscillatorRegions.size() == 1);
    REQUIRE(SpectralOscillatorFrameRenderer::supports(
            compiled.plan,
            compiled.plan.oscillatorRegions.front()));

    constexpr float voiceDurationSeconds = 0.633587786f;
    const PartitionedRender expected = renderPreparedGraph(
            reference.plan, 512, 4096, -1, 72, voiceDurationSeconds);
    const PartitionedRender actual = renderPreparedGraph(
            compiled.plan, 512, 4096, -1, 72, voiceDurationSeconds);
    REQUIRE(actual.frameRenderCount > 0);
    const float leftDifference = maximumDifference(actual.left, expected.left);
    const float rightDifference = maximumDifference(actual.right, expected.right);
    REQUIRE(leftDifference <= std::numeric_limits<float>::epsilon());
    REQUIRE(rightDifference <= std::numeric_limits<float>::epsilon());
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Prepared chained Add preserves a lone connected operand",
        "[cycle-v2][runtime][oscillator-region][chained][add][regression]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph referenceGraph = loadOscillatorPresetGraph("saw");
    NodeGraph graph = referenceGraph;
    GraphNodeFactory factory;
    graph.addNode(factory.createNode(NodeKind::Add, "singleInputAdd", {}));
    graph.removeEdgesToInput("voiceOutput", "time");
    REQUIRE(GraphEditor().connect(
            graph,
            { "timeLayer1", "out", false },
            { "singleInputAdd", "right", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "singleInputAdd", "out", false },
            { "voiceOutput", "time", true }).succeeded());

    const auto reference = GraphCompiler().compile(referenceGraph);
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(reference.succeeded());
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.oscillatorRegions.size() == 1);
    REQUIRE(ChainedOscillatorRecipeRenderer::supports(
            compiled.plan,
            compiled.plan.oscillatorRegions.front()));

    constexpr float voiceDurationSeconds = 1.2669865f;
    const PartitionedRender expected = renderPreparedGraph(
            reference.plan, 512, 4096, -1, 72, voiceDurationSeconds);
    const PartitionedRender actual = renderPreparedGraph(
            compiled.plan, 512, 4096, -1, 72, voiceDurationSeconds);
    REQUIRE(maximumDifference(actual.left, expected.left) == 0.f);
    REQUIRE(maximumDifference(actual.right, expected.right) == 0.f);
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Factory spectral graphs support one-sided Add and optional IFFT phase",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][add][preset]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    for (const String& presetName : { String("dirty-guitar-2"), String("time"), String("trombone") }) {
        DYNAMIC_SECTION(presetName) {
            const auto compiled = GraphCompiler().compile(
                    loadOscillatorPresetGraph(presetName));
            REQUIRE(compiled.succeeded());
            REQUIRE_FALSE(compiled.plan.oscillatorRegions.empty());
            REQUIRE(std::all_of(
                    compiled.plan.oscillatorRegions.begin(),
                    compiled.plan.oscillatorRegions.end(),
                    [&](const OscillatorRegionPlan& region) {
                        return supportsPreparedOscillatorRegion(
                                compiled.plan,
                                region);
                    }));
        }
    }
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Prepared Organ 2 does not use its pitch envelope as Time scratch",
        "[cycle-v2][runtime][oscillator-region][voice-time][organ-2][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(loadOscillatorPresetGraph("organ-2"));
    REQUIRE(compiled.succeeded());
    CycleDsp::SpectralStageCaptureRecorder stages;
    REQUIRE(stages.prepare(4096, 16));
    constexpr float voiceDurationSeconds = 1.2669865f;

    renderPreparedGraph(
            compiled.plan,
            512,
            8192,
            -1,
            48,
            voiceDurationSeconds,
            &stages);

    const auto* timeRaster = stages.record(CycleDsp::SpectralStage::TimeRaster, 0);
    REQUIRE(timeRaster != nullptr);
    REQUIRE(timeRaster->secondary.size() == 3);
    const float expectedVoiceTime = (float) timeRaster->frontier
            / (48000.f * voiceDurationSeconds);
    const float voiceTimeIncrement = 1.f / (48000.f * voiceDurationSeconds);
    REQUIRE(timeRaster->secondary[0]
            == Catch::Approx(expectedVoiceTime).margin(voiceTimeIncrement));

    const auto* reconstructed = stages.record(
            CycleDsp::SpectralStage::ReconstructedFrame,
            0);
    REQUIRE(reconstructed != nullptr);
    const float mean = std::accumulate(
            reconstructed->primary.get(),
            reconstructed->primary.get() + reconstructed->primary.size(),
            0.f) / (float) reconstructed->primary.size();
    REQUIRE(mean == Catch::Approx(0.f).margin(1.0e-6f));
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

std::array<std::vector<float>, 2> renderPreparedPresetFrames(
        const String& presetName) {
    const auto compiled = GraphCompiler().compile(loadAudioPreset(presetName));
    REQUIRE(compiled.succeeded());
    const auto region = std::find_if(
            compiled.plan.oscillatorRegions.begin(),
            compiled.plan.oscillatorRegions.end(),
            [](const OscillatorRegionPlan& candidate) {
                return candidate.strategy
                        == OscillatorExecutionStrategy::SharedSpectralFrame;
            });
    REQUIRE(region != compiled.plan.oscillatorRegions.end());

    SpectralFrameTransformStage rendererTransforms;
    SpectralOscillatorFrameRenderer renderer(rendererTransforms);
    REQUIRE(renderer.prepare(compiled.plan, *region, 4096));
    std::vector<SignalPayload> signals(compiled.plan.buffers.size());
    for (auto& signal : signals) {
        signal.domain = PortDomain::ControlSignal;
        signal.channelLayout = ChannelLayout::Mono;
        signal.block.samples.assign(512, 0.05f);
    }
    AudioVoiceContext voice;
    voice.hasLifecycleSeed = true;
    voice.lifecycleSeed = 0x43594332u;
    PreparedOscillatorProcessContext context;
    context.voice = &voice;
    context.signalBuffers = signals.data();
    context.signalBufferCount = signals.size();
    context.blockFrameCount = 512;
    context.timing.sampleRate = 48000.0;

    std::array<std::vector<float>, 2> result;
    std::array<float, 512> left {};
    std::array<float, 512> right {};
    REQUIRE(renderer.renderFrame(
            512,
            60,
            context,
            0,
            0,
            1,
            Buffer<float>(left.data(), (int) left.size()),
            Buffer<float>(right.data(), (int) right.size())));
    result[0] = std::vector<float>(left.begin(), left.end());

    for (auto& signal : signals) {
        signal.block.samples.assign(512, 0.37f);
    }
    REQUIRE(renderer.renderFrame(
            512,
            60,
            context,
            511,
            511,
            4096,
            Buffer<float>(left.data(), (int) left.size()),
            Buffer<float>(right.data(), (int) right.size())));
    result[1] = std::vector<float>(left.begin(), left.end());
    return result;
}

bool presetHasEvolvingSpectralRaster(const String& presetName) {
    const auto compiled = GraphCompiler().compile(loadAudioPreset(presetName));
    REQUIRE(compiled.succeeded());
    for (const auto& step : compiled.plan.steps) {
        if (step.audioRole != AudioModuleRole::MeshSource
                || step.outputs.empty()
                || (step.outputs.front().domain
                        != PortDomain::SpectralMagnitudeSignal
                    && step.outputs.front().domain
                        != PortDomain::SpectralPhaseSignal)) {
            continue;
        }
        const auto configuration = std::dynamic_pointer_cast<
                const TrimeshConfiguration>(step.configuration.value);
        REQUIRE(configuration != nullptr);
        TrimeshBlockwiseDsp dsp;
        dsp.setGuideCurveProvider(configuration->guideCurveProvider.get());
        dsp.prepare(
                const_cast<Mesh*>(configuration->mesh.get()),
                MorphPosition(0.05f, 0.05f, 0.05f),
                configuration->primaryViewAxis,
                false,
                step.outputs.front().domain);
        dsp.prepareSampling(256);
        dsp.setFrequencyMidiNote(60 + LogRegionMapping::legacyMidiNoteBias);
        std::array<float, 256> early {};
        std::array<float, 256> late {};
        dsp.rasterizePrepared(17);
        dsp.renderPreparedHarmonicsInto(
                Buffer<float>(early.data(), (int) early.size()));
        dsp.setMorphPosition(MorphPosition(0.37f, 0.37f, 0.37f));
        dsp.rasterizePrepared(19);
        dsp.renderPreparedHarmonicsInto(
                Buffer<float>(late.data(), (int) late.size()));
        if (early != late) {
            return true;
        }
    }
    return false;
}

NodeGraph spectralRoundTripGraph() {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
    auto source = factory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    source.model = TrimeshNodeModelState::takeOwnership(
            TrimeshMeshFactory::createDefaultMesh("SpectralRoundTrip"), 1);
    graph.addNode(std::move(source));
    graph.addNode(factory.createNode(NodeKind::Fft, "fft", {}));
    graph.addNode(factory.createNode(NodeKind::Ifft, "ifft", {}));
    REQUIRE(GraphEditor().connect(
            graph,
            { "voice", "context", false },
            { "mesh", "context", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "mesh", "out", false },
            { "fft", "time", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "fft", "mag", false },
            { "ifft", "mag", true }).succeeded());
    REQUIRE(GraphEditor().connect(
            graph,
            { "fft", "phase", false },
            { "ifft", "phase", true }).succeeded());
    return graph;
}

}

TEST_CASE("The last individual Unison voice reaches its own channel at full capacity",
        "[cycle-v2][runtime][oscillator-region][unison]") {
    CycleDsp::UnisonIndividualConfiguration configuration;
    configuration.order = CycleDsp::maximumUnisonVoices;
    configuration.pans.fill(0.f);
    configuration.pans.back() = 1.f;
    configuration.phaseCycles.back() = 0.375f;
    const auto layout = CycleDsp::UnisonCore::makeIndividualLayout(configuration);
    ChainedOscillatorRegionRuntime runtime;
    REQUIRE(runtime.prepare(64, 2048, 48000.0, layout));

    std::array<float, 64> left {};
    std::array<float, 64> right {};
    ConstantCycleRenderer renderer;
    REQUIRE(runtime.process(
            60, 1.f, {},
            Buffer<float>(left.data(), (int) left.size()),
            Buffer<float>(right.data(), (int) right.size()),
            renderer));

    REQUIRE(renderer.renderedPhases.back() == 0.375f);
    const float scale = CycleDsp::UnisonCore::voiceLevelScale(configuration.order);
    REQUIRE(right.front() == Catch::Approx(configuration.order * scale));
}

TEST_CASE("Chained oscillator runtime folds prepared lanes with Cycle 1 pan and level",
        "[cycle-v2][runtime][oscillator-region][unison]") {
    CycleDsp::UnisonIndividualConfiguration configuration;
    configuration.order = 3;
    configuration.detunePositions[0] = 0.25f;
    configuration.detunePositions[1] = 0.5f;
    configuration.detunePositions[2] = 0.75f;
    configuration.pans[0] = 0.f;
    configuration.pans[1] = 0.5f;
    configuration.pans[2] = 1.f;
    configuration.phaseCycles[0] = 0.1f;
    configuration.phaseCycles[1] = 0.2f;
    configuration.phaseCycles[2] = 0.3f;
    const auto layout = CycleDsp::UnisonCore::makeIndividualLayout(configuration);
    ChainedOscillatorRegionRuntime runtime;
    REQUIRE(runtime.prepare(64, 2048, 44100.0, layout));

    std::array<float, 64> left {};
    std::array<float, 64> right {};
    ConstantCycleRenderer renderer;
    REQUIRE(runtime.process(
            60,
            1.f,
            {},
            Buffer<float>(left.data(), (int) left.size()),
            Buffer<float>(right.data(), (int) right.size()),
            renderer));

    const float scale = CycleDsp::UnisonCore::voiceLevelScale(3);
    REQUIRE(left[0] == Catch::Approx((1.f + 2.f) * scale));
    REQUIRE(right[0] == Catch::Approx((2.f + 3.f) * scale));
    REQUIRE(left[1] == Catch::Approx(left[0]));
    REQUIRE(right[1] == Catch::Approx(right[0]));
    REQUIRE(renderer.renderCounts[0] > 0);
    REQUIRE(renderer.renderCounts[1] > 0);
    REQUIRE(renderer.renderCounts[2] > 0);
    REQUIRE(renderer.renderedPhases[0] == Catch::Approx(0.1f));
    REQUIRE(renderer.renderedPhases[2] == Catch::Approx(0.3f));
}

TEST_CASE("Chained oscillator runtime preserves continuity across split blocks",
        "[cycle-v2][runtime][oscillator-region][unison][split-block]") {
    CycleDsp::UnisonGroupConfiguration configuration;
    configuration.order = 1;
    const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
    ChainedOscillatorRegionRuntime contiguous;
    ChainedOscillatorRegionRuntime split;
    REQUIRE(contiguous.prepare(64, 2048, 44100.0, layout));
    REQUIRE(split.prepare(64, 2048, 44100.0, layout));

    std::array<float, 64> wholeLeft {};
    std::array<float, 64> wholeRight {};
    std::array<float, 64> splitLeft {};
    std::array<float, 64> splitRight {};
    ConstantCycleRenderer wholeRenderer;
    ConstantCycleRenderer splitRenderer;
    REQUIRE(contiguous.process(
            60, 1.f, {},
            Buffer<float>(wholeLeft.data(), 64),
            Buffer<float>(wholeRight.data(), 64),
            wholeRenderer));
    REQUIRE(split.process(
            60, 1.f, {},
            Buffer<float>(splitLeft.data(), 23),
            Buffer<float>(splitRight.data(), 23),
            splitRenderer));
    REQUIRE(split.process(
            60, 1.f, {},
            Buffer<float>(splitLeft.data() + 23, 41),
            Buffer<float>(splitRight.data() + 23, 41),
            splitRenderer));

    REQUIRE(splitLeft == wholeLeft);
    REQUIRE(splitRight == wholeRight);
    REQUIRE(splitRenderer.renderCounts == wholeRenderer.renderCounts);
}

TEST_CASE("Trimesh oscillator lanes consume the mature chained VoiceRasterizer",
        "[cycle-v2][runtime][oscillator-region][unison][trimesh]") {
    auto mesh = TrimeshMeshFactory::createDefaultMesh("ChainedRegionTrimesh");
    auto configuration = std::make_shared<TrimeshConfiguration>();
    configuration->mesh = std::shared_ptr<const Mesh>(mesh.get(), [](const Mesh*) {});
    configuration->morph = MorphPosition(0.5f, 0.5f, 0.5f);
    CycleDsp::UnisonGroupConfiguration unison;
    unison.order = 3;
    unison.detuneWidthCents = 12.f;
    const auto layout = CycleDsp::UnisonCore::makeGroupLayout(unison);
    TrimeshOscillatorCycleRenderer renderer;
    ChainedOscillatorRegionRuntime runtime;
    REQUIRE(renderer.prepare(configuration, layout.order));
    REQUIRE(runtime.prepare(256, 4096, 44100.0, layout));

    std::array<float, 256> left {};
    std::array<float, 256> right {};
    REQUIRE(runtime.process(
            60, 1.f, {},
            Buffer<float>(left.data(), (int) left.size()),
            Buffer<float>(right.data(), (int) right.size()),
            renderer));

    REQUIRE(std::any_of(left.begin(), left.end(), [](float sample) {
        return sample != 0.f;
    }));
    REQUIRE(std::any_of(right.begin(), right.end(), [](float sample) {
        return sample != 0.f;
    }));
    REQUIRE(left != right);

    configuration.reset();
    mesh->destroy();
}

TEST_CASE("Spectral oscillator recipes preserve a fixed Trimesh frame through FFT",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][trimesh]") {
    const auto graph = spectralRoundTripGraph();
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.oscillatorRegions.size() == 1);
    const auto& region = compiled.plan.oscillatorRegions.front();
    REQUIRE(region.strategy == OscillatorExecutionStrategy::SharedSpectralFrame);

    SpectralFrameTransformStage rendererTransforms;
    SpectralOscillatorFrameRenderer renderer(rendererTransforms);
    REQUIRE(renderer.prepare(compiled.plan, region, 16384));
    constexpr int frameSize = 256;
    std::array<float, frameSize> left {};
    std::array<float, frameSize> right {};
    REQUIRE(renderer.renderFrame(
            frameSize,
            60,
            Buffer<float>(left.data(), frameSize),
            Buffer<float>(right.data(), frameSize)));
    REQUIRE(left == right);
    OscillatorRegionPerformanceCounts performance;
    PreparedOscillatorProcessContext processContext;
    processContext.performanceCounts = &performance;
    processContext.timing.sampleRate = 44'100.0;
    renderer.reset();
    REQUIRE(renderer.renderFrame(
            frameSize,
            60,
            processContext,
            0,
            0.0,
            0,
            Buffer<float>(left.data(), frameSize),
            Buffer<float>(right.data(), frameSize)));
    REQUIRE(performance.recipeStageOperationCounts[(size_t)
            OscillatorRecipeStage::ForwardTransform] == 1);
    REQUIRE(performance.recipeStageOperationCounts[(size_t)
            OscillatorRecipeStage::InverseTransform] == 1);
    REQUIRE(performance.recipeStageOperationCounts[(size_t)
            OscillatorRecipeStage::TimeSourceRendering] == 1);
    const auto firstFrame = left;
    const auto morphResolutionCount = performance.timeSources.operations[(size_t)
            CycleDsp::SourceRenderStage::MorphResolution];
    const auto rasterizationCount = performance.timeSources.operations[(size_t)
            CycleDsp::SourceRenderStage::Rasterization];
    REQUIRE(renderer.renderFrame(
            frameSize,
            60,
            processContext,
            0,
            0.0,
            0,
            Buffer<float>(left.data(), frameSize),
            Buffer<float>(right.data(), frameSize),
            false));
    REQUIRE(left == firstFrame);
    REQUIRE(performance.recipeStageOperationCounts[(size_t)
            OscillatorRecipeStage::TimeSourceRendering] == 2);
    REQUIRE(performance.timeSources.operations[(size_t)
            CycleDsp::SourceRenderStage::MorphResolution] == morphResolutionCount);
    REQUIRE(performance.timeSources.operations[(size_t)
            CycleDsp::SourceRenderStage::Rasterization] == rasterizationCount);

    const auto& meshStep = *std::find_if(
            compiled.plan.steps.begin(),
            compiled.plan.steps.end(),
            [](const GraphExecutionStep& step) {
                return step.nodeId == "mesh";
            });
    const auto configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(
            meshStep.configuration.value);
    REQUIRE(configuration != nullptr);
    Rasterization::VoiceCycleState expectedState;
    Rasterization::VoiceRasterizer expectedRasterizer;
    expectedRasterizer.setDimensionality(
            configuration->dimensionCount, configuration->staticSlice.get(), MorphDimensions::Plane::YellowRed);
    expectedRasterizer.setCalcDepthDimensions(false);
    expectedRasterizer.setPrepareIntegrals(false);
    expectedRasterizer.setScalingMode(Rasterization::PointScalingMode::Bipolar);
    expectedRasterizer.prepare(
            Rasterization::VoiceRasterizerPreparation::forMesh(
                    *const_cast<Mesh*>(configuration->mesh.get())),
            { &expectedState });
    std::array<float, frameSize> expected {};
    REQUIRE(CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
            expectedRasterizer,
            {
                    const_cast<Mesh*>(configuration->mesh.get()),
                    configuration->morph,
                    0.f,
                    0
            },
            Buffer<float>(expected.data(), frameSize)));
    Buffer<float> expectedBuffer(expected.data(), frameSize);
    expectedBuffer.mul(configuration->gain);
    expectedBuffer.add(-expectedBuffer.mean());
    REQUIRE(Buffer<float>(left.data(), frameSize).normDiffL2({
                    expected.data(),
                    frameSize
            }) < 1.0e-5f);
}

TEST_CASE("Stengah phase layer pans survive spectral materialization",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][pan][preset]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph graph = loadAudioPreset("stengah");

    const auto render = [](const NodeGraph& graphToRender) {
        const auto compiled = GraphCompiler().compile(graphToRender);
        REQUIRE(compiled.succeeded());
        REQUIRE(compiled.plan.oscillatorRegions.size() == 1);

        SpectralFrameTransformStage rendererTransforms;
        SpectralOscillatorFrameRenderer renderer(rendererTransforms);
        REQUIRE(renderer.prepare(
                compiled.plan,
                compiled.plan.oscillatorRegions.front(),
                16384));
        constexpr int frameSize = 256;
        std::array<float, frameSize> left {};
        std::array<float, frameSize> right {};
        REQUIRE(renderer.renderFrame(
                frameSize,
                60,
                Buffer<float>(left.data(), frameSize),
                Buffer<float>(right.data(), frameSize)));
        return std::pair { left, right };
    };

    auto authored = render(graph);
    REQUIRE(Buffer<float>(
            authored.first.data(),
            (int) authored.first.size()).normDiffL2({
                    authored.second.data(),
                    (int) authored.second.size()
            }) > 0.01f);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "phaseLayer1Process", "pan", "Layer Pan", "0.0").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "phaseLayer2Process", "pan", "Layer Pan", "1.0").succeeded());
    auto swapped = render(graph);

    REQUIRE(Buffer<float>(
            authored.first.data(),
            (int) authored.first.size()).normDiffL2({
                    swapped.second.data(),
                    (int) swapped.second.size()
            }) < 1.0e-5f);
    REQUIRE(Buffer<float>(
            authored.second.data(),
            (int) authored.second.size()).normDiffL2({
                    swapped.first.data(),
                    (int) swapped.first.size()
            }) < 1.0e-5f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Spectral oscillator runtime reconstructs one shared frame across Unison lanes",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][unison][split-block]") {
    const auto graph = spectralRoundTripGraph();
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    const auto& region = compiled.plan.oscillatorRegions.front();

    CycleDsp::UnisonIndividualConfiguration unison;
    unison.order = 3;
    unison.detunePositions[0] = 0.25f;
    unison.detunePositions[1] = 0.5f;
    unison.detunePositions[2] = 0.75f;
    unison.pans[0] = 0.f;
    unison.pans[1] = 0.5f;
    unison.pans[2] = 1.f;
    unison.phaseCycles[0] = 0.1f;
    unison.phaseCycles[1] = 0.2f;
    unison.phaseCycles[2] = 0.3f;
    const auto layout = CycleDsp::UnisonCore::makeIndividualLayout(unison);

    SpectralFrameTransformStage wholeRendererTransforms;
    SpectralOscillatorFrameRenderer wholeRenderer(wholeRendererTransforms);
    SpectralFrameTransformStage splitRendererTransforms;
    SpectralOscillatorFrameRenderer splitRenderer(splitRendererTransforms);
    REQUIRE(wholeRenderer.prepare(compiled.plan, region, 16384));
    REQUIRE(splitRenderer.prepare(compiled.plan, region, 16384));
    SpectralOscillatorRegionRuntime wholeRuntime;
    SpectralOscillatorRegionRuntime splitRuntime;
    REQUIRE(wholeRuntime.prepare(128, 4096, 16384, 44100.0, layout, 64, false));
    REQUIRE(splitRuntime.prepare(128, 4096, 16384, 44100.0, layout, 64, false));

    std::array<float, 128> wholeLeft {};
    std::array<float, 128> wholeRight {};
    std::array<float, 128> splitLeft {};
    std::array<float, 128> splitRight {};
    REQUIRE(wholeRuntime.process(
            60, 1.f, {},
            Buffer<float>(wholeLeft.data(), 128),
            Buffer<float>(wholeRight.data(), 128),
            wholeRenderer));
    REQUIRE(splitRuntime.process(
            60, 1.f, {},
            Buffer<float>(splitLeft.data(), 37),
            Buffer<float>(splitRight.data(), 37),
            splitRenderer));
    REQUIRE(splitRuntime.process(
            60, 1.f, {},
            Buffer<float>(splitLeft.data() + 37, 91),
            Buffer<float>(splitRight.data() + 37, 91),
            splitRenderer));

    REQUIRE(wholeRenderer.frameRenderCount() == 2);
    REQUIRE(splitRenderer.frameRenderCount() == 2);
    REQUIRE(splitLeft == wholeLeft);
    REQUIRE(splitRight == wholeRight);
    REQUIRE(std::any_of(wholeLeft.begin(), wholeLeft.end(), [](float sample) {
        return sample != 0.f;
    }));
    REQUIRE(std::any_of(wholeRight.begin(), wholeRight.end(), [](float sample) {
        return sample != 0.f;
    }));
    REQUIRE(wholeLeft != wholeRight);
}

TEST_CASE("Evolving spectral frames are independent of host block partitions",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][live-modulation]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphExecutionPlan plan = loadFilterSawPlan();
    const PartitionedRender reference = renderPreparedGraph(plan, 512, 2048);
    REQUIRE(reference.frameRenderCount > 1);

    for (const int blockSize : { 64, 127, 256 }) {
        DYNAMIC_SECTION("block size " << blockSize) {
            const PartitionedRender partitioned = renderPreparedGraph(
                    plan,
                    blockSize,
                    2048);
            REQUIRE(partitioned.frameRenderCount == reference.frameRenderCount);
            REQUIRE(partitioned.left == reference.left);
            REQUIRE(partitioned.right == reference.right);
        }
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("High spectral notes use the compiled factory control interval",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][control-rate]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const GraphExecutionPlan plan = loadFilterSawPlan();
    REQUIRE_FALSE(plan.voiceContexts.front().pitchIndependentSpectralControl);
    REQUIRE(plan.voiceContexts.front().controlIntervalSamples == 64);
    const PartitionedRender render = renderPreparedGraph(
            plan,
            512,
            128,
            -1,
            120);

    REQUIRE(render.frameRenderCount == 4);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Pitch-independent spectral control updates a bass note within one cycle",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][fixed-time-control]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(
            loadOscillatorPresetGraph("acoustic-2"));
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.size() == 1);
    REQUIRE(compiled.plan.voiceContexts.front().pitchIndependentSpectralControl);
    REQUIRE(compiled.plan.voiceContexts.front().controlIntervalSamples == 64);

    constexpr int sampleCount = 512;
    const PartitionedRender reference = renderPreparedGraph(
            compiled.plan,
            512,
            sampleCount,
            -1,
            21,
            0.496183206f);
    REQUIRE(reference.frameRenderCount == 8);
    REQUIRE(std::any_of(
            reference.left.begin(),
            reference.left.end(),
            [](float sample) { return sample != 0.f; }));

    for (const int blockSize : { 1, 16, 64, 127, 256 }) {
        DYNAMIC_SECTION("block size " << blockSize) {
            const PartitionedRender partitioned = renderPreparedGraph(
                    compiled.plan,
                    blockSize,
                    sampleCount,
                    -1,
                    21,
                    0.496183206f);
            REQUIRE(partitioned.frameRenderCount == reference.frameRenderCount);
            REQUIRE(partitioned.left == reference.left);
            REQUIRE(partitioned.right == reference.right);
        }
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Voice Context frame blends survive reload and host block boundaries",
        "[cycle-v2][voice-context][runtime][fixed-time-control]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    using Mode = CycleDsp::FrameInterpolation;
    NodeGraph graph = loadOscillatorPresetGraph("acoustic-2");
    const auto original = GraphCompiler().compile(graph);
    REQUIRE(original.succeeded());
    REQUIRE(original.plan.voiceContexts.front().frameInterpolation == Mode::CubicBSpline);
    const auto spline = renderPreparedGraph(original.plan, 512, 2048, -1, 72);
    std::vector<float> previous;
    for (const String mode : { "catmullRom", "raisedCosine" }) {
        CAPTURE(mode);
        REQUIRE(GraphNodeStateEditor().setNodeParameter(
                graph, "voice", "frameInterpolation", "Frame Interpolation", mode).succeeded());
        const GraphSerializer serializer;
        const auto restored = serializer.loadJsonString(serializer.toJsonString(graph));
        REQUIRE(restored.succeeded());
        const auto compiled = GraphCompiler().compile(restored.graph);
        REQUIRE(compiled.succeeded());
        REQUIRE(compiled.plan.voiceContexts.front().frameInterpolation
                == (mode == "catmullRom" ? Mode::CatmullRom : Mode::RaisedCosine));
        const auto result = renderPreparedGraph(compiled.plan, 512, 2048, -1, 72);
        const auto split = renderPreparedGraph(compiled.plan, 127, 2048, -1, 72);
        REQUIRE(result.frameRenderCount == spline.frameRenderCount);
        REQUIRE(split.left == result.left);
        REQUIRE(split.right == result.right);
        REQUIRE(std::equal(result.left.begin(), result.left.begin() + 64, spline.left.begin()));
        REQUIRE(result.left != spline.left);
        REQUIRE(result.left != previous);
        previous = result.left;
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Fixed-time spectral frames retain the time source until its cycle boundary",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][fixed-time-control][time-source]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph graph = loadFilterSawGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "voice",
            "pitchIndependentSpectralControl",
            "Pitch-independent spectral control",
            "1").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.front().controlIntervalSamples == 64);

    std::vector<float> initialTimeFrame;
    for (const size_t frameIndex : { 0u, 1u, 23u }) {
        CycleDsp::SpectralStageCaptureRecorder stages;
        REQUIRE(stages.prepare(4096, frameIndex));
        const PartitionedRender rendered = renderPreparedGraph(
                compiled.plan, 512, 1600, -1, 24, 1.f, &stages);
        REQUIRE(rendered.frameRenderCount == 25);
        const auto* timeRaster = stages.record(CycleDsp::SpectralStage::TimeRaster, 0);
        const auto* timeFrame = stages.record(CycleDsp::SpectralStage::TimeFrame, 0);
        const auto* reconstructed = stages.record(
                CycleDsp::SpectralStage::ReconstructedFrame, 0);
        REQUIRE(timeFrame != nullptr);
        REQUIRE(reconstructed != nullptr);
        REQUIRE(reconstructed->frontier == frameIndex * 64);
        if (frameIndex == 0) {
            initialTimeFrame.assign(
                    timeFrame->primary.get(),
                    timeFrame->primary.get() + timeFrame->primary.size());
        }
        if (frameIndex == 1) {
            REQUIRE(timeRaster == nullptr);
            REQUIRE(std::equal(
                    initialTimeFrame.begin(), initialTimeFrame.end(),
                    timeFrame->primary.get()));
        } else {
            REQUIRE(timeRaster != nullptr);
            REQUIRE(timeRaster->frontier == frameIndex * 64);
        }
    }

    const PartitionedRender reference = renderPreparedGraph(
            compiled.plan, 512, 1600, -1, 24);
    for (const int blockSize : { 1, 64, 127 }) {
        const PartitionedRender partitioned = renderPreparedGraph(
                compiled.plan, blockSize, 1600, -1, 24);
        REQUIRE(partitioned.frameRenderCount == reference.frameRenderCount);
        REQUIRE(partitioned.left == reference.left);
        REQUIRE(partitioned.right == reference.right);
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Pitch-independent spectral frontiers preserve timed control causality",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][fixed-time-control][timed-control]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph graph = loadFilterSawGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "voice",
            "pitchIndependentSpectralControl",
            "Pitch-independent spectral control",
            "1").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "morph",
            "yellowSource",
            "Yellow Source",
            "midiCC").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "morph",
            "yellowController",
            "Yellow Controller",
            "74").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "scratchEnvelope1",
            "enabled",
            "Enabled",
            "0").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.voiceContexts.front().controlIntervalSamples == 64);

    const PartitionedRender before = renderPreparedGraph(
            compiled.plan, 512, 256, 63);
    const PartitionedRender on = renderPreparedGraph(
            compiled.plan, 512, 256, 64);
    const PartitionedRender after = renderPreparedGraph(
            compiled.plan, 512, 256, 65);
    REQUIRE(before.left == on.left);
    REQUIRE(before.right == on.right);
    REQUIRE(after.left != on.left);
    REQUIRE(after.right != on.right);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Unison shares spectral frames before and after a randomized scratch segment",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][unison][scratch][guide]") {
    for (const bool fixedTime : { true, false }) {
        DYNAMIC_SECTION("Fixed time " << fixedTime) {
            auto graph = loadFilterSawGraph();
            REQUIRE(GraphNodeStateEditor().setNodeParameter(
                    graph, "voice", "pitchIndependentSpectralControl", "Control",
                    fixedTime ? "1" : "0").succeeded());
            REQUIRE(graph.assignGuideCurve({ "guide1", "scratchEnvelope1",
                    { 3, GuideCurveField::Time }, GuideCurveTargetKind::EnvelopeCubeComponent }));

            auto component = *graph.findGuideCurve("guide1");
            component.id = "component";
            component.shortLabel = "G2";
            component.noise = 0.06f;
            REQUIRE(graph.addGuideCurve(component));
            REQUIRE(graph.assignGuideCurve({ component.id, "timeLayer1", { 0, GuideCurveField::Time } }));
            REQUIRE(graph.assignGuideCurve({ component.id, "magnitudeLayer1", { 0, GuideCurveField::Time } }));

            const auto compile = [&] {
                auto result = GraphCompiler().compile(graph);
                REQUIRE(result.succeeded());
                CycleDsp::UnisonIndividualConfiguration unison;
                unison.order = 2;
                unison.pans[0] = 0.f;
                unison.pans[1] = 1.f;
                result.plan.voiceContexts.front().lanes = CycleDsp::UnisonCore::makeIndividualLayout(unison);
                return std::move(result.plan);
            };
            const auto plain = compile();
            const auto baseline = renderPreparedGraph(plain, 256, 2048, -1, 72, 0.25f);
            REQUIRE(baseline.left == baseline.right);
            auto guide = *graph.findGuideCurve("guide1");
            guide.noise = 0.2f;
            REQUIRE(graph.replaceGuideCurve(guide));
            const auto varying = compile();
            const auto split = renderPreparedGraph(varying, 256, 2048, -1, 72, 0.25f);
            CAPTURE(baseline.frameRenderCount, split.frameRenderCount);
            REQUIRE(split.frameRenderCount > baseline.frameRenderCount);
            REQUIRE(split.frameRenderCount < 2 * baseline.frameRenderCount);
            REQUIRE(maximumDifference(split.left, split.right) > 1.e-6f);
            REQUIRE(std::equal(split.left.begin(), split.left.begin() + 200, baseline.left.begin()));
            REQUIRE(std::equal(split.left.end() - 256, split.left.end(), split.right.end() - 256));
            // Rendering extra frames must not consume the next cycle's oscillator noise.
            REQUIRE(std::equal(split.left.end() - 256, split.left.end(), baseline.left.end() - 256));
            // Reprepare an existing plan after editing just the scratch guide.
            auto edited = plain;
            AudioExecutionSpec spec;
            spec.maximumFrameCount = 512;
            spec.sampleRate = 48000.;
            GraphAudioExecutor executor;
            executor.prepareExecution(edited, spec);
            const auto step = edited.dependencyIndex.stepIndexById.at("scratchEnvelope1");
            auto& replacement = edited.steps[(size_t) step].configuration;
            const auto revision = replacement.revision;
            replacement = varying.steps[(size_t) step].configuration;
            replacement.revision = revision + 1;
            const auto repeat = renderPreparedGraph(edited, fixedTime ? 127 : 256,
                    2048, -1, 72, 0.25f, nullptr, &executor);
            REQUIRE(repeat.frameRenderCount == split.frameRenderCount);
            REQUIRE(repeat.left == split.left);
            REQUIRE(repeat.right == split.right);
        }
    }
}

TEST_CASE("Pitch-independent spectral frame generation is shared across Unison lanes",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][fixed-time-control][unison]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(
            loadOscillatorPresetGraph("acoustic-2"));
    REQUIRE(compiled.succeeded());
    GraphExecutionPlan singlePlan = compiled.plan;
    GraphExecutionPlan unisonPlan = compiled.plan;

    CycleDsp::UnisonGroupConfiguration singleConfiguration;
    singleConfiguration.order = 1;
    singlePlan.voiceContexts.front().lanes
            = CycleDsp::UnisonCore::makeGroupLayout(singleConfiguration);
    CycleDsp::UnisonGroupConfiguration unisonConfiguration;
    unisonConfiguration.order = 4;
    unisonConfiguration.detuneWidthCents = 18.f;
    unisonConfiguration.panSpread = 1.f;
    unisonPlan.voiceContexts.front().lanes
            = CycleDsp::UnisonCore::makeGroupLayout(unisonConfiguration);

    const PartitionedRender single = renderPreparedGraph(
            singlePlan, 256, 512, -1, 21, 0.496183206f);
    const PartitionedRender unison = renderPreparedGraph(
            unisonPlan, 256, 512, -1, 21, 0.496183206f);
    REQUIRE(single.frameRenderCount == 8);
    REQUIRE(unison.frameRenderCount == single.frameRenderCount);
    REQUIRE(unison.left != unison.right);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Fixed-time Unison follows pitch changes between spectral frames",
        "[cycle-v2][runtime][oscillator-region][fixed-time-control][unison]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto plan = loadFilterSawPlan();
    REQUIRE(plan.oscillatorRegions.size() == 1);
    CycleDsp::UnisonGroupConfiguration configuration;
    configuration.order = 4;
    configuration.detuneWidthCents = 18.f;
    configuration.panSpread = 1.f;
    const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);

    constexpr int length = 128;
    float offsets[length] {};
    float envelope[length] {};
    std::fill(envelope, envelope + length, 0.5f);
    std::fill(offsets + 11, offsets + 49, 2.25f);
    std::fill(envelope + 27, envelope + 85, 0.6f);

    auto render = [&](int blockSize) {
        SpectralFrameTransformStage rendererTransforms;
        SpectralOscillatorFrameRenderer renderer(rendererTransforms);
        REQUIRE(renderer.prepare(plan, plan.oscillatorRegions.front(), 16384));
        REQUIRE_FALSE(renderer.hasPitchEnvelope());
        SpectralOscillatorRegionRuntime runtime;
        REQUIRE(runtime.prepare(length, 4096, 16384, 44100.0, layout, 64, true));

        std::array<std::array<float, length>, 2> output {};
        AudioVoiceContext voice;
        voice.oscillatorPitchOffsets = Buffer<float>(offsets, length);
        PreparedOscillatorProcessContext context;
        context.voice = &voice;
        context.midiNote = 60;
        context.velocity = 1.f;
        context.timing.sampleRate = 44100.0;
        context.blockFrameCount = length;
        for (int start = 0; start < length; start += blockSize) {
            const int count = std::min(blockSize, length - start);
            context.voiceSampleStart = start;
            context.blockSampleStart = start;
            context.pitchEnvelope = Buffer<float>(envelope + start, count);
            context.left = Buffer<float>(output[0].data() + start, count);
            context.right = Buffer<float>(output[1].data() + start, count);
            REQUIRE(runtime.process(context, renderer));
        }
        return output;
    };

    const auto reference = render(1);
    REQUIRE(render(length) == reference);
    REQUIRE(render(37) == reference);
    std::fill(offsets, offsets + length, 0.f);
    const auto envelopeOnly = render(length);
    REQUIRE(envelopeOnly != reference);
    std::fill(envelope, envelope + length, 0.5f);
    REQUIRE(render(length) != envelopeOnly);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Fixed-time Unison retains the stereo sum of a static filtered frame",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][fixed-time-control][unison][parity]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(
            loadOscillatorPresetGraph("filter-saw"));
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.oscillatorRegions.size() == 1);

    CycleDsp::UnisonGroupConfiguration configuration;
    configuration.order = 8;
    configuration.detuneWidthCents = 0.f;
    configuration.panSpread = 1.f;
    configuration.phaseSpread = 1.f;
    const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
    SpectralFrameTransformStage legacyRendererTransforms;
    SpectralOscillatorFrameRenderer legacyRenderer(legacyRendererTransforms);
    SpectralFrameTransformStage fixedRendererTransforms;
    SpectralOscillatorFrameRenderer fixedRenderer(fixedRendererTransforms);
    const auto& region = compiled.plan.oscillatorRegions.front();
    REQUIRE(legacyRenderer.prepare(compiled.plan, region, 16384));
    REQUIRE(fixedRenderer.prepare(compiled.plan, region, 16384));

    SpectralOscillatorRegionRuntime legacy;
    SpectralOscillatorRegionRuntime fixed;
    REQUIRE(legacy.prepare(128, 4096, 16384, 44100.0, layout, 256, false));
    REQUIRE(fixed.prepare(128, 4096, 16384, 44100.0, layout, 256, true));
    float legacyLeft[128] {};
    float legacyRight[128] {};
    float fixedLeft[128] {};
    float fixedRight[128] {};
    REQUIRE(legacy.process(
            60, 1.f, {},
            Buffer<float>(legacyLeft, 128),
            Buffer<float>(legacyRight, 128),
            legacyRenderer));
    REQUIRE(fixed.process(
            60, 1.f, {},
            Buffer<float>(fixedLeft, 128),
            Buffer<float>(fixedRight, 128),
            fixedRenderer));

    const float middleLeftDifference = Buffer<float>(legacyLeft + 16, 96).normDiffL2(
            Buffer<float>(fixedLeft + 16, 96));
    const float middleRightDifference = Buffer<float>(legacyRight + 16, 96).normDiffL2(
            Buffer<float>(fixedRight + 16, 96));
    REQUIRE(Buffer<float>(fixedLeft, 128).normL2() > 0.1f);
    REQUIRE(Buffer<float>(fixedRight, 128).normL2() > 0.1f);
    REQUIRE(middleLeftDifference < 1.0e-4f);
    REQUIRE(middleRightDifference < 1.0e-4f);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Prepared oscillator preset matrix is independent of host block partitions",
        "[cycle-v2][runtime][oscillator-region][live-modulation][partition-matrix]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    struct PresetCase {
        String name;
        float voiceDurationSeconds;
    };
    const std::array presets {
            PresetCase { "saw", 1.2669865f },
            PresetCase { "filter-saw", 0.47689545f },
            PresetCase { "pwm", 1.2669865f },
            PresetCase { "dunk-2", 0.5069265f },
            PresetCase { "japan-drum", 1.0113605f }
    };
    for (const auto& preset : presets) {
        const auto compiled = GraphCompiler().compile(
                loadOscillatorPresetGraph(preset.name));
        REQUIRE(compiled.succeeded());
        REQUIRE_FALSE(compiled.plan.oscillatorRegions.empty());
        REQUIRE(std::all_of(
                compiled.plan.oscillatorRegions.begin(),
                compiled.plan.oscillatorRegions.end(),
                [&](const OscillatorRegionPlan& region) {
                    return supportsPreparedOscillatorRegion(compiled.plan, region);
                }));
        for (const int midiNote : { 36, 48, 60, 72 }) {
            for (const int sampleCount : { 1024, 4096 }) {
                DYNAMIC_SECTION(preset.name << " note " << midiNote
                        << " samples " << sampleCount) {
                    const PartitionedRender reference = renderPreparedGraph(
                            compiled.plan,
                            512,
                            sampleCount,
                            -1,
                            midiNote,
                            preset.voiceDurationSeconds);
                    for (const int blockSize : { 64, 127, 256 }) {
                        const PartitionedRender partitioned = renderPreparedGraph(
                                compiled.plan,
                                blockSize,
                                sampleCount,
                                -1,
                                midiNote,
                                preset.voiceDurationSeconds);
                        REQUIRE(partitioned.frameRenderCount
                                == reference.frameRenderCount);
                        REQUIRE(maximumDifference(
                                partitioned.scratch,
                                reference.scratch) == 0.f);
                        REQUIRE(maximumDifference(
                                partitioned.left,
                                reference.left) == 0.f);
                        REQUIRE(maximumDifference(
                                partitioned.right,
                                reference.right) == 0.f);
                    }
                }
            }
        }
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Prepared spectral preset frames rerasterize at live morph positions",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][live-modulation]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto filterSawFrames = renderPreparedPresetFrames("filter-saw");
    REQUIRE(filterSawFrames[0] != filterSawFrames[1]);
    REQUIRE(presetHasEvolvingSpectralRaster("japan-drum"));
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Timed controls enter prepared frames at the synthesis-cycle frontier",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][timed-control]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph graph = loadFilterSawGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "morph",
            "yellowSource",
            "Yellow Source",
            "midiCC").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "morph",
            "yellowController",
            "Yellow Controller",
            "74").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "scratchEnvelope1",
            "enabled",
            "Enabled",
            "0").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    const PartitionedRender before = renderPreparedGraph(compiled.plan, 512, 512, 90);
    const PartitionedRender on = renderPreparedGraph(compiled.plan, 512, 512, 91);
    const PartitionedRender after = renderPreparedGraph(compiled.plan, 512, 512, 92);
    REQUIRE(before.left == on.left);
    REQUIRE(before.right == on.right);
    REQUIRE(after.left != on.left);
    REQUIRE(after.right != on.right);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Prepared spectral scratch follows the authored envelope attachment",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][scratch]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph enabledGraph = loadFilterSawGraph();
    const auto enabled = GraphCompiler().compile(enabledGraph);
    REQUIRE(enabled.succeeded());

    NodeGraph disabledGraph = enabledGraph;
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            disabledGraph,
            "scratchEnvelope1",
            "enabled",
            "Enabled",
            "0").succeeded());
    const auto disabled = GraphCompiler().compile(disabledGraph);
    REQUIRE(disabled.succeeded());

    const PartitionedRender withScratch = renderPreparedGraph(
            enabled.plan, 256, 2048);
    const PartitionedRender withoutScratch = renderPreparedGraph(
            disabled.plan, 256, 2048);
    REQUIRE(withScratch.left != withoutScratch.left);
    REQUIRE(withScratch.right != withoutScratch.right);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Spectral frame refresh count is independent of Unison order",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][unison][live-modulation]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph graph = loadFilterSawGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "scratchEnvelope1",
            "enabled",
            "Enabled",
            "0").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    GraphExecutionPlan singlePlan = compiled.plan;
    GraphExecutionPlan unisonPlan = singlePlan;
    REQUIRE(singlePlan.voiceContexts.size() == 1);
    REQUIRE(unisonPlan.voiceContexts.size() == 1);

    CycleDsp::UnisonGroupConfiguration singleConfiguration;
    singleConfiguration.order = 1;
    singlePlan.voiceContexts.front().lanes
            = CycleDsp::UnisonCore::makeGroupLayout(singleConfiguration);

    CycleDsp::UnisonGroupConfiguration unisonConfiguration;
    unisonConfiguration.order = 4;
    unisonConfiguration.detuneWidthCents = 18.f;
    unisonConfiguration.panSpread = 1.f;
    unisonPlan.voiceContexts.front().lanes
            = CycleDsp::UnisonCore::makeGroupLayout(unisonConfiguration);

    const PartitionedRender single = renderPreparedGraph(singlePlan, 256, 2048);
    const PartitionedRender unison = renderPreparedGraph(unisonPlan, 256, 2048);
    REQUIRE(single.frameRenderCount > 1);
    REQUIRE(unison.frameRenderCount == single.frameRenderCount);
    REQUIRE(unison.left != unison.right);
    constexpr float legacyFrameLatchPartitionTolerance = 2.0e-2f;
    for (const int blockSize : { 64, 127, 512 }) {
        DYNAMIC_SECTION("Unison block size " << blockSize) {
            const PartitionedRender partitioned = renderPreparedGraph(
                    unisonPlan,
                    blockSize,
                    2048);
            REQUIRE(partitioned.frameRenderCount == unison.frameRenderCount);
            REQUIRE(maximumDifference(partitioned.left, unison.left)
                    < legacyFrameLatchPartitionTolerance);
            REQUIRE(maximumDifference(partitioned.right, unison.right)
                    < legacyFrameLatchPartitionTolerance);
        }
    }
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Prepared spectral regions reject unresolved live controls",
        "[cycle-v2][runtime][oscillator-region][spectral-frame][fallback]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    GraphExecutionPlan plan = loadFilterSawPlan();
    REQUIRE(plan.oscillatorRegions.size() == 1);
    REQUIRE(SpectralOscillatorFrameRenderer::supports(
            plan,
            plan.oscillatorRegions.front()));
    bool invalidated = false;
    for (auto& step : plan.steps) {
        for (auto& input : step.inputs) {
            if (input.destPortId == "yellow") {
                input.sourceBufferIndex = -1;
                invalidated = true;
                break;
            }
        }
        if (invalidated) {
            break;
        }
    }
    REQUIRE(invalidated);
    REQUIRE_FALSE(SpectralOscillatorFrameRenderer::supports(
            plan,
            plan.oscillatorRegions.front()));
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Trombone pitch follows notes independently of host callback size",
        "[cycle-v2][runtime][trombone]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(loadOscillatorPresetGraph("trombone"));
    REQUIRE(compiled.succeeded());
    const auto full = renderPreparedGraph(compiled.plan, 512, 24000, -1, 60);
    const auto split = renderPreparedGraph(compiled.plan, 127, 24000, -1, 60);
    const auto octave = renderPreparedGraph(compiled.plan, 256, 24000, -1, 72);
    double error = 0.0;
    double energy = 0.0;
    for (size_t i = 0; i < full.left.size(); ++i) {
        error += std::abs(full.left[i] - split.left[i]);
        energy += std::abs(full.left[i]);
    }
    REQUIRE(energy > 0.01);
    REQUIRE(error / energy < 0.01);
    const auto periodicity = [](const std::vector<float>& audio, int expectedPeriod) {
        double best = 0.0;
        for (int lag = expectedPeriod - 3; lag <= expectedPeriod + 3; ++lag) {
            double cross = 0.0;
            double energyA = 0.0;
            double energyB = 0.0;
            for (size_t i = 4800; i < 9600; ++i) {
                cross += audio[i] * audio[i + (size_t) lag];
                energyA += audio[i] * audio[i];
                energyB += audio[i + (size_t) lag] * audio[i + (size_t) lag];
            }
            best = std::max(best, cross / std::sqrt(energyA * energyB));
        }
        return best;
    };
    REQUIRE(periodicity(full.left, 183) > 0.8);
    REQUIRE(periodicity(octave.left, 92) > 0.8);
#endif
}
