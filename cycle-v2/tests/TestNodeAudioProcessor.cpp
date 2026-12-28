#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "Runtime/AudioProcessContextUtils.h"
#include "Runtime/NodeAudioProcessor.h"
#include "Runtime/SmoothedMorphPosition.h"
#include "Runtime/TrimeshMorphResolver.h"
#include "Graph/GraphNodeFactory.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/EnvelopeMeshState.h"
#include "Nodes/Envelope/EnvelopeSignalProcessor.h"
#include "Runtime/PreviewTraversal.h"
#include "Nodes/Trimesh/Dsp/TrimeshBlockwiseDsp.h"

#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/VertCube.h>

#include <algorithm>
#include <cmath>
#include <numeric>

using namespace CycleV2;

TEST_CASE("Morph controls smooth monotonically and independently of block partitioning",
        "[cycle-v2][runtime][morph][smoothing]") {
    SmoothedMorphPosition whole;
    SmoothedMorphPosition partitioned;
    const MorphPosition initial(0.f, 0.f, 0.75f);
    const MorphPosition target(1.f, 1.f, 0.25f);
    whole.reset(initial);
    partitioned.reset(initial);
    whole.setTargets(target);
    partitioned.setTargets(target);

    REQUIRE(whole.advance(64, 44100.0) == 64);
    REQUIRE(partitioned.advance(32, 44100.0) == 32);
    const float halfway = partitioned.current().red.getCurrentValue();
    REQUIRE(partitioned.advance(32, 44100.0) == 32);

    REQUIRE(halfway > 0.f);
    REQUIRE(halfway < whole.current().red.getCurrentValue());
    REQUIRE(whole.current().red.getCurrentValue() < 1.f);
    REQUIRE(partitioned.current().red.getCurrentValue()
            == Catch::Approx(whole.current().red.getCurrentValue()));
    REQUIRE(partitioned.current().blue.getCurrentValue()
            == Catch::Approx(whole.current().blue.getCurrentValue()));
}

TEST_CASE("Trimesh morph resolution shares control and scratch semantics",
        "[cycle-v2][runtime][morph][scratch]") {
    SignalPayload yellow;
    SignalPayload red;
    SignalPayload blue;
    SignalPayload scratch;
    yellow.block.samples = SignalBuffer { 0.2f, 0.3f, 0.4f, 0.5f };
    red.block.samples = SignalBuffer { 0.3f, 0.4f, 0.5f, 0.6f };
    blue.block.samples = SignalBuffer { 0.4f, 0.5f, 0.6f, 0.7f };
    scratch.block.samples = SignalBuffer { 0.8f, 0.7f, 0.6f, 0.5f };
    const TrimeshMorphInputs inputs {
            { &yellow, &red, &blue },
            {},
            {},
            &scratch
    };
    const MorphPosition fallback(0.1f, 0.1f, 0.1f);
    TrimeshMorphResolver ordinary;
    TrimeshMorphResolver prepared;
    ordinary.reset(fallback);
    prepared.reset(fallback);

    const MorphPosition ordinaryMorph = ordinary.resolve(
            inputs,
            fallback,
            PortDomain::TimeSignal,
            Vertex::Time,
            2,
            32,
            48000.0,
            true);
    const MorphPosition preparedMorph = prepared.resolve(
            inputs,
            fallback,
            PortDomain::TimeSignal,
            Vertex::Time,
            2,
            32,
            48000.0,
            true);

    REQUIRE(preparedMorph.time.getCurrentValue() == Catch::Approx(0.6f));
    REQUIRE(preparedMorph.red.getCurrentValue()
            == Catch::Approx(ordinaryMorph.red.getCurrentValue()));
    REQUIRE(preparedMorph.blue.getCurrentValue()
            == Catch::Approx(ordinaryMorph.blue.getCurrentValue()));

    const MorphPosition withoutScratch = prepared.resolve(
            inputs,
            fallback,
            PortDomain::TimeSignal,
            Vertex::Time,
            2,
            0,
            48000.0,
            false);
    REQUIRE(withoutScratch.time.getCurrentValue() == Catch::Approx(0.4f));
}

TEST_CASE("Prepared oscillator depth morph snaps to routed note-start controls",
        "[cycle-v2][runtime][morph][note-start][parity]") {
    SignalPayload yellow;
    SignalPayload red;
    SignalPayload blue;
    yellow.block.samples = SignalBuffer { 0.2f };
    red.block.samples = SignalBuffer { 0.37f };
    blue.block.samples = SignalBuffer { 0.19f };
    const TrimeshMorphInputs inputs {
            { &yellow, &red, &blue },
            {},
            {},
            nullptr
    };
    const MorphPosition fallback(0.5f, 0.5f, 0.5f);
    TrimeshMorphResolver resolver;
    resolver.reset(fallback, true);

    const MorphPosition first = resolver.resolve(
            inputs,
            fallback,
            PortDomain::SpectralMagnitudeSignal,
            Vertex::Time,
            0,
            1,
            48000.0,
            false);

    REQUIRE(first.time.getCurrentValue() == 0.2f);
    REQUIRE(first.red.getCurrentValue() == 0.37f);
    REQUIRE(first.blue.getCurrentValue() == 0.19f);
}

TEST_CASE("Envelope preparation preserves Cycle purpose resolution",
        "[cycle-v2][runtime][envelope][parity]") {
    const auto configurationFor = [](const String& purpose) {
        return EnvelopeSignalProcessor::buildConfiguration({
                { "purpose", "Purpose", purpose }
        });
    };

    const auto volume = configurationFor("volume");
    const auto pitch = configurationFor("pitch");
    const auto scratch = configurationFor("scratch");
    REQUIRE(volume != nullptr);
    REQUIRE(pitch != nullptr);
    REQUIRE(scratch != nullptr);
    REQUIRE_FALSE(volume->lowResolution);
    REQUIRE(pitch->lowResolution);
    REQUIRE(scratch->lowResolution);
}

TEST_CASE("Envelope preparation fixes time while retaining red and blue morph",
        "[cycle-v2][runtime][envelope][parity]") {
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration({
            { "red", "Red", "0.2" },
            { "blue", "Blue", "0.8" }
    });

    REQUIRE(configuration != nullptr);
    REQUIRE(configuration->realtimePlan.request.morph.time.getCurrentValue()
            == Catch::Approx(0.f));
    REQUIRE(configuration->realtimePlan.request.morph.red.getCurrentValue()
            == Catch::Approx(0.2f));
    REQUIRE(configuration->realtimePlan.request.morph.blue.getCurrentValue()
            == Catch::Approx(0.8f));
}

namespace {

std::vector<NodeParameter> curveParameters(std::vector<FlatCurveVertex> vertices) {
    (void) vertices;
    return {};
}

NodeModelStatePtr curveModel(std::vector<FlatCurveVertex> vertices) {
    FlatCurveModel model;
    REQUIRE(model.replaceVertices(std::move(vertices)));
    return CurveNodeModelState::copyOf(model, model.revision());
}

std::vector<NodeParameter> envelopeParameters(const String& payload = EnvelopeMeshState::defaultSnapshot()) {
    (void) payload;
    return { { "dimensionCount", "Dimensions", "3" } };
}

SignalPayload payload(std::initializer_list<float> samples) {
    SignalPayload result;
    result.block.samples = std::vector<float>(samples);
    result.domain = PortDomain::TimeSignal;
    result.channelLayout = ChannelLayout::LinkedStereo;
    return result;
}

SignalPayload payload(const std::vector<float>& samples) {
    SignalPayload result;
    result.block.samples = samples;
    result.domain = PortDomain::TimeSignal;
    result.channelLayout = ChannelLayout::LinkedStereo;
    return result;
}

SignalPayload gridPayload(std::initializer_list<float> samples, size_t columns, size_t rows) {
    SignalPayload result = payload(samples);
    result.traversalGrid.values = std::vector<float>(samples);
    result.traversalGrid.columns = columns;
    result.traversalGrid.rows = rows;
    result.traversalGrid.metadata = makeTraversalGridMetadata(
            result.domain,
            columns,
            rows,
            TraversalGridAxis::Repeated,
            TraversalGridAxis::Time);
    return result;
}

SignalPayload gridPayload(const std::vector<float>& samples, size_t columns, size_t rows) {
    REQUIRE(samples.size() >= rows);
    SignalPayload result;
    result.block.samples.assign(samples.begin(), samples.begin() + (std::ptrdiff_t) rows);
    result.domain = PortDomain::TimeSignal;
    result.channelLayout = ChannelLayout::LinkedStereo;
    result.traversalGrid.values = samples;
    result.traversalGrid.columns = columns;
    result.traversalGrid.rows = rows;
    result.traversalGrid.metadata = makeTraversalGridMetadata(
            result.domain,
            columns,
            rows,
            TraversalGridAxis::Repeated,
            TraversalGridAxis::Time);
    return result;
}

const SignalPayload& output(const AudioProcessContext& context, size_t index = 0) {
    REQUIRE(context.outputs.size() > index);
    return context.outputs[index];
}

void prepareProcessor(
        NodeAudioProcessor& processor,
        AudioModuleRole role,
        const AudioProcessContext& context,
        size_t maximumFrameCount = 0,
        uint64_t revision = 1,
        NodeModelStatePtr model = {}) {
    if (model == nullptr && role == AudioModuleRole::Waveshaper) {
        model = CurveNodeDomainCodec(NodeKind::Waveshaper).createDefault();
    }
    if (model == nullptr && role == AudioModuleRole::ImpulseResponse) {
        model = CurveNodeDomainCodec(NodeKind::ImpulseResponse).createDefault();
    }
    if (model == nullptr && role == AudioModuleRole::Envelope) {
        EnvelopeNodeModel envelope;
        model = CurveNodeModelState::copyOf(envelope, 0.5f, 0.5f, 1);
    }
    AudioExecutionSpec spec;
    spec.maximumFrameCount = maximumFrameCount == 0 ? context.frameCount : maximumFrameCount;
    spec.sampleRate = context.timing.sampleRate;
    spec.bpm = context.timing.bpm;
    spec.beatsPerMeasure = context.timing.beatsPerMeasure;
    const auto configuration = NodeDspConfigurationFactory().create(
            role, context.parameters, std::move(model), spec);
    REQUIRE(configuration != nullptr);
    processor.adoptConfiguration({ revision, "test-configuration", configuration });
    processor.prepareExecution(spec);
}

}

TEST_CASE("Node audio processor factory creates executable modules", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    const AudioModuleRole roles[] {
            AudioModuleRole::VoiceContext,
            AudioModuleRole::WaveSource,
            AudioModuleRole::ImageSource,
            AudioModuleRole::MeshSource,
            AudioModuleRole::SpectralLayer,
            AudioModuleRole::Fft,
            AudioModuleRole::Ifft,
            AudioModuleRole::Add,
            AudioModuleRole::Multiply,
            AudioModuleRole::Envelope,
            AudioModuleRole::ImpulseResponse,
            AudioModuleRole::Waveshaper,
            AudioModuleRole::Reverb,
            AudioModuleRole::Delay,
            AudioModuleRole::Equalizer,
            AudioModuleRole::StereoSplit,
            AudioModuleRole::StereoJoin,
            AudioModuleRole::GlobalOutput,
            AudioModuleRole::GenericProcessor
    };

    for (const AudioModuleRole role : roles) {
        CAPTURE(role);
        auto processor = factory.create(role);
        REQUIRE(processor != nullptr);
        REQUIRE(processor->role() == role);
    }

    REQUIRE(factory.create(AudioModuleRole::None) == nullptr);
}

TEST_CASE("Disabled layer sources publish operation identities",
        "[cycle-v2][runtime][layers][enabled]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext envelopeContext;
    envelopeContext.frameCount = 4;
    envelopeContext.parameters = {
            { "enabled", "Enabled", "0" },
            { "purpose", "Purpose", "volume" }
    };
    auto envelope = factory.create(AudioModuleRole::Envelope);
    prepareProcessor(*envelope, AudioModuleRole::Envelope, envelopeContext);
    envelope->process(envelopeContext);
    REQUIRE(output(envelopeContext).block.samples == std::vector<float>(4, 1.f));

    AudioProcessContext meshContext;
    meshContext.frameCount = 4;
    meshContext.parameters = { { "enabled", "Enabled", "0" } };
    meshContext.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };
    auto mesh = factory.create(AudioModuleRole::MeshSource);
    prepareProcessor(*mesh, AudioModuleRole::MeshSource, meshContext);
    mesh->process(meshContext);
    REQUIRE(output(meshContext).block.samples == std::vector<float>(4, 0.f));
}

