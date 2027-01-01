#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <Audio/CycleDsp/EffectParameterMapping.h>
#include <Audio/CycleDsp/OscillatorLaneCore.h>
#include <Audio/CycleDsp/SpectralStageCapture.h>
#include <Audio/CycleDsp/UnisonCore.h>
#include <Curve/Mesh/Mesh.h>

#include <algorithm>
#include <cmath>
#include <vector>

#include "AudioPresetFixture.h"
#include "App/StandaloneAudioEngine.h"
#include "TrimeshAuthoringTestSupport.h"
#include "Graph/GraphCompiler.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/NodeParameterMap.h"
#include "Graph/GraphSerializer.h"
#include "Graph/NodeGraph.h"
#include "Runtime/OfflineGraphAudioRenderer.h"
#include "Runtime/RealtimeGraphRenderer.h"
#include "UI/PerformanceKeyboard.h"
#include "Runtime/GraphPresentationModel.h"
#include "Graph/GraphDocument.h"
#include "Graph/GraphCommandDispatcher.h"
#include "Runtime/PreparedOscillatorRegion.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"

using namespace CycleV2;
using namespace juce;

namespace {

NodeGraph audibleDemoGraph() {
    NodeGraph graph = NodeGraph::createDemoGraph();
    const auto* source = graph.findNode("waveMesh");
    REQUIRE(source != nullptr);
    REQUIRE(source->model != nullptr);
    const auto revision = source->model->revision();
    REQUIRE(GraphNodeStateEditor().replaceNodeModel(
            graph, source->id, revision,
            TrimeshNodeModelState::takeOwnership(
                    TrimeshMeshFactory::createDefaultMesh("DemoWaveform"), revision + 1)).succeeded());
    return graph;
}

NodeGraph legatoGraph(bool volumeEnvelope = false) {
    NodeGraph graph = audibleDemoGraph();
    if (!volumeEnvelope) {
        graph.removeNode("env");
        graph.removeNode("multiply");
        graph.addEdge({ "ifft", "time", "voiceOutput", "time",
                PortDomain::TimeSignal, ConnectionKind::Signal });
    }
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "voice", "noteMode", "Note Mode", "legato").succeeded());
    return graph;
}

struct LegatoRender {
    std::unique_ptr<RealtimeGraphRenderer::PreparedGraph> prepared;
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    AudioBuffer<float> output { 2, 256 };
    static constexpr double sampleRate = 48000.;

    explicit LegatoRender(bool portamento = false, bool volumeEnvelope = false,
            bool fixedTime = false, bool polyphonic = false) {
        auto graph = polyphonic ? audibleDemoGraph() : legatoGraph(volumeEnvelope);
        REQUIRE(GraphNodeStateEditor().setNodeParameter(
                graph, "voice", "portamento", "Portamento", portamento ? "true" : "false").succeeded());
        REQUIRE(GraphNodeStateEditor().setNodeParameter(
                graph, "voice", "portamentoSeconds", "Glide", "0.001").succeeded());
        REQUIRE(GraphNodeStateEditor().setNodeParameter(
                graph, "voice", "pitchIndependentSpectralControl", "Spectral Clock",
                fixedTime ? "true" : "false").succeeded());
        const auto compiled = GraphCompiler().compile(graph);
        REQUIRE(compiled.succeeded());
        AudioExecutionSpec spec;
        spec.maximumFrameCount = 256;
        spec.sampleRate = sampleRate;
        prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
        renderer.setPreparedGraph(prepared.get());
        renderer.setRandomSeedForTesting(1729);
    }

    void send(const MidiMessage& message, int sample, MidiEventSource source = MidiEventSource::Hardware) {
        REQUIRE(queue.enqueue(message, source, 1. + sample / sampleRate));
    }

    void process(int start = 0) {
        float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
        renderer.process(queue, channels, 2, 256, sampleRate, 1. + start / sampleRate);
    }
};

const GainNodeConfiguration& gainConfiguration(const GraphExecutionPlan& plan) {
    const auto step = std::find_if(plan.steps.begin(), plan.steps.end(),
            [](const auto& candidate) { return candidate.nodeId == "out"; });
    REQUIRE(step != plan.steps.end());
    const auto* configuration = dynamic_cast<const GainNodeConfiguration*>(step->configuration.value.get());
    REQUIRE(configuration != nullptr);
    return *configuration;
}

std::vector<float> renderOutputGain(float gainUnitValue, float& compiledGain,
        bool explicitUnity = false) {
    NodeGraph graph = audibleDemoGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph,
            "out",
            "gain",
            "Gain",
            String(gainUnitValue)).succeeded());

    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    compiledGain = gainConfiguration(compiled.plan).gain;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    REQUIRE(spec.prewarmTraversalGrid);
    REQUIRE_FALSE(prepared->spec.prewarmTraversalGrid);
    RealtimeGraphRenderer renderer;
    if (explicitUnity) {
        renderer.setOutputGain(1.f);
    }
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));

    AudioBuffer<float> outputBuffer(2, 256);
    float* channels[] {
            outputBuffer.getWritePointer(0),
            outputBuffer.getWritePointer(1)
    };
    renderer.process(queue, channels, 2, 256, 44100.0, 1.0);
    return {
            outputBuffer.getReadPointer(0),
            outputBuffer.getReadPointer(0) + outputBuffer.getNumSamples()
    };
}

std::vector<float> renderAstralRealtimeNote(int midiNote) {
#if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(loadAudioPreset("astral"));
    REQUIRE(compiled.succeeded());

    constexpr int blockSize = 512;
    constexpr int sampleCount = 8192;
    constexpr double sampleRate = 44'100.0;
    constexpr double blockDuration = blockSize / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = blockSize;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, midiNote, (uint8) 102),
            MidiEventSource::PerformanceKeyboard,
            1.0));

    AudioBuffer<float> output(2, blockSize);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    std::vector<float> samples;
    samples.reserve(sampleCount);
    double callbackTime = 1.0;
    for (int start = 0; start < sampleCount; start += blockSize) {
        renderer.process(
                queue,
                channels,
                2,
                blockSize,
                sampleRate,
                callbackTime);
        samples.insert(
                samples.end(),
                output.getReadPointer(0),
                output.getReadPointer(0) + blockSize);
        callbackTime += blockDuration;
    }
    return samples;
#else
    ignoreUnused(midiNote);
    return {};
#endif
}

std::vector<float> renderAttachedVelocityMapping(
        const String& source,
        float constant,
        uint8 velocity) {
#if defined(CYCLE_V2_SOURCE_DIR)
    const File preset = audioPresetFile("bright-lead-3");
    GraphLoadResult loaded = GraphSerializer().loadJsonString(preset.loadFileAsString());
    REQUIRE(loaded.succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            loaded.graph,
            "morph",
            "blueSource",
            "Blue Source",
            source).succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            loaded.graph,
            "morph",
            "blueConstant",
            "Blue Constant",
            String(constant)).succeeded());
    const auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());

    constexpr int blockSize = 256;
    constexpr int sampleCount = 2048;
    constexpr double sampleRate = 44'100.0;
    constexpr double blockDuration = blockSize / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = blockSize;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    renderer.setRandomSeedForTesting(0x42564c55);
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, velocity),
            MidiEventSource::PerformanceKeyboard,
            1.0));

    AudioBuffer<float> output(2, blockSize);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    std::vector<float> samples;
    samples.reserve(sampleCount);
    double callbackTime = 1.0;
    for (int start = 0; start < sampleCount; start += blockSize) {
        renderer.process(
                queue,
                channels,
                2,
                blockSize,
                sampleRate,
                callbackTime);
        samples.insert(
                samples.end(),
                output.getReadPointer(0),
                output.getReadPointer(0) + blockSize);
        callbackTime += blockDuration;
    }
    return samples;
#else
    ignoreUnused(source, constant, velocity);
    return {};
#endif
}

double sinusoidMagnitude(
        const std::vector<float>& samples,
        double sampleRate,
        double frequency) {
    constexpr size_t start = 4096;
    constexpr size_t count = 4096;
    REQUIRE(samples.size() >= start + count);
    double real {};
    double imaginary {};
    for (size_t index = 0; index < count; ++index) {
        const double phase = MathConstants<double>::twoPi
                * frequency
                * (double) index
                / sampleRate;
        const double window = 0.5 - 0.5 * std::cos(
                MathConstants<double>::twoPi * (double) index / (double) (count - 1));
        const double sample = (double) samples[start + index] * window;
        real += sample * std::cos(phase);
        imaginary -= sample * std::sin(phase);
    }
    return std::sqrt(real * real + imaginary * imaginary);
}

