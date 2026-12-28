#include <atomic>
#include <cstdlib>
#include <cstring>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Settings.h>
#include <Audio/AudioHub.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/MorphDocumentTrace.h"
#include "Support/OscillatorDocumentTrace.h"
#include "../CycleEngineBootstrap.h"
#include "../CycleLayerGroups.h"
#include "../../Util/CycleEnums.h"
#include "../CycleMorphDocument.h"
#include "../../Audio/AudioSourceRepo.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Audio/WavAudioSource.h"

#if !CYCLE_MORPH_HEADLESS
#include "Support/CycleTestHarness.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/Morphing/CubeDisplay.h"
#include "../CycleTour.h"
#endif

static_assert(!std::is_base_of_v<juce::Component, CycleMorphDocument>);
static_assert(!std::is_base_of_v<juce::AsyncUpdater, CycleMorphDocument>);

extern "C" void amaranthMorphProofPhase(const char* name);
#if CYCLE_MORPH_HEADLESS
extern "C" {
  #if defined(__GNUC__)
    __attribute__((noinline))
  #endif
    void amaranthMorphProofPhase(const char* name) {
        juce::ignoreUnused(name);
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }
}
#endif

namespace {
    using MorphDocumentTestSupport::RouteRecorder;

    void requireEqual(const juce::var& actual, const juce::var& expected) {
        REQUIRE(juce::JSON::toString(actual) == juce::JSON::toString(expected));
    }

    juce::var original() {
        const char* path = std::getenv("AMARANTH_MORPH_DOCUMENT_REFERENCE");
        if (path == nullptr) {
            SKIP("Supply the immutable pre-extraction morph corpus");
        }
        auto result = juce::JSON::parse(juce::File(juce::String::fromUTF8(path)));
        REQUIRE(result.getDynamicObject() != nullptr);
        return result;
    }

    void requireHeadless() {
      #if CYCLE_MORPH_HEADLESS
        REQUIRE(juce::JUCEApplicationBase::getInstance() == nullptr);
      #endif
    }

    struct Engine {
        Engine(int salt = 0) {
            requireHeadless();
            engine.initialiseCold(salt);
            engine.audioSource().synth.handleController(1, Synthesizer::ModWheel, 32);
        }
        ColdBootstrapProof::PrivateHome home;
        CycleEngineBootstrap engine;
    };

    class Changes final : public CycleMorphDocument::Listener {
    public:
        void morphChanged(const CycleMorphDocument::Change& change) override {
            last = change.snapshot;
            quietControl = change.quietControl;
            fromRestore = change.fromRestore;
            ++count;
        }
        int count {};
        CycleMorphDocument::Snapshot last;
        bool quietControl {};
        bool fromRestore {};
    };

    void requireState(CycleMorphDocument& document, const juce::var& state) {
        requireEqual(document.writeJSON(), state["saved"]);
        juce::XmlElement xml("Preset");
        document.writeXML(&xml);
        REQUIRE(xml.toString() == state["xml"].toString());
        requireEqual(MorphDocumentTestSupport::positionState(document.getMorphPosition()), state["position"]);
        requireEqual(MorphDocumentTestSupport::positionState(document.getOffsetPosition(false)), state["offsetWithoutDepths"]);
        requireEqual(MorphDocumentTestSupport::positionState(document.getOffsetPosition(true)), state["offsetWithDepths"]);
    }

    void requireSamplePositions(const juce::var& actual, const juce::var& expected) {
        REQUIRE(actual.getArray() != nullptr);
        REQUIRE(expected.getArray() != nullptr);
        REQUIRE(actual.getArray()->size() == expected.getArray()->size());
        for (int index = 0; index < actual.getArray()->size(); ++index) {
            const auto& sample = (*actual.getArray())[index];
            const auto& old = (*expected.getArray())[index];
            for (const char* key : { "midi", "velocity", "position", "frames", "sampleRate", "current" }) {
                requireEqual(sample[key], old[key]);
            }
            // Production bootstrap configures real wave-pitch layer ownership; the old UI harness did not.
            REQUIRE(int(sample["meshLayer"]) == index);
            REQUIRE(int(old["meshLayer"]) == -1);
        }
    }

    void loadRoot(Document& document, const juce::var& root) {
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream compressor(&compressed, 5);
            REQUIRE(compressor.writeText(juce::JSON::toString(root), false, false, nullptr));
        }
        juce::MemoryInputStream stream(compressed.getData(), compressed.getDataSize(), false);
        REQUIRE(document.open(&stream));
    }
}

