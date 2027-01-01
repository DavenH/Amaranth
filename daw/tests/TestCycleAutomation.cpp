#include <catch2/catch_test_macros.hpp>
#include <juce_audio_processors/juce_audio_processors.h>

#include <map>
#include <pluginterfaces/vst/ivstcomponent.h>

#include "../../sdk/state-provider/v1/IStateProvider.h"
#include "../../lib/src/Midi/VoiceModulation.h"
#include "../../cycle-v2/tests/Support/IDocumentGesture.h"

using namespace juce;

static std::unique_ptr<AudioPluginInstance> loadInstrument(const File& file) {
    AudioPluginFormatManager formats;
    formats.addDefaultFormats();
    OwnedArray<PluginDescription> types;
    for (auto* format : formats.getFormats()) {
        if (format->getName() == "VST3") {
            format->findAllTypesForFile(types, file.getFullPathName());
        }
    }
    REQUIRE(types.size() == 1);
    String error;
    auto instance = formats.createPluginInstance(*types[0], 48000., 512, error);
    INFO(error.toStdString());
    REQUIRE(instance);
    return instance;
}

TEST_CASE("Cycle VST3 controls support grouped, ID-based block automation without an editor",
        "[daw][.plugin-host]") {
    ScopedJuceInitialiser_GUI gui;
    const auto file = File::getCurrentWorkingDirectory().getChildFile(
            SystemStats::getEnvironmentVariable("DAW_PLUGIN", "build/plugin-debug/cycle/Cycle.vst3"));
    const bool v2 = file.getFileName() == "CycleV2.vst3";
    if (!v2 && file.getFileName() != "Cycle.vst3") {
        SKIP("This parameter contract applies to the Cycle instruments");
    }
    auto instance = loadInstrument(file);
    instance->prepareToPlay(48000., 512);
    std::map<String, HostedAudioProcessorParameter*> controls;
    for (auto* parameter : instance->getParameters()) {
        auto* hosted = dynamic_cast<HostedAudioProcessorParameter*>(parameter);
        REQUIRE(hosted);
        REQUIRE(controls.emplace(hosted->getParameterID(), hosted).second);
    }
    REQUIRE(controls.size() == 2112);
    REQUIRE(controls.at("1652125811")->getName(64) == "Bypass");
    if (!v2) {
        REQUIRE(controls.at("1886548852")->getName(64) == "Program");
    }
    REQUIRE(controls.at("945785985")->getName(64) == "Modulation Utility 01");
    REQUIRE(controls.at("945786046")->getName(64) == "Modulation Utility 20");
    auto* detune = controls.at("1027120325");
    REQUIRE(detune->getName(64) == "Unison Detune");
    REQUIRE(detune->getLabel() == "cents");
    REQUIRE(detune->getValueForText("35 cents") == 0.5f);
    REQUIRE(detune->getText(0.5f, 32).getFloatValue() == 35.f);
    auto* wet = controls.at("1677259899");
    StringArray path;
    for (auto* group : instance->getParameterTree().getGroupsForParameter(wet)) {
        path.add(group->getName());
    }
    REQUIRE(path.joinIntoString("/") == "Effects/Delay");
    REQUIRE(wet->getLabel() == "%");

    auto* target = controls.at(v2 ? "950082647" : "1746902400");
    REQUIRE(target->isAutomatable());
    AudioBuffer<float> buffer(2, 512);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1, 60, (uint8) 110), 0);
    target->beginChangeGesture();
    float peaks[3] {};
    const float values[] { 0.25f, 0.f, 1.f };
    for (int stage = 0; stage < 3; ++stage) {
        target->setValueNotifyingHost(values[stage]);
        for (int block = 0; block < 16; ++block) {
            buffer.clear();
            instance->processBlock(buffer, midi);
            midi.clear();
            const float peak = buffer.getMagnitude(0, 512);
            REQUIRE(std::isfinite(peak));
            if (block > 0) {
                peaks[stage] = jmax(peaks[stage], peak);
            }
        }
        REQUIRE(target->getValue() == values[stage]);
    }
    target->endChangeGesture();
    instance->releaseResources();
    REQUIRE(peaks[0] > 0.f);
    REQUIRE(peaks[2] > 0.f);
    if (v2) {
        REQUIRE(peaks[1] == 0.f);
    }
}