double lagCorrelation(const std::vector<float>& samples, size_t lag) {
    constexpr size_t start = 2048;
    constexpr size_t count = 4096;
    REQUIRE(samples.size() >= start + count + lag);
    double product {};
    double firstEnergy {};
    double secondEnergy {};
    for (size_t index = 0; index < count; ++index) {
        const double first = samples[start + index];
        const double second = samples[start + index + lag];
        product += first * second;
        firstEnergy += first * first;
        secondEnergy += second * second;
    }
    return product / std::sqrt(firstEnergy * secondEnergy);
}

}

TEST_CASE("Realtime audio telemetry does not change rendered output",
        "[cycle-v2][audio-device][realtime][performance]") {
    const auto render = [](bool instrumented) {
        const auto compiled = GraphCompiler().compile(audibleDemoGraph());
        REQUIRE(compiled.succeeded());
        AudioExecutionSpec spec;
        spec.maximumFrameCount = 256;
        auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 23, spec);
        RealtimeGraphRenderer renderer;
        RealtimeMidiEventQueue queue;
        renderer.setPreparedGraph(prepared.get());
        renderer.setRandomSeedForTesting(0x41554449);
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 60, (uint8) 100),
                MidiEventSource::PerformanceKeyboard,
                1.0));
        AudioBuffer<float> output(2, 256);
        float* channels[] {
                output.getWritePointer(0),
                output.getWritePointer(1)
            };
        AudioPerformanceMetrics::RealtimeSample sample;
        renderer.process(
                queue,
                channels,
                2,
                256,
                44'100.0,
                1.0,
                instrumented ? &sample : nullptr);
        if (instrumented) {
            REQUIRE(sample.timeSources.waveform.waveformSegments > 0);
            REQUIRE(sample.timeSources.waveform.integralSegments == 0);
            REQUIRE(sample.graphRevision == 23);
            REQUIRE(sample.executionStepCount == compiled.plan.steps.size());
            REQUIRE(sample.activeVoiceCount == 1);
            REQUIRE(sample.oscillatorRegionRenderCount > 0);
            REQUIRE(sample.oscillatorRecipeRenderCount > 0);
            REQUIRE(sample.oscillatorMixedLaneCount > 0);
            REQUIRE(sample.oscillatorStageDurations[(size_t)
                    AudioPerformanceMetrics::OscillatorStage::RegionRendering] > 0);
            REQUIRE(sample.oscillatorRecipeStageOperationCounts[(size_t)
                    OscillatorRecipeStage::TimeSourceRendering] > 0);
            for (const auto stage : {
                    CycleDsp::SourceRenderStage::MorphResolution,
                    CycleDsp::SourceRenderStage::Rasterization,
                    CycleDsp::SourceRenderStage::Sampling,
                    CycleDsp::SourceRenderStage::StereoCopy }) {
                REQUIRE(sample.timeSources.operations[(size_t) stage] > 0);
            }
        }
        return std::vector<float>(
                output.getReadPointer(0),
                output.getReadPointer(0) + output.getNumSamples());
    };

    const auto plain = render(false);
    const auto instrumented = render(true);
    REQUIRE(Buffer<float>(
            const_cast<float*>(plain.data()),
            (int) plain.size()).normDiffL2({
                const_cast<float*>(instrumented.data()),
                (int) instrumented.size()
            }) == 0.f);
}

TEST_CASE("Realtime graph renderer applies the Gain node without hidden attenuation",
        "[cycle-v2][audio-device][realtime][output][gain]") {
    float quietGain {};
    float unityGain {};
    const auto quiet = renderOutputGain(0.4f, quietGain);
    const auto unity = renderOutputGain(0.5f, unityGain);

    REQUIRE(quietGain == Catch::Approx(CycleDsp::outputGain(0.4f)));
    REQUIRE(unityGain == Catch::Approx(1.f));
    float explicitGain {};
    const auto explicitUnity = renderOutputGain(0.5f, explicitGain, true);
    REQUIRE(unity == explicitUnity);
    REQUIRE(*std::max_element(unity.begin(), unity.end()) > 0.01f);
    float maximumResidual = 0.f;
    for (size_t index = 0; index < quiet.size(); ++index) {
        maximumResidual = std::max(
                maximumResidual,
                std::abs(quiet[index] - unity[index] * quietGain));
    }
    REQUIRE(maximumResidual < 1e-6f);
}

TEST_CASE("Realtime keyboard velocity follows the attached Mod Triple mapping",
        "[cycle-v2][audio-device][realtime][modulation][velocity]") {
    constexpr uint8 velocity = 32;
    const auto mappedVelocity = renderAttachedVelocityMapping("velocity", 0.f, velocity);
    const auto inverseVelocity = renderAttachedVelocityMapping("inverseVelocity", 0.f, velocity);
    const auto constant = renderAttachedVelocityMapping("constant", 0.f, velocity);

    REQUIRE(Buffer<float>(
            const_cast<float*>(mappedVelocity.data()),
            (int) mappedVelocity.size()).normDiffL2({
                const_cast<float*>(inverseVelocity.data()),
                (int) inverseVelocity.size()
            }) > 0.01f);
    REQUIRE(Buffer<float>(
            const_cast<float*>(mappedVelocity.data()),
            (int) mappedVelocity.size()).normDiffL2({
                const_cast<float*>(constant.data()),
                (int) constant.size()
            }) > 0.01f);
}

TEST_CASE("Realtime Output gain changes do not replace the graph or active voice",
        "[cycle-v2][audio-device][realtime][output][gain][gesture]") {
    GraphDocument document(legatoGraph());
    GraphCommandDispatcher commands(document);
    GraphPresentationModel presentation;
    REQUIRE(presentation.refresh(document.graph(), document.revision()));
    const auto compiled = presentation.compileResult();
    REQUIRE(compiled.succeeded());
    constexpr int frameCount = 256;
    constexpr double sampleRate = 44'100.0;
    constexpr double blockDuration = frameCount / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 41, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    renderer.setVoiceDurationSeconds(2.f);
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));
    AudioBuffer<float> output(2, frameCount);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, frameCount, sampleRate, 1.0);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);

    REQUIRE(renderer.diagnostics(queue).peak > 0.02f);
    REQUIRE(commands.setNodeParameter("out", "gain", "Gain", "0.25").succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    REQUIRE(commands.setNodeParameter("out", "gain", "Gain", "0").succeeded());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    double callbackTime = 1.0 + blockDuration;
    for (int block = 0; block < 8; ++block) {
        renderer.process(
                queue,
                channels,
                2,
                frameCount,
                sampleRate,
                callbackTime);
        callbackTime += blockDuration;
    }

    const auto quiet = renderer.diagnostics(queue);
    REQUIRE(quiet.graphRevision == 41);
    REQUIRE(quiet.activeVoiceCount == 1);
    REQUIRE(quiet.peak > 0.f);
    REQUIRE(quiet.peak < 0.02f);
    REQUIRE(document.undo());
    REQUIRE(presentation.refresh(document.graph(), document.revision(), document.lastChange()));
    for (int block = 0; block < 8; ++block) {
        renderer.process(queue, channels, 2, frameCount, sampleRate, callbackTime);
        callbackTime += blockDuration;
    }
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);
    REQUIRE(renderer.diagnostics(queue).graphRevision == 41);
    REQUIRE(renderer.diagnostics(queue).peak > quiet.peak * 5.f);

}

TEST_CASE("Realtime graph renderer turns MIDI note gestures into graph audio",
        "[cycle-v2][audio-device][realtime][midi]") {
    const auto compiled = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compiled.succeeded());

    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 17, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    renderer.setVoiceDurationSeconds(1.f);

    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));
    AudioBuffer<float> output(2, 256);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 256, 44100.0, 1.0);

    const auto started = renderer.diagnostics(queue);
    REQUIRE(started.graphRevision == 17);
    REQUIRE(started.activeVoiceCount == 1);
    REQUIRE(started.peak > 0.f);
    REQUIRE(started.rms > 0.f);
    REQUIRE(started.leftPeak > 0.f);
    REQUIRE(started.rightPeak > 0.f);
    REQUIRE(started.peak == juce::jmax(started.leftPeak, started.rightPeak));

    REQUIRE(queue.enqueue(
            MidiMessage::noteOff(1, 60),
            MidiEventSource::PerformanceKeyboard,
            1.1));
    renderer.process(queue, channels, 2, 256, 44100.0, 1.1);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);

    double callbackTime = 1.1 + 256.0 / 44100.0;
    for (int block = 0;
            block < 64 && renderer.diagnostics(queue).activeVoiceCount > 0;
            ++block) {
        renderer.process(queue, channels, 2, 256, 44100.0, callbackTime);
        callbackTime += 256.0 / 44100.0;
    }
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 0);
}

