#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>
#include <UI/Widgets/Knob.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Audio/Effects/Equalizer.h"
#include "../../Audio/Effects/Reverb.h"
#include "../../UI/Effects/DelayUI.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/EqualizerUI.h"
#include "../../UI/Effects/ReverbUI.h"
#include "../../UI/Effects/UnisonUI.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;

    double savedValue(const juce::var& object, int parameter) {
        const juce::var values = PresetJson::property(object, "knobs");
        REQUIRE(values.getArray() != nullptr);
        return double(values.getArray()->getReference(parameter));
    }

    void dispatchDisplays() {
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
    }

    template<class Dsp>
    void requireLatestCommand(DirectEffectUI& panel, Dsp& effect, int parameter) {
        auto& group = panel.getParamGroup();
        auto* knob = group.getKnob<juce::Slider>(parameter);
        REQUIRE(knob != nullptr);
        const double previousDisplay = knob->getValue();
        group.setKnobValue(parameter, 0.35, false, true);
        REQUIRE(knob->getValue() == previousDisplay);
        REQUIRE(effect.parameters().commandValue(parameter) == 0.35);
        REQUIRE(savedValue(panel.writeJSON(), parameter) == 0.35);
        const auto groupValues = group.writeKnobJSON();
        REQUIRE(double(groupValues.getArray()->getReference(parameter)) == 0.35);

        // A newer engine command wins over an already queued widget notification.
        REQUIRE(effect.parameters().setParameter(parameter, 0.65).accepted);
        REQUIRE(savedValue(panel.writeJSON(), parameter) == 0.65);
        dispatchDisplays();
        REQUIRE(knob->getValue() == 0.65);
        REQUIRE(group.getKnobValue(parameter) == 0.65);
        REQUIRE(effect.parameters().commandValue(parameter) == 0.65);

        const auto revision = effect.parameters().revision();
        knob->setValue(0.25, juce::sendNotificationSync);
        knob->setValue(0.75, juce::sendNotificationSync);
        REQUIRE(effect.parameters().revision() == revision + 2);
        REQUIRE(effect.parameters().commandValue(parameter) == 0.75);
        REQUIRE(savedValue(panel.writeJSON(), parameter) == 0.75);

        REQUIRE(effect.parameters().setEnabled(true));
        REQUIRE(panel.isEffectEnabled());
        auto* enable = dynamic_cast<juce::Button*>(panel.getComponent(CycleTour::TargEffectEnable));
        REQUIRE(enable != nullptr);
        enable->triggerClick();
        dispatchDisplays();
        REQUIRE_FALSE(effect.isEnabled());
        REQUIRE_FALSE(panel.isEffectEnabled());
        enable->triggerClick();
        dispatchDisplays();
        REQUIRE(effect.isEnabled());
        REQUIRE(panel.isEffectEnabled());
    }
}

TEST_CASE("Original direct effect controls delegate live and deferred commands to engine state",
          "[cycle][direct-effect-state][integration][presentation]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    const auto unisonBefore = repo.get<UnisonUI>("UnisonUI").writeJSON();

    requireLatestCommand(repo.get<DelayUI>("DelayUI"), repo.get<CycDelay>("Delay"), CycDelay::Wet);
    requireLatestCommand(repo.get<ReverbUI>("ReverbUI"), repo.get<ReverbEffect>("ReverbEffect"), ReverbEffect::Wet);
    requireLatestCommand(repo.get<EqualizerUI>("EqualizerUI"), repo.get<Equalizer>("Equalizer"), Equalizer::Band3Gain);

    const bool unisonUnchanged = juce::JSON::toString(repo.get<UnisonUI>("UnisonUI").writeJSON())
            == juce::JSON::toString(unisonBefore);
    REQUIRE(unisonUnchanged);
}