TEST_CASE("Spectral Trimesh publishes a canonical zero raster when disabled",
        "[cycle-v2][runtime][layers][enabled][spectral]") {
    GraphNodeFactory nodeFactory;
    NodeGraph graph;
    Node mesh = nodeFactory.createNode(NodeKind::TrilinearMesh, "mesh", {});
    for (auto& parameter : mesh.parameters) {
        if (parameter.id == "enabled") {
            parameter.value = "0";
        }
    }
    graph.addNode(std::move(mesh));
    graph.addNode(nodeFactory.createNode(NodeKind::SpectralLayer, "pan", {}));
    graph.addNode(nodeFactory.createNode(NodeKind::Multiply, "multiply", {}));
    graph.addEdge({
            "mesh", "out", "pan", "in", PortDomain::ControlSignal
    });
    graph.addEdge({
            "pan", "out", "multiply", "right", PortDomain::ControlSignal
    });

    const Node* meshNode = graph.findNode("mesh");
    REQUIRE(meshNode != nullptr);
    const auto configuration = NodeDspConfigurationFactory().create(
            AudioModuleRole::MeshSource,
            meshNode->parameters,
            meshNode->model,
            {},
            &graph,
            meshNode->id);
    const auto spectral = std::dynamic_pointer_cast<const TrimeshConfiguration>(configuration);
    REQUIRE(spectral != nullptr);
    REQUIRE_FALSE(spectral->enabled);

    auto processor = NodeAudioProcessorFactory().create(AudioModuleRole::MeshSource);
    REQUIRE(processor != nullptr);
    processor->adoptConfiguration({ 1, "disabled-source", configuration });
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 4;
    spec.domain = PortDomain::SpectralMagnitudeSignal;
    processor->prepareExecution(spec);
    AudioProcessContext context;
    context.frameCount = 4;
    context.outputPorts = {
            { "out", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo }
    };
    context.inputs.push_back(payload({ 0.2f, 0.3f, 0.4f, 0.5f }));
    context.inputs.front().domain = PortDomain::SpectralMagnitudeSignal;
    processor->process(context);
    REQUIRE(output(context).block.samples == std::vector<float>(4, 0.f));
}

TEST_CASE("Pan configuration follows the upstream magnitude mode through other pans",
        "[cycle-v2][runtime][layers][pan]") {
    const auto keyFor = [](NodeKind operation, const String& mode) {
        GraphNodeFactory nodeFactory;
        NodeGraph graph;
        Node mesh = nodeFactory.createNode(NodeKind::TrilinearMesh, "mesh", {});
        mesh.parameters = {
                { "signalType", "Type", "spectralMagnitude" },
                { "magnitudeMode", "Mode", mode }
        };
        graph.addNode(mesh);
        graph.addNode(nodeFactory.createNode(NodeKind::SpectralLayer, "first", {}));
        graph.addNode(nodeFactory.createNode(NodeKind::SpectralLayer, "pan", {}));
        graph.addNode(nodeFactory.createNode(operation, "operation", {}));
        const auto domain = PortDomain::SpectralMagnitudeSignal;
        graph.addEdge({ "mesh", "out", "first", "in", domain });
        graph.addEdge({ "first", "out", "pan", "in", domain });
        graph.addEdge({ "pan", "out", "operation", "right", domain });

        return NodeDspConfigurationFactory().keyFor(
                AudioModuleRole::SpectralLayer, {}, {}, {}, &graph, "pan");
    };

    REQUIRE(keyFor(NodeKind::Add, "spectrum") == keyFor(NodeKind::Multiply, "spectrum"));
    REQUIRE(keyFor(NodeKind::Add, "filter") == keyFor(NodeKind::Multiply, "filter"));
    REQUIRE(keyFor(NodeKind::Add, "spectrum") != keyFor(NodeKind::Add, "filter"));
}

TEST_CASE("Pan places time signals with the mature layer gain law",
        "[cycle-v2][runtime][pan][time]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::SpectralLayer);
    REQUIRE(processor != nullptr);

    AudioProcessContext context;
    context.frameCount = 4;
    context.parameters = { { "pan", "Pan", "1" } };
    context.inputs.push_back(payload({ 0.2f, -0.3f, 0.4f, -0.5f }));
    context.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::StereoPair }
    };
    prepareProcessor(*processor, AudioModuleRole::SpectralLayer, context);
    processor->process(context);

    REQUIRE(output(context).domain == PortDomain::TimeSignal);
    REQUIRE(output(context).channelLayout == ChannelLayout::StereoPair);
    REQUIRE(output(context).block.samples == std::vector<float>(4, 0.f));
    REQUIRE(output(context).secondaryBlock.samples
            == std::vector<float>({ 0.2f, -0.3f, 0.4f, -0.5f }));
}

TEST_CASE("Wave source reuses the default Trimesh renderer", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto waveProcessor = factory.create(AudioModuleRole::WaveSource);
    auto meshProcessor = factory.create(AudioModuleRole::MeshSource);
    REQUIRE(waveProcessor != nullptr);
    REQUIRE(meshProcessor != nullptr);

    AudioProcessContext waveContext;
    waveContext.frameCount = 5;
    waveContext.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };
    AudioProcessContext meshContext = waveContext;
    prepareProcessor(*waveProcessor, AudioModuleRole::WaveSource, waveContext);
    prepareProcessor(*meshProcessor, AudioModuleRole::MeshSource, meshContext);
    waveProcessor->process(waveContext);
    meshProcessor->process(meshContext);

    REQUIRE(output(waveContext).block.samples == output(meshContext).block.samples);
    REQUIRE(output(waveContext).traversalGrid.values == output(meshContext).traversalGrid.values);
    REQUIRE(output(waveContext).traversalGrid.isValid());
    REQUIRE(output(waveContext).traversalGrid.rows == 5);
    REQUIRE(output(waveContext).traversalGrid.values.size()
            == output(waveContext).traversalGrid.columns * 5);
    REQUIRE(output(waveContext).traversalGrid.metadata.arity == TraversalGridArity::Matrix);
    REQUIRE(output(waveContext).traversalGrid.metadata.valueDomain == PortDomain::TimeSignal);
    REQUIRE(output(waveContext).traversalGrid.metadata.columnAxis
            == output(meshContext).traversalGrid.metadata.columnAxis);
    REQUIRE(output(waveContext).traversalGrid.metadata.rowAxis
            == output(meshContext).traversalGrid.metadata.rowAxis);
}

TEST_CASE("Image source publishes a two-dimensional traversal grid", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::ImageSource);
    REQUIRE(processor != nullptr);

    AudioProcessContext context;
    context.frameCount = 4;
    processor->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { 0.f, 1.f / 3.f, 2.f / 3.f, 1.f });
    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).traversalGrid.rows == 4);
    REQUIRE(output(context).traversalGrid.columns == 8);
    REQUIRE(output(context).traversalGrid.metadata.arity == TraversalGridArity::Matrix);
    REQUIRE(output(context).traversalGrid.metadata.columnAxis == TraversalGridAxis::ImageX);
    REQUIRE(output(context).traversalGrid.metadata.rowAxis == TraversalGridAxis::ImageY);
    REQUIRE(output(context).traversalGrid.values[0] == Catch::Approx(0.f));
    REQUIRE(output(context).traversalGrid.values[3] == Catch::Approx(0.35f));
    REQUIRE(output(context).traversalGrid.values[4] == Catch::Approx(0.65f / 7.f));
}

TEST_CASE("Audio processors read node parameters from process context", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext unitySource;
    unitySource.frameCount = 3;
    AudioProcessContext quietSource = unitySource;
    quietSource.parameters = { { "level", "Level", "0.5" } };
    auto unityProcessor = factory.create(AudioModuleRole::WaveSource);
    auto quietProcessor = factory.create(AudioModuleRole::WaveSource);
    prepareProcessor(*unityProcessor, AudioModuleRole::WaveSource, unitySource);
    prepareProcessor(*quietProcessor, AudioModuleRole::WaveSource, quietSource);
    unityProcessor->process(unitySource);
    quietProcessor->process(quietSource);

    for (size_t index = 0; index < output(unitySource).block.samples.size(); ++index) {
        REQUIRE(output(quietSource).block.samples[index]
                == Catch::Approx(0.5f * output(unitySource).block.samples[index]));
    }

    AudioProcessContext envelopeContext;
    envelopeContext.frameCount = 4;
    envelopeContext.timing.sampleRate = 8.0;
    envelopeContext.parameters = envelopeParameters();
    envelopeContext.parameters.push_back({ "level", "Level", "0.25" });
    envelopeContext.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    auto envelopeProcessor = factory.create(AudioModuleRole::Envelope);
    prepareProcessor(*envelopeProcessor, AudioModuleRole::Envelope, envelopeContext);
    envelopeProcessor->process(envelopeContext);

    REQUIRE(output(envelopeContext).block.samples.front() < 0.001f);
    REQUIRE(output(envelopeContext).block.samples.back() > output(envelopeContext).block.samples.front());
    REQUIRE(*std::max_element(
            output(envelopeContext).block.samples.begin(),
            output(envelopeContext).block.samples.end()) <= 0.25f);
}

TEST_CASE("Envelope processor applies sample-offset lifecycle events", "[cycle-v2][runtime][envelope]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::Envelope);
    const std::vector<NodeParameter> parameters = envelopeParameters();

    AudioProcessContext noteOn;
    noteOn.frameCount = 8;
    noteOn.timing.sampleRate = 16.0;
    noteOn.parameters = parameters;
    noteOn.voice.events.push_back({ NoteLifecycleType::NoteOn, 3, 0 });
    prepareProcessor(*processor, AudioModuleRole::Envelope, noteOn);
    processor->process(noteOn);

    REQUIRE(output(noteOn).block.samples[0] == Catch::Approx(0.f));
    REQUIRE(output(noteOn).block.samples[2] == Catch::Approx(0.f));
    REQUIRE(output(noteOn).block.samples[4] > 0.f);

    AudioProcessContext noteOff;
    noteOff.frameCount = 8;
    noteOff.timing.sampleRate = 16.0;
    noteOff.parameters = parameters;
    noteOff.voice.events.push_back({ NoteLifecycleType::NoteOff, 0, 0 });
    processor->process(noteOff);

    REQUIRE(output(noteOff).block.samples.front() > 0.f);

    AudioProcessContext reset;
    reset.frameCount = 4;
    reset.timing.sampleRate = 16.0;
    reset.parameters = parameters;
    reset.voice.events.push_back({ NoteLifecycleType::Reset, 0, 0 });
    processor->process(reset);

    REQUIRE(output(reset).block.samples == std::vector<float> { 0.f, 0.f, 0.f, 0.f });

    AudioProcessContext retrigger;
    retrigger.frameCount = 4;
    retrigger.timing.sampleRate = 16.0;
    retrigger.parameters = parameters;
    retrigger.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    processor->process(retrigger);

    REQUIRE(output(retrigger).block.samples.front() < 0.001f);
    REQUIRE(output(retrigger).block.samples.back() > 0.f);
}

TEST_CASE("Envelope processor follows the normalized voice duration",
        "[cycle-v2][runtime][envelope][voice-time]") {
    const auto render = [](float normalizedTimeIncrement) {
        const auto configuration = EnvelopeSignalProcessor::buildConfiguration(envelopeParameters());
        REQUIRE(configuration != nullptr);
        EnvelopeSignalProcessor processor;
        processor.adoptConfiguration({ 1, "voice-duration-envelope", configuration });
        AudioExecutionSpec spec;
        spec.maximumFrameCount = 4;
        spec.sampleRate = 48'000.;
        processor.prepareExecution(spec);

        AudioProcessContext context;
        context.frameCount = 4;
        context.timing.sampleRate = 48'000.;
        context.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
        context.voice.controls.normalizedVoiceTimeIncrement = normalizedTimeIncrement;
        context.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
        processor.process(context);
        return std::make_pair(
                output(context).block.samples,
                processor.playbackPosition());
    };

    const auto [shortVoice, shortPosition] = render(0.1f);
    const auto [longVoice, longPosition] = render(0.05f);

    REQUIRE(shortPosition == Catch::Approx(2. * longPosition));
    REQUIRE(shortVoice != longVoice);
}

TEST_CASE("Volume envelopes consume their dedicated output-rate clock",
        "[cycle-v2][runtime][envelope][voice-time][parity]") {
    const auto render = [](const String& purpose) {
        const auto configuration = EnvelopeSignalProcessor::buildConfiguration({
                { "purpose", "Purpose", purpose }
        });
        REQUIRE(configuration != nullptr);
        EnvelopeSignalProcessor processor;
        processor.adoptConfiguration({ 1, "split-rate-envelope", configuration });
        AudioExecutionSpec spec;
        spec.maximumFrameCount = 4;
        spec.sampleRate = 44'100.;
        processor.prepareExecution(spec);

        AudioProcessContext context;
        context.frameCount = 4;
        context.timing.sampleRate = 44'100.;
        context.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
        context.voice.controls.normalizedVoiceTimeIncrement = 0.05f;
        context.voice.controls.normalizedVolumeEnvelopeTimeIncrement = 0.025f;
        context.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
        processor.process(context);
        return processor.playbackPosition();
    };

    REQUIRE(render("control") == Catch::Approx(0.2));
    REQUIRE(render("volume") == Catch::Approx(0.1));
}

TEST_CASE("Envelope processor becomes inactive on note-off without a release curve",
        "[cycle-v2][runtime][envelope][release]") {
    EnvelopeNodeModel model;
    model.getMesh().sustainCubes.clear();
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration(
            {},
            CurveNodeModelState::copyOf(model, 0.5f, 0.5f, model.revision()));
    REQUIRE(configuration != nullptr);

    EnvelopeSignalProcessor processor;
    processor.adoptConfiguration({ 1, "no-release-envelope", configuration });
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 8;
    spec.sampleRate = 16.0;
    processor.prepareExecution(spec);

    AudioProcessContext noteOn;
    noteOn.frameCount = 8;
    noteOn.timing.sampleRate = 16.0;
    noteOn.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
    noteOn.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    processor.process(noteOn);
    REQUIRE(processor.isActive());

    AudioProcessContext noteOff;
    noteOff.frameCount = 8;
    noteOff.timing.sampleRate = 16.0;
    noteOff.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
    noteOff.voice.events.push_back({ NoteLifecycleType::NoteOff, 0, 0 });
    processor.process(noteOff);

    REQUIRE_FALSE(processor.isActive());
    REQUIRE(output(noteOff).block.samples == std::vector<float>(8, 0.f));
}