TEST_CASE("Astral realtime pitch follows MIDI rather than the audio callback period",
        "[cycle-v2][audio-device][realtime][midi][astral][parity]") {
#if defined(CYCLE_V2_SOURCE_DIR)
    constexpr double sampleRate = 44'100.0;
    constexpr double callbackFrequency = sampleRate / 512.0;
    const std::vector<float> midi60 = renderAstralRealtimeNote(60);
    const std::vector<float> midi72 = renderAstralRealtimeNote(72);
    const double midi60Fundamental = sinusoidMagnitude(midi60, sampleRate, 261.625565);
    const double midi72Fundamental = sinusoidMagnitude(midi72, sampleRate, 523.251131);
    const double midi60CallbackTone = sinusoidMagnitude(
            midi60,
            sampleRate,
            callbackFrequency);
    const double midi72CallbackTone = sinusoidMagnitude(
            midi72,
            sampleRate,
            callbackFrequency);

    REQUIRE(midi60Fundamental > midi60CallbackTone * 100.0);
    REQUIRE(midi72Fundamental > midi72CallbackTone * 100.0);
    REQUIRE(lagCorrelation(midi60, 169) > lagCorrelation(midi60, 512));
    REQUIRE(lagCorrelation(midi72, 84) > lagCorrelation(midi72, 512));
#else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
#endif
}

TEST_CASE("Realtime renderer supplies the mixed voice terminal through Global Input",
        "[cycle-v2][audio-device][realtime][audio-scope]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(TestSupport::populatedTrimesh("voiceTerminal"));
    graph.addNode(factory.createNode(NodeKind::VoiceOutput, "voiceOut", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalInput, "boundary", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({
            "boundary", "time", "out", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({ "voiceTerminal", "out", "voiceOut", "time", PortDomain::TimeSignal, ConnectionKind::Signal });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 71, spec);
    REQUIRE(prepared != nullptr);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    renderer.setVoiceDurationSeconds(1.f);
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));

    AudioBuffer<float> output(2, 256);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 256, 44'100.0, 1.0);

    const auto diagnostics = renderer.diagnostics(queue);
    REQUIRE(diagnostics.peak > 0.f);
    REQUIRE(diagnostics.leftPeak > 0.f);
    REQUIRE(diagnostics.rightPeak > 0.f);
}

TEST_CASE("Realtime graph renderer supplies the legacy volume-envelope clock",
        "[cycle-v2][audio-device][realtime][envelope][internal-rate][parity]") {
    const auto render = [](double volumeEnvelopeSampleRate) {
        const auto compiled = GraphCompiler().compile(audibleDemoGraph());
        REQUIRE(compiled.succeeded());

        AudioExecutionSpec spec;
        spec.maximumFrameCount = 256;
        spec.sampleRate = 44'100.;
        auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 19, spec);
        RealtimeGraphRenderer renderer;
        RealtimeMidiEventQueue queue;
        renderer.setPreparedGraph(prepared.get());
        renderer.setVoiceDurationSeconds(0.02f);
        renderer.setVolumeEnvelopeClockSampleRate(volumeEnvelopeSampleRate);
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 60, (uint8) 100),
                MidiEventSource::PerformanceKeyboard,
                1.0));

        AudioBuffer<float> output(2, 256);
        float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
        renderer.process(queue, channels, 2, 256, 44'100., 1.0);
        return std::vector<float>(
                output.getReadPointer(0),
                output.getReadPointer(0) + output.getNumSamples());
    };

    const auto internalClock = render(44'100.);
    const auto outputClock = render(48'000.);
    REQUIRE(Buffer<float>(
            const_cast<float*>(internalClock.data()),
            (int) internalClock.size()).normDiffL2({
                const_cast<float*>(outputClock.data()),
                (int) outputClock.size()
            }) > 0.001f);
}

TEST_CASE("Realtime voice length updates the active voice-time clock",
        "[cycle-v2][audio-device][realtime][voice-length]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationSource, "time", {}));
    graph.replaceNodeParameters("time", {
            { "source", "Source", "voiceTime" },
            { "controller", "Controller", "1" },
            { "constant", "Constant", "0.5" }
    });
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({
            "time", "value", "out", "time",
            PortDomain::ControlSignal, ConnectionKind::Signal
    });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    constexpr int frameCount = 10;
    constexpr double sampleRate = 1'000.0;
    constexpr double blockDuration = frameCount / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 31, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    renderer.setVoiceDurationSeconds(1.f);

    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));
    AudioBuffer<float> output(2, frameCount);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, frameCount, sampleRate, 1.0);
    const float slowDelta = output.getSample(0, frameCount - 1)
            - output.getSample(0, 0);

    renderer.setVoiceDurationSeconds(0.1f);
    renderer.process(
            queue,
            channels,
            2,
            frameCount,
            sampleRate,
            1.0 + blockDuration);
    const float fastDelta = output.getSample(0, frameCount - 1)
            - output.getSample(0, 0);

    REQUIRE(slowDelta > 0.f);
    REQUIRE(fastDelta == Catch::Approx(10.f * slowDelta).margin(1.0e-6f));
}

TEST_CASE("Realtime graph replacement preserves channel controllers for the next note",
        "[cycle-v2][audio-device][realtime][modulation][graph-adoption]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationSource, "mod", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({
            "mod", "value", "out", "time",
            PortDomain::ControlSignal, ConnectionKind::Signal
    });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    const auto renderAfterReplacement = [&](int controllerValue) {
        constexpr int frameCount = 64;
        constexpr double sampleRate = 44'100.0;
        constexpr double blockDuration = frameCount / sampleRate;
        AudioExecutionSpec spec;
        spec.maximumFrameCount = frameCount;
        spec.sampleRate = sampleRate;
        auto initial = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
        auto replacement = RealtimeGraphRenderer::prepareGraph(compiled.plan, 2, spec);
        RealtimeGraphRenderer renderer;
        RealtimeMidiEventQueue queue;
        renderer.setPreparedGraph(initial.get());
        REQUIRE(queue.enqueue(
                MidiMessage::controllerEvent(1, 1, controllerValue),
                MidiEventSource::PerformanceKeyboard,
                1.0));

        AudioBuffer<float> output(2, frameCount);
        float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
        renderer.process(queue, channels, 2, frameCount, sampleRate, 1.0);
        renderer.setPreparedGraph(replacement.get());
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 60, (uint8) 100),
                MidiEventSource::PerformanceKeyboard,
                1.0 + blockDuration));
        renderer.process(
                queue,
                channels,
                2,
                frameCount,
                sampleRate,
                1.0 + blockDuration);
        REQUIRE(renderer.diagnostics(queue).graphRevision == 2);
        return output.getSample(0, frameCount - 1);
    };

    REQUIRE(renderAfterReplacement(127) > renderAfterReplacement(0) + 0.1f);
}

TEST_CASE("Realtime voice-time clock uses the compiled Voice Context length",
        "[cycle-v2][audio-device][realtime][voice-context][voice-length]") {
    const auto renderDelta = [](float voiceLength) {
        GraphNodeFactory factory;
        GraphEditor editor;
        NodeGraph graph;
        graph.addNode(factory.createNode(NodeKind::VoiceContext, "voice", {}));
        graph.addNode(factory.createNode(NodeKind::TrilinearMesh, "mesh", {}));
        graph.addNode(factory.createNode(NodeKind::ModulationSource, "time", {}));
        graph.replaceNodeParameters("time", {
                { "source", "Source", "voiceTime" },
                { "controller", "Controller", "1" },
                { "constant", "Constant", "0.5" }
        });
        graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
        REQUIRE(GraphNodeStateEditor().setNodeParameter(
                graph,
                "voice",
                "voiceLength",
                "Voice Length",
                String(voiceLength)).succeeded());
        REQUIRE(editor.connect(
                graph,
                { "voice", "context", false },
                { "mesh", "context", true }).succeeded());
        REQUIRE(editor.connect(
                graph,
                { "time", "value", false },
                { "out", "time", true }).succeeded());
        const auto compiled = GraphCompiler().compile(graph);
        REQUIRE(compiled.succeeded());
        REQUIRE(compiled.plan.voiceContexts.front().voiceDurationSeconds
                == Catch::Approx(CycleDsp::voiceLengthSeconds(voiceLength)));

        constexpr int frameCount = 10;
        constexpr double sampleRate = 1'000.0;
        AudioExecutionSpec spec;
        spec.maximumFrameCount = frameCount;
        spec.sampleRate = sampleRate;
        auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 31, spec);
        RealtimeGraphRenderer renderer;
        RealtimeMidiEventQueue queue;
        renderer.setPreparedGraph(prepared.get());
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 60, (uint8) 100),
                MidiEventSource::PerformanceKeyboard,
                1.0));
        AudioBuffer<float> output(2, frameCount);
        float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
        renderer.process(queue, channels, 2, frameCount, sampleRate, 1.0);
        return output.getSample(0, frameCount - 1) - output.getSample(0, 0);
    };

    const float oneSecond = renderDelta(CycleDsp::voiceLengthUnitValue(1.0));
    const float oneTenthSecond = renderDelta(CycleDsp::voiceLengthUnitValue(0.1));
    REQUIRE(oneSecond > 0.f);
    REQUIRE(oneTenthSecond == Catch::Approx(10.f * oneSecond).margin(1.0e-6f));
}