namespace {

using Provider = Amaranth::IStateProvider;

struct Discovery final : ExtensionsVisitor {
    void visitVST3Client(const VST3Client& client) override {
        auto* component = client.getIComponentPtr();
        REQUIRE(component);
        void* result = nullptr;
        REQUIRE(component->queryInterface(Amaranth::IStateProvider_iid, &result) == Steinberg::kResultOk);
        provider = static_cast<Provider*>(result);
    }

    ~Discovery() override {
        if (provider) {
            provider->release();
        }
    }

    Provider* provider = nullptr;
};

struct Reply {
    static void PLUGIN_API receive(void* context, const char* data, Steinberg::uint32 size) {
        auto& reply = *static_cast<Reply*>(context);
        ++reply.calls;
        reply.text = String::fromUTF8(data, (int) size);
    }

    String text;
    int calls = 0;
};

var send(Provider& provider, const String& text, String expectedError = {}) {
    Reply reply;
    REQUIRE(provider.request(text.toRawUTF8(), (Steinberg::uint32) text.getNumBytesAsUTF8(),
            &reply, Reply::receive) == Steinberg::kResultOk);
    REQUIRE(reply.calls == 1);
    const auto response = JSON::parse(reply.text);
    INFO(response["error"]["message"].toString().toStdString());
    REQUIRE((int) response["api"] == 1);
    REQUIRE(response["ok"].isBool());
    REQUIRE((bool) response["ok"] == expectedError.isEmpty());
    if (expectedError.isNotEmpty()) {
        REQUIRE(response["error"]["code"].toString() == expectedError);
        REQUIRE_FALSE(response.hasProperty("state"));
    }
    return response;
}

var request(Provider& provider, const String& method, const NamedValueSet& fields = {}, String expectedError = {}) {
    auto input = std::make_unique<DynamicObject>();
    input->getProperties() = fields;
    input->setProperty("api", 1);
    input->setProperty("method", method);
    return send(provider, JSON::toString(var(input.release()), true, 17), expectedError);
}

var node(const var& snapshot, const String& id) {
    const auto& nodes = snapshot["data"]["patch"]["nodes"];
    REQUIRE(nodes.isArray());
    for (const auto& item : *nodes.getArray()) {
        if (item["id"].toString() == id) {
            return item;
        }
    }
    FAIL("Missing graph node " << id.toStdString());
}

}