TEST_CASE("Document declick supplies a neutral volume envelope and owns note release",
        "[cycle-v2][runtime][envelope][declick][parity]") {
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration({
            { "enabled", "Enabled", "false" },
            { "purpose", "Purpose", "volume" },
            { "declick", "Declick", "true" }
    });
    REQUIRE(configuration != nullptr);

    EnvelopeSignalProcessor processor;
    processor.adoptConfiguration({ 1, "document-declick", configuration });
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 512;
    spec.sampleRate = 48'000.;
    processor.prepareExecution(spec);

    AudioProcessContext attack;
    const int attackSamples = CycleDsp::VoiceDeclick::attackSampleCount(spec.sampleRate);
    const int releaseSamples = CycleDsp::VoiceDeclick::releaseSampleCount(spec.sampleRate);
    attack.frameCount = (size_t) attackSamples;
    attack.timing.sampleRate = 48'000.;
    attack.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
    attack.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    processor.process(attack);

    ScopedAlloc<float> expectedAttack(attackSamples);
    CycleDsp::VoiceDeclick::prepareAttack(expectedAttack);
    REQUIRE(output(attack).block.samples
            == std::vector<float>(expectedAttack.begin(), expectedAttack.end()));
    REQUIRE(processor.isActive());

    AudioProcessContext release;
    release.frameCount = (size_t) releaseSamples - 1;
    release.timing.sampleRate = 48'000.;
    release.outputPorts = attack.outputPorts;
    release.voice.events.push_back({ NoteLifecycleType::NoteOff, 0, 0 });
    processor.process(release);

    ScopedAlloc<float> expectedRelease(releaseSamples);
    CycleDsp::VoiceDeclick::prepareRelease(expectedRelease);
    REQUIRE(output(release).block.samples.front() == expectedRelease.front());
    REQUIRE(output(release).block.samples.back() == expectedRelease[expectedRelease.size() - 2]);
    REQUIRE(processor.isActive());

    AudioProcessContext releaseEnd;
    releaseEnd.frameCount = 1;
    releaseEnd.timing.sampleRate = 48'000.;
    releaseEnd.outputPorts = attack.outputPorts;
    processor.process(releaseEnd);

    REQUIRE(output(releaseEnd).block.samples.front() == expectedRelease.back());
    REQUIRE_FALSE(processor.isActive());
}

TEST_CASE("Envelope processor maps morph and logarithmic parameters", "[cycle-v2][runtime][envelope]") {
    NodeAudioProcessorFactory factory;
    const String snapshot = EnvelopeMeshState::defaultSnapshot();
    auto render = [&](float red, bool logarithmic) {
        AudioProcessContext context;
        context.frameCount = 16;
        context.timing.sampleRate = 16.0;
        context.parameters = envelopeParameters(snapshot);
        context.parameters.insert(context.parameters.end(), {
                { "red", "Red", String(red) },
                { "blue", "Blue", "0" },
                { "logarithmic", "Logarithmic", logarithmic ? "1" : "0" }
        });
        context.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
        auto processor = factory.create(AudioModuleRole::Envelope);
        prepareProcessor(*processor, AudioModuleRole::Envelope, context);
        processor->process(context);
        return output(context).block.samples;
    };

    const auto linear = render(0.f, false);
    const auto morphed = render(1.f, false);
    const auto logarithmic = render(0.f, true);

    REQUIRE(morphed != linear);
    REQUIRE(logarithmic != linear);
}

TEST_CASE("Envelope traversal samples phase across grid columns", "[cycle-v2][runtime][envelope][grid]") {
    NodeAudioProcessorFactory factory;
    const auto parameters = envelopeParameters();
    AudioProcessContext envelopeContext;
    envelopeContext.frameCount = 4;
    envelopeContext.timing.sampleRate = 16.0;
    envelopeContext.parameters = parameters;
    envelopeContext.outputPorts = {
            { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono }
    };
    envelopeContext.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    auto envelopeProcessor = factory.create(AudioModuleRole::Envelope);
    prepareProcessor(*envelopeProcessor, AudioModuleRole::Envelope, envelopeContext);
    envelopeProcessor->process(envelopeContext);

    const SignalPayload& envelope = output(envelopeContext);
    REQUIRE(envelope.traversalGrid.columns == 8);
    REQUIRE(envelope.traversalGrid.rows == 4);
    REQUIRE(envelope.traversalGrid.metadata.columnAxis == TraversalGridAxis::Time);
    REQUIRE(envelope.traversalGrid.metadata.rowAxis == TraversalGridAxis::Repeated);

    const auto configuration = EnvelopeSignalProcessor::buildConfiguration(parameters);
    REQUIRE(configuration != nullptr);
    const auto expectedTraversal = [&](size_t columns) {
        Rasterization::EnvelopePlaybackEngine expectedPlayback;
        expectedPlayback.ensureVoiceCount(1);
        expectedPlayback.setOneSamplePerCycle(true);
        expectedPlayback.validate(configuration->rasterizer->preparedPlaybackView());
        expectedPlayback.noteOn();
        MeshLibrary::EnvProps expectedProps;
        expectedProps.active = true;
        std::vector<float> expected(columns);
        const PreviewTraversal traversal(columns, Rasterization::EnvelopePlaybackEngine::releaseDuration(
                configuration->rasterizer->preparedPlaybackView()));
        for (size_t column = 0; column < columns; ++column) {
            if (traversal.beginsRelease(column)) {
                expectedPlayback.noteOff(configuration->rasterizer->preparedPlaybackView());
            }
            expectedPlayback.renderToBuffer(
                    configuration->rasterizer->preparedPlaybackView(),
                    1,
                    traversal.increment(column),
                    Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex,
                    expectedProps,
                    1.f);
            expected[column] = expectedPlayback.sustainLevel(
                    Rasterization::EnvelopePlaybackEngine::firstAudioVoiceIndex);
        }
        return expected;
    };
    const auto expected = expectedTraversal(envelope.traversalGrid.columns);

    for (size_t column = 0; column < envelope.traversalGrid.columns; ++column) {
        const float columnValue = envelope.traversalGrid.values[column * envelope.traversalGrid.rows];
        REQUIRE(columnValue == Catch::Approx(expected[column]));
        for (size_t row = 1; row < envelope.traversalGrid.rows; ++row) {
            REQUIRE(envelope.traversalGrid.values[column * envelope.traversalGrid.rows + row]
                    == Catch::Approx(columnValue));
        }
    }

    AudioProcessContext tallerContext;
    tallerContext.frameCount = 6;
    tallerContext.timing.sampleRate = 16.0;
    tallerContext.parameters = parameters;
    tallerContext.outputPorts = envelopeContext.outputPorts;
    tallerContext.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    auto tallerProcessor = factory.create(AudioModuleRole::Envelope);
    prepareProcessor(*tallerProcessor, AudioModuleRole::Envelope, tallerContext);
    tallerProcessor->process(tallerContext);

    const SignalTraversalGrid& taller = output(tallerContext).traversalGrid;
    REQUIRE(taller.columns == envelope.traversalGrid.columns);
    REQUIRE(taller.rows == 6);
    for (size_t column = 0; column < taller.columns; ++column) {
        REQUIRE(taller.values[column * taller.rows]
                == Catch::Approx(envelope.traversalGrid.values[column * envelope.traversalGrid.rows]));
    }

    AudioProcessContext widerContext;
    widerContext.frameCount = 12;
    widerContext.timing.sampleRate = 16.0;
    widerContext.parameters = parameters;
    widerContext.outputPorts = envelopeContext.outputPorts;
    widerContext.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    auto widerProcessor = factory.create(AudioModuleRole::Envelope);
    prepareProcessor(*widerProcessor, AudioModuleRole::Envelope, widerContext);
    widerProcessor->process(widerContext);

    const SignalTraversalGrid& wider = output(widerContext).traversalGrid;
    REQUIRE(wider.columns == 12);
    const auto widerExpected = expectedTraversal(wider.columns);
    for (size_t column = 0; column < wider.columns; ++column) {
        REQUIRE(wider.values[column * wider.rows] == Catch::Approx(widerExpected[column]));
    }

    REQUIRE(envelope.traversalGrid.values[0]
            != Catch::Approx(envelope.traversalGrid.values[4 * envelope.traversalGrid.rows]));

    SignalPayload input = gridPayload(std::vector<float>(16, 1.f), 4, 4);
    input.traversalGrid.metadata.columnAxis = TraversalGridAxis::Phase;
    AudioProcessContext multiplyContext;
    multiplyContext.frameCount = 4;
    multiplyContext.inputs = { std::move(input), envelope };
    factory.create(AudioModuleRole::Multiply)->process(multiplyContext);

    const SignalTraversalGrid& multiplied = output(multiplyContext).traversalGrid;
    REQUIRE(multiplied.isValid());
    REQUIRE(multiplied.values[0] == Catch::Approx(envelope.traversalGrid.values[0]));
    REQUIRE(multiplied.columns == 4);
    REQUIRE(multiplied.values[2 * multiplied.rows]
            == Catch::Approx(envelope.traversalGrid.values[4 * envelope.traversalGrid.rows]));
}

TEST_CASE("Envelope latches absolute morph inputs per note",
        "[cycle-v2][runtime][envelope][modulation]") {
    auto parameters = envelopeParameters();
    parameters.push_back({ "red", "Red", "0.5" });
    parameters.push_back({ "blue", "Blue", "0.5" });
    EnvelopeNodeModel model;
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration(
            parameters, CurveNodeModelState::copyOf(model, 0.5f, 0.5f, 1));
    REQUIRE(configuration != nullptr);

    EnvelopeSignalProcessor processor;
    processor.adoptConfiguration({ 1, "latched-envelope", configuration });
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 16;
    spec.sampleRate = 32.0;
    processor.prepareExecution(spec);

    const auto processAt = [&](float red, bool noteOn) {
        AudioProcessContext context;
        context.frameCount = 8;
        context.timing.sampleRate = 32.0;
        context.inputs = { payload({ red }), payload({ 0.25f }) };
        context.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
        if (noteOn) {
            context.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
        }
        processor.process(context);
        return output(context).traversalGrid.values;
    };

    const auto firstNote = processAt(0.1f, true);
    const uint64_t preparationsAfterLatch = processor.realtimePreparationDiagnostics().attempts;

    const auto unchangedActiveNote = processAt(0.9f, false);
    REQUIRE(unchangedActiveNote == firstNote);
    REQUIRE(processor.realtimePreparationDiagnostics().attempts == preparationsAfterLatch);

    const auto firstGeneration = processor.cycleEnvelopeGeneration();
    REQUIRE(processAt(0.1f, true) == firstNote);
    REQUIRE(processor.cycleEnvelopeGeneration() == firstGeneration + 1);
    REQUIRE(processor.realtimePreparationDiagnostics().attempts == preparationsAfterLatch);

    const auto secondNote = processAt(0.9f, true);
    REQUIRE(processor.realtimePreparationDiagnostics().attempts == preparationsAfterLatch + 1);
    REQUIRE(secondNote != firstNote);

    const auto secondGeneration = processor.cycleEnvelopeGeneration();
    REQUIRE(processAt(0.1f, true) == firstNote);
    REQUIRE(processor.cycleEnvelopeGeneration() == secondGeneration + 1);
    REQUIRE(processor.realtimePreparationDiagnostics().attempts == preparationsAfterLatch + 1);
    const auto view = processor.cycleEnvelopePlaybackView();
    REQUIRE(view.display.waveform.area.empty());
    REQUIRE_FALSE(view.display.waveform.slope.empty());

    processor.adoptConfiguration({ 2, "revised-envelope", configuration });
    processor.prepareExecution(spec);
    REQUIRE(processAt(0.9f, true) == secondNote);
    REQUIRE(processor.realtimePreparationDiagnostics().attempts == 1);
}

TEST_CASE("Envelope materializes routed morph at a nonzero note-on sample offset",
        "[cycle-v2][runtime][envelope][note-start][parity]") {
    auto parameters = envelopeParameters();
    parameters.push_back({ "red", "Red", "0" });
    parameters.push_back({ "blue", "Blue", "0.25" });
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration(parameters);
    REQUIRE(configuration != nullptr);

    EnvelopeSignalProcessor processor;
    processor.adoptConfiguration({ 1, "offset-envelope", configuration });
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 8;
    spec.sampleRate = 32.0;
    processor.prepareExecution(spec);

    AudioProcessContext context;
    context.frameCount = 8;
    context.timing.sampleRate = spec.sampleRate;
    context.inputs = { payload({ 0.f, 0.f, 0.f, 0.f, 1.f, 1.f, 1.f, 1.f }) };
    context.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
    context.voice.events.push_back({ NoteLifecycleType::NoteOn, 4, 0 });
    processor.process(context);

    const auto& samples = output(context).block.samples;
    REQUIRE(std::all_of(samples.begin(), samples.begin() + 4, [](float sample) {
        return sample == 0.f;
    }));
    REQUIRE(processor.realtimePreparationDiagnostics().attempts == 1);
    REQUIRE(processor.realtimePreparationDiagnostics().failures == 0);

    auto expectedParameters = envelopeParameters();
    expectedParameters.push_back({ "red", "Red", "1" });
    expectedParameters.push_back({ "blue", "Blue", "0.25" });
    const auto expectedConfiguration = EnvelopeSignalProcessor::buildConfiguration(expectedParameters);
    REQUIRE(expectedConfiguration != nullptr);
    EnvelopeSignalProcessor expected;
    expected.adoptConfiguration({ 1, "expected-envelope", expectedConfiguration });
    expected.prepareExecution(spec);
    AudioProcessContext expectedContext;
    expectedContext.frameCount = 4;
    expectedContext.timing.sampleRate = spec.sampleRate;
    expectedContext.outputPorts = context.outputPorts;
    expectedContext.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    expected.process(expectedContext);

    REQUIRE(std::equal(
            samples.begin() + 4,
            samples.end(),
            output(expectedContext).block.samples.begin()));
}