TEST_CASE("Owned cold morph is the live production positioner and preserves original initialized defaults",
          "[cycle][morph-document][cold]") {
    Engine fixture;
    auto& engine = fixture.engine;
    auto& morph = engine.morphDocument();
    REQUIRE(&engine.repository().getMorphPosition() == &morph);
    REQUIRE(engine.audioSource().synth.getNumVoices() == 12);
    REQUIRE(engine.repository().get<AudioHub>("AudioHub").getAudioSourceProcessor() == nullptr);
    REQUIRE(morph.getYellow() == 0.f);
    REQUIRE(morph.pan() == 0.5);
    auto& settings = engine.repository().get<Settings>("Settings");
    morph.setPrimaryDimension(Vertex::Blue);
    morph.setLinked(Vertex::Red, false);
    morph.setRangeEnabled(Vertex::Red, true);
    REQUIRE(settings.getGlobalSetting(AppSettings::CurrentMorphAxis) == Vertex::Blue);
    REQUIRE(settings.getGlobalSetting(AppSettings::LinkRed) == 0);
    REQUIRE(settings.getGlobalSetting(AppSettings::UseRedDepth) == 1);
    REQUIRE(morph.getPrimaryDimension() == Vertex::Blue);
    REQUIRE(morph.usesLineDepthFor(Vertex::Red));
    morph.setValue(Vertex::Time, 0.83);
    REQUIRE(engine.repository().getMorphPosition().getYellow() == 0.83f);
    requireHeadless();
}

TEST_CASE("Morph snapshots subscriptions origin exclusion and owner first teardown retain detached values",
          "[cycle][morph-document][lifecycle]") {
    Engine fixture;
    auto& repo = fixture.engine.repository();
    auto owner = std::make_unique<CycleMorphDocument>(&repo, repo.get<Document>("Document"),
            repo.get<Settings>("Settings"), repo.get<ModulationService>("ModulationService"));
    Changes first;
    Changes peer;
    auto origin = owner->subscribe(first);
    auto subscription = owner->subscribe(peer);
    REQUIRE(owner->setValue(Vertex::Blue, 0.371234567891, origin.get()));
    REQUIRE(first.count == 0);
    REQUIRE(peer.count == 1);
    const auto saved = owner->snapshot();
    owner->applyStartupDefaults();
    REQUIRE(owner->commandValue(Vertex::Blue) == 0.371234567891);
    REQUIRE(owner->pan() == 0.5);
    owner->setValue(Vertex::Blue, 0.81);
    REQUIRE(saved.value(Vertex::Blue) == 0.371234567891);
    REQUIRE(peer.last.value(Vertex::Blue) == 0.81);
    owner.reset();
    origin.reset();
    subscription.reset();
    REQUIRE(saved.value(Vertex::Blue) == 0.371234567891);
    requireHeadless();
}

TEST_CASE("Morph publication releases its gate before callbacks and callback snapshots remain detached",
          "[cycle][morph-document][publication]") {
    Engine fixture;
    auto& owner = fixture.engine.morphDocument();
    struct Probe final : CycleMorphDocument::Listener {
        explicit Probe(CycleMorphDocument& owner) : owner(owner) {
        }
        void morphChanged(const CycleMorphDocument::Change& change) override {
            published = change.snapshot;
            worker = std::thread([this] {
                observed = owner.snapshot();
                finished.signal();
            });
            availableDuringCallback = finished.wait(2000);
        }
        CycleMorphDocument& owner;
        CycleMorphDocument::Snapshot published;
        CycleMorphDocument::Snapshot observed;
        juce::WaitableEvent finished;
        std::thread worker;
        bool availableDuringCallback {};
    } probe(owner);
    auto subscription = owner.subscribe(probe);
    REQUIRE(owner.setValue(Vertex::Blue, 0.371234567891));
    probe.worker.join();
    REQUIRE(probe.availableDuringCallback);
    REQUIRE(probe.observed.value(Vertex::Blue) == 0.371234567891);
    subscription.reset();
    owner.setValue(Vertex::Blue, 0.82);
    REQUIRE(probe.published.value(Vertex::Blue) == 0.371234567891);
    requireHeadless();
}