TEST_CASE("Realtime graph renderer stops immediately without a volume envelope",
        "[cycle-v2][audio-device][realtime][midi][release]") {
    NodeGraph graph = NodeGraph::createDemoGraph();
    graph.removeNode("env");
    graph.removeNode("multiply");
    graph.addEdge({
            "ifft", "time", "voiceOutput", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 18, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());

    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));
    AudioBuffer<float> output(2, 256);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 256, 44100.0, 1.0);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);

    REQUIRE(queue.enqueue(
            MidiMessage::noteOff(1, 60),
            MidiEventSource::PerformanceKeyboard,
            1.1));
    renderer.process(queue, channels, 2, 256, 44100.0, 1.1);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 0);
}

namespace {

GraphExecutionPlan delayPlan(const String& time) {
    NodeGraph graph = legatoGraph();
    GraphNodeFactory factory;
    graph.addNode(factory.createNode(NodeKind::Delay, "delay", {}));
    graph.replaceNodeParameters("delay", {
            { "enabled", "Enabled", "1" },
            { "time", "Time", time },
            { "feedback", "Feedback", "0.5" },
            { "wet", "Wet", "1" },
            { "spin", "Pan Amount", "0" },
            { "spinIters", "Pan Cycle", "0" }
    });
    const auto globalOutputEdge = std::find_if(
            graph.getEdges().begin(),
            graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.sourceNodeId == "out"
                        && edge.destNodeId == "globalOutput";
            });
    REQUIRE(globalOutputEdge != graph.getEdges().end());
    graph.removeEdgeAt((size_t) std::distance(
            graph.getEdges().begin(),
            globalOutputEdge));
    graph.addEdge({
            "out", "time", "delay", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "delay", "time", "globalOutput", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    return compiled.plan;
}

void checkFirstEcho(const std::vector<float>& samples, int delay) {
    constexpr int frames = 256;
    const auto peak = [&](int start, int end) {
        float result = 0.f;
        for (int i = start; i < end; ++i) {
            result = std::max(result, std::abs(samples[(size_t) i]));
        }
        return result;
    };
    REQUIRE(peak(0, frames) > 0.0001f);
    REQUIRE(peak(frames, delay) < 0.00001f);
    float error = 0.f;
    for (int i = 0; i < frames; ++i) {
        error = std::max(error, std::abs(samples[(size_t) (delay + i)] - samples[(size_t) i]));
    }
    REQUIRE(error < 0.00001f);
}

}

TEST_CASE("Offline delay follows the requested beat across block boundaries",
        "[cycle-v2][offline][delay][tempo]") {
    OfflineGraphAudioRequest request;
    request.sampleRate = 48000;
    request.blockSize = 256;
    request.sampleCount = 25000;
    request.events = {
            { 0, MidiMessage::noteOn(1, 60, (uint8) 100) },
            { 256, MidiMessage::noteOff(1, 60) }
    };
    const auto plan = delayPlan("0.5");
    const auto legacy = OfflineGraphAudioRenderer::render(plan, 1, request);
    REQUIRE(legacy.succeeded);
    checkFirstEcho(legacy.channels[0], 24000);

    request.tempoBpm = 140;
    const auto faster = OfflineGraphAudioRenderer::render(plan, 1, request);
    REQUIRE(faster.succeeded);
    checkFirstEcho(faster.channels[0], 20571);

    request.tempoBpm = 0;
    REQUIRE_FALSE(OfflineGraphAudioRenderer::render(plan, 1, request).succeeded);
}

TEST_CASE("Pattern tempo reaches the live delay without republishing or clearing held voices",
        "[cycle-v2][audio-engine][delay][tempo]") {
    ScopedJuceInitialiser_GUI gui;
    StandaloneAudioEngine engine;
    MidiKeyboardState keyboard;
    PerformanceKeyboardPanel panel(keyboard, engine);
    PresetMidiSequence phrase;
    phrase.tempoBpm = 140;
    panel.setSequence(phrase);
    REQUIRE(engine.publishGraph(delayPlan("0.5"), 1));

    constexpr int frames = 256;
    AudioBuffer<float> output(2, frames);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    const auto process = [&] {
        engine.audioDeviceIOCallbackWithContext(nullptr, 0, channels, 2, frames, {});
    };
    const auto play = [&] {
        REQUIRE(engine.enqueueMidiMessage(
                MidiMessage::noteOn(1, 60, (uint8) 100), MidiEventSource::Hardware));
        process();
        REQUIRE(engine.status().renderer.activeVoiceCount == 1);
    };
    const auto capture = [&](int delay, bool reselect = false) {
        play();
        std::vector<float> samples(channels[0], channels[0] + frames);
        if (reselect) {
            panel.setSequence(phrase);
        }
        REQUIRE(engine.enqueueMidiMessage(
                MidiMessage::noteOff(1, 60), MidiEventSource::Hardware));
        while ((int) samples.size() < delay + frames) {
            process();
            samples.insert(samples.end(), channels[0], channels[0] + frames);
        }
        checkFirstEcho(samples, delay);
    };
    SECTION("Selecting the same tempo preserves the pending repeat") {
        capture(18900, true);
    }
    SECTION("Only the latest change before the next block is audible") {
        capture(18900);
        phrase.tempoBpm = 80;
        panel.setSequence(phrase);
        phrase.tempoBpm = 150;
        panel.setSequence(phrase);
        capture(17640);
        phrase.tempoBpm = 140;
        panel.setSequence(phrase);
        capture(18900);
    }
    SECTION("Clearing a pattern restores the default") {
        panel.setSequence(std::nullopt);
        capture(22050);
    }
    SECTION("An active hardware note survives a change") {
        play();
        phrase.tempoBpm = 160;
        panel.setSequence(phrase);
        process();
        REQUIRE(engine.status().renderer.activeVoiceCount == 1);
    }
}

TEST_CASE("Global delay continues after its source voice retires",
        "[cycle-v2][audio-device][realtime][delay][audio-scope]") {
    const auto plan = delayPlan("0");
    constexpr int frameCount = 256;
    constexpr double sampleRate = 44'100.0;
    constexpr double blockDuration = frameCount / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(plan, 29, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());

    double callbackTime = 1.0;
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            callbackTime));
    AudioBuffer<float> output(2, frameCount);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(
            queue,
            channels,
            2,
            frameCount,
            sampleRate,
            callbackTime);

    callbackTime += blockDuration;
    REQUIRE(queue.enqueue(
            MidiMessage::noteOff(1, 60),
            MidiEventSource::PerformanceKeyboard,
            callbackTime));

    float releasedPeak = 0.f;
    for (int block = 0; block < 12; ++block) {
        renderer.process(
                queue,
                channels,
                2,
                frameCount,
                sampleRate,
                callbackTime);
        REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 0);
        REQUIRE(renderer.diagnostics(queue).monitorLeftPeak == 0.f);
        REQUIRE(renderer.diagnostics(queue).monitorRightPeak == 0.f);
        releasedPeak = jmax(releasedPeak, renderer.diagnostics(queue).peak);
        callbackTime += blockDuration;
    }

    REQUIRE(releasedPeak > 1.0e-4f);
}