TEST_CASE("Voice-authorized Envelope morph adopts once at block start and freezes on release",
        "[cycle-v2][runtime][envelope][modulation][live]") {
    const auto configuration = EnvelopeSignalProcessor::buildConfiguration(envelopeParameters());
    REQUIRE(configuration != nullptr);
    for (const double sampleRate : { 44100., 96000. }) {
        for (const size_t frameCount : { 16u, 256u }) {
            EnvelopeSignalProcessor processor;
            processor.adoptConfiguration({ 1, "live-envelope", configuration });
            AudioExecutionSpec spec;
            spec.maximumFrameCount = frameCount;
            spec.sampleRate = sampleRate;
            processor.prepareExecution(spec);
            const auto process = [&](std::vector<float> red,
                                     std::vector<NoteLifecycleEvent> events = {}) {
                AudioProcessContext context;
                context.frameCount = frameCount;
                context.liveEnvelopeMorph = true;
                context.captureTraversalGrid = false;
                context.timing.sampleRate = sampleRate;
                context.inputs = { payload(red), payload({ 0.25f }) };
                context.outputPorts = { { "env", PortDomain::EnvelopeSignal, ChannelLayout::Mono } };
                context.voice.events = std::move(events);
                processor.process(context);
            };
            process({ 0.1f }, { { NoteLifecycleType::NoteOn, 3, 0 } });
            const uint64_t firstGeneration = processor.cycleEnvelopeGeneration();
            REQUIRE(firstGeneration == 1);
            const double firstPosition = processor.playbackPosition();
            std::vector<float> timedControl(frameCount, 0.9f);
            timedControl.front() = 0.1f;
            process(timedControl);
            REQUIRE(processor.cycleEnvelopeGeneration() == firstGeneration);
            REQUIRE(processor.realtimePreparationDiagnostics().attempts == 1);
            process({ 0.9f });
            REQUIRE(processor.cycleEnvelopeGeneration() == firstGeneration + 1);
            REQUIRE(processor.realtimePreparationDiagnostics().attempts == 2);
            REQUIRE(processor.playbackPosition() > firstPosition);
            REQUIRE(processor.cycleEnvelopeConfiguration() == configuration.get());
            process({ 0.9f });
            REQUIRE(processor.realtimePreparationDiagnostics().attempts == 2);
            process({ 0.2f }, { { NoteLifecycleType::NoteOff, 0, 0 } });
            process({ 0.3f });
            REQUIRE(processor.realtimePreparationDiagnostics().attempts == 2);
            process({ 0.4f }, { { NoteLifecycleType::NoteOn, 2, 0 } });
            REQUIRE(processor.cycleEnvelopeGeneration() == firstGeneration + 2);
            process({ 0.7f }, { { NoteLifecycleType::Reset, 0, 0 } });
            process({ 0.8f });
            REQUIRE(processor.realtimePreparationDiagnostics().attempts == 3);
        }
    }
}

TEST_CASE("Live Envelope Yellow changes adopt without restarting and inactive axes do no work",
        "[cycle-v2][runtime][envelope][modulation][live][mesh-dimensions]") {
    EnvelopeNodeModel model;
    for (auto* cube : model.getMesh().getCubes()) {
        for (int corner = 0; corner < (int) VertCube::numVerts; ++corner) {
            auto* vertex = cube->getVertex(corner);
            vertex->values[Vertex::Time] = corner >= 4 ? 1.f : 0.f;
            vertex->values[Vertex::Amp] = corner >= 4 ? 0.8f : 0.2f;
        }
    }
    const auto state = CurveNodeModelState::copyOf(model, 0.5f, 0.5f, 1);
    for (const int dimensions : { 2, 3 }) {
        CAPTURE(dimensions);
        const auto configuration = EnvelopeSignalProcessor::buildConfiguration(
                { { "dimensionCount", "Dimensions", String(dimensions) } }, state);
        REQUIRE(configuration != nullptr);
        EnvelopeSignalProcessor processor;
        processor.adoptConfiguration({ 1, "live-yellow", configuration });
        AudioExecutionSpec spec;
        spec.sampleRate = 48000.;
        spec.maximumFrameCount = 8;
        processor.prepareExecution(spec);
        const auto process = [&](float yellow, bool noteOn) {
            AudioProcessContext context;
            context.frameCount = spec.maximumFrameCount;
            context.liveEnvelopeMorph = true;
            context.captureTraversalGrid = false;
            context.timing.sampleRate = spec.sampleRate;
            context.inputs = { {}, {}, payload({ yellow }) };
            context.outputPorts = { { "env", PortDomain::ControlSignal, ChannelLayout::Mono } };
            if (noteOn) {
                context.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
            }
            processor.process(context);
            return output(context).block.samples.front();
        };
        REQUIRE(process(0.f, true) == Catch::Approx(0.2f).margin(0.002f));
        const double position = processor.playbackPosition();
        REQUIRE(process(1.f, false)
                == Catch::Approx(dimensions == 3 ? 0.8f : 0.2f).margin(0.002f));
        REQUIRE(processor.playbackPosition() > position);
        REQUIRE(processor.cycleEnvelopeConfiguration() == configuration.get());
        REQUIRE(processor.cycleEnvelopeGeneration() == (dimensions == 3 ? 2 : 1));
        REQUIRE(processor.realtimePreparationDiagnostics().attempts == (dimensions == 3 ? 2 : 1));
        process(1.f, false);
        REQUIRE(processor.realtimePreparationDiagnostics().attempts == (dimensions == 3 ? 2 : 1));
    }
}

TEST_CASE("Envelope processor preserves active position across snapshot edits", "[cycle-v2][runtime][envelope]") {
    const String initialSnapshot = EnvelopeMeshState::defaultSnapshot();
    EnvelopeMesh editedMesh("EditedEnvelope");
    REQUIRE(EnvelopeMeshState::apply(initialSnapshot, editedMesh));

    VertCube* editedCube = editedMesh.getCubes()[2];
    for (int i = 0; i < (int) VertCube::numVerts; ++i) {
        editedCube->getVertex(i)->values[Vertex::Amp] = 0.25f;
    }

    const String editedSnapshot = EnvelopeMeshState::serialize(editedMesh);
    editedMesh.destroy();

    NodeAudioProcessorFactory factory;
    auto activeProcessor = factory.create(AudioModuleRole::Envelope);
    AudioProcessContext start;
    start.frameCount = 8;
    start.timing.sampleRate = 16.0;
    start.parameters = envelopeParameters(initialSnapshot);
    start.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    prepareProcessor(*activeProcessor, AudioModuleRole::Envelope, start, 8, 1);
    activeProcessor->process(start);

    AudioProcessContext edited;
    edited.frameCount = 4;
    edited.timing.sampleRate = 16.0;
    edited.parameters = envelopeParameters(editedSnapshot);
    prepareProcessor(*activeProcessor, AudioModuleRole::Envelope, edited, 8, 2);
    activeProcessor->process(edited);

    auto freshProcessor = factory.create(AudioModuleRole::Envelope);
    AudioProcessContext fresh;
    fresh.frameCount = 4;
    fresh.timing.sampleRate = 16.0;
    fresh.parameters = edited.parameters;
    fresh.voice.events.push_back({ NoteLifecycleType::NoteOn, 0, 0 });
    prepareProcessor(*freshProcessor, AudioModuleRole::Envelope, fresh);
    freshProcessor->process(fresh);

    REQUIRE(output(edited).block.samples.front() > output(fresh).block.samples.front());
}

TEST_CASE("Utility audio processors add and multiply inputs", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext addContext;
    addContext.frameCount = 4;
    addContext.inputs = { payload({ 1.f, 2.f, 3.f, 4.f }), payload({ 0.5f, 1.f, 1.5f, 2.f }) };
    factory.create(AudioModuleRole::Add)->process(addContext);

    REQUIRE(output(addContext).block.samples == std::vector<float> { 1.5f, 3.f, 4.5f, 6.f });

    AudioProcessContext multiplyContext;
    multiplyContext.frameCount = 4;
    multiplyContext.inputs = { payload({ 1.f, 2.f, 3.f, 4.f }), payload({ 0.5f, 1.f, 1.5f, 2.f }) };
    factory.create(AudioModuleRole::Multiply)->process(multiplyContext);

    REQUIRE(output(multiplyContext).block.samples == std::vector<float> { 0.5f, 2.f, 4.5f, 8.f });
}

TEST_CASE("Spectral arithmetic applies the prepared source transfers",
        "[cycle-v2][runtime][spectral][transfer]") {
    NodeAudioProcessorFactory factory;
    SignalPayload positive = payload({ 10.f, 10.f, 10.f });
    positive.domain = PortDomain::SpectralMagnitudeSignal;
    SignalPayload canonical = payload({ 0.f, 0.5f, 1.f });
    canonical.domain = PortDomain::SpectralMagnitudeSignal;

    AudioProcessContext addContext;
    addContext.frameCount = 3;
    addContext.inputs = { positive, canonical };
    addContext.magnitudeTransfers = {
            {},
            { SpectralMagnitudeTransferMode::Spectrum, 1.f / 3.f, 1.f, 1.f, true, true }
    };
    factory.create(AudioModuleRole::Add)->process(addContext);

    AudioProcessContext multiplyContext;
    multiplyContext.frameCount = 3;
    multiplyContext.inputs = { positive, canonical };
    multiplyContext.magnitudeTransfers = {
            {},
            { SpectralMagnitudeTransferMode::Filter, 1.f / 3.f, 1.f, 1.f, true, true }
    };
    factory.create(AudioModuleRole::Multiply)->process(multiplyContext);

    REQUIRE(output(addContext).block.samples[1] == Catch::Approx(10.f));
    REQUIRE(output(multiplyContext).block.samples[1] == Catch::Approx(10.f));

    addContext.outputs.clear();
    addContext.magnitudeTransfers[1].enabled = false;
    factory.create(AudioModuleRole::Add)->process(addContext);
    multiplyContext.outputs.clear();
    multiplyContext.magnitudeTransfers[1].enabled = false;
    factory.create(AudioModuleRole::Multiply)->process(multiplyContext);

    REQUIRE(output(addContext).block.samples == std::vector<float>(3, 10.f));
    REQUIRE(output(multiplyContext).block.samples == std::vector<float>(3, 10.f));
}

TEST_CASE("Spectral layer processor makes phase panning explicit in both payload forms",
        "[cycle-v2][runtime][spectral-layer][pan]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::SpectralLayer);
    REQUIRE(processor != nullptr);

    AudioProcessContext context;
    context.frameCount = 3;
    context.parameters = {
            { "pan", "Pan", "1" },
            { "range", "Range", "0.6" },
            { "mode", "Mode", "additive" }
    };
    context.inputs = { gridPayload({ 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f }, 2, 3) };
    context.inputs.front().domain = PortDomain::SpectralPhaseSignal;
    context.inputs.front().traversalGrid.metadata.valueDomain
            = PortDomain::SpectralPhaseSignal;
    context.outputPorts = {
            { "out", PortDomain::SpectralPhaseSignal, ChannelLayout::StereoPair }
    };
    prepareProcessor(*processor, AudioModuleRole::SpectralLayer, context);
    processor->process(context);

    const auto& result = output(context);
    REQUIRE(result.channelLayout == ChannelLayout::StereoPair);
    REQUIRE(Buffer<float>(
            const_cast<float*>(result.block.samples.data()),
            (int) result.block.samples.size()).normL2() < 1.0e-6f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(result.secondaryBlock.samples.data()),
            (int) result.secondaryBlock.samples.size()).normL2() > 0.01f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(result.traversalGrid.values.data()),
            (int) result.traversalGrid.values.size()).normL2() < 1.0e-6f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(result.secondaryTraversalGrid.values.data()),
            (int) result.secondaryTraversalGrid.values.size()).normL2() > 0.01f);
    const SignalTraversalGrid* probeGrid = processor->probeTraversalGrid(context, 0);
    REQUIRE(probeGrid != nullptr);
    REQUIRE(probeGrid->values == context.inputs.front().traversalGrid.values);
}