TEST_CASE("Deferred morph publication survives origin teardown and retires with its real headless owner",
          "[cycle][morph-document][publication][lifecycle]") {
  #if CYCLE_MORPH_HEADLESS
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == nullptr);
  #endif
    ColdBootstrapProof::PrivateHome home;
    auto engine = std::make_unique<CycleEngineBootstrap>();
    engine->initialiseCold(0);
    struct Queue final : CycleMorphDocument::PublicationScheduler {
        void post(CycleMorphDocument::Publication publication) override {
            pending.push_back(std::move(publication));
        }
        std::vector<CycleMorphDocument::Publication> pending;
    } queue;
    Changes origin;
    Changes peer;
    auto token = engine->morphDocument().subscribe(origin, &queue);
    auto subscription = engine->morphDocument().subscribe(peer);
    REQUIRE(engine->morphDocument().setValue(Vertex::Blue, 0.41, token.get()));
    REQUIRE(engine->morphDocument().commandValue(Vertex::Blue) == 0.41);
    REQUIRE(queue.pending.size() == 1);
    REQUIRE(peer.count == 0);
    token.reset();
    queue.pending.front().deliver();
    REQUIRE(peer.count == 1);
    REQUIRE(origin.count == 0);
    token = engine->morphDocument().subscribe(origin, &queue);
    REQUIRE(engine->morphDocument().setValue(Vertex::Blue, 0.82, token.get()));
    REQUIRE(queue.pending.size() == 2);
    engine.reset();
    queue.pending.back().deliver();
    token.reset();
    subscription.reset();
    REQUIRE(peer.count == 1);
  #if CYCLE_MORPH_HEADLESS
    REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == nullptr);
  #endif
}

TEST_CASE("Morph ordinary codecs migrations and target current offsets equal genuine old output",
          "[cycle][morph-document][frozen]") {
    const auto corpus = original();
    Engine fixture;
    auto& morph = fixture.engine.morphDocument();
    requireState(morph, corpus["defaults"]["initialized"]);
    const auto& codecs = corpus["codecs"].getDynamicObject()->getProperties();
    for (const auto& entry : codecs) {
        if (entry.name.toString() == "document/missing-section") {
            continue;
        }
        INFO(entry.name.toString());
        REQUIRE(morph.readJSON(entry.value["before"]["saved"]));
        bool accepted;
        if (entry.name.toString().startsWith("xml/")) {
            const auto xml = juce::parseXML(entry.value["request"].toString());
            REQUIRE(xml != nullptr);
            accepted = morph.readXML(xml.get());
        } else {
            accepted = morph.readJSON(entry.value["request"]);
        }
        REQUIRE(accepted == bool(entry.value["accepted"]));
        requireState(morph, entry.value["after"]);
    }
    const auto& migrations = corpus["migrations"].getDynamicObject()->getProperties();
    for (const auto& entry : migrations) {
        REQUIRE(morph.readJSON(entry.value["directXML"]["saved"]));
        requireState(morph, entry.value["directXML"]);
        REQUIRE(morph.readJSON(corpus["codecs"]["json/empty"]["before"]["saved"]));
        REQUIRE(morph.readJSON(entry.value["migratedSection"]));
        requireState(morph, entry.value["migratedJSON"]);
    }
    for (const auto& entry : corpus["positions-depths"].getDynamicObject()->getProperties()) {
        INFO(entry.name.toString());
        REQUIRE(morph.readJSON(entry.value["saved"]));
        requireState(morph, entry.value);
    }
    requireHeadless();
}

TEST_CASE("Quiet control acceptance retains origin publication and never delivers live Blue",
          "[cycle][morph-document][quiet-control]") {
    Engine fixture;
    auto& owner = fixture.engine.morphDocument();
    auto& repo = fixture.engine.repository();
    auto& source = fixture.engine.audioSource();
    auto& modulation = repo.get<ModulationService>("ModulationService");
    RouteRecorder routes(source);
    modulation.bindSink(routes, source.getLock());
    modulation.addInput(ModulationService::ModWheel);
    modulation.addDestination(ModulationService::TimeSurfId);
    modulation.setMapping(ModulationService::ModWheel, ModulationService::TimeSurfId, ModulationService::BlueDim);
    struct Queue final : CycleMorphDocument::PublicationScheduler {
        void post(CycleMorphDocument::Publication publication) override {
            pending.push_back(std::move(publication));
        }
        std::vector<CycleMorphDocument::Publication> pending;
    } queue;
    Changes origin;
    Changes peer;
    auto token = owner.subscribe(origin, &queue);
    auto subscription = owner.subscribe(peer);
    const auto feedback = modulation.feedback().blue.generation;
    const auto routeCount = routes.count;
    REQUIRE(owner.acceptControlValue(Vertex::Blue, 0.371234567891, token.get()));
    REQUIRE(owner.acceptControlValue(Vertex::Blue, 0.64, token.get()));
    REQUIRE(owner.acceptControlValue(CycleMorphDocument::panDimension, 0.73, token.get()));
    REQUIRE(owner.commandValue(Vertex::Blue) == 0.64);
    REQUIRE(owner.getBlue() == float(0.64));
    REQUIRE(owner.pan() == 0.73);
    REQUIRE(queue.pending.size() == 3);
    REQUIRE(origin.count == 0);
    REQUIRE(peer.count == 0);
    REQUIRE(routes.count == routeCount);
    REQUIRE(modulation.feedback().blue.generation == feedback);
    token.reset();
    for (const auto& publication : queue.pending) {
        publication.deliver();
        REQUIRE(peer.quietControl);
        REQUIRE_FALSE(peer.fromRestore);
    }
    REQUIRE(origin.count == 0);
    REQUIRE(peer.count == 3);
    REQUIRE(peer.last.value(Vertex::Blue) == 0.64);
    REQUIRE(peer.last.values[3] == 0.73);
    REQUIRE(routes.count == routeCount);
    REQUIRE(owner.setValue(Vertex::Red, 0.24));
    REQUIRE_FALSE(peer.quietControl);
    REQUIRE_FALSE(peer.fromRestore);
    REQUIRE(owner.readJSON(juce::JSON::parse("{}")));
    REQUIRE_FALSE(peer.quietControl);
    REQUIRE(peer.fromRestore);
    modulation.bindSink(source, source.getLock());
}

