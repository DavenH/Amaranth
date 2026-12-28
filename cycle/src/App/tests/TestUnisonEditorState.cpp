#include <catch2/catch_test_macros.hpp>

#include <limits>

#include <App/SingletonRepo.h>

#include "../UnisonEditorState.h"
#include "../../Audio/Effects/Unison.h"

namespace {
    juce::var individualState() {
        return juce::JSON::parse(R"({
            "enabled":true,"groupMode":false,"knobs":[0.45,0.7,0.3,0.2,0.15,0.5,0.5],
            "voices":[{"fine":0.2,"pan":0.1,"phase":0.25},
                      {"fine":0.5,"pan":0.6,"phase":0.5},
                      {"fine":0.8,"pan":0.9,"phase":0.75}]
        })");
    }

    struct EditorFixture {
        void load() {
            REQUIRE(unison.readJSON(individualState()));
            unison.audioThreadUpdate();
            editor.reconcile();
        }

        SingletonRepo repo;
        Unison unison { &repo };
        UnisonEditorState editor { unison };
    };

    void requireIndexedWork(const Unison::WorkCounts& before, const Unison::WorkCounts& after,
                            std::uint64_t updates) {
        REQUIRE(after.indexedVoiceUpdates - before.indexedVoiceUpdates == updates);
        REQUIRE(after.layoutVoiceVisits == before.layoutVoiceVisits);
        REQUIRE(after.snapshotRegistrations == before.snapshotRegistrations);
        REQUIRE(after.snapshotVoiceCopies == before.snapshotVoiceCopies);
        REQUIRE(after.snapshotVoicePreservations == before.snapshotVoicePreservations);
    }
}

TEST_CASE("Unison editor attachment and selection read the owner without republishing defaults",
          "[cycle][unison-editor][selection][commands]") {
    EditorFixture fixture;
    fixture.load();
    auto& unison = fixture.unison;
    REQUIRE(unison.setParameter(Unison::Fine, 0.91, 1));
    const auto revision = unison.revision();
    const auto work = unison.workCounts();
    UnisonEditorState editor(unison);
    editor.reconcile();
    REQUIRE(editor.selectedVoice() == 0);
    REQUIRE(float(editor.parameterValue(Unison::Fine)) == 0.2f);
    REQUIRE(unison.parameterValue(Unison::Fine) == 0.91);
    REQUIRE(unison.revision() == revision);

    const double untouched = unison.getDetune(0);
    REQUIRE(editor.selectVoice(2));
    REQUIRE(editor.selectedVoice() == 2);
    REQUIRE(float(editor.parameterValue(Unison::Fine)) == 0.8f);
    REQUIRE(unison.parameterValue(Unison::Fine) == editor.parameterValue(Unison::Fine));
    REQUIRE_FALSE(editor.selectVoice(2));
    REQUIRE(unison.setParameter(Unison::Pan, 0.35, 2));
    REQUIRE(editor.parameterValue(Unison::Pan) == 0.35);
    REQUIRE(unison.setParameter(Unison::Fine, 0.93, 1));
    REQUIRE(float(editor.parameterValue(Unison::Fine)) == 0.8f);
    editor.projectSelection();
    REQUIRE(float(unison.parameterValue(Unison::Fine)) == 0.8f);
    REQUIRE(unison.getDetune(0) == untouched);
    requireIndexedWork(work, unison.workCounts(), 4);

    REQUIRE(editor.selectVoice(-1));
    REQUIRE(editor.selectedVoice() == 0);
    REQUIRE(editor.selectVoice(100));
    REQUIRE(editor.selectedVoice() == 2);
    REQUIRE(editor.beginEdit(Unison::Fine));
    REQUIRE(editor.updateEdit(0.875));
    REQUIRE(editor.selectVoice(1));
    REQUIRE_FALSE(editor.editing());
    REQUIRE_FALSE(editor.cancelEdit());
    REQUIRE(unison.parameterValue(Unison::Fine, 2) == 0.875);
}