TEST_CASE("Compiled linked-stereo graph preserves distinct channels through Delay",
        "[cycle-v2][audio-device][realtime][delay][stereo]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    NodeGraph graph = loadAudioPreset("icycle");
    const auto delayInput = std::find_if(
            graph.getEdges().begin(),
            graph.getEdges().end(),
            [](const Edge& edge) {
                return edge.destNodeId == "delay" && edge.destPortId == "time";
            });
    REQUIRE(delayInput != graph.getEdges().end());
    const auto upstream = *delayInput;
    REQUIRE(GraphEditor().removeEdgeAt(
            graph,
            (size_t) std::distance(graph.getEdges().begin(), delayInput)).succeeded());

    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::StereoSplit,
            "delayStereoSplit",
            {}));
    graph.addNode(GraphNodeFactory().createNode(
            NodeKind::StereoJoin,
            "delayStereoJoin",
            {}));
    graph.addEdge({
            upstream.sourceNodeId, upstream.sourcePortId, "delayStereoSplit", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "delayStereoSplit", "left", "delayStereoJoin", "left",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "delayStereoSplit", "right", "delayStereoJoin", "right",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    graph.addEdge({
            "delayStereoJoin", "time", "delay", "time",
            PortDomain::TimeSignal, ConnectionKind::Signal
    });
    REQUIRE(GraphValidator().isValid(graph));

    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    constexpr int frameCount = 256;
    constexpr double sampleRate = 44'100.0;
    constexpr double blockDuration = frameCount / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 53, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 48, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            1.0));

    AudioBuffer<float> output(2, frameCount);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    float stereoDifference = 0.f;
    double callbackTime = 1.0;
    for (int block = 0; block < 8; ++block) {
        renderer.process(
                queue,
                channels,
                2,
                frameCount,
                sampleRate,
                callbackTime);
        for (int sample = 0; sample < frameCount; ++sample) {
            stereoDifference = jmax(
                    stereoDifference,
                    std::abs(output.getSample(0, sample) - output.getSample(1, sample)));
        }
        callbackTime += blockDuration;
    }

    REQUIRE(renderer.diagnostics(queue).leftPeak > 0.f);
    REQUIRE(renderer.diagnostics(queue).rightPeak > 0.f);
    REQUIRE(stereoDifference > 1.0e-4f);
  #endif
}

TEST_CASE("Realtime graph renderer isolates voices and steals the oldest voice",
        "[cycle-v2][audio-device][realtime][midi]") {
    const auto compiled = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compiled.succeeded());

    AudioExecutionSpec spec;
    spec.maximumFrameCount = 64;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());

    for (size_t note = 0; note < RealtimeGraphRenderer::voiceCount + 1; ++note) {
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 48 + (int) note, (uint8) 100),
                MidiEventSource::Hardware,
                2.0));
    }

    AudioBuffer<float> output(2, 64);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 64, 44100.0, 2.0);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == RealtimeGraphRenderer::voiceCount);
}

TEST_CASE("Realtime graph renderer defers events beyond the current callback",
        "[cycle-v2][audio-device][realtime][midi]") {
    const auto compiled = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compiled.succeeded());

    AudioExecutionSpec spec;
    spec.maximumFrameCount = 64;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(
            MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PerformanceKeyboard,
            2.0));

    AudioBuffer<float> output(2, 64);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    AudioPerformanceMetrics::RealtimeSample firstPerformance;
    renderer.process(
            queue,
            channels,
            2,
            64,
            44100.0,
            1.0,
            &firstPerformance);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 0);
    REQUIRE(firstPerformance.dequeuedMidiEventCount == 1);
    REQUIRE(firstPerformance.sortedMidiItemCount == 1);

    AudioPerformanceMetrics::RealtimeSample secondPerformance;
    renderer.process(
            queue,
            channels,
            2,
            64,
            44100.0,
            2.0,
            &secondPerformance);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);
    REQUIRE(renderer.diagnostics(queue).peak > 0.f);
    REQUIRE(secondPerformance.dequeuedMidiEventCount == 0);
    REQUIRE(secondPerformance.sortedMidiItemCount == 0);
}

TEST_CASE("Pattern timestamps reach sample offsets and canceled notes leave manual voices playing",
        "[cycle-v2][audio-device][realtime][midi][sequence]") {
    const auto compiled = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compiled.succeeded());

    constexpr int frameCount = 256;
    constexpr double sampleRate = 44100.0;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PatternPlayback, 1.0 + 137.0 / sampleRate));

    AudioBuffer<float> output(2, frameCount);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, frameCount, sampleRate, 1.0);
    for (int sample = 0; sample < 137; ++sample) {
        REQUIRE(output.getSample(0, sample) == 0.f);
    }
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);

    queue.cancelSource(MidiEventSource::PatternPlayback);
    REQUIRE(queue.enqueue(MidiMessage::allNotesOff(1),
            MidiEventSource::PatternPlayback, 1.01));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 64, (uint8) 100),
            MidiEventSource::PerformanceKeyboard, 1.01));
    renderer.process(queue, channels, 2, frameCount, sampleRate, 1.01);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount >= 1);
    const auto voicesAfterRelease = renderer.diagnostics(queue).activeVoiceCount;
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 67, (uint8) 100),
            MidiEventSource::PatternPlayback, 2.0));
    queue.cancelSource(MidiEventSource::PatternPlayback);
    AudioPerformanceMetrics::RealtimeSample performance;
    renderer.process(queue, channels, 2, frameCount, sampleRate, 2.0,
            &performance);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == voicesAfterRelease);
    REQUIRE(performance.scheduledMidiEventCount == 0);
}

TEST_CASE("Stopping a pattern resets its sounding voice without releasing the manual keyboard",
        "[cycle-v2][audio-device][realtime][midi][sequence][stop]") {
    const auto compiled = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compiled.succeeded());
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::PatternPlayback, 1.0));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 64, (uint8) 100),
            MidiEventSource::PerformanceKeyboard, 1.0));

    AudioBuffer<float> output(2, 256);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 256, 44100.0, 1.0);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 2);

    queue.cancelSource(MidiEventSource::PatternPlayback);
    REQUIRE(queue.enqueue(MidiMessage::allSoundOff(1),
            MidiEventSource::PatternPlayback, 1.01));
    renderer.process(queue, channels, 2, 256, 44100.0, 1.01);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);
    REQUIRE(renderer.diagnostics(queue).peak > 0.f);
}

TEST_CASE("Editor audition hard reset preserves manual and hardware voices",
        "[cycle-v2][audio-device][realtime][midi][sequence][editor-audition]") {
    const auto compiled = GraphCompiler().compile(NodeGraph::createDemoGraph());
    REQUIRE(compiled.succeeded());
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 100),
            MidiEventSource::EditorAudition, 1.0));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 64, (uint8) 100),
            MidiEventSource::PerformanceKeyboard, 1.0));

    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 67, (uint8) 100),
            MidiEventSource::Hardware, 1.0));

    AudioBuffer<float> output(2, 256);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 256, 44100.0, 1.0);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 3);

    REQUIRE(queue.enqueue(MidiMessage::allSoundOff(1),
            MidiEventSource::EditorAudition, 1.01));
    renderer.process(queue, channels, 2, 256, 44100.0, 1.01);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 2);
    REQUIRE(renderer.diagnostics(queue).peak > 0.f);
}

TEST_CASE("Fully released spectral notes repeat on the same voice instance",
        "[cycle-v2][audio-device][realtime][midi][spectral-frame][repeat-note]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const auto compiled = GraphCompiler().compile(loadAudioPreset("filter-saw"));
    REQUIRE(compiled.succeeded());

    constexpr int frameCount = 256;
    constexpr double sampleRate = 48000.0;
    constexpr double blockDuration = frameCount / sampleRate;
    AudioExecutionSpec spec;
    spec.maximumFrameCount = frameCount;
    spec.sampleRate = sampleRate;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 23, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    renderer.setVoiceDurationSeconds(1.f);
    AudioBuffer<float> output(2, frameCount);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    double callbackTime = 1.0;

    const auto renderNote = [&] {
        REQUIRE(queue.enqueue(
                MidiMessage::noteOn(1, 72, (uint8) 100),
                MidiEventSource::PerformanceKeyboard,
                callbackTime));
        std::vector<float> samples;
        samples.reserve(8 * frameCount);
        for (int block = 0; block < 8; ++block) {
            renderer.process(
                    queue,
                    channels,
                    2,
                    frameCount,
                    sampleRate,
                    callbackTime);
            samples.insert(
                    samples.end(),
                    output.getReadPointer(0),
                    output.getReadPointer(0) + frameCount);
            callbackTime += blockDuration;
        }
        return samples;
    };

    const std::vector<float> first = renderNote();
    REQUIRE(queue.enqueue(
            MidiMessage::noteOff(1, 72),
            MidiEventSource::PerformanceKeyboard,
            callbackTime));
    for (int block = 0;
            block < 256 && renderer.diagnostics(queue).activeVoiceCount > 0;
            ++block) {
        renderer.process(
                queue,
                channels,
                2,
                frameCount,
                sampleRate,
                callbackTime);
        callbackTime += blockDuration;
    }
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 0);

    const std::vector<float> second = renderNote();
    REQUIRE(second == first);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Legato note priority retains duplicate presses and returns to held predecessors",
        "[cycle-v2][legato]") {
    VoiceNoteState notes;
    notes.start(60);
    notes.press(64, 0);
    notes.press(60, 0);
    REQUIRE(notes.currentNote() == 60);
    REQUIRE(notes.release(60, 0));
    REQUIRE(notes.currentNote() == 60);
    REQUIRE(notes.release(60, 0));
    REQUIRE(notes.currentNote() == 64);
    REQUIRE_FALSE(notes.release(67, 0));
    REQUIRE(notes.release(64, 0));
    REQUIRE(notes.currentNote() == -1);
}

