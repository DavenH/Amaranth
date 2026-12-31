#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include <Curve/GuideCurveProvider.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Sampling/WaveformSampler.h>

#include "AudioPresetFixture.h"
#include "Graph/GraphSerializer.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/EnvelopeSignalProcessor.h"
#include "Runtime/NodeAudioProcessor.h"
#include "Runtime/PreparedCycleEnvelopeBank.h"

using namespace CycleV2;
using namespace juce;

namespace {

class EnvelopeProcessorAdapter final : public NodeAudioProcessor {
public:
    explicit EnvelopeProcessorAdapter(EnvelopeSignalProcessor& processor) : processor(processor) {}

    AudioModuleRole role() const override { return AudioModuleRole::Envelope; }
    void process(AudioProcessContext&) override {}
    const CycleEnvelopePlaybackSource* cycleEnvelopePlaybackSource() const override {
        return &processor;
    }

private:
    EnvelopeSignalProcessor& processor;
};

void prepareProcessor(
        EnvelopeSignalProcessor& processor,
        const String& nodeId,
        const std::shared_ptr<const EnvelopeConfiguration>& configuration) {
    processor.adoptConfiguration({ 1, nodeId, configuration });
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 8;
    spec.sampleRate = 44100.0;
    processor.prepareExecution(spec);

    AudioProcessContext noteOn;
    noteOn.frameCount = 8;
    noteOn.timing.sampleRate = spec.sampleRate;
    noteOn.outputPorts = {
            { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono }
    };
    noteOn.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    processor.process(noteOn);
}

TEST_CASE("Pitch bank reconciles live generations without changing configuration identity",
        "[cycle-v2][envelope][runtime][live]") {
    EnvelopeNodeModel model;
    EnvelopeMesh& mesh = model.getMesh();
    mesh.destroy();
    constexpr float phases[] { 0.f, 0.45f, 1.f };
    constexpr float amplitudes[] { 0.2f, 0.8f, 0.5f };
    for (int cubeIndex = 0; cubeIndex < 3; ++cubeIndex) {
        auto* cube = new VertCube(&mesh);
        for (int vertexIndex = 0; vertexIndex < (int) VertCube::numVerts; ++vertexIndex) {
            bool time, red, blue;
            VertCube::getPoles(vertexIndex, time, red, blue);
            Vertex* vertex = cube->getVertex(vertexIndex);
            vertex->values[Vertex::Time] = time ? 1.f : 0.f;
            vertex->values[Vertex::Red] = red ? 1.f : 0.f;
            vertex->values[Vertex::Blue] = blue ? 1.f : 0.f;
            vertex->values[Vertex::Phase] = cubeIndex == 1 && red ? 0.75f : phases[cubeIndex];
            vertex->values[Vertex::Amp] = amplitudes[cubeIndex];
            vertex->values[Vertex::Curve] = 0.5f;
        }
        mesh.addCube(cube);
    }
    mesh.loopCubes.insert(mesh.getCubes()[0]);
    mesh.sustainCubes.insert(mesh.getCubes()[1]);
    REQUIRE(model.synchronizeFromMesh(nullptr));
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration(
            { { "purpose", "Purpose", "pitch" }, { "red", "Red", "0" },
                    { "dimensionCount", "Dimensions", "2" } },
            CurveNodeModelState::copyOf(model, 0.f, 0.5f, model.revision()));
    REQUIRE(configuration != nullptr);
    EnvelopeSignalProcessor processor;
    prepareProcessor(processor, "pitch", configuration);
    EnvelopeProcessorAdapter source(processor);
    GraphExecutionPlan plan;
    plan.dependencyIndex.stepIndexById["pitch"] = 0;
    PreparedCycleEnvelopeBank bank;
    REQUIRE(bank.prepare(plan, {}, { &source }, 2, "pitch"));
    bank.applyLifecycleEvent({ NoteLifecycleType::NoteOn, 0, 0 });
    bank.advanceLane(0, 67, 0.01);
    bank.advanceLane(1, 80, 0.01);

    AudioProcessContext update;
    update.frameCount = 8;
    update.liveEnvelopeMorph = true;
    update.captureTraversalGrid = false;
    update.inputs.push_back({});
    update.inputs.back().block.samples = SignalBuffer { 1.f };
    update.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
    processor.process(update);
    // A low oscillator period can span several host blocks without advancing this bank.
    for (const float red : { 0.2f, 0.4f, 1.f }) {
        update.inputs.front().block.samples.front() = red;
        processor.process(update);
    }
    REQUIRE(processor.cycleEnvelopeGeneration() == 5);
    REQUIRE(processor.cycleEnvelopeConfiguration() == configuration.get());
    const auto replacement = processor.cycleEnvelopePlaybackView();
    const float expectedFirst = Rasterization::WaveformSampler::sampleAt(
            replacement.loop.waveform, false, 0.22 / 0.45 * 0.75);
    const float expectedSecond = Rasterization::WaveformSampler::sampleAt(
            replacement.loop.waveform, false, 0.35 / 0.45 * 0.75);
    PlaybackCursorCapture cursor;
    cursor.nodeKey = (uint64_t) String("pitch").hashCode64();
    bank.advanceAll(1, 0.01, &cursor);
    REQUIRE(cursor.hasEnvelopeTime);
    REQUIRE(cursor.envelopeTime == Catch::Approx(0.35 / 0.45 * 0.75 + 0.01));
    REQUIRE(bank.pitchValue(0) == Catch::Approx(expectedFirst));
    REQUIRE(bank.pitchValue(1) == Catch::Approx(expectedSecond));
    REQUIRE(bank.pitchValue(0) != Catch::Approx(bank.pitchValue(1)));
}

std::vector<std::array<float, 3>> renderPitchLanes(
        PreparedCycleEnvelopeBank& bank,
        uint32_t seed) {
    bank.reset();
    bank.applyLifecycleEvent({ NoteLifecycleType::NoteOn, 0, 0 });
    bank.setVoiceLifecycleSeed(seed);

    std::vector<std::array<float, 3>> values;
    for (int cycle = 0; cycle < 512; ++cycle) {
        std::array<float, 3> laneValues {};
        for (int lane = 0; lane < 3; ++lane) {
            bank.advanceLane(lane, 1, 0.01);
            laneValues[(size_t) lane] = bank.pitchValue(lane);
        }
        values.push_back(laneValues);
    }
    return values;
}

}

