#include <catch2/catch_test_macros.hpp>

#include <atomic>
#include <cstdlib>
#include <limits>
#include <thread>
#include <utility>

#include <App/Doc/PresetFileReader.h>
#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>

#include "../../Audio/Effects/Unison.h"

namespace {
    using juce::var;

    struct HeadlessUnison {
        SingletonRepo repo;
        Unison unison { &repo };
    };

    var individualState() {
        return juce::JSON::parse(R"({
            "enabled":true,"groupMode":false,
            "knobs":[0.45,0.7,0.3,0.2,0.15,0.5,0.5],
            "voices":[{"fine":0.2,"pan":0.1,"phase":0.25},
                      {"fine":0.5,"pan":0.6,"phase":0.5},
                      {"fine":0.8,"pan":0.9,"phase":0.75}]
        })");
    }

    var oracle() {
        const char* path = std::getenv("AMARANTH_UNISON_REFERENCE");
        if (path == nullptr) {
            SKIP("Set AMARANTH_UNISON_REFERENCE to the independent original Unison artifact");
        }
        const var result = juce::JSON::parse(juce::File(juce::String::fromUTF8(path)));
        REQUIRE(result.getDynamicObject() != nullptr);
        return result;
    }

    void requirePhase(Unison& unison, const var& proof, const juce::String& name) {
        INFO("headless Unison phase=" << name.toStdString());
        const var phase = PresetJson::property(proof, name);
        REQUIRE(phase.getDynamicObject() != nullptr);
        const bool sameState = juce::JSON::toString(unison.writeJSON())
                == juce::JSON::toString(PresetJson::property(phase, "state"));
        REQUIRE(sameState);
        juce::XmlElement xml("Effects");
        unison.writeXML(&xml);
        REQUIRE(xml.toString() == PresetJson::stringProperty(phase, "xml"));
        const var audio = PresetJson::property(phase, "audio");
        const var voices = PresetJson::property(audio, "voices");
        REQUIRE(unison.getOrder(true) == PresetJson::intProperty(audio, "order"));
        REQUIRE(unison.isStereo() == PresetJson::boolProperty(audio, "stereo"));
        REQUIRE(unison.isPhased() == PresetJson::boolProperty(audio, "phased"));
        for (int index = 0; index < unison.getOrder(true); ++index) {
            const var& voice = voices.getArray()->getReference(index);
            REQUIRE(float(unison.getDetune(index)) == float(PresetJson::doubleProperty(voice, "detune")));
            REQUIRE(float(unison.getPan(index)) == float(PresetJson::doubleProperty(voice, "pan")));
            REQUIRE(float(unison.getPhase(index)) == float(PresetJson::doubleProperty(voice, "phase")));
        }
        const var graphic = PresetJson::property(phase, "graphic");
        const auto& group = unison.getGraphicParams();
        REQUIRE(unison.getOrder(false) == PresetJson::intProperty(graphic, "order"));
        REQUIRE(group.groupModeOrder == PresetJson::intProperty(graphic, "groupOrder"));
        REQUIRE(group.width == float(PresetJson::doubleProperty(graphic, "width")));
        REQUIRE(group.panScale == float(PresetJson::doubleProperty(graphic, "panSpread")));
        REQUIRE(group.phaseScale == float(PresetJson::doubleProperty(graphic, "phaseSpread")));
        REQUIRE(group.jitterScale == float(PresetJson::doubleProperty(graphic, "jitter")));
    }

    void requirePublication(Unison& unison, const var& proof, const juce::String& name) {
        requirePhase(unison, proof, name + "/before-audio");
        unison.audioThreadUpdate();
        requirePhase(unison, proof, name + "/after-audio");
    }

    void editVoice(Unison& unison, int voice, double fine, double pan, double phase) {
        unison.projectVoiceParameters(voice);
        REQUIRE(unison.setParameter(Unison::Fine, fine, voice));
        REQUIRE(unison.setParameter(Unison::Pan, pan, voice));
        REQUIRE(unison.setParameter(Unison::Phase, phase, voice));
    }

    class BlockedSnapshot : public Unison::Snapshot {
    public:
        explicit BlockedSnapshot(const Snapshot& snapshot) : Snapshot(snapshot) {
        }

        double parameterValue(int index) const override {
            if (index == Unison::Phase) {
                entered.signal();
                release.wait();
            }
            return Snapshot::parameterValue(index);
        }

        mutable juce::WaitableEvent entered;
        mutable juce::WaitableEvent release { true };
    };
}

