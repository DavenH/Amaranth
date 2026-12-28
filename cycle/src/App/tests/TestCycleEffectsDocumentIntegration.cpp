#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <UI/IConsole.h>
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "Support/IrModellerTestSupport.h"
#include "../CycleEffectsDocument.h"
#include "../CycleTour.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../UI/Effects/UnisonUI.h"
#include "../../UI/Effects/WaveshaperUI.h"

namespace {
    class CoordinateConsole : public IConsole {
    public:
        explicit CoordinateConsole(SingletonRepo* repo) : IConsole(repo, "EffectsCoordinateObserver") {
        }
        void write(const juce::String& value, int) override { text = value; }
        void setKeys(const juce::String&) override {
        }
        void setMouseUsage(const MouseUsage&) override {
        }
        void reset() override { text.clear(); }
        juce::String text;
    };
}

TEST_CASE("Aggregate restore refreshes real Unison selection before the next indexed edit",
          "[cycle][effects-document][integration][selection]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<CycleEffectsDocument>("CycleEffectsDocument");
    auto& model = repo.get<Unison>("Unison");
    auto& panel = repo.get<UnisonUI>("UnisonUI");
    auto state = owner.writeJSON();
    state.getDynamicObject()->setProperty("Unison", juce::JSON::parse(R"({
        "enabled":true,"groupMode":false,"knobs":[0.5,0.7,0.3,0.2,0.1,0.5,0.9],
        "voices":[{"fine":0.2,"pan":0.1,"phase":0.25},
                  {"fine":0.5,"pan":0.6,"phase":0.5},
                  {"fine":0.8,"pan":0.9,"phase":0.75}]})"));
    REQUIRE(owner.readJSON(state));
    auto* selector = dynamic_cast<UnisonUI::VoiceSelector*>(panel.getComponent(CycleTour::TargUniVoiceSlct));
    REQUIRE(selector != nullptr);
    selector->rowClicked(2);
    REQUIRE(panel.getCurrentIndex() == 2);
    REQUIRE(owner.readJSON(state));
    REQUIRE(panel.getCurrentIndex() == 0);
    model.audioThreadUpdate();
    auto* fine = panel.getParamGroup().getKnob<juce::Slider>(Unison::Fine);
    REQUIRE(float(fine->getValue()) == 0.2f);
    const float other = model.getGraphicParams().voices[2].finePct;
    fine->setValue(0.3, juce::sendNotificationSync);
    fine->setValue(0.7, juce::sendNotificationSync);
    REQUIRE(model.getGraphicParams().voices[0].finePct == 0.7f);
    REQUIRE(model.getGraphicParams().voices[2].finePct == other);
}

TEST_CASE("Aggregate IR restore refreshes raw 64-sample labels independently of the slider minimum",
          "[cycle][effects-document][integration][axis]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<CycleEffectsDocument>("CycleEffectsDocument");
    auto& panel = repo.get<IrModellerUI>("IrModellerUI");
    auto& ir = repo.get<IrModeller>("IrModeller");
    const auto file = IrModellerTestSupport::writeShortImpulseWave();
    juce::XmlElement root("Preset");
    owner.writeXML(&root);
    auto* effect = root.getChildByName("Effects")->getChildByName("IrModellerUI");
    effect->setAttribute("waveLoaded", true);
    effect->setAttribute("wavePath", file.getFullPathName());
    REQUIRE(owner.readXML(&root));
    REQUIRE(ir.commandedImpulseLength() == 64);
    REQUIRE(panel.getParamGroup().getKnob<juce::Slider>(IrModeller::Length)->getValue() == 0.0);
    CoordinateConsole console(&repo);
    auto* original = &repo.getConsole();
    ScopedLambda binding([&] { repo.setConsole(&console); }, [&] { repo.setConsole(original); });
    panel.state.currentMouse = Vertex2(1.f, 0.75f);
    panel.showCoordinates();
    REQUIRE(console.text.startsWith("smp: 64, "));
}

TEST_CASE("Destroyed original effect presenters release aggregate subscriptions before later restores",
          "[cycle][effects-document][integration][lifetime]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    auto& owner = repo.get<CycleEffectsDocument>("CycleEffectsDocument");
    {
        DelayUI delay(&repo, &repo.get<CycDelay>("Delay"));
        UnisonUI unison(&repo, &repo.get<Unison>("Unison"));
        WaveshaperUI wave(&repo);
        IrModellerUI ir(&repo);
        delay.init();
        unison.init();
        wave.init();
        ir.init();
        wave.deactivateContext();
        ir.deactivateContext();
    }
    repo.get<Document>("Document").getDetails().setProductVersion(1.9);
    const auto state = owner.writeJSON();
    REQUIRE(owner.readJSON(state));
    REQUIRE(juce::JSON::toString(owner.writeJSON()) == juce::JSON::toString(state));
}