TEST_CASE("Spectral layer normalizes every magnitude traversal column independently",
        "[cycle-v2][runtime][spectral-layer][grid]") {
    NodeAudioProcessorFactory factory;
    auto gridProcessor = factory.create(AudioModuleRole::SpectralLayer);
    REQUIRE(gridProcessor != nullptr);

    AudioProcessContext gridContext;
    gridContext.frameCount = 3;
    gridContext.parameters = {
            { "pan", "Pan", "0.5" },
            { "range", "Range", "0.625" },
            { "mode", "Mode", "additive" }
    };
    gridContext.inputs = { gridPayload({
            0.1f, 0.2f, 0.3f,
            0.4f, 0.5f, 0.6f
    }, 2, 3) };
    gridContext.inputs.front().domain = PortDomain::SpectralMagnitudeSignal;
    gridContext.inputs.front().traversalGrid.metadata.valueDomain
            = PortDomain::SpectralMagnitudeSignal;
    gridContext.outputPorts = {
            { "out", PortDomain::SpectralMagnitudeSignal, ChannelLayout::StereoPair }
    };
    prepareProcessor(*gridProcessor, AudioModuleRole::SpectralLayer, gridContext);
    gridProcessor->process(gridContext);

    for (size_t column = 0; column < 2; ++column) {
        auto columnProcessor = factory.create(AudioModuleRole::SpectralLayer);
        AudioProcessContext columnContext;
        columnContext.frameCount = 3;
        columnContext.parameters = gridContext.parameters;
        const size_t offset = column * 3;
        columnContext.inputs = { payload({
                gridContext.inputs.front().traversalGrid.values[offset],
                gridContext.inputs.front().traversalGrid.values[offset + 1],
                gridContext.inputs.front().traversalGrid.values[offset + 2]
        }) };
        columnContext.inputs.front().domain = PortDomain::SpectralMagnitudeSignal;
        columnContext.outputPorts = gridContext.outputPorts;
        prepareProcessor(*columnProcessor, AudioModuleRole::SpectralLayer, columnContext);
        columnProcessor->process(columnContext);

        const auto& gridResult = output(gridContext);
        const auto& columnResult = output(columnContext);
        for (size_t row = 0; row < 3; ++row) {
            CHECK(gridResult.traversalGrid.values[offset + row]
                    == Catch::Approx(columnResult.block.samples[row]));
            CHECK(gridResult.secondaryTraversalGrid.values[offset + row]
                    == Catch::Approx(columnResult.secondaryBlock.samples[row]));
        }
    }

    const SignalTraversalGrid* probeGrid = gridProcessor->probeTraversalGrid(
            gridContext,
            0);
    REQUIRE(probeGrid != nullptr);
    REQUIRE(probeGrid->values == gridContext.inputs.front().traversalGrid.values);
}

TEST_CASE("Utility audio processors combine both channels of spectral traversal grids",
        "[cycle-v2][runtime][spectral-layer][stereo]") {
    auto left = gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3);
    auto right = gridPayload({ 10.f, 20.f, 30.f, 40.f, 50.f, 60.f }, 2, 3);
    for (SignalPayload* payloadToConfigure : { &left, &right }) {
        payloadToConfigure->domain = PortDomain::SpectralPhaseSignal;
        payloadToConfigure->channelLayout = ChannelLayout::StereoPair;
        payloadToConfigure->traversalGrid.metadata.valueDomain
                = PortDomain::SpectralPhaseSignal;
    }
    left.secondaryBlock.samples = std::vector<float> { 100.f, 200.f, 300.f };
    left.secondaryTraversalGrid = left.traversalGrid;
    left.secondaryTraversalGrid.values
            = std::vector<float> { 100.f, 200.f, 300.f, 400.f, 500.f, 600.f };
    right.secondaryBlock.samples = std::vector<float> { 1000.f, 2000.f, 3000.f };
    right.secondaryTraversalGrid = right.traversalGrid;
    right.secondaryTraversalGrid.values
            = std::vector<float> { 1000.f, 2000.f, 3000.f, 4000.f, 5000.f, 6000.f };

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = { left, right };
    context.outputPorts = {
            { "out", PortDomain::SpectralPhaseSignal, ChannelLayout::StereoPair }
    };
    NodeAudioProcessorFactory().create(AudioModuleRole::Add)->process(context);

    REQUIRE(output(context).traversalGrid.values
            == std::vector<float> { 11.f, 22.f, 33.f, 44.f, 55.f, 66.f });
    REQUIRE(output(context).secondaryTraversalGrid.values
            == std::vector<float> { 1100.f, 2200.f, 3300.f, 4400.f, 5500.f, 6600.f });
}

TEST_CASE("Utility audio processors transform traversal grids", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext addContext;
    addContext.frameCount = 3;
    addContext.inputs = {
            gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3),
            payload({ 10.f, 20.f, 30.f })
    };
    factory.create(AudioModuleRole::Add)->process(addContext);

    REQUIRE(output(addContext).traversalGrid.isValid());
    REQUIRE(output(addContext).traversalGrid.columns == 2);
    REQUIRE(output(addContext).traversalGrid.rows == 3);
    REQUIRE(output(addContext).traversalGrid.values
            == std::vector<float> { 11.f, 22.f, 33.f, 14.f, 25.f, 36.f });

    AudioProcessContext multiplyContext;
    multiplyContext.frameCount = 3;
    multiplyContext.inputs = {
            gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3),
            payload({ 2.f, 3.f, 4.f })
    };
    factory.create(AudioModuleRole::Multiply)->process(multiplyContext);

    REQUIRE(output(multiplyContext).traversalGrid.isValid());
    REQUIRE(output(multiplyContext).traversalGrid.values
            == std::vector<float> { 2.f, 6.f, 12.f, 8.f, 15.f, 24.f });
}

TEST_CASE("Utility audio processors apply scalar operands across vectors and traversal grids", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext vectorContext;
    vectorContext.frameCount = 3;
    vectorContext.inputs = {
            payload({ 2.f }),
            payload({ 1.f, 2.f, 3.f })
    };
    factory.create(AudioModuleRole::Multiply)->process(vectorContext);

    REQUIRE(output(vectorContext).block.samples == std::vector<float> { 2.f, 4.f, 6.f });

    AudioProcessContext gridContext;
    gridContext.frameCount = 3;
    gridContext.inputs = {
            gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3),
            payload({ 10.f })
    };
    factory.create(AudioModuleRole::Add)->process(gridContext);

    REQUIRE(output(gridContext).block.samples == std::vector<float> { 11.f, 12.f, 13.f });
    REQUIRE(output(gridContext).traversalGrid.values
            == std::vector<float> { 11.f, 12.f, 13.f, 14.f, 15.f, 16.f });
}

TEST_CASE("Utility audio processors broadcast single-column matrix operands", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = {
            gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3),
            gridPayload({ 10.f, 20.f, 30.f }, 1, 3)
    };
    factory.create(AudioModuleRole::Add)->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { 11.f, 22.f, 33.f });
    REQUIRE(output(context).traversalGrid.values
            == std::vector<float> { 11.f, 22.f, 33.f, 14.f, 25.f, 36.f });
}

TEST_CASE("Utility audio processors preserve output traversal metadata across elementwise grids", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    auto left = gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3);
    auto right = gridPayload({ 10.f, 20.f, 30.f, 40.f, 50.f, 60.f }, 2, 3);
    right.domain = PortDomain::ControlSignal;
    right.traversalGrid.metadata.valueDomain = PortDomain::ControlSignal;
    right.traversalGrid.metadata.rowAxis = TraversalGridAxis::Frequency;

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = { left, right };
    factory.create(AudioModuleRole::Add)->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { 11.f, 22.f, 33.f });
    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).traversalGrid.values
            == std::vector<float> { 11.f, 22.f, 33.f, 44.f, 55.f, 66.f });
    REQUIRE(output(context).traversalGrid.metadata.rowAxis == TraversalGridAxis::Time);
}

TEST_CASE("Utility audio processors reject mismatched concrete traversal axes", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    auto left = gridPayload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f }, 2, 3);
    auto right = gridPayload({ 10.f, 20.f, 30.f, 40.f, 50.f, 60.f }, 2, 3);
    right.traversalGrid.metadata.rowAxis = TraversalGridAxis::Frequency;

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = { left, right };
    factory.create(AudioModuleRole::Add)->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { 11.f, 22.f, 33.f });
    REQUIRE_FALSE(output(context).traversalGrid.isValid());
}

TEST_CASE("Audio process work arena reserves block and traversal-grid storage", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::WaveSource);
    REQUIRE(processor != nullptr);

    AudioProcessWorkArena arena;
    arena.prepare(8, 1, 1, 64);
    REQUIRE(arena.preparePayloadStorage(1));
    SignalPayload preparedOutput;
    arena.bind(preparedOutput);

    AudioProcessContext context;
    context.frameCount = 8;
    context.workArena = &arena;
    context.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };
    context.outputViews = { &preparedOutput };
    processor->process(context);

    REQUIRE(output(context).block.samples.isBound());
    REQUIRE(output(context).traversalGrid.values.isBound());
    REQUIRE(output(context).block.samples.capacity() >= 8);
    REQUIRE(output(context).traversalGrid.values.capacity() >= 64);
}

TEST_CASE("Signal buffers preserve value semantics outside realtime storage", "[cycle-v2][runtime]") {
    SignalBuffer source { 1.f, 2.f, 3.f };
    SignalBuffer copy = source;
    copy[0] = 4.f;

    REQUIRE(source == std::vector<float> { 1.f, 2.f, 3.f });
    REQUIRE(copy == std::vector<float> { 4.f, 2.f, 3.f });

    ScopedAlloc<float> storage(4);
    SignalBuffer realtime;
    realtime.bind(storage);
    realtime.assign(source.begin(), source.end());
    REQUIRE(realtime.isBound());
    REQUIRE(realtime.data() == storage.get());

    SignalBuffer diagnosticCopy = realtime;
    REQUIRE_FALSE(diagnosticCopy.isBound());
    REQUIRE(diagnosticCopy == source);

    SignalBuffer moved = std::move(realtime);
    REQUIRE(moved.isBound());
    REQUIRE(moved.data() == storage.get());
    REQUIRE(realtime.empty());
}

TEST_CASE("Transparent audio processors pass through first input", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::GlobalOutput);
    REQUIRE(processor != nullptr);

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = { payload({ -0.25f, 0.f, 0.5f }) };
    processor->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { -0.25f, 0.f, 0.5f });
    REQUIRE_FALSE(output(context).traversalGrid.isValid());
}

TEST_CASE("Gain processor maps and smooths its persisted level",
        "[cycle-v2][runtime][output][gain]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::Gain);
    REQUIRE(processor != nullptr);

    AudioProcessContext quiet;
    quiet.frameCount = 3;
    quiet.parameters = { { "gain", "Gain", "0" } };
    SignalPayload stereo = gridPayload({ 1.f, -0.5f, 0.25f }, 1, 3);
    stereo.channelLayout = ChannelLayout::StereoPair;
    stereo.secondaryBlock.samples = SignalBuffer { -1.f, 0.5f, -0.25f };
    stereo.secondaryTraversalGrid = stereo.traversalGrid;
    stereo.secondaryTraversalGrid.values = SignalBuffer { -1.f, 0.5f, -0.25f };
    quiet.inputs = { std::move(stereo) };
    prepareProcessor(*processor, AudioModuleRole::Gain, quiet, 128);
    processor->process(quiet);

    const float quietGain = CycleDsp::outputGain(0.f);
    REQUIRE(output(quiet).block.samples[0] == Catch::Approx(quietGain));
    REQUIRE(output(quiet).secondaryBlock.samples[0] == Catch::Approx(-quietGain));
    REQUIRE(output(quiet).traversalGrid.values[1] == Catch::Approx(-0.5f * quietGain));
    REQUIRE(output(quiet).secondaryTraversalGrid.values[1]
            == Catch::Approx(0.5f * quietGain));

    AudioProcessContext raised;
    raised.frameCount = 128;
    raised.parameters = { { "gain", "Gain", "1" } };
    raised.inputs = { payload(std::vector<float>(128, 1.f)) };
    prepareProcessor(*processor, AudioModuleRole::Gain, raised, 128, 2);
    processor->process(raised);

    const auto& ramp = output(raised).block.samples;
    REQUIRE(ramp.front() == Catch::Approx(quietGain));
    REQUIRE(ramp.back() > ramp.front());
    REQUIRE(ramp.back() < CycleDsp::outputGain(1.f));
}

TEST_CASE("Gain changes follow sample time across host partitions",
        "[cycle-v2][runtime][gain][partition]") {
    const auto replay = [](int blockSize) {
        auto processor = NodeAudioProcessorFactory().create(AudioModuleRole::Gain);
        std::vector<float> samples;
        uint64_t revision = 0;
        for (const auto& [level, duration] : std::vector<std::pair<String, int>> {
                { "0", 32 }, { "1", 173 }, { "0.4", 4096 }, { "0", 512 } }) {
            AudioProcessContext context;
            context.parameters = { { "gain", "Gain", level } };
            prepareProcessor(*processor, AudioModuleRole::Gain, context, 512, ++revision);
            for (int offset = 0; offset < duration; offset += blockSize) {
                context.frameCount = (size_t) std::min(blockSize, duration - offset);
                context.inputs = { payload(std::vector<float>(context.frameCount, 1.f)) };
                processor->process(context);
                const auto& rendered = output(context).block.samples;
                samples.insert(samples.end(), rendered.begin(), rendered.end());
            }
        }
        return samples;
    };

    const auto reference = replay(512);
    const float quiet = CycleDsp::outputGain(0.f);
    REQUIRE(reference[32] == Catch::Approx(quiet));
    REQUIRE(reference[160] == Catch::Approx(0.5f * (quiet + CycleDsp::outputGain(1.f))));
    REQUIRE(reference[4300] == Catch::Approx(CycleDsp::outputGain(0.4f)));
    for (int blockSize : { 1, 32, 79, 256 }) {
        CAPTURE(blockSize);
        const auto split = replay(blockSize);
        REQUIRE(split.size() == reference.size());
        const auto mismatch = std::mismatch(split.begin(), split.end(), reference.begin());
        INFO("First difference at frame " << std::distance(split.begin(), mismatch.first));
        REQUIRE(mismatch.first == split.end());
    }
}