TEST_CASE("Headless Unison reproduces the original constructor, group and mode publication oracle",
          "[cycle][unison-state][headless][parity]") {
    const var proof = oracle();
    HeadlessUnison fixture;
    auto& unison = fixture.unison;
    requirePhase(unison, proof, "constructor/disabled");
    REQUIRE(unison.setEnabled(true));
    requirePublication(unison, proof, "constructor/enabled");
    REQUIRE(unison.readJSON(unison.writeJSON()));
    requirePublication(unison, proof, "constructor/displayed-defaults-applied");
    for (double value : { 0.25, 0.65, 1.0, 0.15 }) {
        REQUIRE(unison.setParameter(Unison::Order, value, -1));
        requirePublication(unison, proof, "group/order-" + juce::String(Unison::calcOrder(value)));
    }
    for (double value : { 0.2, 0.8 }) {
        for (int parameter : { Unison::Width, Unison::PanSpread, Unison::Phase, Unison::Jitter }) {
            REQUIRE(unison.setParameter(parameter, value, -1));
        }
        requirePhase(unison, proof, "group/target-" + juce::String(value, 1));
    }
    REQUIRE(unison.setEnabled(false));
    requirePublication(unison, proof, "group/disabled-retains-voices");
    REQUIRE(unison.setEnabled(true));
    requirePublication(unison, proof, "group/reenabled");
    unison.setMode(false);
    requirePublication(unison, proof, "mode/group-to-individual-retains-surplus");
    unison.setMode(true);
    requirePublication(unison, proof, "mode/individual-to-group");
}

TEST_CASE("Headless indexed Unison commands retain distinct voices and original owned-copy publication",
          "[cycle][unison-state][headless][parity][commands]") {
    const var proof = oracle();
    HeadlessUnison fixture;
    auto& unison = fixture.unison;
    REQUIRE(unison.readJSON(individualState()));
    requirePublication(unison, proof, "individual/load-three");
    unison.projectVoiceParameters(2);
    requirePhase(unison, proof, "individual/select-voice-two");
    editVoice(unison, 0, 0.15, 0.25, 0.35);
    requirePhase(unison, proof, "individual/voice-zero-target-one");
    editVoice(unison, 2, 0.85, 0.75, 0.65);
    requirePhase(unison, proof, "individual/voice-two-target");
    editVoice(unison, 0, 0.3, 0.4, 0.5);
    requirePhase(unison, proof, "individual/voice-zero-target-two");
    REQUIRE(unison.addVoice({ 0.5f, 0.5f, 0.f }));
    unison.projectVoiceParameters(3);
    requirePublication(unison, proof, "individual/add-voice");
    unison.projectVoiceParameters(1);
    REQUIRE(unison.removeVoice(1));
    unison.projectVoiceParameters(1);
    requirePublication(unison, proof, "individual/remove-middle-voice");
    std::vector<Unison::UnivoiceData> voices { { 0.2f, 0.3f, 0.4f }, { 0.8f, 0.7f, 0.6f } };
    unison.setVoices(voices);
    voices[0] = { 0.99f, 0.99f, 0.99f };
    requirePublication(unison, proof, "individual/replacement-is-owned-copy");
    const var saved = unison.writeJSON();
    REQUIRE(unison.readJSON(saved));
    requirePublication(unison, proof, "individual/json-roundtrip-restores-selection-zero");
}

