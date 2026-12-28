#include <cstdlib>
#include <limits>
#include <thread>
#include <type_traits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/HeadlessRealSource.h"
#include "Support/OscillatorDocumentTrace.h"
#include "../../Util/CycleEnums.h"

#ifndef CYCLE_OSCILLATOR_HEADLESS
#include "Support/CycleTestHarness.h"
#include "../../UI/Panels/OscControlPanel.h"
#endif

static_assert(!std::is_base_of_v<juce::Component, CycleOscillatorDocument>);
static_assert(!std::is_base_of_v<juce::AsyncUpdater, CycleOscillatorDocument>);

namespace {
    using juce::String;
    using juce::var;
    using Owner = CycleOscillatorDocument;
    using Delivery = Owner::DisplayDelivery;
    using RealSourceTestSupport::HeadlessRealSource;
    using namespace OscillatorDocumentTestSupport;

    var oracle() {
        const char* path = std::getenv("AMARANTH_OSCILLATOR_DOCUMENT_REFERENCE");
        if (path == nullptr) {
            SKIP("Set AMARANTH_OSCILLATOR_DOCUMENT_REFERENCE to the frozen pre-extraction artifact");
        }
        const auto result = juce::JSON::parse(juce::File(String::fromUTF8(path)));
        REQUIRE(result.getDynamicObject() != nullptr);
        return result;
    }

    void requireEqual(const var& actual, const var& expected) {
        auto left = PresetJson::object();
        auto right = PresetJson::object();
        left->setProperty("value", actual);
        right->setProperty("value", expected);
        RealSourceTestSupport::compareTrace(PresetJson::toVar(left), PresetJson::toVar(right));
    }

    var commands(const Owner& owner) {
        const auto snapshot = owner.snapshot();
        juce::Array<var> values;
        for (int index = 0; index < snapshot.parameterCount(); ++index) {
            values.add(snapshot.commandValue(index));
        }
        return var(values);
    }

    var checkpoint(HeadlessRealSource& fixture, const ControllerLog& controllers, int block) {
        auto result = PresetJson::object();
        result->setProperty("block", block);
        result->setProperty("source", sourceState(*fixture.source));
        result->setProperty("commands", commands(*fixture.oscillatorDocument));
        result->setProperty("controllerCount", controllers.count);
        return PresetJson::toVar(result);
    }

    void requireOwnerState(HeadlessRealSource& fixture, const ControllerLog& controllers, const var& expected) {
        auto& owner = *fixture.oscillatorDocument;
        requireEqual(commands(owner), PresetJson::property(expected, "commands"));
        requireEqual(owner.writeJSON(), PresetJson::property(expected, "approvedLatestModelSave"));
        juce::XmlElement xml("Preset");
        owner.writeXML(&xml);
        REQUIRE(xml.toString() == PresetJson::stringProperty(expected, "approvedLatestModelXML"));
        requireEqual(sourceState(*fixture.source), PresetJson::property(expected, "source"));
        REQUIRE(controllers.count == PresetJson::intProperty(expected, "controllerCount"));
        requireEqual(fixture.document.exportSavableJSON("OscControlPanel"), owner.writeJSON());
    }

    struct Observations : Owner::Listener {
        void oscillatorChanged(unsigned touched, Delivery delivery) override {
            masks.push_back(touched);
            deliveries.push_back(delivery);
        }
        std::vector<unsigned> masks;
        std::vector<Delivery> deliveries;
    };

    void requireNoDomainWork(const var& trace) {
        for (const char* field : { "meshCopies", "ownerCopies", "jsonWrites", "xmlWrites",
                                   "jsonReads", "guideFills", "guideBakes" }) {
            INFO("work field=" << field);
            REQUIRE(PresetJson::intProperty(trace, field) == 0);
        }
    }