TEST_CASE("Passthrough audio processors expand scalar input safely", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 4;
    context.inputs = { payload({ 0.25f }) };
    factory.create(AudioModuleRole::GlobalOutput)->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { 0.25f, 0.25f, 0.25f, 0.25f });
}

TEST_CASE("Stereo split expands scalar input safely", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = { payload({ -0.5f }) };
    factory.create(AudioModuleRole::StereoSplit)->process(context);

    REQUIRE(context.outputs.size() == 2);
    REQUIRE(context.outputs[0].block.samples == std::vector<float> { -0.5f, -0.5f, -0.5f });
    REQUIRE(context.outputs[1].block.samples == std::vector<float> { -0.5f, -0.5f, -0.5f });
}

TEST_CASE("Waveshaper processor applies the same transform to block and traversal grid", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = {
            gridPayload({ -0.5f, 0.f, 0.5f, 0.75f, -0.75f, 0.25f }, 2, 3)
    };
    context.parameters = {
            { "pre", "Pre", "2" },
            { "post", "Post", "0.5" }
    };
    auto processor = factory.create(AudioModuleRole::Waveshaper);
    prepareProcessor(*processor, AudioModuleRole::Waveshaper, context);
    processor->process(context);

    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).traversalGrid.columns == 2);
    REQUIRE(output(context).traversalGrid.rows == 3);
    REQUIRE(output(context).block.samples.size() == 3);
    REQUIRE(output(context).traversalGrid.values.size() == 6);
    REQUIRE(output(context).block.samples[0] == Catch::Approx(output(context).traversalGrid.values[0]));
    REQUIRE(output(context).block.samples[1] == Catch::Approx(output(context).traversalGrid.values[1]));
    REQUIRE(output(context).block.samples[2] == Catch::Approx(output(context).traversalGrid.values[2]));
    REQUIRE(output(context).block.samples[0] < 0.f);
    REQUIRE(output(context).block.samples[1] == Catch::Approx(0.f).margin(0.0001f));
    REQUIRE(output(context).block.samples[2] > 0.f);
}

TEST_CASE("Unprepared configured effects bypass without realtime reconstruction", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = { payload({ -0.5f, 0.f, 0.5f }) };
    context.parameters = {
            { "pre", "Pre", "1" },
            { "post", "Post", "0" }
    };

    factory.create(AudioModuleRole::Waveshaper)->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { -0.5f, 0.f, 0.5f });
}

TEST_CASE("Waveshaper processor uses persisted FX rasterizer vertices", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    const auto shapedModel = curveModel({
            { 1, 0.0625f, 0.875f, 1.f },
            { 2, 0.9375f, 0.875f, 1.f }
    });

    AudioProcessContext defaultContext;
    defaultContext.frameCount = 3;
    defaultContext.inputs = {
            gridPayload({ -0.5f, 0.f, 0.5f }, 1, 3)
    };
    auto defaultProcessor = factory.create(AudioModuleRole::Waveshaper);
    prepareProcessor(*defaultProcessor, AudioModuleRole::Waveshaper, defaultContext);
    defaultProcessor->process(defaultContext);

    AudioProcessContext shapedContext;
    shapedContext.frameCount = 3;
    shapedContext.inputs = {
            gridPayload({ -0.5f, 0.f, 0.5f }, 1, 3)
    };
    auto shapedProcessor = factory.create(AudioModuleRole::Waveshaper);
    prepareProcessor(*shapedProcessor, AudioModuleRole::Waveshaper, shapedContext, 0, 1, shapedModel);
    shapedProcessor->process(shapedContext);

    REQUIRE(output(shapedContext).traversalGrid.isValid());
    REQUIRE(output(shapedContext).block.samples[2] != Catch::Approx(output(defaultContext).block.samples[2]));
    REQUIRE(output(shapedContext).traversalGrid.values[1] == Catch::Approx(output(shapedContext).block.samples[1]));
}

TEST_CASE("Waveshaper oversamples audio while keeping traversal columns independent", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 64;
    std::vector<float> signal(64);
    for (size_t i = 0; i < signal.size(); ++i) {
        signal[i] = i % 2 == 0 ? -0.9f : 0.9f;
    }
    context.inputs = { gridPayload(signal, 1, signal.size()) };
    context.parameters = curveParameters({
            { 1, 0.0625f, 0.95f, 1.f },
            { 2, 0.9375f, 0.05f, 1.f }
    });
    context.parameters.insert(context.parameters.end(), {
            { "pre", "Pre", "2" },
            { "post", "Post", "1" },
            { "aaFactor", "AA Factor", "4" }
    });

    auto processor = factory.create(AudioModuleRole::Waveshaper);
    prepareProcessor(*processor, AudioModuleRole::Waveshaper, context);
    processor->process(context);

    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).block.samples != output(context).traversalGrid.values);
    REQUIRE(std::all_of(
            output(context).block.samples.begin(),
            output(context).block.samples.end(),
            [](float value) { return std::isfinite(value); }));
}

TEST_CASE("Waveshaper oversampling keeps identical stereo channels independent",
        "[cycle-v2][runtime][waveshaper][stereo][parity]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 64;
    std::vector<float> signal(64);
    for (size_t i = 0; i < signal.size(); ++i) {
        signal[i] = i % 2 == 0 ? -0.75f : 0.75f;
    }
    SignalPayload stereo = payload(signal);
    stereo.channelLayout = ChannelLayout::StereoPair;
    stereo.secondaryBlock.samples = signal;
    context.inputs = { std::move(stereo) };
    context.parameters = {
            { "pre", "Pre", "0.8" },
            { "post", "Post", "0.4" },
            { "aaFactor", "AA Factor", "2" }
    };

    auto processor = factory.create(AudioModuleRole::Waveshaper);
    prepareProcessor(*processor, AudioModuleRole::Waveshaper, context);
    processor->process(context);

    REQUIRE(output(context).isStereo());
    REQUIRE(output(context).block.samples == output(context).secondaryBlock.samples);
}

TEST_CASE("Disabled waveshaper passes block and traversal grid through unchanged", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 3;
    context.outputPorts = {
            { "time", PortDomain::TimeSignal, ChannelLayout::Mono }
    };
    SignalPayload stereo = gridPayload(
            { -0.5f, 0.f, 0.5f, 0.75f, -0.75f, 0.25f }, 2, 3);
    stereo.channelLayout = ChannelLayout::StereoPair;
    stereo.secondaryBlock.samples = SignalBuffer { 0.5f, 0.f, -0.5f };
    stereo.secondaryTraversalGrid = stereo.traversalGrid;
    stereo.secondaryTraversalGrid.values = SignalBuffer {
            0.5f, 0.f, -0.5f, -0.75f, 0.75f, -0.25f
    };
    context.inputs = { std::move(stereo) };
    context.parameters = {
            { "enabled", "Enabled", "0" },
            { "pre", "Pre", "2" },
            { "post", "Post", "0.5" }
    };
    auto processor = factory.create(AudioModuleRole::Waveshaper);
    prepareProcessor(*processor, AudioModuleRole::Waveshaper, context);
    processor->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { -0.5f, 0.f, 0.5f });
    REQUIRE(output(context).isStereo());
    REQUIRE(output(context).secondaryBlock.samples
            == std::vector<float> { 0.5f, 0.f, -0.5f });
    REQUIRE(output(context).traversalGrid.values
            == std::vector<float> { -0.5f, 0.f, 0.5f, 0.75f, -0.75f, 0.25f });
    REQUIRE(output(context).secondaryTraversalGrid.values
            == std::vector<float> { 0.5f, 0.f, -0.5f, -0.75f, 0.75f, -0.25f });
}

TEST_CASE("IR processor transforms block and traversal grid through convolution", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 4;
    context.inputs = {
            gridPayload({ 1.f, 0.f, 0.f, 0.f, 0.5f, 0.f, 0.f, 0.f }, 2, 4)
    };
    context.parameters = {
            { "size", "Size", "0" },
            { "post", "Post", "0.5" },
            { "highPass", "HighPass", "0" }
    };
    auto processor = factory.create(AudioModuleRole::ImpulseResponse);
    prepareProcessor(*processor, AudioModuleRole::ImpulseResponse, context);
    processor->process(context);

    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).traversalGrid.columns == 2);
    REQUIRE(output(context).traversalGrid.rows == 4);
    REQUIRE(output(context).block.samples != std::vector<float> { 1.f, 0.f, 0.f, 0.f });
    REQUIRE(output(context).traversalGrid.values != context.inputs.front().traversalGrid.values);
    for (size_t row = 0; row < context.frameCount; ++row) {
        REQUIRE(output(context).traversalGrid.values[row]
                == Catch::Approx(output(context).block.samples[row]).margin(1.0e-5f));
    }
}

TEST_CASE("IR processor uses Cycle 1 post-gain and prefilter policies", "[cycle-v2][runtime][ir]") {
    NodeAudioProcessorFactory factory;
    auto unityProcessor = factory.create(AudioModuleRole::ImpulseResponse);
    auto quietProcessor = factory.create(AudioModuleRole::ImpulseResponse);
    auto filteredProcessor = factory.create(AudioModuleRole::ImpulseResponse);
    std::vector<float> input(128, 0.f);
    input[0] = 1.f;

    AudioProcessContext unity;
    unity.frameCount = input.size();
    unity.inputs = { payload(input) };
    unity.parameters = curveParameters({
            { 1, 0.03125f, 0.75f, 1.f },
            { 2, 0.0625f, 0.75f, 1.f },
            { 3, 1.f, 0.75f, 1.f }
    });
    unity.parameters.insert(unity.parameters.end(), {
            { "size", "Size", "0" },
            { "post", "Post", "0.5" },
            { "highPass", "HighPass", "0" }
    });
    prepareProcessor(*unityProcessor, AudioModuleRole::ImpulseResponse, unity);
    unityProcessor->process(unity);

    AudioProcessContext quiet = unity;
    std::find_if(quiet.parameters.begin(), quiet.parameters.end(), [](const auto& parameter) {
        return parameter.id == "post";
    })->value = "0";
    prepareProcessor(*quietProcessor, AudioModuleRole::ImpulseResponse, quiet);
    quietProcessor->process(quiet);

    AudioProcessContext filtered = unity;
    std::find_if(filtered.parameters.begin(), filtered.parameters.end(), [](const auto& parameter) {
        return parameter.id == "highPass";
    })->value = "1";
    prepareProcessor(*filteredProcessor, AudioModuleRole::ImpulseResponse, filtered);
    filteredProcessor->process(filtered);

    const auto& unitySamples = output(unity).block.samples;
    const auto& quietSamples = output(quiet).block.samples;
    const auto& filteredSamples = output(filtered).block.samples;
    const float unityMagnitude = std::accumulate(
            unitySamples.begin(), unitySamples.end(), 0.f,
            [](float sum, float value) { return sum + std::abs(value); });
    const float quietMagnitude = std::accumulate(
            quietSamples.begin(), quietSamples.end(), 0.f,
            [](float sum, float value) { return sum + std::abs(value); });
    REQUIRE(quietMagnitude / unityMagnitude == Catch::Approx(std::exp(-5.f)).epsilon(0.02f));
    REQUIRE(filteredSamples != unitySamples);
}

TEST_CASE("Disabled IR processor passes its input through", "[cycle-v2][runtime][ir]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 4;
    context.inputs = { payload({ 1.f, -0.5f, 0.25f, 0.f }) };
    context.parameters = {
            { "enabled", "Enabled", "0" },
            { "size", "Size", "1" },
            { "post", "Post", "1" },
            { "highPass", "HighPass", "1" }
    };

    auto processor = factory.create(AudioModuleRole::ImpulseResponse);
    prepareProcessor(*processor, AudioModuleRole::ImpulseResponse, context);
    processor->process(context);

    REQUIRE(output(context).block.samples == std::vector<float> { 1.f, -0.5f, 0.25f, 0.f });
}