TEST_CASE("Headless Unison preserves partial JSON and ordered XML restoration policies",
          "[cycle][unison-state][headless][parity][codec]") {
    const var proof = oracle();
    HeadlessUnison fixture;
    auto& unison = fixture.unison;
    REQUIRE(unison.readJSON(individualState()));
    unison.audioThreadUpdate();
    REQUIRE_FALSE(unison.readJSON(var()));
    requirePhase(unison, proof, "restore/invalid-json-retains-state");
    const struct RestoreCase {
        const char* name;
        const char* json;
    } cases[] {
        { "json-missing-voices", R"({"enabled":true,"groupMode":false,"knobs":[0.6,0.7,0.3,0.2,0.1]})" },
        { "json-empty-arrays", R"({"enabled":true,"groupMode":false,"knobs":[],"voices":[]})" },
        { "json-missing-knobs", R"({"enabled":true,"groupMode":true})" }
    };
    for (const auto& input : cases) {
        REQUIRE(unison.readJSON(juce::JSON::parse(input.json)));
        requirePublication(unison, proof, "restore/" + juce::String(input.name));
    }
    juce::XmlElement sparse("Effects");
    auto* effect = sparse.createNewChildElement("UnisonUI");
    effect->setAttribute("enabled", true);
    effect->setAttribute("mode", true);
    auto* knobs = effect->createNewChildElement("Knobs");
    for (double value : { 0.25, 0.75 }) {
        auto* knob = knobs->createNewChildElement("Knob");
        knob->setAttribute("number", Unison::Width);
        knob->setAttribute("value", value);
    }
    knobs->createNewChildElement("Knob")->setAttribute("number", Unison::PanSpread);
    REQUIRE(unison.readXML(&sparse));
    requirePublication(unison, proof, "restore/xml-ordered-duplicates-and-fallback");
    juce::XmlElement missing("Effects");
    REQUIRE(unison.readXML(&missing));
    requirePublication(unison, proof, "restore/xml-missing-effect-in-group");
    effect->setAttribute("mode", false);
    REQUIRE(unison.readXML(&sparse));
    requirePublication(unison, proof, "restore/xml-missing-voice-data-in-individual");
    REQUIRE(unison.readXML(&missing));
    requirePhase(unison, proof, "restore/xml-missing-effect-in-individual");
    effect->createNewChildElement("VoiceData");
    REQUIRE(unison.readXML(&sparse));
    requirePublication(unison, proof, "restore/xml-empty-voice-data-in-individual");
}

TEST_CASE("Headless Unison restores real preset voices and survives lifecycle reconciliation",
          "[cycle][unison-state][headless][parity][persistence]") {
    const var proof = oracle();
    for (const char* name : { "Cello.cyc", "Blinding.cyc", "AfricanHorn.cyc" }) {
        HeadlessUnison fixture;
        auto& unison = fixture.unison;
        const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(file.existsAsFile());
        const var root = PresetFileReader::read(file.getFullPathName(), 0xc0dedbad);
        const var preset = PresetJson::property(root, "preset");
        const var effects = PresetJson::property(preset, "effects");
        REQUIRE(unison.readJSON(PresetJson::property(effects, "Unison")));
        requirePublication(unison, proof, juce::String(name) + "/loaded");
        unison.reset();
        unison.reconcileLoadedState();
        requirePublication(unison, proof, juce::String(name) + "/lifecycle-reconciled");
    }
}

TEST_CASE("Unison projections do not select an audio voice and indexed movement has constant work",
          "[cycle][unison-state][headless][complexity][commands]") {
    for (int count : { 3, 1024 }) {
        HeadlessUnison fixture;
        auto& unison = fixture.unison;
        REQUIRE(unison.readJSON(individualState()));
        unison.audioThreadUpdate();
        while (unison.voiceCount() < count) {
            REQUIRE(unison.addVoice({ 0.5f, 0.5f, 0.f }, false));
        }
        const auto before = unison.workCounts();
        const auto untouched = unison.getGraphicParams().voices.back();
        const double otherDetune = unison.getDetune(0);
        unison.projectVoiceParameters(0);
        unison.projectVoiceParameters(2);
        REQUIRE(unison.getDetune(0) == otherDetune);
        unison.reconcileLoadedState();
        REQUIRE(unison.getDetune(0) == otherDetune);
        REQUIRE(unison.setParameter(Unison::Fine, 0.1, 1));
        const double first = unison.getDetune(1);
        REQUIRE(unison.setParameter(Unison::Fine, 0.9, 1));
        const auto after = unison.workCounts();
        REQUIRE(unison.getDetune(1) != first);
        REQUIRE(unison.getDetune(0) == otherDetune);
        REQUIRE(unison.getGraphicParams().voices.back().finePct == untouched.finePct);
        REQUIRE(after.indexedVoiceUpdates - before.indexedVoiceUpdates == 4);
        REQUIRE(after.layoutVoiceVisits == before.layoutVoiceVisits);
        REQUIRE_FALSE(unison.paramChanged(Unison::Fine, 0.2, true));
        REQUIRE_FALSE(unison.setParameter(Unison::Fine, 0.2, -1));
        REQUIRE_FALSE(unison.setParameter(Unison::Fine, std::numeric_limits<double>::infinity(), 1));
    }
}