TEST_CASE("Pitch Envelope Guide phase is distinct per Unison lane and stable per note seed",
        "[cycle-v2][envelope][guide][unison][runtime]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = audioPresetFile("brass-section");
    const GraphLoadResult loaded = GraphSerializer().loadJsonString(
            preset.loadFileAsString());
    REQUIRE(loaded.succeeded());
    const Node* pitch = loaded.graph.findNode("pitchEnvelope1");
    REQUIRE(pitch != nullptr);
    auto configuration = EnvelopeSignalProcessor::buildConfiguration(
            pitch->parameters, pitch->model, &loaded.graph, pitch->id);
    REQUIRE(configuration != nullptr);
    REQUIRE(configuration->rasterizer->preparedPlaybackView().display.guideCurveRegions.empty());

    EnvelopeSignalProcessor liveProcessor;
    prepareProcessor(liveProcessor, pitch->id, configuration);
    REQUIRE_FALSE(liveProcessor.cycleEnvelopePlaybackView()
            .display.guideCurveRegions.empty());

    EnvelopeProcessorAdapter source(liveProcessor);
    GraphExecutionPlan plan;
    plan.dependencyIndex.stepIndexById[pitch->id] = 0;
    std::vector<NodeAudioProcessor*> processors { &source };
    PreparedCycleEnvelopeBank bank;
    REQUIRE(bank.prepare(plan, {}, processors, 3, pitch->id));

    const auto first = renderPitchLanes(bank, 101u);
    const auto repeated = renderPitchLanes(bank, 101u);
    const auto nextNote = renderPitchLanes(bank, 202u);
    REQUIRE(first == repeated);
    REQUIRE(first != nextNote);

    bool lanesDiffer = false;
    for (const auto& cycle : first) {
        lanesDiffer |= cycle[0] != cycle[1] || cycle[1] != cycle[2];
    }
    REQUIRE(lanesDiffer);

    EnvRasterizer legacy(
            configuration->guideCurveProvider.get(), "BrassPitchComparison");
    legacy.setMesh(configuration->mesh.get());
    legacy.setMorphPosition(configuration->morph);
    legacy.setLowresCurves(configuration->lowResolution);
    legacy.setCalcDepthDimensions(false);
    legacy.setWantOneSamplePerCycle(true);
    legacy.renderWaveformOnly(configuration->mesh.get(), 0.f);
    legacy.ensureParamSize(3);
    Random lifecycleRandom(101);
    legacy.updateOffsetSeeds(
            Rasterization::GuideCurveSeed::voiceLifecycle(
                    (uint32_t) lifecycleRandom.nextInt()));
    legacy.setNoteOn();
    MeshLibrary::EnvProps props;
    props.active = true;
    bool legacyActive = true;
    std::vector<std::array<float, 3>> legacyValues;
    legacyValues.reserve(first.size());
    for (size_t index = 0; index < first.size(); ++index) {
        std::array<float, 3> laneValues {};
        for (int lane = 0; lane < 3; ++lane) {
            legacyActive &= legacy.renderToBuffer(
                    1,
                    0.01,
                    EnvRasterizer::headUnisonIndex + lane,
                    props,
                    1.f);
            laneValues[(size_t) lane] = legacy.getSustainLevel(
                    EnvRasterizer::headUnisonIndex + lane);
        }
        legacyValues.push_back(laneValues);
    }
    REQUIRE(legacyActive);
    REQUIRE(first == legacyValues);

    NodeGraph plainGraph = loaded.graph;
    REQUIRE(plainGraph.removeGuideAssignment(
            pitch->id, { 1, GuideCurveField::Time }));
    auto plainConfiguration = EnvelopeSignalProcessor::buildConfiguration(
            pitch->parameters, pitch->model, &plainGraph, pitch->id);
    REQUIRE(plainConfiguration != nullptr);
    EnvelopeSignalProcessor plainProcessor;
    prepareProcessor(plainProcessor, pitch->id, plainConfiguration);
    EnvelopeProcessorAdapter plainSource(plainProcessor);
    std::vector<NodeAudioProcessor*> plainProcessors { &plainSource };
    PreparedCycleEnvelopeBank plainBank;
    REQUIRE(plainBank.prepare(plan, {}, plainProcessors, 3, pitch->id));
    const auto plain = renderPitchLanes(plainBank, 101u);
    REQUIRE(std::all_of(plain.begin(), plain.end(), [](const auto& cycle) {
        return cycle[0] == cycle[1] && cycle[1] == cycle[2];
    }));
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Spectral envelope bank samples one shared position unless the assigned guide varies",
        "[cycle-v2][runtime][envelope][unison][guide]") {
    class MeasuredEnvelope final : public EnvelopeSignalProcessor {
    public:
        Rasterization::PreparedEnvelopePlaybackView cycleEnvelopePlaybackView() const override {
            ++reads;
            return EnvelopeSignalProcessor::cycleEnvelopePlaybackView();
        }

        mutable int reads {};
    };

    auto graph = loadAudioPreset("filter-saw");
    const auto* scratch = graph.findNode("scratchEnvelope1");
    REQUIRE(scratch != nullptr);
    REQUIRE(graph.assignGuideCurve({ "guide1", scratch->id,
            { 3, GuideCurveField::Time }, GuideCurveTargetKind::EnvelopeCubeComponent }));
    GraphExecutionPlan plan;
    plan.steps.resize(2);
    plan.steps[0].nodeId = scratch->id;
    plan.steps[1].attachments.push_back({ scratch->id, "env", "scratch", PortDomain::EnvelopeSignal, 0 });
    plan.buffers.resize(1);
    plan.buffers.front().firstProducerStep = 0;
    OscillatorRegionPlan region;
    region.strategy = OscillatorExecutionStrategy::SharedSpectralFrame;
    region.stepIndices = { 1 };
    const auto measure = [&](float noise, float vertical, float phase, bool enabled) {
        auto guide = *graph.findGuideCurve("guide1");
        guide.noise = noise;
        guide.dcOffset = vertical;
        guide.phase = phase;
        guide.enabled = enabled;
        REQUIRE(graph.replaceGuideCurve(guide));
        const auto config = EnvelopeSignalProcessor::buildConfiguration(
                scratch->parameters, scratch->model, &graph, scratch->id);
        REQUIRE(config != nullptr);
        MeasuredEnvelope processor;
        prepareProcessor(processor, scratch->id, config);
        EnvelopeProcessorAdapter source(processor);
        PreparedCycleEnvelopeBank bank;
        REQUIRE(bank.prepare(plan, region, { &source }, 8));
        const auto play = [&](uint32_t seed) {
            bank.reset();
            bank.applyLifecycleEvent({ NoteLifecycleType::NoteOn, 0, 0 });
            bank.setVoiceLifecycleSeed(seed);
            bank.advanceAll(4, 0.01);
            processor.reads = 0;
            bank.advanceAll(1, 0.01);
            return bank.value(0, 0);
        };
        const float first = play(101);
        if (enabled && (noise > 0.f || vertical > 0.f)) {
            REQUIRE(bank.value(0, 0) != bank.value(0, 7));
        } else if (processor.reads == 1) {
            REQUIRE(bank.value(0, 0) == bank.value(0, 7));
        }
        if (enabled && noise > 0.f) {
            REQUIRE(play(101) == first);
            REQUIRE(play(202) != first);
        }
        return processor.reads;
    };

    REQUIRE(measure(0.f, 0.f, 0.f, true) == 1);
    REQUIRE(measure(0.2f, 0.f, 0.f, true) == 8);
    REQUIRE(measure(0.f, 0.2f, 0.f, true) == 8);
    REQUIRE(measure(0.f, 0.f, 0.2f, true) == 8);
    REQUIRE(measure(0.2f, 0.2f, 0.2f, false) == 1);
}
