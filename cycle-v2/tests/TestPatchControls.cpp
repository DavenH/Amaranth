#include <catch2/catch_test_macros.hpp>
#include <catch2/catch_approx.hpp>

#include "../Plugin/PatchState.h"
#include "../bench/RealtimeDiagnostics.h"
#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Graph/GraphSerializer.h"

using namespace CycleV2;

namespace {

AudioProcessorParameter& findParameter(AudioProcessor& processor, const String& id) {
    for (auto* parameter : processor.getParameters()) {
        if (static_cast<AudioProcessorParameterWithID*>(parameter)->getParameterID() == id) {
            return *parameter;
        }
    }
    throw std::runtime_error("Missing host parameter " + id.toStdString());
}

}

TEST_CASE("Constant automation follows an explicit source and leaves MIDI sources alone",
        "[cycle-v2][host-automation]") {
    ScopedJuceInitialiser_GUI gui;
    GraphNodeFactory factory;
    NodeGraph graph;
    graph.addNode(factory.createNode(NodeKind::ModulationSource, "source", {}));
    graph.addNode(factory.createNode(NodeKind::GlobalOutput, "out", {}));
    graph.addEdge({ "source", "value", "out", "time", PortDomain::ControlSignal, ConnectionKind::Signal });
    Assignments ids;
    REQUIRE(ids.assignUtility(19, "source"));
    REQUIRE_FALSE(ids.assignUtility(0, "source"));
    auto midi = GraphCompiler().compile(graph);
    REQUIRE(midi.succeeded());
    REQUIRE_FALSE(PatchControls(midi.plan, ids).utilities[19]);

    REQUIRE(GraphNodeStateEditor().setNodeParameter(graph, "source", "source", "Source", "constant").succeeded());
    auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE_FALSE(PatchControls(compiled.plan, {}).utilities[19]);
    PatchControls controls(compiled.plan, ids);
    REQUIRE(controls.utilities[19]);
    REQUIRE_FALSE(controls.utilities[0]);
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 128;
    auto prepared = RealtimeGraphRenderer::prepareGraph(std::move(compiled.plan), 1, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    AudioProcessorGraph processor;
    PluginParameters parameters(processor);
    parameters.restore(controls, {}, false);
    auto& constant = findParameter(processor, "mod.utility20");
    AudioBuffer<float> output(2, 128);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 127), MidiEventSource::Hardware, 0.));
    findParameter(processor, "mod.utility01").setValue(1.f);
    constant.setValue(0.25f);
    parameters.apply(controls, renderer);
    renderer.process(queue, channels, 2, 128, spec.sampleRate, 0.);
    const auto low = output.getSample(0, 127);
    REQUIRE(low > 0.f);
    constant.setValue(0.75f);
    parameters.apply(controls, renderer);
    renderer.process(queue, channels, 2, 128, spec.sampleRate, 128. / spec.sampleRate);
    REQUIRE(output.getSample(0, 127) == Catch::Approx(3.f * low));
}

TEST_CASE("Live unison and delay automation uses prepared storage on a held note",
        "[cycle-v2][host-automation][unison][delay]") {
    ScopedJuceInitialiser_GUI gui;
    const auto file = File(CYCLE_V2_SOURCE_DIR).getChildFile("content/presets/ooh-aah.cyclegraph");
    auto loaded = GraphSerializer().loadJsonString(file.loadFileAsString());
    REQUIRE(loaded.succeeded());
    auto compiled = GraphCompiler().compile(loaded.graph);
    REQUIRE(compiled.succeeded());
    PatchControls controls(compiled.plan, {});
    REQUIRE(controls.lanes);
    REQUIRE(controls.delay);
    AudioExecutionSpec spec;
    spec.maximumFrameCount = 512;
    spec.channelLayout = ChannelLayout::LinkedStereo;
    auto prepared = RealtimeGraphRenderer::prepareGraph(std::move(compiled.plan), 2, spec);
    RealtimeGraphRenderer renderer;
    RealtimeMidiEventQueue queue;
    renderer.setPreparedGraph(prepared.get());
    AudioProcessorGraph processor;
    PluginParameters parameters(processor);
    parameters.restore(controls, {}, false);
    auto& detune = findParameter(processor, "unison.detune");
    auto& spread = findParameter(processor, "unison.spread");
    auto& wet = findParameter(processor, "delay.wet");
    REQUIRE(detune.getValue() == Catch::Approx(25.48f / CycleDsp::maximumUnisonDetuneCents));
    REQUIRE(queue.enqueue(MidiMessage::noteOn(1, 60, (uint8) 127), MidiEventSource::Hardware, 0.));
    AudioBuffer<float> output(2, 512);
    float* channels[] { output.getWritePointer(0), output.getWritePointer(1) };
    const auto render = [&](int block) {
        parameters.apply(controls, renderer);
        renderer.process(queue, channels, 2, 512, spec.sampleRate, block * 512. / spec.sampleRate);
    };
    render(0);
    RealtimeOperations operations;
    {
        ScopedRealtimeDiagnostics diagnostics;
        for (int block = 1; block <= 16; ++block) {
            detune.setValue(block / 16.f);
            spread.setValue(0.f);
            wet.setValue(1.f - block / 16.f);
            render(block);
        }
        operations = diagnostics.operations;
    }
    CHECK(operations.allocations == 0);
    CHECK(operations.deallocations == 0);
    CHECK(operations.locks == 0);
    CHECK(operations.waits == 0);
    REQUIRE(renderer.diagnostics(queue).graphRevision == 2);
    REQUIRE(renderer.diagnostics(queue).activeVoiceCount == 1);
    REQUIRE(output.getMagnitude(0, 512) > 0.f);
    REQUIRE(controls.group.detuneWidthCents == CycleDsp::maximumUnisonDetuneCents);
    REQUIRE(controls.delay->wet == 0.f);
}

TEST_CASE("Cycle state reports survive JSON and full selection between factory patches",
        "[cycle-v2][.state-library]") {
    ScopedJuceInitialiser_GUI gui;
    const auto folder = File(CYCLE_V2_SOURCE_DIR).getChildFile("content/presets");
    auto files = folder.findChildFiles(File::findFiles, false, "*.cyclegraph");
    files.sort();
    REQUIRE(files.size() > 1);
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    AudioProcessorGraph host;
    PluginParameters parameters(host);
    var previous;
    for (const auto& file : files) {
        const auto title = file.getFileNameWithoutExtension();
        INFO(title.toStdString());
        const auto saved = JSON::toString(State::object({ { "version", 1 }, { "title", title },
                { "patch", file.loadFileAsString() } }), true);
        plugin->setStateInformation(saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
        REQUIRE(plugin->getProgramName(0) == title);
        MemoryBlock bytes;
        plugin->getStateInformation(bytes);
        try {
            const auto report = State::describe(JSON::parse(bytes.toString()));
            const auto snapshot = JSON::parse(JSON::toString(report, true, 17));
            State::validate(snapshot, parameters);
            if (previous.isObject()) {
                const auto changes = State::compare(previous, snapshot);
                Array<var> all;
                for (const auto& change : *changes.getArray()) {
                    all.add(change["id"]);
                }
                const auto result = State::compose(previous, snapshot, all);
                CHECK(JSONUtils::deepEqual(result, snapshot));
            }
            previous = snapshot;
        } catch (const State::Error& error) {
            FAIL_CHECK(error.message.toStdString());
        }
    }
}