    void requireLive(const char* name) {
        const auto reference = oracle();
        const auto expected = PresetJson::property(reference, name);
        const auto input = PresetJson::property(expected, "input");
        HeadlessRealSource fixture(input);
        fixture.load(input);
        ControllerLog controllers;
        auto* observer = new ControllerObservingVoice(fixture.repo, controllers);
        fixture.source->synth.addVoice(observer);
        RealSourceTestSupport::prepareSource(fixture.repo, PresetJson::doubleProperty(input, "sampleRate"),
                PresetJson::intProperty(input, "initialModWheel"));
        controllers.clear();
        const auto steps = PresetJson::property(expected, "steps");
        auto& owner = *fixture.oscillatorDocument;
        const auto command = [&](int block) {
            switch (block) {
                case 4:
                case 7:
                    REQUIRE(owner.setParameter(Owner::Speed, block == 4 ? 0.21 : 0.58));
                    REQUIRE(owner.setParameter(Owner::Volume, block == 4 ? 0.79 : 0.22));
                    requireOwnerState(fixture, controllers, PresetJson::property(steps, "targets/" + String(block)));
                    break;
                case 8:
                    REQUIRE(owner.setParameter(Owner::Octave, 0.7));
                    break;
                case 9:
                    REQUIRE(owner.setParameter(Owner::Speed, 0.61));
                    REQUIRE(owner.setParameter(Owner::Volume, 0.23));
                    requireOwnerState(fixture, controllers, PresetJson::property(steps, "queued/before-sample-length"));
                    break;
                case 10: {
                    const int before = controllers.count;
                    owner.setLengthInSeconds(1.234f);
                    REQUIRE(controllers.count == before);
                    requireOwnerState(fixture, controllers, PresetJson::property(steps, "queued/after-sample-length"));
                    break;
                }
                case 12:
                    // No presentation event loop is needed to save, restore or process audio.
                    requireOwnerState(fixture, controllers, PresetJson::property(steps, "queued/before-flush"));
                    requireOwnerState(fixture, controllers, PresetJson::property(steps, "queued/after-flush"));
                    break;
                case 16: {
                    const int before = controllers.count;
                    REQUIRE(owner.setParameter(Owner::Speed, owner.commandValue(Owner::Speed)));
                    REQUIRE(controllers.count == before + 1);
                    requireOwnerState(fixture, controllers, PresetJson::property(steps, "same-value-dispatch"));
                    break;
                }
                case 24:
                    REQUIRE(owner.setParameter(Owner::Octave, 0.2));
                    break;
                default:
                    break;
            }
        };
        const auto trace = renderSourceTrace(fixture.repo, controllers, *observer, command,
                [&](int block) { return checkpoint(fixture, controllers, block); });
        requireNoDomainWork(trace);
        REQUIRE(controllers.count == 6);
        RealSourceTestSupport::compareTrace(trace, PresetJson::property(expected, "trace"));
    }
}

TEST_CASE("Headless oscillator defaults preserve the original cold and explicit application phases",
          "[oscillator-document][headless][startup][parity]") {
    const auto expected = PresetJson::property(oracle(), "startup");
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    ControllerLog controllers;
    auto* observer = new ControllerObservingVoice(fixture.repo, controllers);
    fixture.source->synth.addVoice(observer);
    auto& owner = *fixture.oscillatorDocument;
    requireEqual(sourceState(*fixture.source), PresetJson::property(expected, "sourceBeforeControls"));
    requireOwnerState(fixture, controllers, PresetJson::property(expected, "controlConstructor"));
    owner.applyStartupDefaults();
    requireOwnerState(fixture, controllers, PresetJson::property(expected, "appliedDefaults"));
    requireEqual(controllers.writeJSON(), PresetJson::property(expected, "startupControllers"));
    owner.applyStartupDefaults();
    REQUIRE(controllers.count == 2);
    controllers.clear();
    REQUIRE(owner.readJSON(owner.writeJSON()));
    requireOwnerState(fixture, controllers, PresetJson::property(expected, "sameDefaultsAppliedAgain"));
    requireEqual(controllers.writeJSON(), PresetJson::property(expected, "repeatedControllers"));
}

TEST_CASE("Headless oscillator codecs preserve every original ordinary payload and dispatch sequence",
          "[oscillator-document][headless][codecs][parity]") {
    const auto cases = PresetJson::property(oracle(), "codecs");
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    fixture.load(HeadlessRealSource::smokeInput());
    ControllerLog controllers;
    fixture.source->synth.addVoice(new ControllerObservingVoice(fixture.repo, controllers));
    auto& owner = *fixture.oscillatorDocument;
    const auto& entries = cases.getDynamicObject()->getProperties();
    REQUIRE(entries.size() == 12);
    for (int index = 0; index < entries.size(); ++index) {
        const auto name = entries.getName(index).toString();
        INFO("original codec=" << name.toStdString());
        for (int parameter = 0; parameter < Owner::numParameters; ++parameter) {
            REQUIRE(owner.setParameter(parameter, 0.5));
        }
        controllers.clear();
        const auto entry = entries.getValueAt(index);
        requireOwnerState(fixture, controllers, PresetJson::property(entry, "before"));
        bool accepted;
        if (name.startsWith("xml/")) {
            const auto request = juce::parseXML(PresetJson::stringProperty(entry, "request"));
            REQUIRE(request != nullptr);
            accepted = owner.readXML(request.get());
        } else {
            accepted = owner.readJSON(PresetJson::property(entry, "request"));
        }
        REQUIRE(accepted == PresetJson::boolProperty(entry, "accepted"));
        requireOwnerState(fixture, controllers, PresetJson::property(entry, "after"));
        requireEqual(controllers.writeJSON(), PresetJson::property(entry, "controllers"));
    }
}