TEST_CASE("Legato glide retains fractional semitones across partitions and retargets continuously",
        "[cycle-v2][legato]") {
    VoiceNoteState notes;
    notes.start(60);
    notes.press(72, 48);
    std::vector<float> first(24), second(24), returned(49);
    notes.renderPitch({ first.data(), (int) first.size() });
    notes.renderPitch({ second.data(), (int) second.size() });
    REQUIRE(first.front() == 60.f);
    REQUIRE(first.back() == Catch::Approx(65.75f));
    REQUIRE(second.front() == 66.f);
    REQUIRE(second.back() == Catch::Approx(71.75f));
    notes.release(72, 48);
    notes.renderPitch({ returned.data(), (int) returned.size() });
    REQUIRE(returned.front() == 72.f);
    REQUIRE(returned[24] == 66.f);
    REQUIRE(returned.back() == 60.f);
}

TEST_CASE("Legato oscillator pitch lookup preserves octave offsets and fractional pitch",
        "[cycle-v2][legato]") {
    std::vector<float> offsets { 0.f, 0.5f, 1.f };
    AudioVoiceContext voice;
    voice.oscillatorPitchOffsets = { offsets.data(), (int) offsets.size() };
    PreparedOscillatorProcessContext context;
    context.voice = &voice;
    context.midiNote = 72;
    REQUIRE(context.midiPitchAt(0) == 72.);
    REQUIRE(context.midiPitchAt(1) == 72.5);
    REQUIRE(context.midiPitchAt(12) == 73.);
    REQUIRE(CycleDsp::OscillatorLaneCore::angleDeltaForPitchUnit(72.5, 0.f, .5f, 48000.)
            == Catch::Approx(CycleDsp::UnisonCore::frequencyForMidiPitch(72.5) / 48000.));
}

TEST_CASE("Pitch wheel follows its channel and adds to glide at the event sample",
        "[cycle-v2][realtime][expression]") {
    const bool polyphonic = GENERATE(false, true);
    LegatoRender render(true, false, false, polyphonic);
    render.send(MidiMessage::noteOn(2, 56, (uint8) 101), 0);
    render.send(MidiMessage::pitchWheel(1, 16383), 0);
    render.send(MidiMessage::noteOn(1, 39, (uint8) 83), 0);
    render.send(MidiMessage::pitchWheel(2, 0), 71);
    if (!polyphonic) {
        render.send(MidiMessage::noteOn(2, 68, (uint8) 101), 100);
    }
    render.send(MidiMessage::pitchWheel(2, 8192), 211);
    render.process();
    const auto offsets = render.prepared->pitchRamps.withSize(512);
    REQUIRE(offsets[70] == 0.f);
    REQUIRE(offsets[71] == -2.f);
    REQUIRE(offsets[124] == (polyphonic ? -2.f : 4.f));
    REQUIRE(offsets[210] == (polyphonic ? -2.f : 10.f));
    REQUIRE(offsets[211] == (polyphonic ? 0.f : 12.f));
    REQUIRE(offsets[256 + 124] == 2.f);
    render.send(MidiMessage::pitchWheel(1, 8192), 300);
    render.process(256);
    REQUIRE(offsets[256 + 43] == 2.f);
    REQUIRE(offsets[256 + 44] == 0.f);
}

TEST_CASE("Legato retargets and held-note return begin at their scheduled samples",
        "[cycle-v2][realtime][legato]") {
    for (const bool glide : { false, true }) {
        LegatoRender render(glide);
        render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
        render.send(MidiMessage::noteOn(1, 72, (uint8) 20), 113);
        render.send(MidiMessage::noteOff(1, 72), 191);
        render.process();
        REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 1);
        const auto pitches = render.prepared->pitchRamps.withSize(256);
        REQUIRE(pitches[112] == 0.f);
        REQUIRE(pitches[113] == (glide ? 0.f : 12.f));
        REQUIRE(pitches[137] == (glide ? 6.f : 12.f));
        REQUIRE(pitches[190] == 12.f);
        REQUIRE(pitches[191] == (glide ? 12.f : 0.f));
        REQUIRE(pitches[215] == (glide ? 6.f : 0.f));
        REQUIRE(pitches[240] == 0.f);
        render.send(MidiMessage::noteOff(1, 60), 270);
        render.process(256);
        REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 0);
    }
}

TEST_CASE("Legato retargeting leaves the preceding audio prefix unchanged",
        "[cycle-v2][realtime][legato]") {
    LegatoRender reference;
    LegatoRender changed;
    for (auto* render : { &reference, &changed }) {
        render->send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
    }
    changed.send(MidiMessage::noteOn(1, 72, (uint8) 20), 113);
    double difference {};
    for (int start = 0; start < 1024; start += 256) {
        reference.process(start);
        changed.process(start);
        for (int sample = 0; sample < 256; ++sample) {
            if (start == 0 && sample < 113) {
                REQUIRE(changed.output.getSample(0, sample) == reference.output.getSample(0, sample));
            } else {
                difference += std::abs(changed.output.getSample(0, sample) - reference.output.getSample(0, sample));
            }
        }
    }
    REQUIRE(difference > 1.e-5);
}

TEST_CASE("Legato duplicate releases do not release a still-held pitch",
        "[cycle-v2][realtime][legato]") {
    LegatoRender render;
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 100);
    render.send(MidiMessage::noteOff(1, 60), 150);
    render.process();
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 1);
    render.send(MidiMessage::noteOff(1, 60), 270);
    render.process(256);
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 0);
}

TEST_CASE("Legato sources and channels remain independent through channel resets",
        "[cycle-v2][realtime][legato]") {
    LegatoRender render;
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
    render.send(MidiMessage::noteOn(2, 64, (uint8) 100), 0);
    render.send(MidiMessage::noteOn(1, 67, (uint8) 100), 0, MidiEventSource::PerformanceKeyboard);
    render.send(MidiMessage::noteOn(1, 72, (uint8) 100), 100);
    render.process();
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 3);
    render.send(MidiMessage::allSoundOff(1), 270);
    render.process(256);
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 2);
    render.send(MidiMessage::allNotesOff(2), 520);
    render.process(512);
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 1);
}

TEST_CASE("Legato stolen-note releases do not release a replacement phrase",
        "[cycle-v2][realtime][legato]") {
    LegatoRender render;
    for (int channel = 1; channel <= 9; ++channel) {
        render.send(MidiMessage::noteOn(channel, 60, (uint8) 100), 0);
    }
    render.process();
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 8);
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 270);
    render.send(MidiMessage::noteOff(1, 60), 280);
    render.process(256);
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 8);
    render.send(MidiMessage::noteOff(1, 60), 520);
    render.process(512);
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 7);
}

TEST_CASE("Canceling a legato pattern clears its held stack without affecting manual notes",
        "[cycle-v2][realtime][legato]") {
    LegatoRender render;
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 0, MidiEventSource::PatternPlayback);
    render.send(MidiMessage::noteOn(1, 64, (uint8) 100), 80, MidiEventSource::PatternPlayback);
    render.send(MidiMessage::noteOn(1, 67, (uint8) 100), 0);
    render.process();
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 2);
    render.queue.cancelSource(MidiEventSource::PatternPlayback);
    render.process(256);
    REQUIRE(render.renderer.diagnostics(render.queue).activeVoiceCount == 1);
}