TEST_CASE("Unison snapshot capture completes with an indexed command before every copied voice",
          "[cycle][unison-state][headless][concurrency][capture][complexity]") {
    for (int count : { 3, 1024 }) {
        HeadlessUnison fixture;
        auto& unison = fixture.unison;
        REQUIRE(unison.readJSON(individualState()));
        unison.audioThreadUpdate();
        while (unison.voiceCount() < count) {
            REQUIRE(unison.addVoice({ 0.5f, 0.5f, 0.f }, false));
        }
        const auto expected = unison.snapshot();
        const auto before = unison.workCounts();
        juce::WaitableEvent requested;
        juce::WaitableEvent finished;
        std::atomic<bool> stop { false };
        bool accepted = true;
        int commands = 0;
        std::thread writer([&] {
            for (int step = 0; step < count; ++step) {
                if (!requested.wait(5000) || stop.load()) {
                    break;
                }
                accepted &= unison.setParameter(Unison::Fine, step % 2 == 0 ? 0.1 : 0.9, count - 1);
                ++commands;
                finished.signal();
            }
        });

        Unison::Snapshot actual;
        int copied = 0;
        bool progressed = true;
        {
            auto capture = unison.beginSnapshot();
            for (int step = 0; step < count; ++step) {
                requested.signal();
                if (!finished.wait(5000) || !capture.copyNextVoice()) {
                    progressed = false;
                    break;
                }
                ++copied;
            }
            actual = std::move(capture).finish();
        }
        stop.store(true);
        requested.signal();
        writer.join();

        REQUIRE(progressed);
        REQUIRE(accepted);
        REQUIRE(commands == count);
        REQUIRE(copied == count);
        REQUIRE(actual.revision == expected.revision);
        const bool same = juce::JSON::toString(actual.writeJSON()) == juce::JSON::toString(expected.writeJSON());
        REQUIRE(same);
        const auto after = unison.workCounts();
        REQUIRE(after.snapshotRegistrations - before.snapshotRegistrations == 1);
        REQUIRE(after.snapshotVoiceCopies - before.snapshotVoiceCopies == (std::uint64_t) count);
        REQUIRE(after.snapshotVoicePreservations - before.snapshotVoicePreservations == 1);
        REQUIRE(after.indexedVoiceUpdates - before.indexedVoiceUpdates == (std::uint64_t) (2 * count));
        REQUIRE(after.layoutVoiceVisits == before.layoutVoiceVisits);
        const auto latest = unison.snapshot();
        REQUIRE(latest.revision > actual.revision);
        REQUIRE(latest.voices.back().finePct == (count % 2 == 0 ? 0.9f : 0.1f));
    }
}