TEST_CASE("Headless normalized filter source matches original at 44100", "[oscillator-document][headless][parity]") {
    requireLive("live/filter/44100");
}

TEST_CASE("Headless normalized filter source matches original at 48000", "[oscillator-document][headless][parity]") {
    requireLive("live/filter/48000");
}

TEST_CASE("Headless normalized unison source matches original at 44100", "[oscillator-document][headless][parity]") {
    requireLive("live/unison/44100");
}

TEST_CASE("Headless normalized unison source matches original at 48000", "[oscillator-document][headless][parity]") {
    requireLive("live/unison/48000");
}

TEST_CASE("Headless missing-value restores match separately captured genuine latest-value source scenes",
          "[oscillator-document][headless][fallback][parity]") {
    const auto reference = oracle();
    for (const char* format : { "json", "xml" }) {
        INFO("fallback format=" << format);
        const String prefix = "fallback/" + String(format) + "/";
        const auto original = PresetJson::property(reference, prefix + "original");
        const auto expected = PresetJson::property(reference, prefix + "approved-equivalent");
        const auto input = PresetJson::property(expected, "input");
        HeadlessRealSource fixture(input);
        fixture.load(input);
        ControllerLog controllers;
        auto* observer = new ControllerObservingVoice(fixture.repo, controllers);
        fixture.source->synth.addVoice(observer);
        RealSourceTestSupport::prepareSource(fixture.repo, 44100.0,
                PresetJson::intProperty(input, "initialModWheel"));
        controllers.clear();
        const auto steps = PresetJson::property(expected, "steps");
        const auto originalSteps = PresetJson::property(original, "steps");
        const auto command = [&](int block) {
            auto& owner = *fixture.oscillatorDocument;
            if (block == 4) {
                REQUIRE(owner.setParameter(Owner::Speed, 0.61));
                REQUIRE(owner.setParameter(Owner::Volume, 0.23));
                requireOwnerState(fixture, controllers, PresetJson::property(steps, "queued"));
            } else if (block == 7) {
                if (String(format) == "xml") {
                    const auto request = juce::parseXML(PresetJson::stringProperty(originalSteps, "request"));
                    REQUIRE(request != nullptr);
                    REQUIRE(owner.readXML(request.get()));
                } else {
                    REQUIRE(owner.readJSON(PresetJson::property(originalSteps, "request")));
                }
                requireOwnerState(fixture, controllers, PresetJson::property(steps, "after-fallback"));
            } else if (block == 12) {
                requireOwnerState(fixture, controllers, PresetJson::property(steps, "after-flush"));
            }
        };
        const auto trace = renderSourceTrace(fixture.repo, controllers, *observer, command,
                [&](int block) { return checkpoint(fixture, controllers, block); });
        requireNoDomainWork(trace);
        const auto expectedTrace = PresetJson::property(expected, "trace");
        REQUIRE(PresetJson::property(expectedTrace, "audio")
                != PresetJson::property(PresetJson::property(original, "trace"), "audio"));
        RealSourceTestSupport::compareTrace(trace, expectedTrace);
    }
}