TEST_CASE("Unison editor restores reset selection and discard capture without writing into a new load",
          "[cycle][unison-editor][restore][gesture]") {
    for (int voice : { 0, 2 }) {
        for (bool xml : { false, true }) {
            INFO("voice=" << voice << ", XML restore=" << xml);
            EditorFixture fixture;
            fixture.load();
            auto& unison = fixture.unison;
            auto& editor = fixture.editor;
            REQUIRE(unison.setParameter(Unison::Phase, 0.125, 0));
            const auto json = unison.writeJSON();
            juce::XmlElement registry("Effects");
            unison.writeXML(&registry);
            REQUIRE(unison.setParameter(Unison::Phase, 0.25, 0));
            (void) editor.selectVoice(voice);
            REQUIRE(editor.beginEdit(Unison::Phase));
            REQUIRE(editor.updateEdit(0.95));
            REQUIRE_FALSE(unison.readJSON(juce::var(3)));
            editor.reconcile();
            REQUIRE(editor.editing());
            const bool accepted = xml ? unison.readXML(&registry) : unison.readJSON(json);
            REQUIRE(accepted);
            const auto revision = unison.revision();
            REQUIRE(editor.selectedVoice() == 0);
            REQUIRE_FALSE(editor.editing());
            REQUIRE_FALSE(editor.cancelEdit());
            REQUIRE_FALSE(editor.updateEdit(0.6));
            editor.reconcile();
            REQUIRE_FALSE(editor.commitEdit());
            REQUIRE(unison.revision() == revision);
            REQUIRE(editor.parameterValue(Unison::Phase) == 0.125);
            REQUIRE(unison.parameterValue(Unison::Phase, 2) == 0.75);
            unison.audioThreadUpdate();
            REQUIRE(unison.getPhase(0) == 0.125);
            REQUIRE(unison.getPhase(2) == 0.75);
        }
    }
}

TEST_CASE("Unison editor structural coordination retains source mode and deferred voice commands",
          "[cycle][unison-editor][structure][commands]") {
    EditorFixture fixture;
    fixture.load();
    auto& unison = fixture.unison;
    auto& editor = fixture.editor;

    SECTION("Add selects the new voice and removal clamps or retains the selected row") {
        REQUIRE(editor.selectVoice(1));
        REQUIRE(editor.beginEdit(Unison::Fine));
        REQUIRE(editor.updateEdit(0.875));
        REQUIRE(editor.addVoice());
        REQUIRE_FALSE(editor.editing());
        REQUIRE(editor.selectedVoice() == 3);
        REQUIRE(editor.voiceCount() == 4);
        REQUIRE(editor.parameterValue(Unison::Phase) == 0.0);
        REQUIRE(unison.parameterValue(Unison::Fine, 1) == 0.875);
        REQUIRE(unison.getOrder(true) == 3);
        REQUIRE_FALSE(editor.addVoice());
        unison.audioThreadUpdate();
        REQUIRE(unison.getOrder(true) == 4);

        REQUIRE(editor.beginEdit(Unison::Pan));
        REQUIRE(editor.updateEdit(0.25));
        REQUIRE(editor.removeVoice());
        REQUIRE_FALSE(editor.editing());
        REQUIRE(editor.selectedVoice() == 2);
        REQUIRE(editor.voiceCount() == 3);
        REQUIRE(editor.parameterValue(Unison::Phase) == 0.75);
        REQUIRE(unison.getOrder(true) == 4);
        unison.audioThreadUpdate();
        REQUIRE(unison.getOrder(true) == 3);

        REQUIRE(editor.selectVoice(1));
        REQUIRE(editor.removeVoice());
        REQUIRE(editor.selectedVoice() == 1);
        REQUIRE(editor.parameterValue(Unison::Phase) == 0.75);
        unison.audioThreadUpdate();
        REQUIRE(editor.removeVoice());
        unison.audioThreadUpdate();
        REQUIRE(editor.selectedVoice() == 0);
        REQUIRE(editor.voiceCount() == 1);
        REQUIRE_FALSE(editor.removeVoice());
    }

    SECTION("Mode delegates unchanged to the owner and ends live capture") {
        Unison expected(&fixture.repo);
        REQUIRE(expected.readJSON(individualState()));
        expected.audioThreadUpdate();
        REQUIRE(editor.selectVoice(2));
        expected.projectVoiceParameters(2);
        REQUIRE(editor.beginEdit(Unison::Phase));
        REQUIRE(editor.updateEdit(0.875));
        REQUIRE(expected.setParameter(Unison::Phase, 0.875, 2));
        for (bool group : { true, false }) {
            editor.setMode(group);
            expected.setMode(group, 2);
            REQUIRE(editor.groupMode() == group);
            REQUIRE_FALSE(editor.editing());
            REQUIRE_FALSE(editor.cancelEdit());
            REQUIRE(editor.selectedVoice() == 2);
            REQUIRE(juce::JSON::toString(unison.writeJSON()) == juce::JSON::toString(expected.writeJSON()));
            unison.audioThreadUpdate();
            expected.audioThreadUpdate();
            REQUIRE(unison.getOrder(true) == expected.getOrder(true));
            REQUIRE(unison.getPhase(2) == expected.getPhase(2));
        }
    }
}