TEST_CASE("Cycle 2 offers detached state history through a real hosted VST3 component",
        "[daw][.plugin-host][state-provider]") {
    ScopedJuceInitialiser_GUI gui;
    const auto file = File::getCurrentWorkingDirectory().getChildFile(
            SystemStats::getEnvironmentVariable("DAW_PLUGIN", "build/plugin-debug/cycle-v2/CycleV2.vst3"));
    if (file.getFileName() != "CycleV2.vst3") {
        SKIP("State provider tests require Cycle 2");
    }
    auto instance = loadInstrument(file);
    Discovery discovery;
    instance->getExtensions(discovery);
    REQUIRE(discovery.provider);
    auto& api = *discovery.provider;
    const auto capabilities = request(api, "capabilities");
    REQUIRE(capabilities["provider"].toString() == "com.amaranth.cycle2");
    REQUIRE((int) capabilities["schema"] == 1);
    REQUIRE((int) capabilities["minor"] >= 1);
    for (auto method : { "describeState", "validateState", "composeState", "compareStates",
            "readDocumentEdits", "describeDocumentAt", "compareDocumentEdits" }) {
        REQUIRE(capabilities["methods"].getArray()->contains(var(method)));
    }
    void* unknown = nullptr;
    REQUIRE(api.queryInterface(Steinberg::FUnknown_iid, &unknown) == Steinberg::kResultOk);
    REQUIRE(unknown == &api);
    static_cast<Steinberg::FUnknown*>(unknown)->release();
    REQUIRE(api.request(nullptr, 0, nullptr, nullptr) == Steinberg::kInvalidArgument);
    send(api, "{", "invalidRequest");
    send(api, "{}{}", "invalidRequest");
    send(api, String::repeatedString("{", 129) + String::repeatedString("}", 129), "invalidRequest");
    request(api, "describeState", { { "source", "unknown" } }, "invalidRequest");
    send(api, R"({"api":2,"method":"capabilities"})", "unsupportedApi");
    request(api, "futureMethod", {}, "unsupportedMethod");

    const auto before = request(api, "describeState")["state"];
    request(api, "validateState", { { "state", before } });
    MemoryBlock saved;
    instance->getStateInformation(saved);
    REQUIRE(saved.getSize() > 0);
    const auto last = request(api, "describeState", { { "source", "lastCapture" } })["state"];
    REQUIRE(JSONUtils::deepEqual(last, before));
    const auto compare = [&](const var& to) {
        return request(api, "compareStates", { { "before", before }, { "after", to } })["changes"];
    };
    REQUIRE(compare(before).size() == 0);
    auto after = before.clone();
    node(after, "output")["parameters"].getDynamicObject()->setProperty("gain", .25);
    after["data"]["values"].getDynamicObject()->setProperty("output.level", .75);
    after["data"].getDynamicObject()->setProperty("title", String::fromUTF8("Échos"));
    const auto changes = compare(after);
    REQUIRE(changes.size() == 3);
    Array<var> all;
    String gain;
    for (const auto& change : *changes.getArray()) {
        all.add(change["id"]);
        if (change["kind"].toString() == "parameter") {
            gain = change["id"].toString();
            REQUIRE((double) change["after"] == .25);
        }
    }
    REQUIRE(gain.isNotEmpty());
    const auto compose = [&](const var& to, const var& take, const String& error = String()) {
        return request(api, "composeState", { { "before", before }, { "after", to }, { "take", take } }, error)["state"];
    };
    REQUIRE(JSONUtils::deepEqual(compose(after, Array<var>()), before));
    REQUIRE(JSONUtils::deepEqual(compose(after, all), after));
    const auto result = compose(after, Array<var> { gain });
    REQUIRE((double) node(result, "output")["parameters"]["gain"] == .25);
    REQUIRE(JSONUtils::deepEqual(result["data"]["values"], before["data"]["values"]));
    REQUIRE(compare(result).size() == 1);
    compose(after, Array<var> { gain, gain }, "invalidSelection");
    compose(after, Array<var> { "missing" }, "invalidSelection");
    compose(after, var(), "invalidSelection");

    auto rerouted = before.clone();
    const auto& patch = rerouted["data"]["patch"];
    node(rerouted, "delay").getDynamicObject()->setProperty("id", "echo");
    rerouted["data"].getDynamicObject()->setProperty("delay", "echo");
    for (const auto& edge : *patch["edges"].getArray()) {
        for (const auto* key : { "sourceNodeId", "destNodeId" }) {
            if (edge[key].toString() == "delay") {
                edge.getDynamicObject()->setProperty(key, "echo");
            }
        }
    }
    const auto mesh = node(rerouted, "magnitudeLayer1")["model"]["mesh"];
    mesh["vertices"][0].getDynamicObject()->setProperty("amp", .5);
    const auto topology = compare(rerouted);
    Array<var> topologyIds;
    String model, assignment;
    int connections = 0;
    for (const auto& item : *topology.getArray()) {
        topologyIds.add(item["id"]);
        const String kind = item["kind"];
        if (kind == "model") {
            model = item["id"].toString();
        } else if (kind == "assignment") {
            assignment = item["id"].toString();
        } else if (kind == "connection") {
            ++connections;
        }
    }
    REQUIRE(model.isNotEmpty());
    REQUIRE(assignment.isNotEmpty());
    REQUIRE(connections == 4);
    compose(rerouted, Array<var> { assignment }, "invalidState");
    REQUIRE(JSONUtils::deepEqual(compose(rerouted, topologyIds), rerouted));
    const auto reshaped = compose(rerouted, Array<var> { model });
    REQUIRE(reshaped["data"]["delay"].toString() == "delay");
    REQUIRE(compare(reshaped).size() == 1);

    auto bad = before.clone();
    bad.getDynamicObject()->setProperty("schema", 2);
    request(api, "validateState", { { "state", bad } }, "incompatibleState");
    bad = before.clone();
    bad.getDynamicObject()->setProperty("provider", "org.example.other");
    request(api, "compareStates", { { "before", before }, { "after", bad } }, "incompatibleState");
    bad = before.clone();
    bad["data"]["patch"].getDynamicObject()->setProperty("unknownSchemaField", 0);
    request(api, "validateState", { { "state", bad } }, "invalidState");
    bad = before.clone();
    bad["data"]["values"].getDynamicObject()->setProperty("output.level", 10);
    request(api, "validateState", { { "state", bad } }, "invalidState");
    bad = before.clone();
    bad["data"].getDynamicObject()->setProperty("delay", "voice");
    request(api, "validateState", { { "state", bad } }, "invalidState");
    bad = before.clone();
    bad["data"]["patch"]["edges"][0].getDynamicObject()->setProperty("sourceNodeId", "missing");
    request(api, "validateState", { { "state", bad } }, "invalidState");
    REQUIRE(JSONUtils::deepEqual(request(api, "describeState")["state"], before));
    MemoryBlock finalState;
    instance->getStateInformation(finalState);
    REQUIRE(finalState == saved);

    // Move a real host parameter between saving and asking for its semantic snapshot.
    instance->prepareToPlay(48000., 512);
    AudioProcessorParameter* output = nullptr;
    for (auto* parameter : instance->getParameters()) {
        if (parameter->getName(64) == "Output Level") {
            output = parameter;
        }
    }
    REQUIRE(output);
    output->setValueNotifyingHost(.375f);
    AudioBuffer<float> audio(2, 512);
    audio.clear();
    MidiBuffer midi;
    instance->processBlock(audio, midi);
    const auto live = request(api, "describeState")["state"];
    REQUIRE((double) live["data"]["values"]["output.level"] == .375);
    const auto prior = request(api, "describeState", { { "source", "lastCapture" } })["state"];
    REQUIRE(JSONUtils::deepEqual(prior, before));
    instance->setStateInformation(saved.getData(), (int) saved.getSize());
    REQUIRE(JSONUtils::deepEqual(request(api, "describeState")["state"], before));
    instance->releaseResources();
}