TEST_CASE("Oscillator snapshots are detached normalized values and projections touch only accepted targets",
          "[oscillator-document][snapshot][commands][lifecycle]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto& owner = *fixture.oscillatorDocument;
    Observations observer;
    auto subscription = owner.subscribe(observer);
    REQUIRE(owner.setParameter(Owner::Volume, 0.23));
    owner.applyStartupDefaults();
    REQUIRE(owner.commandValue(Owner::Volume) == 0.23);
    REQUIRE(fixture.source->getOutputGain() == CycleDsp::outputGain(0.23f));
    REQUIRE(observer.masks == std::vector<unsigned> { 1u << Owner::Volume, 1u << Owner::Octave, 1u << Owner::Speed });
    const auto saved = owner.snapshot();
    REQUIRE(owner.setParameter(Owner::Octave, 1.25));
    REQUIRE(owner.commandValue(Owner::Octave) == 1.25);
    REQUIRE(owner.normalizedValue(Owner::Octave) == 1.0);
    REQUIRE(subscription->parameterValue(Owner::Octave) == 1.25);
    REQUIRE(saved.commandValue(Owner::Octave) == 0.5);
    REQUIRE_FALSE(owner.setParameter(-1, 0.1));
    REQUIRE_FALSE(owner.setParameter(3, 0.1));
    REQUIRE_FALSE(owner.setParameter(Owner::Speed, std::numeric_limits<double>::quiet_NaN()));
    REQUIRE_FALSE(owner.setParameter(Owner::Volume, std::numeric_limits<double>::infinity()));
    REQUIRE(observer.masks.size() == 4);
    juce::WaitableEvent encoded;
    bool encodedWhileHeld;
    std::thread encoder;
    {
        const juce::ScopedLock audio(fixture.source->getLock());
        encoder = std::thread([&] {
            auto json = saved.writeJSON();
            juce::XmlElement xml("Preset");
            saved.writeXML(&xml);
            encoded.signal();
        });
        encodedWhileHeld = encoded.wait(2000);
    }
    encoder.join();
    REQUIRE(encodedWhileHeld);
    for (float seconds : { 1.234f, 0.001f, 1000.f }) {
        owner.setLengthInSeconds(seconds);
        const float unit = CycleDsp::voiceLengthUnitValue(seconds);
        REQUIRE(owner.commandValue(Owner::Speed) == unit);
        REQUIRE(fixture.source->getVoiceLengthSeconds() == float(CycleDsp::voiceLengthSeconds(unit)));
        REQUIRE(observer.masks.back() == 1u << Owner::Speed);
        REQUIRE(observer.deliveries.back() == Delivery::Immediate);
    }
}

TEST_CASE("Oscillator missing values preserve raw accepted commands while saves remain normalized",
          "[oscillator-document][raw-fallback][regression]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto& owner = *fixture.oscillatorDocument;
    owner.applyStartupDefaults();
    ControllerLog controllers;
    fixture.source->synth.addVoice(new ControllerObservingVoice(fixture.repo, controllers));
    Observations publications;
    auto subscription = owner.subscribe(publications);

    SECTION("Raw command followed by missing JSON value") {
        REQUIRE(owner.setParameter(Owner::Octave, 1.25));
        REQUIRE(controllers.count == 1);
        REQUIRE(owner.readJSON(juce::JSON::parse("{\"knobs\":[{},{}]}")));
        REQUIRE(publications.masks == std::vector<unsigned> { 1u << Owner::Octave,
                (1u << Owner::Volume) | (1u << Owner::Octave) });
    }
    SECTION("Raw command followed by missing XML value") {
        REQUIRE(owner.setParameter(Owner::Octave, 1.25));
        REQUIRE(controllers.count == 1);
        const auto request = juce::parseXML(
                "<Preset><OscControls><Knobs><Knob number='1'/></Knobs></OscControls></Preset>");
        REQUIRE(request != nullptr);
        REQUIRE(owner.readXML(request.get()));
        REQUIRE(publications.masks == std::vector<unsigned>(2, 1u << Owner::Octave));
    }
    SECTION("Explicit raw XML value followed by missing duplicate") {
        const auto request = juce::parseXML("<Preset><OscControls><Knobs>"
                "<Knob number='1' value='1.25'/><Knob number='1'/>"
                "</Knobs></OscControls></Preset>");
        REQUIRE(request != nullptr);
        REQUIRE(owner.readXML(request.get()));
        REQUIRE(publications.masks == std::vector<unsigned> { 1u << Owner::Octave });
    }

    REQUIRE(owner.commandValue(Owner::Octave) == 1.25);
    REQUIRE(subscription->parameterValue(Owner::Octave) == 1.25);
    REQUIRE(owner.normalizedValue(Owner::Octave) == 1.0);
    REQUIRE(controllers.count == 2);
    for (int index = 0; index < controllers.count; ++index) {
        REQUIRE(controllers.events[static_cast<size_t>(index)].controller == Synthesizer::OctaveParam);
        REQUIRE(controllers.events[static_cast<size_t>(index)].value == 508);
    }
    REQUIRE(publications.deliveries.back() == Delivery::Immediate);
    const auto saved = PresetJson::property(owner.writeJSON(), "knobs");
    REQUIRE(double(saved[Owner::Octave]) == 1.0);
    juce::XmlElement xml("Preset");
    owner.writeXML(&xml);
    const auto* controls = xml.getChildByName("OscControls");
    REQUIRE(controls != nullptr);
    const auto* knobs = controls->getChildByName("Knobs");
    REQUIRE(knobs != nullptr);
    const auto* octave = knobs->getChildElement(Owner::Octave);
    REQUIRE(octave != nullptr);
    REQUIRE(octave->getDoubleAttribute("value") == 1.0);
    REQUIRE(owner.commandValue(Owner::Octave) == 1.25);
    REQUIRE(controllers.count == 2);
}