TEST_CASE("Repeated legato pitch preserves oscillator phase envelope traversal and initial velocity",
        "[cycle-v2][realtime][legato]") {
    for (const bool volumeEnvelope : { false, true }) {
        LegatoRender reference(false, volumeEnvelope);
        LegatoRender changed(false, volumeEnvelope);
        for (auto* render : { &reference, &changed }) {
            render->send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
        }
        changed.send(MidiMessage::noteOn(1, 60, (uint8) 20), 113);
        for (int start = 0; start < 1024; start += 256) {
            reference.process(start);
            changed.process(start);
            for (int sample = 0; sample < 256; ++sample) {
                REQUIRE(changed.output.getSample(0, sample) == reference.output.getSample(0, sample));
            }
        }
    }
}

TEST_CASE("Wide upward slurs preserve their prefix and refresh harmonic limits without resetting phase",
        "[cycle-v2][realtime][legato][spectral-frame]") {
    class Capture final : public CycleDsp::SpectralStageCaptureSink {
    public:
        void capture(const CycleDsp::SpectralStageFrame& frame) noexcept override {
            if (frame.stage != CycleDsp::SpectralStage::PostLayerSpectrum || frame.channel != 0) {
                return;
            }
            if (frame.midiNote == 60 && firstHarmonics == 0) {
                firstHarmonics = frame.primary.size();
            }
            if (frame.midiNote == 84) {
                upperHarmonics = frame.primary.size();
                earlyUpperFrame = earlyUpperFrame || frame.frontier < 113;
            }
        }
        int firstHarmonics {};
        int upperHarmonics {};
        bool earlyUpperFrame {};
    };
    for (const bool fixedTime : { false, true }) {
        Capture capture;
        LegatoRender reference(false, false, fixedTime);
        LegatoRender changed(false, false, fixedTime);
        changed.renderer.setSpectralStageCapture(&capture);
        for (auto* render : { &reference, &changed }) {
            render->send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
        }
        changed.send(MidiMessage::noteOn(1, 84, (uint8) 100), 113);
        for (int start = 0; start < 1024; start += 256) {
            reference.process(start);
            changed.process(start);
            for (int sample = 0; sample < 256; ++sample) {
                const float value = changed.output.getSample(0, sample);
                REQUIRE(std::isfinite(value));
                REQUIRE(std::abs(value) < 16.f);
                if (start == 0 && sample < 113) {
                    REQUIRE(value == reference.output.getSample(0, sample));
                }
            }
        }
        REQUIRE(capture.firstHarmonics > 0);
        REQUIRE(capture.upperHarmonics > 0);
        REQUIRE(capture.upperHarmonics < capture.firstHarmonics);
        REQUIRE_FALSE(capture.earlyUpperFrame);
        REQUIRE(changed.renderer.diagnostics(changed.queue).activeVoiceCount == 1);
    }
}

TEST_CASE("High-to-low legato retains the fresh low note harmonic capacity",
        "[cycle-v2][realtime][legato][spectral-frame]") {
    class Capture final : public CycleDsp::SpectralStageCaptureSink {
    public:
        void capture(const CycleDsp::SpectralStageFrame& frame) noexcept override {
            if (frame.stage == CycleDsp::SpectralStage::PostLayerSpectrum
                    && frame.channel == 0 && frame.midiNote == 48) {
                lowHarmonics = frame.primary.size();
            }
        }
        int lowHarmonics {};
    };
    for (const bool fixedTime : { false, true }) {
        Capture freshCapture;
        Capture slurredCapture;
        LegatoRender fresh(false, false, fixedTime);
        LegatoRender slurred(false, false, fixedTime);
        LegatoRender high(false, false, fixedTime);
        fresh.renderer.setSpectralStageCapture(&freshCapture);
        slurred.renderer.setSpectralStageCapture(&slurredCapture);
        fresh.send(MidiMessage::noteOn(1, 48, (uint8) 100), 0);
        slurred.send(MidiMessage::noteOn(1, 84, (uint8) 100), 0);
        high.send(MidiMessage::noteOn(1, 84, (uint8) 100), 0);
        slurred.send(MidiMessage::noteOn(1, 48, (uint8) 100), 113);
        for (int start = 0; start < 2048; start += 256) {
            fresh.process(start);
            slurred.process(start);
            high.process(start);
            for (int sample = 0; sample < 256; ++sample) {
                REQUIRE(std::isfinite(slurred.output.getSample(0, sample)));
                if (start == 0 && sample < 113) {
                    REQUIRE(slurred.output.getSample(0, sample) == high.output.getSample(0, sample));
                }
            }
        }
        REQUIRE(freshCapture.lowHarmonics > 0);
        REQUIRE(slurredCapture.lowHarmonics == freshCapture.lowHarmonics);
        REQUIRE(slurred.renderer.diagnostics(slurred.queue).activeVoiceCount == 1);
    }
}

TEST_CASE("Repeated current legato pitches retain an in-flight portamento duration",
        "[cycle-v2][realtime][legato]") {
    LegatoRender reference(true);
    LegatoRender repeated(true);
    for (auto* render : { &reference, &repeated }) {
        render->send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
        render->send(MidiMessage::noteOn(1, 72, (uint8) 100), 100);
    }
    repeated.send(MidiMessage::noteOn(1, 72, (uint8) 20), 124);
    for (int start = 0; start < 1024; start += 256) {
        reference.process(start);
        repeated.process(start);
        const auto first = reference.prepared->pitchRamps.withSize(256);
        const auto second = repeated.prepared->pitchRamps.withSize(256);
        for (int sample = 0; sample < 256; ++sample) {
            REQUIRE(second[sample] == first[sample]);
            REQUIRE(repeated.output.getSample(0, sample) == reference.output.getSample(0, sample));
        }
        if (start == 0) {
            REQUIRE(second[148] == 12.f);
        }
    }
}

TEST_CASE("Playback cursor follows rendered morph and clears after note release",
        "[cycle-v2][runtime][playback-cursor]") {
    LegatoRender render;
    const auto key = (uint64_t) String("waveMesh").hashCode64();
    render.renderer.playbackCursors().request(key);
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
    render.process();
    auto frame = render.renderer.playbackCursors().read();
    REQUIRE(frame.nodeKey == key);
    REQUIRE(frame.graphRevision == 1);
    REQUIRE(frame.count == 1);
    REQUIRE(frame.voices[0].hasMorph);
    const float firstTime = frame.voices[0].morph[0];
    render.process(256);
    frame = render.renderer.playbackCursors().read();
    REQUIRE(frame.count == 1);
    REQUIRE(frame.voices[0].morph[0] > firstTime);
    render.send(MidiMessage::noteOff(1, 60), 512);
    render.process(512);
    REQUIRE(render.renderer.playbackCursors().read().count == 0);
    render.renderer.resetVoices(true);
    REQUIRE(render.renderer.playbackCursors().read().count == 0);
}

TEST_CASE("Playback cursors retain overlapping voice positions",
        "[cycle-v2][runtime][playback-cursor]") {
    auto graph = legatoGraph(true);
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "voice", "noteMode", "Note Mode", "polyphonic").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 256;
    spec.sampleRate = 48000.;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    renderer.setPreparedGraph(prepared.get());
    renderer.playbackCursors().request((uint64_t) String("env").hashCode64());
    RealtimeMidiEventQueue queue;
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 100), MidiEventSource::Hardware, 1.));
    AudioBuffer<float> output(2, 256);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    renderer.process(queue, channels, 2, 256, spec.sampleRate, 1.);
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 64, (uint8) 100), MidiEventSource::Hardware,
            1. + 256. / spec.sampleRate));
    renderer.process(queue, channels, 2, 256, spec.sampleRate, 1. + 256. / spec.sampleRate);
    const auto frame = renderer.playbackCursors().read();
    REQUIRE(frame.count == 2);
    REQUIRE(frame.voices[0].hasEnvelopeTime);
    REQUIRE(frame.voices[1].hasEnvelopeTime);
    REQUIRE(frame.voices[0].envelopeTime > frame.voices[1].envelopeTime);
    renderer.resetVoices(false);
    REQUIRE(renderer.playbackCursors().read().count == 0);
}