TEST_CASE("Cycle VST3 document polling isolates instances and preserves save identity",
        "[daw][.plugin-host][document-history]") {
    ScopedJuceInitialiser_GUI gui;
    auto file = File::getCurrentWorkingDirectory().getChildFile(
            SystemStats::getEnvironmentVariable("DAW_PLUGIN", "build/plugin-debug/cycle-v2/CycleV2.vst3"));
    if (file.getFileName() != "CycleV2.vst3") {
        SKIP("Cycle 2 only");
    }
    auto instance = loadInstrument(file);
    auto other = loadInstrument(file);
    Discovery discovery, second;
    instance->getExtensions(discovery);
    other->getExtensions(second);
    auto& api = *discovery.provider;
    const auto initial = request(api, "readDocumentEdits");
    const auto epoch = initial["epoch"];
    const auto head = initial["head"];
    REQUIRE(initial["events"].size() == 0);
    REQUIRE(initial["next"] == "0");
    REQUIRE(request(*second.provider, "readDocumentEdits")["epoch"] != epoch);
    REQUIRE(request(api, "describeDocumentAt", { { "epoch", epoch }, { "point", head } })["document"].isObject());
    request(api, "describeDocumentAt", { { "epoch", epoch }, { "point", "999" } }, "unknownPoint");
    request(api, "readDocumentEdits", { { "after", "0" } }, "invalidRequest");
    request(api, "readDocumentEdits", { { "limit", 201 } }, "invalidRequest");
    request(api, "readDocumentEdits", { { "epoch", epoch }, { "after", "-1" } }, "invalidRequest");
    MemoryBlock saved;
    instance->getStateInformation(saved);
    instance->setStateInformation(saved.getData(), (int) saved.getSize());
    auto mismatch = request(api, "readDocumentEdits", { { "epoch", epoch } }, "epochMismatch");
    REQUIRE(mismatch["epoch"] != epoch);
    REQUIRE(request(api, "describeState", { { "source", "lastCapture" } })["documentPosition"]["epoch"] == epoch);
}