TEST_CASE("Oscillator origin exclusion is scoped to one subscriber and restores publish one complete batch",
          "[oscillator-document][origin-publication][regression]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto& owner = *fixture.oscillatorDocument;
    owner.applyStartupDefaults();
    ControllerLog controllers;
    fixture.source->synth.addVoice(new ControllerObservingVoice(fixture.repo, controllers));
    Observations origin;
    Observations peer;
    Observations recording;
    auto originSubscription = owner.subscribe(origin);
    auto peerSubscription = owner.subscribe(peer);
    auto recordingSubscription = owner.subscribe(recording);
    REQUIRE(owner.setParameter(Owner::Speed, 0.61, Delivery::Queued, originSubscription.get()));
    REQUIRE(origin.masks.empty());
    REQUIRE(peer.masks == std::vector<unsigned> { 1u << Owner::Speed });
    REQUIRE(recording.masks == peer.masks);
    REQUIRE(peer.deliveries == std::vector<Delivery> { Delivery::Queued });
    REQUIRE(controllers.count == 1);

    const auto request = juce::parseXML("<Preset><OscControls><Knobs>"
            "<Knob number='0' value='0.23'/><Knob number='2' value='0.21'/>"
            "<Knob number='2' value='0.21'/></Knobs></OscControls></Preset>");
    REQUIRE(request != nullptr);
    REQUIRE(owner.readXML(request.get()));
    const unsigned restored = (1u << Owner::Volume) | (1u << Owner::Speed);
    REQUIRE(origin.masks == std::vector<unsigned> { restored });
    REQUIRE(origin.deliveries == std::vector<Delivery> { Delivery::Immediate });
    REQUIRE(peer.masks == std::vector<unsigned> { 1u << Owner::Speed, restored });
    REQUIRE(recording.masks == peer.masks);
    REQUIRE(peer.deliveries == std::vector<Delivery> { Delivery::Queued, Delivery::Immediate });
    REQUIRE(recording.deliveries == peer.deliveries);
    REQUIRE(controllers.count == 3);
    REQUIRE(owner.commandValue(Owner::Volume) == 0.23);
    REQUIRE(owner.commandValue(Owner::Speed) == 0.21);
}

TEST_CASE("Oscillator commands synchronize publication and notify projections outside the audio gate",
          "[oscillator-document][locking]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto& owner = *fixture.oscillatorDocument;
    juce::WaitableEvent started;
    juce::WaitableEvent completed;
    bool publishedWhileHeld;
    bool commandStarted;
    bool accepted {};
    std::thread command;
    {
        const juce::ScopedLock audio(fixture.source->getLock());
        command = std::thread([&] {
            started.signal();
            accepted = owner.setParameter(Owner::Volume, 0.23);
            completed.signal();
        });
        commandStarted = started.wait(2000);
        publishedWhileHeld = completed.wait(100);
    }
    command.join();
    REQUIRE(commandStarted);
    REQUIRE_FALSE(publishedWhileHeld);
    REQUIRE(accepted);
    REQUIRE(owner.commandValue(Owner::Volume) == 0.23);
    struct GateObserver : Owner::Listener {
        explicit GateObserver(juce::CriticalSection& gate) : gate(gate) {
        }
        void oscillatorChanged(unsigned, Delivery) override {
            std::thread probe([&] {
                available = gate.tryEnter();
                if (available) {
                    gate.exit();
                }
            });
            probe.join();
        }
        bool available {};
        juce::CriticalSection& gate;
    } observer(fixture.source->getLock());
    auto subscription = owner.subscribe(observer);
    REQUIRE(owner.setParameter(Owner::Speed, 0.61));
    REQUIRE(observer.available);
}