TEST_CASE("Registered Unison captures preserve their point across structural and layout commands",
          "[cycle][unison-state][headless][concurrency][capture][topology]") {
    HeadlessUnison fixture;
    auto& unison = fixture.unison;
    REQUIRE(unison.readJSON(individualState()));
    unison.audioThreadUpdate();
    const auto expected = unison.snapshot();
    auto capture = unison.beginSnapshot();
    REQUIRE(capture.copyNextVoice());
    SECTION("Shifted suffix removal") {
        REQUIRE(unison.removeVoice(1));
    }
    SECTION("Tail removal preserves only the removed voice") {
        const auto before = unison.workCounts();
        REQUIRE(unison.removeVoice(2));
        REQUIRE(unison.workCounts().snapshotVoicePreservations - before.snapshotVoicePreservations == 1);
    }
    SECTION("Whole voice list replacement") {
        unison.setVoices({ { 0.4f, 0.3f, 0.2f }, { 0.6f, 0.7f, 0.8f } });
    }
    SECTION("Reset") {
        unison.resetParameters();
    }
    SECTION("Append and grow preservation storage") {
        while (unison.voiceCount() < 64) {
            REQUIRE(unison.addVoice({ 0.4f, 0.3f, 0.2f }, false));
        }
    }
    SECTION("Mode generated layout") {
        unison.setMode(true);
    }
    SECTION("Individual width recomputes tuning") {
        REQUIRE(unison.setParameter(Unison::Width, 0.9, 0));
    }
    unison.audioThreadUpdate();
    const auto actual = std::move(capture).finish();
    REQUIRE(actual.revision == expected.revision);
    const bool same = juce::JSON::toString(actual.writeJSON()) == juce::JSON::toString(expected.writeJSON());
    REQUIRE(same);
    REQUIRE(actual.voices.size() == expected.voices.size());
    for (size_t index = 0; index < expected.voices.size(); ++index) {
        REQUIRE(actual.voices[index].fine == expected.voices[index].fine);
    }
}

TEST_CASE("Cancelling a Unison capture releases preservation without leaking old values to the next save",
          "[cycle][unison-state][headless][concurrency][capture][lifetime]") {
    HeadlessUnison fixture;
    auto& unison = fixture.unison;
    REQUIRE(unison.readJSON(individualState()));
    unison.audioThreadUpdate();
    {
        auto capture = unison.beginSnapshot();
        REQUIRE(capture.copyNextVoice());
        REQUIRE(unison.setParameter(Unison::Fine, 0.1, 2));
    }
    REQUIRE(unison.setParameter(Unison::Fine, 0.9, 2));
    const auto latest = unison.snapshot();
    REQUIRE(latest.parameters[Unison::Fine] == 0.9);
    REQUIRE(latest.voices[2].finePct == 0.9f);
    REQUIRE(unison.getDetune(2) > 0.0);
}

TEST_CASE("Detached Unison encoders cannot retain the authoritative indexed-command gate",
          "[cycle][unison-state][headless][concurrency][codec]") {
    bool xml = false;
    SECTION("JSON") {
    }
    SECTION("XML") {
        xml = true;
    }
    HeadlessUnison fixture;
    auto& unison = fixture.unison;
    REQUIRE(unison.readJSON(individualState()));
    unison.audioThreadUpdate();
    const var beforeJSON = unison.writeJSON();
    juce::XmlElement beforeXML("Effects");
    unison.writeXML(&beforeXML);
    BlockedSnapshot snapshot(unison.snapshot());
    var savedJSON;
    juce::XmlElement savedXML("Effects");
    std::thread serializer([&] {
        if (xml) {
            snapshot.writeXML(&savedXML);
        } else {
            savedJSON = snapshot.writeJSON();
        }
    });
    const bool blocked = snapshot.entered.wait(5000);
    bool first = false;
    bool second = false;
    juce::WaitableEvent finished;
    std::thread command([&] {
        first = unison.setParameter(Unison::Fine, 0.1, 1);
        second = unison.setParameter(Unison::Fine, 0.9, 1);
        finished.signal();
    });
    const bool completedWhileBlocked = finished.wait(5000);
    snapshot.release.signal();
    serializer.join();
    command.join();
    REQUIRE(blocked);
    REQUIRE(completedWhileBlocked);
    REQUIRE(first);
    REQUIRE(second);
    REQUIRE(unison.getDetune(1) > 0.0);
    REQUIRE(unison.parameterValue(Unison::Fine) == 0.9);
    if (xml) {
        REQUIRE(savedXML.toString() == beforeXML.toString());
    } else {
        const bool unchanged = juce::JSON::toString(savedJSON) == juce::JSON::toString(beforeJSON);
        REQUIRE(unchanged);
    }
    const var next = unison.writeJSON();
    const var knobs = PresetJson::property(next, "knobs");
    REQUIRE(double(knobs.getArray()->getReference(Unison::Fine)) == 0.9);
    const var voices = PresetJson::property(next, "voices");
    REQUIRE(PresetJson::doubleProperty(voices.getArray()->getReference(1), "fine") == double(0.9f));
}