TEST_CASE("A hosted Cycle editor can close before reading a divergent document history",
        "[daw][.plugin-host][document-history]") {
    ScopedJuceInitialiser_GUI gui;
    auto file = File::getCurrentWorkingDirectory().getChildFile(
            SystemStats::getEnvironmentVariable("DAW_PLUGIN", "build/plugin-debug/cycle-v2/CycleV2.vst3"));
    if (file.getFileName() != "CycleV2.vst3") {
        SKIP("Cycle 2 only");
    }
    auto instance = loadInstrument(file);
    Discovery discovery;
    instance->getExtensions(discovery);
    auto& api = *discovery.provider;

    struct Fixture : ExtensionsVisitor {
        void visitVST3Client(const VST3Client& client) override {
            void* result = nullptr;
            if (client.getIComponentPtr()->queryInterface(CycleV2::Test::gestureId, &result) == Steinberg::kResultOk) {
                gestures = static_cast<CycleV2::Test::IDocumentGesture*>(result);
            }
        }
        ~Fixture() override {
            if (gestures) {
                gestures->release();
            }
        }
        CycleV2::Test::IDocumentGesture* gestures {};
    } fixture;
    instance->getExtensions(fixture);
    if (!fixture.gestures) {
        SKIP("Configure plugin-debug with -DCYCLE_V2_HISTORY_TEST=ON for the input fixture");
    }
    auto& input = *fixture.gestures;
    const auto open = [&] {
        std::unique_ptr<AudioProcessorEditor> editor(instance->createEditorIfNeeded());
        REQUIRE(editor);
        editor->addToDesktop(0);
        editor->setVisible(true);
        return editor;
    };
    auto editor = open();
    REQUIRE(input.drag(0.83) == Steinberg::kResultOk);
    MemoryBlock saved;
    instance->getStateInformation(saved);
    editor.reset();
    const auto first = request(api, "readDocumentEdits");
    REQUIRE(first["events"].size() == 1);
    const auto epoch = first["epoch"];
    const auto abandoned = first["head"];
    const auto base = first["events"][0]["before"];
    editor = open();
    REQUIRE(input.undo() == Steinberg::kResultOk);
    REQUIRE(input.redo() == Steinberg::kResultOk);
    REQUIRE(input.undo() == Steinberg::kResultOk);
    REQUIRE(input.drag(0.42) == Steinberg::kResultOk);
    editor.reset();

    auto poll = [&](String after) {
        return request(api, "readDocumentEdits", { { "epoch", epoch }, { "after", after },
                { "through", "5" }, { "limit", 2 } });
    };
    auto page = poll("1");
    REQUIRE(JSONUtils::deepEqual(poll("1"), page));
    REQUIRE(page["events"][0]["operation"] == "undo");
    REQUIRE(page["events"][0]["of"] == "1");
    REQUIRE(page["events"][1]["after"] == abandoned);
    REQUIRE((bool) page["hasMore"]);
    auto last = poll(page["next"]);
    REQUIRE(last["events"][0]["after"] == base);
    REQUIRE(last["events"][1]["before"] == base);
    REQUIRE_FALSE((bool) last["hasMore"]);
    REQUIRE(poll("5")["events"].size() == 0);
    const auto capture = request(api, "describeState", { { "source", "lastCapture" } });
    REQUIRE(capture["documentPosition"]["point"] == abandoned);
    REQUIRE(capture["documentPosition"]["seq"] == "1");
    auto previous = request(api, "describeDocumentAt", { { "epoch", epoch }, { "point", abandoned } });
    REQUIRE(JSONUtils::deepEqual(previous["document"], capture["state"]["data"]["patch"]));
    auto diff = request(api, "compareDocumentEdits", { { "epoch", epoch },
            { "before", abandoned }, { "after", last["head"] } });
    REQUIRE(diff["changes"].size() == 1);
    REQUIRE(diff["changes"][0]["id"] == "node/delay/parameter/wet");
    REQUIRE(instance->getActiveEditor() == nullptr);
    const auto preset = File::getCurrentWorkingDirectory().getChildFile("cycle-v2/content/presets/30-bmi.cyclegraph");
    const auto before = request(api, "describeState")["state"]["data"];
    REQUIRE(input.selectPreset(preset.getFullPathName().toRawUTF8()) == Steinberg::kResultOk);
    const auto loaded = request(api, "describeState")["state"]["data"];
    REQUIRE(loaded["title"].toString() == "30-bmi");
    REQUIRE(request(api, "readDocumentEdits", { { "epoch", epoch }, { "after", "5" } })["events"][0]["operation"] == "replace");
    REQUIRE(input.undo() == Steinberg::kResultOk);
    REQUIRE(JSONUtils::deepEqual(before, request(api, "describeState")["state"]["data"]));
    REQUIRE(input.redo() == Steinberg::kResultOk);
    REQUIRE(JSONUtils::deepEqual(loaded, request(api, "describeState")["state"]["data"]));
    REQUIRE(input.undo() == Steinberg::kResultOk);
    for (int i = 0; i < 24; ++i) {
        REQUIRE(input.drag(i % 2 ? 0.3 : 0.6) == Steinberg::kResultOk);
    }
    auto gap = request(api, "readDocumentEdits", { { "epoch", epoch }, { "after", "0" } }, "cursorExpired");
    auto fresh = request(api, "readDocumentEdits");
    REQUIRE(gap["oldestCursor"] == fresh["oldestCursor"]);
    REQUIRE(gap["head"] == fresh["head"]);
    request(api, "describeDocumentAt", { { "epoch", epoch }, { "point", fresh["events"][0]["before"] } });
}