TEST_CASE("Oscillator commands perform no model or preparation work as unrelated guides grow",
          "[oscillator-document][complexity]") {
    REQUIRE(MeshOperationDiagnostics::enabled());
    for (int extra : { 0, 64 }) {
        HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
        fixture.load(HeadlessRealSource::smokeInput());
        for (int index = 0; index < extra; ++index) {
            fixture.library.addLayer(LayerGroups::GroupGuideCurve);
        }
        fixture.guides->prepareAllTables();
        RealSourceTestSupport::prepareSource(fixture.repo, 44100.0, RealSourceTestSupport::initialModWheel);
        ControllerLog controllers;
        fixture.source->synth.addVoice(new ControllerObservingVoice(fixture.repo, controllers));
        juce::AudioSampleBuffer audio(2, RealSourceTestSupport::blockSize);
        juce::MidiBuffer midi;
        midi.addEvent(juce::MidiMessage::noteOn(1, 60, 0.75f), 17);
        fixture.source->processBlock(audio, midi);
        midi.clear();
        const auto before = MeshOperationDiagnostics::counts();
        const auto reads = Mesh::getJsonReadCount();
        const auto fills = fixture.guides->preparationCount();
        const auto bakes = fixture.guides->waveformPreparationCount();
        for (double target : { 0.21, 0.58 }) {
            REQUIRE(fixture.oscillatorDocument->setParameter(Owner::Speed, target));
            REQUIRE(fixture.oscillatorDocument->setParameter(Owner::Volume, target));
            REQUIRE(fixture.oscillatorDocument->setParameter(Owner::Octave, target));
            fixture.source->processBlock(audio, midi);
        }
        fixture.oscillatorDocument->setLengthInSeconds(1.234f);
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
        REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == before.jsonWrites);
        REQUIRE(after.xmlWrites == before.xmlWrites);
        REQUIRE(Mesh::getJsonReadCount() == reads);
        REQUIRE(fixture.guides->preparationCount() == fills);
        REQUIRE(fixture.guides->waveformPreparationCount() == bakes);
        REQUIRE(controllers.count == 4);
    }
}

TEST_CASE("Oscillator ordered binding and scoped projections survive either teardown order",
          "[oscillator-document][binding][lifecycle]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    auto& owner = *fixture.oscillatorDocument;
    const auto preset = PresetJson::property(fixture.document.exportPresetJSON(), "preset");
    const auto& names = preset.getDynamicObject()->getProperties();
    REQUIRE(names.getName(1) == juce::Identifier("meshLibrary"));
    REQUIRE(names.getName(2) == juce::Identifier("oscControls"));
    REQUIRE(names.getName(3) == juce::Identifier("settings"));
    REQUIRE(fixture.document.exportSavableJSON("CycleOscillatorDocument").isVoid());
    Observations observer;
    auto subscription = owner.subscribe(observer);
    REQUIRE(owner.setParameter(Owner::Volume, 0.23));
    REQUIRE(observer.masks.size() == 1);
    SECTION("Projection releases first") {
        subscription.reset();
        REQUIRE(owner.setParameter(Owner::Volume, 0.42));
        REQUIRE(observer.masks.size() == 1);
        owner.detach();
        owner.detach();
    }
    SECTION("Owner releases first") {
        fixture.oscillatorDocument.reset();
        REQUIRE(subscription->parameterValue(Owner::Volume) == 0.0);
        subscription.reset();
    }
    REQUIRE(RealSourceTestSupport::section(fixture.document.exportPresetJSON(), "oscControls").isVoid());
    REQUIRE(fixture.document.exportSavableJSON("OscControlPanel").isVoid());
}

#ifndef CYCLE_OSCILLATOR_HEADLESS
TEST_CASE("Oscillator view creation recreation and queued projections never command the source",
          "[oscillator-document][projection][lifecycle]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<Owner>("CycleOscillatorDocument");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& panel = repo.get<OscControlPanel>("OscControlPanel");
    ControllerLog controllers;
    source.synth.addVoice(new ControllerObservingVoice(repo, controllers));
    auto& group = panel.getParamGroup();
    auto* volume = group.getKnob<juce::Slider>(Owner::Volume);
    auto* speed = group.getKnob<juce::Slider>(Owner::Speed);
    REQUIRE(owner.setParameter(Owner::Volume, 0.23));
    REQUIRE(owner.setParameter(Owner::Speed, 0.61));
    REQUIRE(volume->getValue() == 0.5);
    REQUIRE(speed->getValue() == 0.5);
    owner.setLengthInSeconds(1.234f);
    REQUIRE(speed->getValue() == CycleDsp::voiceLengthUnitValue(1.234f));
    REQUIRE(volume->getValue() == 0.5);
    REQUIRE(controllers.count == 1);
    {
        OscControlPanel recreated(&repo);
        recreated.init();
        REQUIRE(recreated.getParamGroup().getKnob<juce::Slider>(Owner::Volume)->getValue() == 0.23);
        REQUIRE(controllers.count == 1);
        REQUIRE(owner.setParameter(Owner::Volume, 0.42));
    }
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(volume->getValue() == 0.42);
    REQUIRE(speed->getValue() == CycleDsp::voiceLengthUnitValue(1.234f));
    REQUIRE(controllers.count == 1);
}