TEST_CASE("Polyphonic mesh cursors persist between oscillator frame renders",
        "[cycle-v2][runtime][playback-cursor]") {
    const bool fixedTime = GENERATE(false, true);
    auto graph = legatoGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "voice", "pitchIndependentSpectralControl", "Spectral Clock",
            fixedTime ? "true" : "false").succeeded());
    REQUIRE(GraphNodeStateEditor().setNodeParameter(
            graph, "voice", "noteMode", "Note Mode", "polyphonic").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 64;
    spec.sampleRate = 48000.;
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, spec);
    RealtimeGraphRenderer renderer;
    renderer.setPreparedGraph(prepared.get());
    renderer.playbackCursors().request((uint64_t) String("waveMesh").hashCode64());
    RealtimeMidiEventQueue queue;
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 24, (uint8) 100), MidiEventSource::Hardware, 1.));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 31, (uint8) 100), MidiEventSource::Hardware, 1.));
    AudioBuffer<float> output(2, 64);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    std::array<float, 2> previous {};
    for (int block = 0; block < 100; ++block) {
        INFO("audio block " << block);
        renderer.process(queue, channels, 2, 64, spec.sampleRate, 1. + block * 64. / spec.sampleRate);
        const auto frame = renderer.playbackCursors().read();
        REQUIRE(frame.count == 2);
        REQUIRE(frame.timelineCount == 2);
        REQUIRE(frame.timeline[0].time > 0.f);
        REQUIRE(frame.timeline[0].releaseTime < 0.f);
        for (size_t index = 0; index < frame.count; ++index) {
            REQUIRE(frame.voices[index].hasMorph);
            REQUIRE(frame.voices[index].morph[0] >= previous[index]);
            previous[index] = frame.voices[index].morph[0];
        }
    }
    REQUIRE(previous[0] > 0.f);
    REQUIRE(previous[1] > 0.f);
    renderer.playbackCursors().request((uint64_t) String("another-editor").hashCode64());
    renderer.process(queue, channels, 2, 64, spec.sampleRate, 1. + 100. * 64. / spec.sampleRate);
    REQUIRE(renderer.playbackCursors().read().count == 0);
    REQUIRE(renderer.playbackCursors().read().timelineCount == 2);
    renderer.playbackCursors().request((uint64_t) String("waveMesh").hashCode64());
    for (int block = 101; block < 133; ++block) {
        renderer.process(queue, channels, 2, 64, spec.sampleRate, 1. + block * 64. / spec.sampleRate);
    }
    REQUIRE(renderer.playbackCursors().read().count == 2);
    renderer.resetVoices(false);
    REQUIRE(renderer.playbackCursors().read().count == 0);
    const double restartedAt = 1. + 133. * 64. / spec.sampleRate;
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 24, (uint8) 100), MidiEventSource::Hardware, restartedAt));
    renderer.process(queue, channels, 2, 64, spec.sampleRate, restartedAt);
    const auto restarted = renderer.playbackCursors().read();
    REQUIRE(restarted.count == 1);
    REQUIRE(restarted.voices[0].morph[0] < previous[0]);
    renderer.setPreparedGraph(nullptr);
    REQUIRE(renderer.playbackCursors().read().count == 0);
}

TEST_CASE("Voice waveform timelines release and retire independently of editor selection",
        "[cycle-v2][runtime][performance-waveform][playback-cursor]") {
    LegatoRender render(false, true);
    render.send(MidiMessage::noteOn(1, 60, (uint8) 100), 0);
    render.process();
    auto frame = render.renderer.playbackCursors().read();
    REQUIRE(frame.count == 0);
    REQUIRE(frame.timelineCount == 1);
    const float start = frame.timeline[0].time;
    const auto firstVoice = render.renderer.voicePlaybackFrame(1. + 256. / 48000.).voices[0];
    REQUIRE(start == Catch::Approx(firstVoice.ageSeconds / firstVoice.durationSeconds));
    render.process(256);
    frame = render.renderer.playbackCursors().read();
    REQUIRE(frame.timeline[0].time > start);
    render.send(MidiMessage::noteOff(1, 60), 512);
    render.process(512);
    frame = render.renderer.playbackCursors().read();
    REQUIRE(frame.timelineCount == 1);
    REQUIRE(frame.timeline[0].releaseTime >= start);
    const auto releasedVoice = render.renderer.voicePlaybackFrame(1. + 768. / 48000.).voices[0];
    REQUIRE(frame.timeline[0].time == Catch::Approx(releasedVoice.ageSeconds / releasedVoice.durationSeconds));
    REQUIRE(frame.timeline[0].releaseTime == Catch::Approx(
            (releasedVoice.ageSeconds - releasedVoice.releaseAgeSeconds) / releasedVoice.durationSeconds));
    const float release = frame.timeline[0].releaseTime;
    for (int block = 3; block < 1500 && frame.timelineCount > 0; ++block) {
        render.process(block * 256);
        frame = render.renderer.playbackCursors().read();
        if (frame.timelineCount > 0) {
            REQUIRE(frame.timeline[0].releaseTime == release);
        }
    }
    REQUIRE(frame.timelineCount == 0);
    render.renderer.resetVoices(false);
    REQUIRE(render.renderer.playbackCursors().read().timelineCount == 0);
}

TEST_CASE("Movie voice telemetry preserves legato identity and bounds stolen polyphony",
        "[cycle-v2][realtime][spy-movie]") {
    LegatoRender legato;
    legato.renderer.setKeyScaleNoteOverride(60);
    legato.send(MidiMessage::noteOn(1, 60, (uint8) 90), 0);
    legato.process();
    const auto first = legato.renderer.voicePlaybackFrame(1. + 255. / 48000.);
    REQUIRE(first.count == 1);
    legato.send(MidiMessage::noteOn(1, 67, (uint8) 90), 300);
    legato.process(256);
    const auto second = legato.renderer.voicePlaybackFrame(1. + 511. / 48000.);
    REQUIRE(second.count == 1);
    CHECK(second.voices[0].voiceId == first.voices[0].voiceId);
    CHECK(second.voices[0].midiNote == 67);
    CHECK(second.voices[0].ageSeconds > first.voices[0].ageSeconds);

    auto graph = legatoGraph();
    REQUIRE(GraphNodeStateEditor().setNodeParameter(graph, "voice", "noteMode", "Note Mode", "polyphonic").succeeded());
    const auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    auto prepared = RealtimeGraphRenderer::prepareGraph(compiled.plan, 1, { 256, 48000. });
    RealtimeGraphRenderer renderer;
    renderer.setPreparedGraph(prepared.get());
    RealtimeMidiEventQueue queue;
    for (int note = 60; note < 70; ++note) {
        REQUIRE(queue.enqueue(MidiMessage::noteOn(1, note, (uint8) 90), MidiEventSource::Hardware, 0.));
    }
    AudioBuffer<float> output(2, 256);
    renderer.process(queue, output.getArrayOfWritePointers(), 2, 256, 48000., 0.);
    const auto voices = renderer.voicePlaybackFrame(0.);
    REQUIRE(voices.count == RealtimeGraphRenderer::voiceCount);
    CHECK(std::none_of(voices.voices.begin(), voices.voices.begin() + voices.count,
            [](const auto& voice) { return voice.midiNote < 62; }));
    renderer.resetVoices(false);
    CHECK(renderer.voicePlaybackFrame(0.).count == 0);
}

TEST_CASE("A host mod wheel sets the block baseline and later MIDI takes over at its offset",
        "[cycle-v2][host-automation][modulation]") {
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationSource, "mod", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({ "mod", "value", "out", "time", PortDomain::ControlSignal, ConnectionKind::Signal });
    auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());

    AudioExecutionSpec spec;
    spec.maximumFrameCount = 128;
    spec.sampleRate = 48000.;
    auto prepared = RealtimeGraphRenderer::prepareGraph(std::move(compiled.plan), 7, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    AudioBuffer<float> output(2, 128);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    REQUIRE(queue.enqueue(MidiMessage::noteOn(2, 60, (uint8) 127), MidiEventSource::Hardware, 1.));
    renderer.setModWheel(0.25f);
    renderer.process(queue, channels, 2, 128, spec.sampleRate, 1.);
    const float low = output.getSample(0, 127);
    REQUIRE(low > 0.f);
    renderer.setModWheel(0.75f);
    REQUIRE(queue.enqueue(MidiMessage::controllerEvent(2, 1, 0), MidiEventSource::Hardware,
            1. + 192. / spec.sampleRate));
    renderer.process(queue, channels, 2, 128, spec.sampleRate, 1. + 128. / spec.sampleRate);
    REQUIRE(output.getSample(0, 60) > 2.f * low);
    REQUIRE(output.getSample(0, 127) == Catch::Approx(0.f).margin(1.e-6f));
    renderer.process(queue, channels, 2, 128, spec.sampleRate, 1. + 256. / spec.sampleRate);
    REQUIRE(output.getSample(0, 127) == Catch::Approx(0.f).margin(1.e-6f));
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);
    REQUIRE(renderer.diagnostics(queue).graphRevision == 7);
}