TEST_CASE("Unison editor preserves legacy DSP results but gestures report accepted normalized changes",
          "[cycle][unison-editor][commands][gesture]") {
    EditorFixture fixture;
    auto& unison = fixture.unison;
    auto& editor = fixture.editor;
    REQUIRE(unison.setEnabled(true));
    const auto revision = unison.revision();
    REQUIRE_FALSE(editor.setParameter(Unison::Order, 0.01, false));
    REQUIRE(unison.revision() > revision);
    REQUIRE(editor.parameterValue(Unison::Order) == 0.01);
    REQUIRE(editor.beginEdit(Unison::Order));
    REQUIRE(editor.updateEdit(0.02));
    REQUIRE(editor.parameterValue(Unison::Order) == 0.02);
    REQUIRE(editor.cancelEdit());
    REQUIRE(editor.parameterValue(Unison::Order) == 0.01);
    REQUIRE(editor.beginEdit(Unison::Order));
    REQUIRE(editor.updateEdit(0.02));
    REQUIRE(editor.commitEdit());
    REQUIRE_FALSE(editor.editing());
    REQUIRE_FALSE(editor.commitEdit());

    REQUIRE(editor.beginEdit(Unison::Order));
    const auto beforeInvalid = unison.revision();
    REQUIRE_FALSE(editor.updateEdit(std::numeric_limits<double>::infinity()));
    REQUIRE_FALSE(editor.updateEdit(std::numeric_limits<double>::quiet_NaN()));
    REQUIRE_FALSE(editor.updateEdit(0.02));
    REQUIRE_FALSE(editor.setParameter(Unison::numParams, 0.5));
    REQUIRE(unison.revision() == beforeInvalid);
    REQUIRE(editor.editing());
    REQUIRE(editor.updateEdit(-2.0));
    REQUIRE(editor.parameterValue(Unison::Order) == 0.0);
    REQUIRE(editor.updateEdit(2.0));
    REQUIRE(editor.parameterValue(Unison::Order) == 1.0);
    REQUIRE(editor.cancelEdit());
    REQUIRE(editor.parameterValue(Unison::Order) == 0.02);
    REQUIRE_FALSE(editor.beginEdit(-1));
    REQUIRE_FALSE(editor.beginEdit(Unison::numParams));
}

TEST_CASE("Unison editor per-voice begin, movement, commit and cancel have constant indexed work",
          "[cycle][unison-editor][gesture][complexity]") {
    for (int count : { 3, 1024 }) {
        INFO("voice count=" << count);
        EditorFixture fixture;
        fixture.load();
        auto& unison = fixture.unison;
        auto& editor = fixture.editor;
        while (unison.voiceCount() < count) {
            REQUIRE(unison.addVoice({ 0.5f, 0.5f, 0.f }, false));
        }
        REQUIRE(editor.selectVoice(1));
        const auto untouched = unison.getGraphicParams().voices.back();
        for (int index : { Unison::Fine, Unison::Pan, Unison::Phase }) {
            auto before = unison.workCounts();
            REQUIRE(editor.beginEdit(index));
            requireIndexedWork(before, unison.workCounts(), 0);
            for (double value : { 0.125, 0.875 }) {
                before = unison.workCounts();
                REQUIRE(editor.updateEdit(value));
                REQUIRE(editor.parameterValue(index) == value);
                requireIndexedWork(before, unison.workCounts(), 2);
            }
            before = unison.workCounts();
            REQUIRE(editor.commitEdit());
            REQUIRE(unison.parameterValue(index, 1) == 0.875);
            requireIndexedWork(before, unison.workCounts(), 0);

            before = unison.workCounts();
            REQUIRE(editor.beginEdit(index));
            requireIndexedWork(before, unison.workCounts(), 0);
            for (double value : { 0.25, 0.75 }) {
                before = unison.workCounts();
                REQUIRE(editor.updateEdit(value));
                requireIndexedWork(before, unison.workCounts(), 2);
            }
            before = unison.workCounts();
            REQUIRE(editor.cancelEdit());
            REQUIRE(editor.parameterValue(index) == 0.875);
            REQUIRE(unison.parameterValue(index, 1) == 0.875);
            requireIndexedWork(before, unison.workCounts(), 2);
        }
        const auto& last = unison.getGraphicParams().voices.back();
        REQUIRE(last.finePct == untouched.finePct);
        REQUIRE(last.pan == untouched.pan);
        REQUIRE(last.phase == untouched.phase);
    }
}
