#include <catch2/catch_test_macros.hpp>

#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../../Audio/Effects/Unison.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/UnisonUI.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;

    juce::var initialState() {
        return juce::JSON::parse(R"({
            "enabled":true,"groupMode":false,"knobs":[0.5,0.7,0.3,0.2,0.1,0.5,0.5],
            "voices":[{"fine":0.2,"pan":0.1,"phase":0.25},
                      {"fine":0.5,"pan":0.6,"phase":0.5},
                      {"fine":0.8,"pan":0.9,"phase":0.75}]
        })");
    }

    double savedKnob(const juce::var& state, int parameter) {
        const auto knobs = PresetJson::property(state, "knobs");
        REQUIRE(knobs.getArray() != nullptr);
        return double(knobs.getArray()->getReference(parameter));
    }
}

TEST_CASE("Original Unison controls publish indexed targets before deferred display and registry save",
          "[cycle][unison-state][integration][commands][persistence]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& panel = repo.get<UnisonUI>("UnisonUI");
    auto& unison = repo.get<Unison>("Unison");
    REQUIRE(panel.readJSON(initialState()));
    unison.audioThreadUpdate();
    auto* selector = dynamic_cast<UnisonUI::VoiceSelector*>(panel.getComponent(CycleTour::TargUniVoiceSlct));
    REQUIRE(selector != nullptr);
    selector->rowClicked(2);
    auto& group = panel.getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(Unison::Fine);
    REQUIRE(knob != nullptr);
    const double previousDisplay = knob->getValue();
    const double untouched = unison.getDetune(0);
    group.setKnobValue(Unison::Fine, 0.15, false, true);
    REQUIRE(knob->getValue() == previousDisplay);
    REQUIRE(unison.getDetune(2) < 0.0);
    REQUIRE(unison.getDetune(0) == untouched);
    const auto first = repo.get<CycleEffectsDocument>("CycleEffectsDocument").writeJSON();
    REQUIRE(savedKnob(PresetJson::property(first, "Unison"), Unison::Fine) == 0.15);

    REQUIRE(unison.setParameter(Unison::Fine, 0.85, 2));
    REQUIRE(unison.getDetune(2) > 0.0);
    REQUIRE(savedKnob(panel.writeJSON(), Unison::Fine) == 0.85);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    REQUIRE(knob->getValue() == 0.85);
    REQUIRE(group.getKnobValue(Unison::Fine) == 0.85);
    REQUIRE(unison.getDetune(0) == untouched);

    const auto beforeSelection = unison.workCounts();
    selector->rowClicked(0);
    const auto afterSelection = unison.workCounts();
    REQUIRE(afterSelection.indexedVoiceUpdates == beforeSelection.indexedVoiceUpdates);
    REQUIRE(afterSelection.layoutVoiceVisits == beforeSelection.layoutVoiceVisits);
    REQUIRE(unison.getDetune(2) > 0.0);
}

TEST_CASE("Recreating Unison presentation does not publish defaults or become a second state owner",
          "[cycle][unison-state][integration][lifetime]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& unison = repo.get<Unison>("Unison");
    REQUIRE(unison.readJSON(initialState()));
    unison.audioThreadUpdate();
    REQUIRE(unison.setParameter(Unison::Fine, 0.9, 1));
    const auto revision = unison.revision();
    const double detune = unison.getDetune(1);
    const auto before = unison.writeJSON();
    {
        UnisonUI recreated(&repo, &unison);
        recreated.init();
        const bool same = juce::JSON::toString(recreated.writeJSON()) == juce::JSON::toString(before);
        REQUIRE(same);
        REQUIRE(savedKnob(recreated.writeJSON(), Unison::Fine) == 0.9);
        REQUIRE(recreated.getCurrentIndex() == 0);
        auto& group = recreated.getParamGroup();
        auto* fine = group.getKnob<juce::Slider>(Unison::Fine);
        REQUIRE(float(fine->getValue()) == 0.2f);
        REQUIRE(float(group.getKnob<juce::Slider>(Unison::Pan)->getValue()) == 0.1f);
        REQUIRE(group.getKnob<juce::Slider>(Unison::Phase)->getValue() == 0.25);
        REQUIRE(unison.revision() == revision);
        REQUIRE(unison.getDetune(1) == detune);

        fine->setValue(0.3, juce::sendNotificationSync);
        REQUIRE(unison.getDetune(0) < 0.0);
        fine->setValue(0.7, juce::sendNotificationSync);
        REQUIRE(unison.getDetune(0) > 0.0);
        REQUIRE(unison.getGraphicParams().voices[0].finePct == 0.7f);
        REQUIRE(unison.getDetune(1) == detune);
        REQUIRE(recreated.getCurrentIndex() == 0);
    }
    REQUIRE(unison.revision() == revision + 2);
    REQUIRE(unison.getDetune(1) == detune);
}

TEST_CASE("Deferred Unison displays stay on the selected voice when another voice is commanded",
          "[cycle][unison-state][integration][presentation][commands]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& panel = repo.get<UnisonUI>("UnisonUI");
    auto& unison = repo.get<Unison>("Unison");
    REQUIRE(panel.readJSON(initialState()));
    unison.audioThreadUpdate();
    REQUIRE(panel.getCurrentIndex() == 0);
    auto& group = panel.getParamGroup();
    group.setKnobValue(Unison::Fine, 0.25, false, true);
    REQUIRE(unison.setParameter(Unison::Fine, 0.9, 1));
    const double otherVoice = unison.getDetune(1);
    REQUIRE(savedKnob(panel.writeJSON(), Unison::Fine) == 0.9);
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    auto* fine = group.getKnob<juce::Slider>(Unison::Fine);
    REQUIRE(fine->getValue() == 0.25);
    REQUIRE(group.getKnobValue(Unison::Fine) == 0.25);
    REQUIRE(unison.getGraphicParams().voices[0].finePct == 0.25f);
    fine->setValue(0.75, juce::sendNotificationSync);
    REQUIRE(unison.getGraphicParams().voices[0].finePct == 0.75f);
    REQUIRE(unison.getDetune(0) > 0.0);
    REQUIRE(unison.getDetune(1) == otherVoice);
}

TEST_CASE("Unison Fine labels retain their original width breakpoints",
          "[cycle][unison-state][integration][presentation]") {
    CycleTestHarness harness;
    auto& panel = harness.getRepo().get<UnisonUI>("UnisonUI");
    const struct LabelCase {
        int width;
        const char* text;
    } cases[] {
        { 249, "dtn%" }, { 250, "dtn %" }, { 299, "dtn %" }, { 300, "dtune %" }
    };
    for (const auto& label : cases) {
        panel.setSize(label.width, 120);
        REQUIRE(panel.getKnobName(Unison::Fine) == label.text);
    }
}