TEST_CASE("Cycle 2 changes hosted utility titles on the same VST3 parameter", "[daw][.plugin-host][utility-names]") {
    ScopedJuceInitialiser_GUI gui;
    const auto file = File::getCurrentWorkingDirectory().getChildFile(
            SystemStats::getEnvironmentVariable("DAW_PLUGIN", "build/plugin-debug/cycle-v2/CycleV2.vst3"));
    if (file.getFileName() != "CycleV2.vst3") {
        SKIP("Cycle 2 only");
    }
    auto instance = loadInstrument(file);
    HostedAudioProcessorParameter* hosted = nullptr;
    for (auto* parameter : instance->getParameters()) {
        auto* candidate = dynamic_cast<HostedAudioProcessorParameter*>(parameter);
        if (candidate && candidate->getParameterID() == "945785985") {
            hosted = candidate;
            break;
        }
    }
    REQUIRE(hosted);
    REQUIRE(hosted->getName(100) == "Modulation Utility 01");
    MemoryBlock original;
    instance->getStateInformation(original);
    auto patch = JSON::parse(File::getCurrentWorkingDirectory().getChildFile(
            "cycle-v2/content/presets/ooh-aah.cyclegraph").loadFileAsString());
    auto node = JSON::parse(R"({"id":"bow","kind":"modulationSource","definitionVersion":1,
            "position":{"x":0,"y":0},"parameters":{"source":"constant","constant":0.25}})");
    patch["nodes"].getArray()->add(node);
    patch["edges"].getArray()->add(JSON::parse(R"({"sourceNodeId":"bow","sourcePortId":"value",
            "destNodeId":"magnitudeLayer1","destPortId":"blue","connectionKind":"signal","attachmentType":"none"})"));
    Discovery discovery;
    instance->getExtensions(discovery);
    REQUIRE(discovery.provider);
    const auto targets = [&] {
        return request(*discovery.provider, "voiceTargets",
                { { "transport", Amaranth::VoiceModulation::transport } })["targets"];
    };
    REQUIRE(targets().size() == 0);
    for (auto title : { "Bow Pressure", "Spectral Tilt" }) {
        node["parameters"].getDynamicObject()->setProperty("displayName", title);
        auto state = JSON::parse(R"({"version":1,"title":"Strings"})");
        state.getDynamicObject()->setProperty("patch", JSON::toString(patch, true, 17));
        const auto text = JSON::toString(state, true);
        MemoryBlock component(text.toRawUTF8(), text.getNumBytesAsUTF8());
        XmlElement xml("VST3PluginState");
        xml.createNewChildElement("IComponent")->addTextElement(component.toBase64Encoding());
        MemoryBlock encoded;
        AudioProcessor::copyXmlToBinary(xml, encoded);
        instance->setStateInformation(encoded.getData(), (int) encoded.getSize());
        REQUIRE(hosted->getName(100) == title);
        const auto lanes = targets();
        REQUIRE(lanes.size() == 1);
        REQUIRE(lanes[0]["name"] == title);
        REQUIRE(lanes[0]["id"] == "mod.utility01");
        REQUIRE((int) lanes[0]["slot"] == 0);
        if (String(title) == "Bow Pressure") {
            const auto render = [&](int channel, int value) {
                auto synth = loadInstrument(file);
                synth->setStateInformation(encoded.getData(), (int) encoded.getSize());
                Discovery ports;
                synth->getExtensions(ports);
                REQUIRE(ports.provider);
                request(*ports.provider, "voiceTargets", { { "transport", Amaranth::VoiceModulation::transport } });
                synth->prepareToPlay(48000., 512);
                MidiBuffer midi;
                midi.addEvent(Amaranth::VoiceModulation::packet(channel, 0, value), 0);
                midi.addEvent(MidiMessage::noteOn(2, 60, (uint8) 108), 0);
                AudioBuffer<float> block(2, 512);
                std::vector<float> samples;
                for (int i = 0; i < 16; ++i) {
                    block.clear();
                    synth->processBlock(block, midi);
                    samples.insert(samples.end(), block.getReadPointer(0), block.getReadPointer(0) + 512);
                    midi.clear();
                }
                synth->releaseResources();
                return samples;
            };
            const auto baseline = render(2, 64);
            const auto other = render(3, 127);
            const auto bent = render(2, 127);
            const auto distance = [&](const auto& samples) {
                float difference = 0;
                for (size_t i = 0; i < samples.size(); ++i) {
                    difference = jmax(difference, std::abs(baseline[i] - samples[i]));
                }
                return difference;
            };
            CHECK(distance(other) < .00001f);
            CHECK(distance(bent) > .001f);
        }
        REQUIRE(hosted->getParameterID() == "945785985");
    }
    instance->setStateInformation(original.getData(), (int) original.getSize());
    REQUIRE(hosted->getName(100) == "Modulation Utility 01");
}