TEST_CASE("One effect registry serializes domain commands before direct effect displays settle",
          "[cycle][direct-effect-state][integration][persistence]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& registry = repo.get<CycleEffectsDocument>("CycleEffectsDocument");
    auto& document = repo.get<Document>("Document");
    document.registerSavable(&registry);
    const auto before = registry.writeJSON();

    repo.get<DelayUI>("DelayUI").getParamGroup().setKnobValue(CycDelay::Wet, 0.33, false, true);
    repo.get<ReverbUI>("ReverbUI").getParamGroup().setKnobValue(ReverbEffect::Wet, 0.44, false, true);
    repo.get<EqualizerUI>("EqualizerUI").getParamGroup().setKnobValue(Equalizer::Band2Gain, 0.66, false, true);
    const auto root = document.exportPresetJSON();
    const auto effects = PresetJson::property(PresetJson::property(root, "preset"), "effects");
    REQUIRE(savedValue(PresetJson::property(effects, "Delay"), CycDelay::Wet) == 0.33);
    REQUIRE(savedValue(PresetJson::property(effects, "Reverb"), ReverbEffect::Wet) == 0.44);
    REQUIRE(savedValue(PresetJson::property(effects, "EQ"), Equalizer::Band2Gain) == 0.66);

    for (const char* key : { "Unison", "Waveshaper", "ImpulseModeller" }) {
        INFO("retained registry section=" << key);
        const bool unchanged = juce::JSON::toString(PresetJson::property(effects, key))
                == juce::JSON::toString(PresetJson::property(before, key));
        REQUIRE(unchanged);
    }
}

TEST_CASE("Recreating original direct effect presentation does not reapply defaults or mutate DSP targets",
          "[cycle][direct-effect-state][integration][lifetime]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& delay = repo.get<CycDelay>("Delay");
    auto& reverb = repo.get<ReverbEffect>("ReverbEffect");
    auto& equalizer = repo.get<Equalizer>("Equalizer");
    REQUIRE(delay.parameters().setParameter(CycDelay::Wet, 0.23).accepted);
    REQUIRE(reverb.parameters().setParameter(ReverbEffect::Wet, 0.34).accepted);
    REQUIRE(equalizer.parameters().setParameter(Equalizer::Band3Gain, 0.67).accepted);
    const auto delayRevision = delay.parameters().revision();
    const auto reverbRevision = reverb.parameters().revision();
    const auto eqRevision = equalizer.parameters().revision();
    const auto eqCurrent = equalizer.getGain(Equalizer::Band3Gain);
    const auto eqTarget = equalizer.getGainTarget(Equalizer::Band3Gain);

    {
        DelayUI delayView(&repo, &delay);
        ReverbUI reverbView(&repo, &reverb);
        EqualizerUI eqView(&repo, &equalizer);
        delayView.init();
        reverbView.init();
        eqView.init();
        REQUIRE(savedValue(delayView.writeJSON(), CycDelay::Wet) == 0.23);
        REQUIRE(savedValue(reverbView.writeJSON(), ReverbEffect::Wet) == 0.34);
        REQUIRE(savedValue(eqView.writeJSON(), Equalizer::Band3Gain) == 0.67);
    }

    REQUIRE(delay.parameters().revision() == delayRevision);
    REQUIRE(reverb.parameters().revision() == reverbRevision);
    REQUIRE(equalizer.parameters().revision() == eqRevision);
    REQUIRE(equalizer.getGain(Equalizer::Band3Gain) == eqCurrent);
    REQUIRE(equalizer.getGainTarget(Equalizer::Band3Gain) == eqTarget);
}

TEST_CASE("Recreated direct effect knobs retain original reset values rather than current commands",
          "[cycle][direct-effect-state][integration][defaults]") {
    CycleTestHarness harness;
    auto& repo = harness.getRepo();
    ScopedPresetLoadSuppression suppression(repo);
    auto& delay = repo.get<CycDelay>("Delay");
    auto& equalizer = repo.get<Equalizer>("Equalizer");
    REQUIRE(delay.parameters().setParameter(CycDelay::Wet, 0.23).accepted);
    REQUIRE(equalizer.parameters().setParameter(Equalizer::Band1Freq, 0.27).accepted);
    DelayUI delayView(&repo, &delay);
    EqualizerUI eqView(&repo, &equalizer);
    delayView.init();
    eqView.init();

    const auto reset = [](Knob& knob) {
        const juce::Point<float> position { 10.f, 10.f };
        const auto now = juce::Time::getCurrentTime();
        const juce::MouseEvent press {
            juce::Desktop::getInstance().getMainMouseSource(), position,
            juce::ModifierKeys::middleButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
            &knob, &knob, now, position, now, 1, false
        };
        knob.mouseDown(press);
        dispatchDisplays();
    };
    reset(*delayView.getParamGroup().getKnob<Knob>(CycDelay::Wet));
    reset(*eqView.getParamGroup().getKnob<Knob>(Equalizer::Band1Freq));
    REQUIRE(delay.parameters().commandValue(CycDelay::Wet) == 0.5);
    REQUIRE(equalizer.parameters().commandValue(Equalizer::Band1Freq) == 1.0);
}