TEST_CASE("IR processor preserves the graph channel policy", "[cycle-v2][runtime][ir]") {
    NodeAudioProcessorFactory factory;
    std::vector<NodeParameter> parameters = curveParameters({
            { 1, 0.f, 0.5f, 1.f },
            { 2, 0.0625f, 0.95f, 0.35f },
            { 3, 0.125f, 0.3f, 0.45f },
            { 4, 0.1875f, 0.55f, 0.7f },
            { 5, 1.f, 0.5f, 1.f }
    });
    parameters.insert(parameters.end(), {
            { "size", "Size", "0" },
            { "post", "Post", "0.5" },
            { "highPass", "HighPass", "0" }
    });
    std::vector<float> reference;

    for (ChannelLayout layout : {
            ChannelLayout::Mono,
            ChannelLayout::LinkedStereo,
            ChannelLayout::Left,
            ChannelLayout::Right,
            ChannelLayout::StereoPair }) {
        AudioProcessContext context;
        context.frameCount = 64;
        context.inputs = { payload(std::vector<float>(64, 0.f)) };
        context.inputs.front().block.samples.front() = 1.f;
        context.inputs.front().channelLayout = layout;
        if (layout == ChannelLayout::StereoPair) {
            context.inputs.front().secondaryBlock.samples =
                    context.inputs.front().block.samples;
        }
        context.parameters = parameters;

        auto processor = factory.create(AudioModuleRole::ImpulseResponse);
        prepareProcessor(*processor, AudioModuleRole::ImpulseResponse, context);
        processor->process(context);

        REQUIRE(output(context).channelLayout == layout);
        if (reference.empty()) {
            const auto& samples = output(context).block.samples;
            reference.assign(samples.begin(), samples.end());
        } else {
            REQUIRE(output(context).block.samples == reference);
        }
        if (layout == ChannelLayout::StereoPair) {
            REQUIRE(output(context).secondaryBlock.samples
                    == output(context).block.samples);
        }
    }
}

TEST_CASE("IR processor is split-block equivalent and preserves its tail", "[cycle-v2][runtime][ir]") {
    NodeAudioProcessorFactory factory;
    auto wholeProcessor = factory.create(AudioModuleRole::ImpulseResponse);
    auto splitProcessor = factory.create(AudioModuleRole::ImpulseResponse);
    std::vector<NodeParameter> parameters = curveParameters({
            { 1, 0.f, 0.5f, 1.f },
            { 2, 0.0625f, 0.95f, 0.35f },
            { 3, 0.125f, 0.3f, 0.45f },
            { 4, 0.1875f, 0.55f, 0.7f },
            { 5, 1.f, 0.5f, 1.f }
    });
    const auto model = curveModel({
            { 1, 0.f, 0.5f, 1.f },
            { 2, 0.0625f, 0.95f, 0.35f },
            { 3, 0.125f, 0.3f, 0.45f },
            { 4, 0.1875f, 0.55f, 0.7f },
            { 5, 1.f, 0.5f, 1.f }
    });
    parameters.insert(parameters.end(), {
            { "size", "Size", "0" },
            { "post", "Post", "0.5" },
            { "highPass", "HighPass", "0" }
    });
    std::vector<float> wholeInput(128, 0.f);
    wholeInput[0] = 1.f;

    AudioProcessContext whole;
    whole.frameCount = wholeInput.size();
    whole.inputs = { payload(wholeInput) };
    whole.parameters = parameters;
    prepareProcessor(*wholeProcessor, AudioModuleRole::ImpulseResponse, whole, 0, 1, model);
    wholeProcessor->process(whole);

    AudioProcessContext firstHalf;
    firstHalf.frameCount = 64;
    firstHalf.inputs = { payload(std::vector<float>(wholeInput.begin(), wholeInput.begin() + 64)) };
    firstHalf.parameters = parameters;
    prepareProcessor(*splitProcessor, AudioModuleRole::ImpulseResponse, firstHalf, 0, 1, model);
    splitProcessor->process(firstHalf);

    AudioProcessContext secondHalf;
    secondHalf.frameCount = 64;
    secondHalf.inputs = { payload(std::vector<float>(64, 0.f)) };
    secondHalf.parameters = parameters;
    splitProcessor->process(secondHalf);

    const auto& wholeSamples = output(whole).block.samples;
    const auto& firstHalfSamples = output(firstHalf).block.samples;
    const auto& secondHalfSamples = output(secondHalf).block.samples;
    for (size_t i = 0; i < 64; ++i) {
        REQUIRE(firstHalfSamples[i] == Catch::Approx(wholeSamples[i]).margin(1.0e-5f));
        REQUIRE(secondHalfSamples[i] == Catch::Approx(wholeSamples[i + 64]).margin(1.0e-5f));
    }
    REQUIRE(std::any_of(
            secondHalfSamples.begin(),
            secondHalfSamples.end(),
            [](float value) { return std::abs(value) > 1.0e-6f; }));
}

TEST_CASE("Delay processor transforms block and traversal grid with matching delay state", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 8;
    context.timing.sampleRate = 128.0;
    context.inputs = {
            gridPayload(
                    {
                            1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f,
                            10.f, 20.f, 30.f, 40.f, 50.f, 60.f, 70.f, 80.f
                    },
                    2,
                    8)
    };
    context.parameters = {
            { "time", "Time", "0" },
            { "feedback", "Feedback", "1" },
            { "wet", "Wet", "1" }
    };
    auto processor = factory.create(AudioModuleRole::Delay);
    prepareProcessor(*processor, AudioModuleRole::Delay, context);
    processor->process(context);

    REQUIRE(output(context).block.samples[0] == Catch::Approx(1.f));
    REQUIRE(output(context).block.samples[5] > context.inputs.front().block.samples[5]);
    REQUIRE(output(context).traversalGrid.values[0] == Catch::Approx(output(context).block.samples[0]));
    REQUIRE(output(context).traversalGrid.values[5] == Catch::Approx(output(context).block.samples[5]));
    REQUIRE(output(context).traversalGrid.values[8] > context.inputs.front().traversalGrid.values[8]);
}

TEST_CASE("Delay processor preserves independent stereo input state",
        "[cycle-v2][runtime][delay][stereo]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 32;
    context.timing.sampleRate = 128.0;
    context.parameters = {
            { "time", "Time", "0" },
            { "feedback", "Feedback", "0.5" },
            { "wet", "Wet", "1" },
            { "spin", "Pan Amount", "0" },
            { "spinIters", "Pan Cycle", "0" }
    };
    SignalPayload stereo = payload(std::vector<float>(32, 0.f));
    stereo.channelLayout = ChannelLayout::LinkedStereo;
    stereo.secondaryBlock.samples.resize(32);
    stereo.block.samples[0] = 1.f;
    stereo.secondaryBlock.samples[3] = 0.5f;
    context.inputs = { std::move(stereo) };

    auto processor = factory.create(AudioModuleRole::Delay);
    prepareProcessor(*processor, AudioModuleRole::Delay, context);
    processor->process(context);

    REQUIRE(output(context).channelLayout == ChannelLayout::LinkedStereo);
    REQUIRE(output(context).secondaryBlock.samples.size() == context.frameCount);
    REQUIRE(output(context).block.samples != output(context).secondaryBlock.samples);
    REQUIRE(output(context).block.samples[0] == Catch::Approx(1.f));
    REQUIRE(output(context).secondaryBlock.samples[0] == Catch::Approx(0.f).margin(1.0e-6f));
    REQUIRE(output(context).secondaryBlock.samples[3] == Catch::Approx(0.5f));
}

TEST_CASE("Delay pan cycle produces complementary stereo echoes",
        "[cycle-v2][runtime][delay][stereo][pan]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 256;
    context.timing.sampleRate = 128.0;
    context.parameters = {
            { "time", "Time", "0" },
            { "feedback", "Feedback", "0.5" },
            { "wet", "Wet", "1" },
            { "spin", "Pan Amount", "1" },
            { "spinIters", "Pan Cycle", "0.5" }
    };
    SignalPayload stereo = payload(std::vector<float>(256, 0.f));
    stereo.channelLayout = ChannelLayout::StereoPair;
    stereo.secondaryBlock.samples.resize(256);
    stereo.block.samples[0] = 1.f;
    stereo.secondaryBlock.samples[0] = 1.f;
    context.inputs = { std::move(stereo) };

    auto processor = factory.create(AudioModuleRole::Delay);
    prepareProcessor(*processor, AudioModuleRole::Delay, context);
    processor->process(context);

    REQUIRE(output(context).isStereo());
    REQUIRE(output(context).block.samples != output(context).secondaryBlock.samples);
}

TEST_CASE("Delay traversal rendering does not overwrite block state", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto withGridProcessor = factory.create(AudioModuleRole::Delay);
    auto blockOnlyProcessor = factory.create(AudioModuleRole::Delay);

    const std::vector<NodeParameter> parameters = {
            { "time", "Time", "0" },
            { "feedback", "Feedback", "1" },
            { "wet", "Wet", "1" }
    };

    AudioProcessContext withGridFirst;
    withGridFirst.frameCount = 8;
    withGridFirst.timing.sampleRate = 128.0;
    withGridFirst.parameters = parameters;
    withGridFirst.inputs = {
            gridPayload(
                    {
                            1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f,
                            100.f, 200.f, 300.f, 400.f, 500.f, 600.f, 700.f, 800.f
                    },
                    2,
                    8)
    };
    prepareProcessor(*withGridProcessor, AudioModuleRole::Delay, withGridFirst);
    withGridProcessor->process(withGridFirst);

    AudioProcessContext blockOnlyFirst;
    blockOnlyFirst.frameCount = 8;
    blockOnlyFirst.timing.sampleRate = 128.0;
    blockOnlyFirst.parameters = parameters;
    blockOnlyFirst.inputs = {
            payload({ 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f })
    };
    prepareProcessor(*blockOnlyProcessor, AudioModuleRole::Delay, blockOnlyFirst);
    blockOnlyProcessor->process(blockOnlyFirst);

    AudioProcessContext withGridSecond;
    withGridSecond.frameCount = 8;
    withGridSecond.timing.sampleRate = 128.0;
    withGridSecond.parameters = parameters;
    withGridSecond.inputs = { payload({ 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f }) };
    withGridProcessor->process(withGridSecond);

    AudioProcessContext blockOnlySecond = withGridSecond;
    blockOnlyProcessor->process(blockOnlySecond);

    REQUIRE(output(withGridSecond).block.samples == output(blockOnlySecond).block.samples);
    REQUIRE(output(withGridSecond).block.samples[0] > 0.f);
}

TEST_CASE("Reverb processor transforms block and carries traversal tails across columns", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 256;
    std::vector<float> values(512, 0.f);
    values.front() = 1.f;
    context.inputs = {
            gridPayload(values, 2, 256)
    };
    context.parameters = {
            { "size", "Size", "0" },
            { "damp", "Damp", "0.2" },
            { "highPass", "HighPass", "0" },
            { "width", "Width", "0.5" },
            { "wet", "Wet", "1" }
    };
    auto processor = factory.create(AudioModuleRole::Reverb);
    prepareProcessor(*processor, AudioModuleRole::Reverb, context);
    processor->process(context);

    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).block.samples != context.inputs.front().block.samples);
    REQUIRE(output(context).traversalGrid.values != context.inputs.front().traversalGrid.values);
    REQUIRE(std::any_of(
            output(context).traversalGrid.values.begin() + 256,
            output(context).traversalGrid.values.end(),
            [](float value) { return std::abs(value) > 0.000001f; }));
}

TEST_CASE("Reverb width mixes independent stereo channels", "[cycle-v2][runtime][reverb][stereo]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 256;
    context.parameters = {
            { "size", "Size", "0" },
            { "damp", "Damp", "0.2" },
            { "highPass", "High Pass", "0" },
            { "width", "Width", "1" },
            { "wet", "Wet", "1" }
    };
    SignalPayload stereo = payload(std::vector<float>(256, 0.f));
    stereo.channelLayout = ChannelLayout::StereoPair;
    stereo.secondaryBlock.samples.resize(256);
    stereo.block.samples.front() = 1.f;
    context.inputs = { stereo };

    auto processor = factory.create(AudioModuleRole::Reverb);
    prepareProcessor(*processor, AudioModuleRole::Reverb, context);
    processor->process(context);

    REQUIRE(output(context).isStereo());
    REQUIRE(output(context).secondaryBlock.samples.size() == 256);
    REQUIRE(output(context).block.samples != output(context).secondaryBlock.samples);
}

TEST_CASE("Equalizer processor applies the published five-band response", "[cycle-v2][runtime][equalizer]") {
    NodeAudioProcessorFactory factory;
    AudioProcessContext context;
    context.frameCount = 512;
    context.timing.sampleRate = 44100.0;
    context.inputs = { payload(std::vector<float>(512, 1.f)) };
    context.parameters = {
            { "band1Gain", "Band 1 Gain", "1" },
            { "band1Frequency", "Band 1 Frequency", "0.2" }
    };
    auto processor = factory.create(AudioModuleRole::Equalizer);
    prepareProcessor(*processor, AudioModuleRole::Equalizer, context);
    processor->process(context);

    REQUIRE(output(context).block.samples.size() == 512);
    REQUIRE(output(context).block.samples != context.inputs.front().block.samples);
}

TEST_CASE("Reverb traversal state restarts for each grid render", "[cycle-v2][runtime][reverb]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::Reverb);

    AudioProcessContext first;
    first.frameCount = 256;
    std::vector<float> values(512, 0.f);
    values.front() = 1.f;
    first.inputs = { gridPayload(values, 2, 256) };
    first.parameters = {
            { "size", "Size", "0" },
            { "damp", "Damp", "0.2" },
            { "highPass", "HighPass", "0" },
            { "width", "Width", "0.5" },
            { "wet", "Wet", "1" }
    };
    prepareProcessor(*processor, AudioModuleRole::Reverb, first);
    processor->process(first);
    const auto firstGrid = output(first).traversalGrid.values;

    AudioProcessContext second;
    second.frameCount = first.frameCount;
    second.inputs = first.inputs;
    second.parameters = first.parameters;
    processor->process(second);

    REQUIRE(output(second).traversalGrid.values == firstGrid);
}