TEST_CASE("Morph sparse restores keep accepted model doubles while serialization keeps original JSON precision",
          "[cycle][morph-document][authority]") {
    Engine fixture;
    auto& morph = fixture.engine.morphDocument();
    constexpr double value = 0.371234567891;
    morph.setValue(Vertex::Blue, value);
    morph.setPan(value);
    for (bool xml : { false, true }) {
        if (xml) {
            juce::XmlElement root("Preset");
            root.createNewChildElement("MorphPanel");
            REQUIRE(morph.readXML(&root));
        } else {
            REQUIRE(morph.readJSON(juce::JSON::parse("{\"position\":{}}")));
        }
        REQUIRE(morph.commandValue(Vertex::Blue) == value);
        REQUIRE(morph.pan() == value);
        REQUIRE(double(morph.writeJSON()["position"]["blue"]) == double(float(value)));
        juce::XmlElement root("Preset");
        morph.writeXML(&root);
        REQUIRE(root.getChildByName("MorphPanel")->getDoubleAttribute("blue") == value);
    }
    requireHeadless();
}

TEST_CASE("Live morph movement and atomic Yellow reads do not copy serialize prepare or invoke listeners on read",
          "[cycle][morph-document][complexity]") {
    REQUIRE(MeshOperationDiagnostics::enabled());
    Engine fixture;
    auto& morph = fixture.engine.morphDocument();
    auto& repo = fixture.engine.repository();
    Changes changes;
    auto subscription = morph.subscribe(changes);
    for (int extra : { 0, 64 }) {
        for (int index = 0; index < extra; ++index) {
            repo.get<MeshLibrary>("MeshLibrary").addLayer(LayerGroups::GroupGuideCurve);
        }
        const auto before = MorphDocumentTestSupport::workState(repo);
        morph.updateModPosition(Vertex::Blue, 0.21f);
        morph.updateModPosition(Vertex::Blue, 0.64f);
        morph.updateModPosition(Vertex::Blue, 0.64f);
        const int notifications = changes.count;
        std::atomic<bool> started { false };
        bool legal = true;
        std::thread reader([&] {
            started.store(true, std::memory_order_release);
            for (int index = 0; index < 20000; ++index) {
                const float yellow = morph.getYellow();
                legal = legal && yellow >= 0.f && yellow <= 1.f;
            }
        });
        while (!started.load(std::memory_order_acquire)) {
            std::this_thread::yield();
        }
        for (int index = 0; index < 100; ++index) {
            morph.setValue(Vertex::Time, (index & 1) ? 0.17 : 0.83);
        }
        reader.join();
        REQUIRE(legal);
        REQUIRE(changes.count == notifications + 100);
        const auto work = MorphDocumentTestSupport::workDifference(before, MorphDocumentTestSupport::workState(repo));
        for (const auto& field : work.getDynamicObject()->getProperties()) {
            REQUIRE(int(field.value) == 0);
        }
    }
    requireHeadless();
}