TEST_CASE("Original oscillator ParameterGroup publishes immediate and queued edits to peer projections",
          "[oscillator-document][projection][peer-publication][regression]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<Owner>("CycleOscillatorDocument");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& original = repo.get<OscControlPanel>("OscControlPanel");
    OscControlPanel peer(&repo);
    peer.init();
    ControllerLog controllers;
    source.synth.addVoice(new ControllerObservingVoice(repo, controllers));
    struct RecordingListener : Owner::Listener {
        struct Event {
            unsigned touched;
            Delivery delivery;
            double volume;
            double speed;
            int controllers;
            bool outsideAudioGate;
        };

        RecordingListener(Owner& owner, SynthAudioSource& source, const ControllerLog& controllers) :
                owner       (owner)
            ,   source      (source)
            ,   controllers (controllers) {
        }

        void oscillatorChanged(unsigned touched, Delivery delivery) override {
            bool outsideAudioGate {};
            std::thread probe([&] {
                outsideAudioGate = source.getLock().tryEnter();
                if (outsideAudioGate) {
                    source.getLock().exit();
                }
            });
            probe.join();
            const auto snapshot = owner.snapshot();
            events.push_back({ touched, delivery, snapshot.commandValue(Owner::Volume),
                    snapshot.commandValue(Owner::Speed), controllers.count, outsideAudioGate });
        }

        Owner& owner;
        SynthAudioSource& source;
        const ControllerLog& controllers;
        std::vector<Event> events;
    } recording(owner, source, controllers);
    auto subscription = owner.subscribe(recording);
    auto& parameters = original.getParamGroup();
    auto& peerParameters = peer.getParamGroup();
    auto* volume = parameters.getKnob<juce::Slider>(Owner::Volume);
    auto* speed = parameters.getKnob<juce::Slider>(Owner::Speed);
    auto* peerVolume = peerParameters.getKnob<juce::Slider>(Owner::Volume);
    auto* peerSpeed = peerParameters.getKnob<juce::Slider>(Owner::Speed);

    auto requireLatestSave = [&](double expectedVolume, double expectedSpeed) {
        for (auto* panel : { &original, &peer }) {
            const auto saved = PresetJson::property(panel->writeJSON(), "knobs");
            REQUIRE(double(saved[Owner::Volume]) == expectedVolume);
            REQUIRE(double(saved[Owner::Speed]) == expectedSpeed);
            REQUIRE(panel->getParamGroup().getKnobValue(Owner::Volume) == expectedVolume);
            REQUIRE(panel->getParamGroup().getKnobValue(Owner::Speed) == expectedSpeed);
        }
    };
    auto requirePublication = [&](size_t count, unsigned touched, double expectedVolume,
                                  double expectedSpeed, int expectedControllers, Delivery delivery) {
        REQUIRE(recording.events.size() == count);
        const auto& event = recording.events.back();
        REQUIRE(event.touched == touched);
        REQUIRE(event.delivery == delivery);
        REQUIRE(event.volume == expectedVolume);
        REQUIRE(event.speed == expectedSpeed);
        REQUIRE(event.controllers == expectedControllers);
        REQUIRE(event.outsideAudioGate);
        REQUIRE(controllers.count == expectedControllers);
        requireLatestSave(expectedVolume, expectedSpeed);
    };

    parameters.setKnobValue(Owner::Volume, 0.23, false, true);
    REQUIRE(volume->getValue() == 0.5);
    REQUIRE(peerVolume->getValue() == 0.5);
    requirePublication(1, 1u << Owner::Volume, 0.23, 0.5, 0, Delivery::Queued);

    parameters.setKnobValue(Owner::Speed, 0.21, false, false);
    REQUIRE(speed->getValue() == 0.21);
    REQUIRE(peerSpeed->getValue() == 0.5);
    REQUIRE(volume->getValue() == 0.5);
    REQUIRE(peerVolume->getValue() == 0.5);
    requirePublication(2, 1u << Owner::Speed, 0.23, 0.21, 1, Delivery::Queued);

    const float sampleUnit = CycleDsp::voiceLengthUnitValue(1.234f);
    owner.setLengthInSeconds(1.234f);
    REQUIRE(speed->getValue() == sampleUnit);
    REQUIRE(peerSpeed->getValue() == sampleUnit);
    REQUIRE(volume->getValue() == 0.5);
    REQUIRE(peerVolume->getValue() == 0.5);
    requirePublication(3, 1u << Owner::Speed, 0.23, sampleUnit, 1, Delivery::Immediate);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(speed->getValue() == sampleUnit);
    REQUIRE(peerSpeed->getValue() == sampleUnit);
    REQUIRE(volume->getValue() == 0.23);
    REQUIRE(peerVolume->getValue() == 0.23);
    REQUIRE(controllers.count == 1);
    REQUIRE(recording.events.size() == 3);

    parameters.setKnobValue(Owner::Volume, 0.42, false, true);
    parameters.setKnobValue(Owner::Speed, 0.61, false, true);
    requirePublication(5, 1u << Owner::Speed, 0.42, 0.61, 2, Delivery::Queued);
    REQUIRE(speed->getValue() == sampleUnit);
    REQUIRE(peerSpeed->getValue() == sampleUnit);
    REQUIRE(volume->getValue() == 0.23);
    REQUIRE(peerVolume->getValue() == 0.23);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(speed->getValue() == 0.61);
    REQUIRE(peerSpeed->getValue() == 0.61);
    REQUIRE(volume->getValue() == 0.42);
    REQUIRE(peerVolume->getValue() == 0.42);
    REQUIRE(controllers.count == 2);
    REQUIRE(recording.events.size() == 5);

    parameters.setKnobValue(Owner::Volume, 0.23, false, true);
    parameters.setKnobValue(Owner::Speed, 0.61, false, true);
    requirePublication(7, 1u << Owner::Speed, 0.23, 0.61, 3, Delivery::Queued);
    parameters.setKnobValue(Owner::Speed, 0.58, false, false);
    REQUIRE(speed->getValue() == 0.58);
    REQUIRE(peerSpeed->getValue() == 0.61);
    REQUIRE(volume->getValue() == 0.42);
    REQUIRE(peerVolume->getValue() == 0.42);
    requirePublication(8, 1u << Owner::Speed, 0.23, 0.58, 4, Delivery::Queued);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(speed->getValue() == 0.58);
    REQUIRE(peerSpeed->getValue() == 0.58);
    REQUIRE(volume->getValue() == 0.23);
    REQUIRE(peerVolume->getValue() == 0.23);
    REQUIRE(controllers.count == 4);
    REQUIRE(recording.events.size() == 8);
    const int saturation = repo.get<AppConstants>("AppConstants").getAppConstant(Constants::ControllerValueSaturation);
    const float expectedUnits[] { 0.21f, 0.61f, 0.61f, 0.58f };
    for (int index = 0; index < controllers.count; ++index) {
        const auto& event = controllers.events[static_cast<size_t>(index)];
        const float target = float(CycleDsp::voiceLengthSeconds(expectedUnits[index]));
        REQUIRE(event.controller == Synthesizer::SpeedParam);
        REQUIRE(event.value == juce::roundToInt(saturation * target));
        REQUIRE(event.lengthAtDispatch == target);
    }
}

TEST_CASE("Oscillator pending projection tolerates owner-first destruction without a dangling value source",
          "[oscillator-document][projection][lifecycle]") {
    HeadlessRealSource fixture(HeadlessRealSource::smokeInput());
    fixture.oscillatorDocument->applyStartupDefaults();
    OscControlPanel panel(&fixture.repo);
    panel.init();
    ControllerLog controllers;
    fixture.source->synth.addVoice(new ControllerObservingVoice(fixture.repo, controllers));
    REQUIRE(fixture.oscillatorDocument->setParameter(Owner::Speed, 0.61));
    REQUIRE(controllers.count == 1);
    fixture.oscillatorDocument.reset();
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(controllers.count == 1);
    REQUIRE_FALSE(panel.updateDsp(Owner::Speed, 0.42, false));
    REQUIRE(panel.writeJSON().isVoid());
}
#endif