TEST_CASE("Reverb traversal rendering does not overwrite block state", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto withGridProcessor = factory.create(AudioModuleRole::Reverb);
    auto blockOnlyProcessor = factory.create(AudioModuleRole::Reverb);
    const std::vector<NodeParameter> parameters = {
            { "size", "Size", "0" },
            { "damp", "Damp", "0.2" },
            { "highPass", "HighPass", "0" },
            { "width", "Width", "0.5" },
            { "wet", "Wet", "1" }
    };

    AudioProcessContext withGridFirst;
    withGridFirst.frameCount = 256;
    withGridFirst.parameters = parameters;
    std::vector<float> gridValues(512, 0.f);
    gridValues.front() = 1.f;
    gridValues[256] = 100.f;
    withGridFirst.inputs = { gridPayload(gridValues, 2, 256) };
    prepareProcessor(*withGridProcessor, AudioModuleRole::Reverb, withGridFirst);
    withGridProcessor->process(withGridFirst);

    AudioProcessContext blockOnlyFirst;
    blockOnlyFirst.frameCount = 256;
    blockOnlyFirst.parameters = parameters;
    std::vector<float> impulse(256, 0.f);
    impulse.front() = 1.f;
    blockOnlyFirst.inputs = { payload(impulse) };
    prepareProcessor(*blockOnlyProcessor, AudioModuleRole::Reverb, blockOnlyFirst);
    blockOnlyProcessor->process(blockOnlyFirst);

    AudioProcessContext withGridSecond;
    withGridSecond.frameCount = 256;
    withGridSecond.parameters = parameters;
    withGridSecond.inputs = { payload(std::vector<float>(256, 0.f)) };
    withGridProcessor->process(withGridSecond);

    AudioProcessContext blockOnlySecond = withGridSecond;
    blockOnlyProcessor->process(blockOnlySecond);

    REQUIRE(output(withGridSecond).block.samples.size()
            == output(blockOnlySecond).block.samples.size());
    for (size_t i = 0; i < output(withGridSecond).block.samples.size(); ++i) {
        REQUIRE(output(withGridSecond).block.samples[i]
                == Catch::Approx(output(blockOnlySecond).block.samples[i]).margin(0.000001f));
    }
}

TEST_CASE("FFT cycle processor publishes separate magnitude and phase ports", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::Fft);
    REQUIRE(processor != nullptr);

    AudioProcessContext context;
    context.frameCount = 4;
    context.inputs = { gridPayload({ -0.5f, -0.25f, 0.25f, 0.5f }, 1, 4) };
    context.outputPorts = {
            { "mag", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo },
            { "phase", PortDomain::SpectralPhaseSignal, ChannelLayout::LinkedStereo }
    };
    processor->process(context);

    REQUIRE(context.outputs.size() == 2);
    REQUIRE(context.outputs[0].domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(context.outputs[0].block.samples.size() == 3);
    REQUIRE(std::any_of(
            context.outputs[0].block.samples.begin(),
            context.outputs[0].block.samples.end(),
            [](float value) {
                return value > 0.f;
            }));
    REQUIRE(context.outputs[0].traversalGrid.isValid());
    REQUIRE(context.outputs[0].traversalGrid.metadata.valueDomain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(context.outputs[0].traversalGrid.metadata.rowAxis == TraversalGridAxis::Frequency);
    REQUIRE(context.outputs[0].traversalGrid.metadata.frequencySampling
            == TraversalGridFrequencySampling::LinearBins);
    REQUIRE(context.outputs[1].domain == PortDomain::SpectralPhaseSignal);
    REQUIRE(context.outputs[1].block.samples.size() == 3);
    REQUIRE(context.outputs[1].traversalGrid.isValid());
    REQUIRE(context.outputs[1].traversalGrid.metadata.valueDomain == PortDomain::SpectralPhaseSignal);
    REQUIRE(context.outputs[1].traversalGrid.metadata.rowAxis == TraversalGridAxis::Frequency);
    REQUIRE(context.outputs[1].traversalGrid.metadata.frequencySampling
            == TraversalGridFrequencySampling::LinearBins);
}

TEST_CASE("FFT expands linked input into resolved stereo output channels",
        "[cycle-v2][runtime][fft][stereo]") {
    NodeAudioProcessorFactory factory;
    auto processor = factory.create(AudioModuleRole::Fft);
    AudioProcessContext context;
    context.frameCount = 4;
    context.inputs = { gridPayload({ -0.5f, -0.25f, 0.25f, 0.5f }, 1, 4) };
    context.inputs.front().channelLayout = ChannelLayout::LinkedStereo;
    context.outputPorts = {
            { "mag", PortDomain::SpectralMagnitudeSignal, ChannelLayout::StereoPair },
            { "phase", PortDomain::SpectralPhaseSignal, ChannelLayout::StereoPair }
    };

    processor->process(context);

    REQUIRE(context.outputs.size() == 2);
    for (const auto& spectral : context.outputs) {
        REQUIRE(spectral.isStereo());
        REQUIRE(spectral.secondaryBlock.samples == spectral.block.samples);
        REQUIRE(spectral.secondaryTraversalGrid.values == spectral.traversalGrid.values);
    }
}

TEST_CASE("FFT and IFFT cycle processors round trip zero-mean cycle buffers", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    const std::vector<float> timeColumns {
            -0.5f, -0.25f, 0.25f, 0.5f,
            0.75f, -0.75f, -0.25f, 0.25f
    };

    AudioProcessContext fftContext;
    fftContext.frameCount = 4;
    fftContext.inputs = { gridPayload(timeColumns, 2, 4) };
    fftContext.inputs.front().traversalGrid.metadata.columnResolution = {
            0.25,
            0.125,
            "seconds"
    };
    fftContext.outputPorts = {
            { "mag", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo },
            { "phase", PortDomain::SpectralPhaseSignal, ChannelLayout::LinkedStereo }
    };
    factory.create(AudioModuleRole::Fft)->process(fftContext);

    REQUIRE(fftContext.outputs[0].traversalGrid.columns == 2);
    REQUIRE(fftContext.outputs[0].traversalGrid.rows == 3);
    REQUIRE(fftContext.outputs[0].traversalGrid.metadata.columnResolution.origin == 0.25);
    REQUIRE(fftContext.outputs[0].traversalGrid.metadata.columnResolution.step == 0.125);
    REQUIRE(fftContext.outputs[0].traversalGrid.metadata.columnResolution.unit == "seconds");
    REQUIRE(fftContext.outputs[1].traversalGrid.columns == 2);
    REQUIRE(fftContext.outputs[1].traversalGrid.rows == 3);

    AudioProcessContext ifftContext;
    ifftContext.frameCount = 4;
    ifftContext.inputs = { fftContext.outputs[0], fftContext.outputs[1] };
    ifftContext.outputPorts = {
            { "time", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };
    factory.create(AudioModuleRole::Ifft)->process(ifftContext);

    REQUIRE(output(ifftContext).traversalGrid.metadata.valueDomain == PortDomain::TimeSignal);
    REQUIRE(output(ifftContext).traversalGrid.metadata.rowAxis == TraversalGridAxis::Time);
    REQUIRE(output(ifftContext).traversalGrid.columns == 2);
    REQUIRE(output(ifftContext).traversalGrid.rows == 4);
    REQUIRE(output(ifftContext).traversalGrid.metadata.columnResolution.origin == 0.25);
    REQUIRE(output(ifftContext).traversalGrid.metadata.columnResolution.step == 0.125);
    REQUIRE(output(ifftContext).traversalGrid.metadata.columnResolution.unit == "seconds");
    for (size_t sample = 0; sample < timeColumns.size(); ++sample) {
        REQUIRE(output(ifftContext).traversalGrid.values[sample]
                == Catch::Approx(timeColumns[sample]).margin(1.0e-5f));
    }
}

TEST_CASE("IFFT rejects incompatible phase traversal columns", "[cycle-v2][runtime][fft]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext fftContext;
    fftContext.frameCount = 4;
    fftContext.inputs = {
            gridPayload({
                    -0.5f, -0.25f, 0.25f, 0.5f,
                    0.75f, -0.75f, -0.25f, 0.25f
            }, 2, 4)
    };
    fftContext.outputPorts = {
            { "mag", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo },
            { "phase", PortDomain::SpectralPhaseSignal, ChannelLayout::LinkedStereo }
    };
    factory.create(AudioModuleRole::Fft)->process(fftContext);

    AudioProcessContext magnitudeOnly;
    magnitudeOnly.frameCount = 4;
    magnitudeOnly.inputs = { fftContext.outputs[0] };
    factory.create(AudioModuleRole::Ifft)->process(magnitudeOnly);

    auto incompatiblePhase = fftContext.outputs[1];
    incompatiblePhase.traversalGrid.metadata.rowAxis = TraversalGridAxis::Time;
    AudioProcessContext incompatible;
    incompatible.frameCount = 4;
    incompatible.inputs = { fftContext.outputs[0], incompatiblePhase };
    factory.create(AudioModuleRole::Ifft)->process(incompatible);

    REQUIRE(output(incompatible).traversalGrid.values
            == output(magnitudeOnly).traversalGrid.values);
}

TEST_CASE("Mesh source processor generates a deterministic operand when unconnected", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 4;
    context.outputPorts = {
            { "out", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo }
    };
    factory.create(AudioModuleRole::MeshSource)->process(context);

    REQUIRE(output(context).domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(output(context).block.samples.size() == 4);
    REQUIRE(output(context).traversalGrid.isValid());
    REQUIRE(output(context).traversalGrid.columns == 8);
    REQUIRE(output(context).traversalGrid.rows == 3);
    REQUIRE(*std::min_element(output(context).block.samples.begin(), output(context).block.samples.end())
            < *std::max_element(output(context).block.samples.begin(), output(context).block.samples.end()));
}

TEST_CASE("Mesh source processor uses non-cyclic rendering for spectral outputs", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;
    auto timeProcessor = factory.create(AudioModuleRole::MeshSource);
    auto spectralProcessor = factory.create(AudioModuleRole::MeshSource);

    AudioProcessContext timeContext;
    timeContext.frameCount = 12;
    timeContext.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };

    AudioProcessContext spectralContext;
    spectralContext.frameCount = 12;
    spectralContext.outputPorts = {
            { "out", PortDomain::SpectralMagnitudeSignal, ChannelLayout::LinkedStereo }
    };

    timeProcessor->process(timeContext);
    spectralProcessor->process(spectralContext);

    REQUIRE(output(timeContext).domain == PortDomain::TimeSignal);
    REQUIRE(output(spectralContext).domain == PortDomain::SpectralMagnitudeSignal);
    REQUIRE(output(timeContext).block.samples != output(spectralContext).block.samples);
}

TEST_CASE("Mesh source morph inputs are absolute and override persisted positions",
        "[cycle-v2][runtime][modulation]") {
    NodeAudioProcessorFactory factory;
    auto baseProcessor = factory.create(AudioModuleRole::MeshSource);
    auto modulatedProcessor = factory.create(AudioModuleRole::MeshSource);

    AudioProcessContext base;
    base.frameCount = 16;
    base.parameters = {
            { "yellow", "Yellow", "0.5" },
            { "red", "Red", "0.5" },
            { "blue", "Blue", "0.5" }
    };
    base.outputPorts = { { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo } };
    baseProcessor->process(base);

    AudioProcessContext modulated;
    modulated.frameCount = 16;
    modulated.parameters = base.parameters;
    modulated.inputs.resize(5);
    modulated.inputs[2] = payload({ 0.1f });
    modulated.inputs[3] = payload({ 0.9f });
    modulated.inputs[4] = payload({ 0.2f });
    modulated.outputPorts = base.outputPorts;
    modulatedProcessor->process(modulated);
    const auto firstSmoothedBlock = output(modulated).block.samples;

    REQUIRE(firstSmoothedBlock != output(base).block.samples);

    AudioProcessContext continued = modulated;
    continued.outputs.clear();
    modulatedProcessor->process(continued);
    REQUIRE(output(continued).block.samples != firstSmoothedBlock);

    AudioProcessContext clamped = modulated;
    clamped.outputs.clear();
    clamped.inputs[2] = payload({ -1.f });
    clamped.inputs[3] = payload({ 2.f });
    clamped.inputs[4] = payload({ 0.2f });
    modulatedProcessor->process(clamped);
    REQUIRE(output(clamped).block.samples != output(modulated).block.samples);
}

TEST_CASE("Mesh source processor defensively ignores unexpected signal inputs", "[cycle-v2][runtime]") {
    NodeAudioProcessorFactory factory;

    AudioProcessContext context;
    context.frameCount = 3;
    context.inputs = {
            payload({ 0.f, 0.f, 0.f }),
            payload({ 0.25f, 0.5f, 0.75f })
    };
    context.inputs[0].domain = PortDomain::DomainContext;
    context.inputs[0].channelLayout = ChannelLayout::Mono;
    context.outputPorts = {
            { "out", PortDomain::TimeSignal, ChannelLayout::LinkedStereo }
    };
    factory.create(AudioModuleRole::MeshSource)->process(context);

    REQUIRE(output(context).block.samples.size() == 3);
    REQUIRE(*std::min_element(output(context).block.samples.begin(), output(context).block.samples.end())
            < *std::max_element(output(context).block.samples.begin(), output(context).block.samples.end()));
}