TEST_CASE("Owned production cold source preserves every frozen real processBlock morph audio trace",
          "[cycle][morph-document][source-parity]") {
    const auto corpus = original();
    // Genuine Reverb retains its event-timer lifecycle; an event service is not a Cycle presentation host.
    juce::ScopedJuceInitialiser_GUI events;
    auto captured = PresetJson::object();
    for (const char* name : { "audio/filter/44100", "audio/filter/48000", "audio/unison/44100", "audio/unison/48000" }) {
        INFO(name);
        const auto expected = corpus[name];
        const auto input = expected["input"];
        Engine fixture { int(input["sourceSeedSalt"]) };
        auto& engine = fixture.engine;
        auto& repo = engine.repository();
        auto& source = engine.audioSource();
        auto& morph = engine.morphDocument();
        auto& modulation = repo.get<ModulationService>("ModulationService");
        loadRoot(repo.get<Document>("Document"), input["root"]);
        if (input["profile"].toString() == "unison") {
            auto& layers = repo.get<OscillatorLayerState>("OscillatorLayerState");
            for (int group : { LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                for (int index = 0; index < layers.layerCount(group); ++index) {
                    layers.setActive(group, index, false);
                }
            }
            source.getUnison().setEnabled(true);
            source.getUnison().setParameter(Unison::Order, 0.25, 0);
            source.getUnison().audioThreadUpdate();
        }
        RealSourceTestSupport::prepareSource(repo, double(input["sampleRate"]), 32);
        RouteRecorder routes(source);
        modulation.bindSink(routes, source.getLock());
        OscillatorDocumentTestSupport::ControllerLog controllers;
        auto* observer = new OscillatorDocumentTestSupport::ControllerObservingVoice(repo, controllers);
        source.synth.addVoice(observer);
        const auto command = [&](int block) {
            routes.phase = block;
            if (block == 4) {
                morph.setValue(Vertex::Blue, 0.41f);
            } else if (block == 7 || block == 9) {
                morph.updateModPosition(Vertex::Blue, 0.73f);
            } else if (block == 24) {
                morph.setValue(Vertex::Blue, 0.19f);
            } else if (block == 40) {
                morph.updateModPosition(Vertex::Blue, 0.31f);
            }
        };
        const auto checkpoint = [&](int block) {
            auto state = PresetJson::object();
            state->setProperty("block", block);
            state->setProperty("morph", morph.writeJSON());
            state->setProperty("routeCount", routes.count);
            state->setProperty("feedback", MorphDocumentTestSupport::feedbackState(modulation.feedback()));
            state->setProperty("source", OscillatorDocumentTestSupport::sourceState(source));
            return PresetJson::toVar(state);
        };
        const auto actual = OscillatorDocumentTestSupport::renderSourceTrace(repo, controllers, *observer, command, checkpoint);
        modulation.bindSink(source, source.getLock());
        RealSourceTestSupport::compareTrace(actual, expected["trace"]);
        requireEqual(routes.writeJSON(), expected["routes"]);
        captured->setProperty(name, actual);
        requireHeadless();
    }
    if (const char* output = std::getenv("AMARANTH_MORPH_DOCUMENT_NATIVE_OUTPUT")) {
        const juce::File file(juce::String::fromUTF8(output));
        REQUIRE(file.replaceWithText(juce::JSON::toString(PresetJson::toVar(captured))));
    }
}

TEST_CASE("Owned live morph drives genuine sample insertion ranges and wave pending playback positions",
          "[cycle][morph-document][samples]") {
    const auto corpus = original();
    Engine fixture;
    auto& engine = fixture.engine;
    auto& repo = engine.repository();
    auto& morph = engine.morphDocument();
    auto& samples = repo.get<Multisample>("Multisample");
    const auto wave = juce::File(juce::String::fromUTF8(std::getenv("HOME"))).getChildFile("morph-native-input.wav");
    {
        juce::AudioBuffer<float> audio(1, 8192);
        Buffer<float>(audio, 0).set(0.25f);
        juce::WavAudioFormat format;
        auto stream = wave.createOutputStream();
        REQUIRE(stream != nullptr);
        std::unique_ptr<juce::AudioFormatWriter> writer(
                format.createWriterFor(stream.release(), 44100.0, 1, 16, {}, 0));
        REQUIRE(writer != nullptr);
        REQUIRE(writer->writeFromAudioSampleBuffer(audio, 0, 8192));
    }
    for (int mask = 0; mask < 8; ++mask) {
        samples.clear();
        const auto expected = PresetJson::property(corpus["multisample-ranges"], juce::String(mask));
        REQUIRE(morph.readJSON(expected["insertionFacts"]["saved"]));
        const auto phase = "range-mask-" + juce::String(mask);
        amaranthMorphProofPhase(phase.toRawUTF8());
        REQUIRE(samples.addSample(wave, 60) != nullptr);
        requireSamplePositions(MorphDocumentTestSupport::sampleState(samples), expected["publicAddSampleResult"]);
    }
    amaranthMorphProofPhase("ranges-complete");
    auto* wav = repo.get<AudioSourceRepo>("AudioSourceRepo").getWavAudioSource().get();
    REQUIRE(wav != nullptr);
    wav->prepareToPlay(64, 44100.0);
    MorphDocumentTestSupport::PositionReads reads(morph);
    repo.setMorphPositioner(&reads);
    struct RestorePositioner {
        SingletonRepo& repo;
        MorphPositioner& owner;
        ~RestorePositioner() { repo.setMorphPositioner(&owner); }
    } restore { repo, morph };
    for (int count : { 1, 16 }) {
        juce::Array<juce::var> encoded;
        for (int index = 0; index < count; ++index) {
            auto sample = PresetJson::object();
            sample->setProperty("path", wave.getFullPathName());
            sample->setProperty("fundNote", 60);
            sample->setProperty("midiStart", 20 + index * 3);
            sample->setProperty("midiEnd", 23 + index * 3);
            sample->setProperty("velStart", 0.0);
            sample->setProperty("velEnd", 1.0);
            encoded.add(PresetJson::toVar(sample));
        }
        auto root = PresetJson::object();
        root->setProperty("samples", encoded);
        REQUIRE(samples.readJSON(PresetJson::toVar(root)));
        reads.clear();
        juce::Array<juce::var> positions;
        for (float value : { 0.17f, 0.83f, 0.83f }) {
            morph.setValue(Vertex::Time, value);
            wav->positionChanged();
            std::thread worker([&] {
                juce::AudioSampleBuffer output(2, 64);
                output.clear();
                juce::MidiBuffer midi;
                for (int block = 0; block < 8; ++block) {
                    wav->processBlock(output, midi);
                }
            });
            worker.join();
            positions.add(MorphDocumentTestSupport::sampleState(samples));
        }
        const auto expected = PresetJson::property(corpus["yellow-cost"], juce::String(count));
        requireEqual(reads.writeJSON(), expected["calls"]);
        const auto oldPositions = expected["samplePositions"];
        REQUIRE(oldPositions.getArray()->size() == positions.size());
        for (int index = 0; index < positions.size(); ++index) {
            requireSamplePositions(positions[index], (*oldPositions.getArray())[index]);
        }
    }
    requireHeadless();
}

#if !CYCLE_MORPH_HEADLESS
TEST_CASE("Real legacy morph controls accept immediately and publish safely after Slider assignments without duplicate routing",
          "[cycle][morph-document][projection]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& first = repo.get<MorphPanel>("MorphPanel");
    auto& owner = repo.get<CycleMorphDocument>("CycleMorphDocument");
    auto& modulation = repo.get<ModulationService>("ModulationService");
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    MorphPanel second(&repo);
    second.init();
    Changes recorder;
    auto subscription = owner.subscribe(recorder);
    RouteRecorder routes(source);
    modulation.bindSink(routes, source.getLock());
    modulation.addInput(ModulationService::ModWheel);
    modulation.addDestination(ModulationService::TimeSurfId);
    modulation.setMapping(ModulationService::ModWheel, ModulationService::TimeSurfId, ModulationService::BlueDim);
    first.getMorphSlider()->setValue(0.21, juce::sendNotificationSync);
    const int immediate = routes.count;
    REQUIRE(immediate > 0);
    REQUIRE(owner.commandValue(Vertex::Blue) == 0.21);
    REQUIRE(recorder.count == 0);
    REQUIRE(second.getMorphSlider()->getValue() == 0.0);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    REQUIRE(second.getMorphSlider()->getValue() == 0.21);
    REQUIRE(recorder.last.value(Vertex::Blue) == 0.21);
    constexpr double latest = 0.371234567891;
    first.getMorphSlider()->setValue(0.123456789123, juce::sendNotificationAsync);
    first.getMorphSlider()->setValue(latest, juce::sendNotificationAsync);
    first.getPanSlider()->setValue(0.73, juce::sendNotificationAsync);
    REQUIRE(owner.commandValue(Vertex::Blue) == latest);
    REQUIRE(second.getMorphSlider()->getValue() == 0.21);
    REQUIRE(recorder.last.value(Vertex::Blue) == 0.21);
    REQUIRE(routes.count == immediate);
    REQUIRE(owner.readJSON(juce::JSON::parse("{}")));
    REQUIRE(owner.commandValue(Vertex::Blue) == latest);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    REQUIRE(routes.count == 2 * immediate);
    REQUIRE(owner.commandValue(Vertex::Blue) == latest);
    REQUIRE(first.getMorphSlider()->getValue() == double(float(latest)));
    REQUIRE(second.getMorphSlider()->getValue() == double(float(latest)));
    REQUIRE(first.getPanSlider()->getValue() == 0.73);
    REQUIRE(owner.pan() == 0.73);
    REQUIRE(recorder.last.value(Vertex::Blue) == latest);
    first.updateModPosition(Vertex::Blue, 0.64f);
    first.updateModPosition(Vertex::Blue, 0.64f);
    REQUIRE(routes.count == 4 * immediate);
    first.getMorphSlider()->setValue(0.44, juce::sendNotificationAsync);
    second.getMorphSlider()->setValue(0.82, juce::sendNotificationAsync);
    REQUIRE(owner.commandValue(Vertex::Blue) == 0.82);
    REQUIRE(first.getMorphSlider()->getValue() == 0.44);
    REQUIRE(routes.count == 4 * immediate);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    REQUIRE(routes.count == 6 * immediate);
    REQUIRE(owner.commandValue(Vertex::Blue) == 0.82);
    modulation.bindSink(source, source.getLock());
}

namespace {
    bool samePixels(const juce::Image& first, const juce::Image& second) {
        if (first.getBounds() != second.getBounds() || !first.isValid() || !second.isValid()) {
            return false;
        }
        const juce::Image::BitmapData a(first, juce::Image::BitmapData::readOnly);
        const juce::Image::BitmapData b(second, juce::Image::BitmapData::readOnly);
        if (a.pixelStride != b.pixelStride) {
            return false;
        }
        for (int row = 0; row < first.getHeight(); ++row) {
            if (std::memcmp(a.getLinePointer(row), b.getLinePointer(row),
                    static_cast<size_t>(first.getWidth() * a.pixelStride)) != 0) {
                return false;
            }
        }
        return true;
    }

    juce::Image panelRegion(MorphPanel& panel, juce::Component& component) {
        auto frame = panel.createComponentSnapshot(panel.getLocalBounds());
        REQUIRE(frame.isValid());
        return frame.getClippedImage(component.getBounds());
    }

    juce::MouseEvent depthEvent(MorphSlider& slider, float position, bool dragged, bool buttonDown = true) {
        const juce::Point<float> pointer(slider.getWidth() * position, slider.getHeight() * 0.5f);
        const auto time = juce::Time::getCurrentTime();
        const auto modifiers = buttonDown ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::noModifiers;
        return { juce::Desktop::getInstance().getMainMouseSource(), pointer, juce::ModifierKeys(modifiers),
                1.f, 0.f, 0.f, 0.f, 0.f, &slider, &slider, time, pointer, time, 1, dragged };
    }

    void saveVisual(const char* name, const juce::Image& image) {
        if (const char* path = std::getenv("AMARANTH_MORPH_REVIEW_ARTIFACTS")) {
            const auto file = juce::File(juce::String::fromUTF8(path)).getChildFile(name);
            juce::MemoryOutputStream stream;
            REQUIRE(juce::PNGImageFormat().writeImageToStream(image, stream));
            REQUIRE(file.replaceWithData(stream.getData(), stream.getDataSize()));
        }
    }
}

TEST_CASE("Morph listener may delete its initiating projection only after the real Slider setter has returned",
          "[cycle][morph-document][projection][delete-during-accept]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<CycleMorphDocument>("CycleMorphDocument");
    const juce::NotificationType notifications[] {
            juce::sendNotificationSync, juce::sendNotificationAsync, juce::dontSendNotification };
    for (int phase = 0; phase < 4; ++phase) {
        owner.setValue(Vertex::Blue, 0.0);
        auto panel = std::make_unique<MorphPanel>(&repo);
        panel->init();
        bool setterActive = true;
        struct DeleteOrigin final : CycleMorphDocument::Listener {
            DeleteOrigin(std::unique_ptr<MorphPanel>& panel, bool& setterActive) : panel(panel), setterActive(setterActive) {
            }
            void morphChanged(const CycleMorphDocument::Change&) override {
                called = true;
                calledInsideSetter = setterActive;
                panel.reset();
            }
            std::unique_ptr<MorphPanel>& panel;
            bool& setterActive;
            bool called {};
            bool calledInsideSetter {};
        } deleter(panel, setterActive);
        auto subscription = owner.subscribe(deleter);
        MorphPanel peer(&repo);
        peer.init();
        juce::Component::SafePointer<juce::Slider> control(panel->getMorphSlider());
        if (phase < 3) {
            panel->getMorphSlider()->setValue(0.371234567891, notifications[phase]);
        } else {
            panel->setSize(370, 165);
            auto* initiator = dynamic_cast<MorphSlider*>(panel->getMorphSlider());
            REQUIRE(initiator != nullptr);
            initiator->mouseDown(depthEvent(*initiator, 0.2f, false));
            REQUIRE(owner.getDepth(Vertex::Blue) > 0.f);
        }
        setterActive = false;
        const double acceptedBlue = phase < 3 ? 0.371234567891 : 0.0;
        REQUIRE(owner.commandValue(Vertex::Blue) == acceptedBlue);
        CHECK_FALSE(deleter.called);
        REQUIRE(control != nullptr);
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
        CHECK(deleter.called);
        CHECK_FALSE(deleter.calledInsideSetter);
        CHECK(control == nullptr);
        CHECK(panel == nullptr);
        REQUIRE(peer.getMorphSlider()->getValue() == acceptedBlue);
    }
}

TEST_CASE("Peer morph projection refreshes the actual cube cache and buffered depth overlay without live delivery",
          "[cycle][morph-document][projection][projection-visuals]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& first = repo.get<MorphPanel>("MorphPanel");
    auto& owner = repo.get<CycleMorphDocument>("CycleMorphDocument");
    MorphPanel peer(&repo);
    peer.init();
    first.setSize(370, 165);
    peer.setSize(370, 165);
    first.setSelectedCube(nullptr, nullptr, -1, false);
    peer.setSelectedCube(nullptr, nullptr, -1, false);
    auto& firstCube = *first.getComponent(CycleTour::TargVertCube);
    auto& peerCube = *peer.getComponent(CycleTour::TargVertCube);
    first.getMorphSlider()->setBufferedToImage(true);
    peer.getMorphSlider()->setBufferedToImage(true);
    REQUIRE(owner.readJSON(juce::JSON::parse("{\"position\":{\"time\":0.17,\"red\":0.37,\"blue\":0.23},\"viewDepth\":{\"blue\":0.2}}")));
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    const auto before = panelRegion(peer, peerCube);
    REQUIRE(samePixels(panelRegion(first, firstCube), before));
    saveVisual("peer-cube-before.png", before);
    first.getMorphSlider()->setValue(0.73, juce::sendNotificationSync);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    const auto moved = panelRegion(peer, peerCube);
    saveVisual("peer-cube-after.png", moved);
    CHECK_FALSE(samePixels(moved, before));
    CHECK(samePixels(panelRegion(first, firstCube), moved));
    const auto depthBefore = panelRegion(peer, *peer.getMorphSlider());
    saveVisual("peer-depth-before.png", depthBefore);
    auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
    auto& modulation = repo.get<ModulationService>("ModulationService");
    RouteRecorder routes(source);
    modulation.bindSink(routes, source.getLock());
    auto* initiator = dynamic_cast<MorphSlider*>(first.getMorphSlider());
    REQUIRE(initiator != nullptr);
    initiator->mouseDown(depthEvent(*initiator, 0.78f, false));
    REQUIRE(owner.getDepth(Vertex::Blue) > 0.f);
    REQUIRE(owner.getDepth(Vertex::Blue) < 0.1f);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    const auto depthAfter = panelRegion(peer, *peer.getMorphSlider());
    saveVisual("peer-depth-after.png", depthAfter);
    CHECK_FALSE(samePixels(depthBefore, depthAfter));
    // The registered panel's ModMatrix label differs from a new view's label. Compare the same
    // peer's genuine buffered frame against its uncached paint, not two unrelated label pixels.
    peer.getMorphSlider()->setBufferedToImage(false);
    const auto uncached = panelRegion(peer, *peer.getMorphSlider());
    saveVisual("peer-depth-uncached-oracle.png", uncached);
    CHECK(samePixels(uncached, depthAfter));
    peer.getMorphSlider()->setBufferedToImage(true);
    const auto beforeDrag = panelRegion(peer, *peer.getMorphSlider());
    initiator->mouseDrag(depthEvent(*initiator, 0.86f, true));
    initiator->mouseUp(depthEvent(*initiator, 0.86f, true, false));
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    REQUIRE(owner.getDepth(Vertex::Blue) > 0.1f);
    const auto afterDrag = panelRegion(peer, *peer.getMorphSlider());
    saveVisual("peer-depth-after-drag.png", afterDrag);
    CHECK_FALSE(samePixels(beforeDrag, afterDrag));
    peer.getMorphSlider()->setBufferedToImage(false);
    CHECK(samePixels(panelRegion(peer, *peer.getMorphSlider()), afterDrag));
    CHECK(routes.count == 0);
    owner.setValue(Vertex::Blue, 0.41);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    CHECK_FALSE(samePixels(panelRegion(peer, peerCube), moved));
    CHECK(samePixels(panelRegion(first, firstCube), panelRegion(peer, peerCube)));
    CHECK(routes.count == 0);
    modulation.bindSink(source, source.getLock());
}

TEST_CASE("Deleting a projection with queued edits cancels only its delivery and retained Values detach safely",
          "[cycle][morph-document][projection][lifecycle]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<CycleMorphDocument>("CycleMorphDocument");
    Changes recorder;
    auto subscription = owner.subscribe(recorder);
    auto panel = std::make_unique<MorphPanel>(&repo);
    panel->init();
    juce::Value retained(panel->getMorphSlider()->getValueObject());
    panel->getMorphSlider()->setValue(0.371234567891, juce::sendNotificationAsync);
    panel.reset();
    const auto accepted = owner.snapshot();
    retained = 0.12;
    REQUIRE(owner.commandValue(Vertex::Blue) == accepted.value(Vertex::Blue));
    REQUIRE(recorder.count == 0);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
    REQUIRE(owner.commandValue(Vertex::Blue) == accepted.value(Vertex::Blue));
    REQUIRE(recorder.count == 1);
    REQUIRE(recorder.last.value(Vertex::Blue) == accepted.value(Vertex::Blue));
}
#endif
