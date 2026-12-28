#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>

#include "Support/CycleTestHarness.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Audio/Effects/Equalizer.h"
#include "../../Audio/Effects/Reverb.h"
#include "../../UI/Effects/DelayUI.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/EqualizerUI.h"
#include "../../UI/Effects/ReverbUI.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;
    using juce::Array;
    using juce::File;
    using juce::JSON;
    using juce::String;
    using juce::var;

    constexpr int blockSize = 512;

    var renderEffect(Effect& effect, int blocks = 16) {
        juce::AudioSampleBuffer audio(2, blockSize);
        Array<var> samples;
        samples.ensureStorageAllocated(2 * blockSize * blocks);

        for (int block = 0; block < blocks; ++block) {
            audio.clear();
            if (block == 0) {
                audio.setSample(0, 0, 1.f);
                audio.setSample(1, 0, 0.5f);
            }

            effect.process(audio);

            for (int channel = 0; channel < 2; ++channel) {
                const Buffer<float> output(audio, channel);
                for (int sample = 0; sample < blockSize; ++sample) {
                    REQUIRE(std::isfinite(output[sample]));
                    samples.add(double(output[sample]));
                }
            }
        }
        return var(samples);
    }

    void settleEffect(CycDelay& effect) {
        effect.audioThreadUpdate();
    }

    void settleEffect(ReverbEffect& effect) {
        effect.setPendingAction(ReverbEffect::blockSize, blockSize);
        effect.updateParametersToTarget();
    }

    void settleEffect(Equalizer& effect) {
        effect.clearGraphicBuffer();
        effect.updateParametersToTarget();
    }

    template<class Dsp>
    var captureEffect(PresetJson::Object& phases, const String& name,
                      GuilessEffect& panel, Dsp& effect, int blocks = 16) {
        INFO("direct effect phase=" << name.toStdString());
        REQUIRE_FALSE(phases->hasProperty(name));
        REQUIRE(effect.isEnabled() == panel.isEffectEnabled());

        settleEffect(effect);
        auto phase = PresetJson::object();
        phase->setProperty("state", panel.writeJSON());
        phase->setProperty("samples", renderEffect(effect, blocks));
        const var result = PresetJson::toVar(phase);
        phases->setProperty(name, result);
        return result;
    }

    void requireOutputChanged(const var& first, const var& second) {
        const var before = PresetJson::property(first, "samples");
        const var after = PresetJson::property(second, "samples");
        REQUIRE(before.getArray() != nullptr);
        REQUIRE(after.getArray() != nullptr);
        REQUIRE(before.getArray()->size() == after.getArray()->size());
        REQUIRE(*before.getArray() != *after.getArray());
    }

    template<class Dsp>
    void captureCommands(PresetJson::Object& phases, const String& name,
                         GuilessEffect& panel, Dsp& effect, int parameter,
                         double firstValue, double secondValue) {
        const var defaults = panel.writeJSON();
        captureEffect(phases, name + "/initial-disabled", panel, effect);

        // Reading the displayed defaults is deliberately not constructor initialization.
        REQUIRE(panel.readJSON(defaults));
        panel.setEffectEnabled(true, false, true);
        captureEffect(phases, name + "/applied-defaults", panel, effect);

        panel.getParamGroup().setKnobValue(parameter, firstValue, false);
        const var first = captureEffect(phases, name + "/target-one", panel, effect);
        panel.getParamGroup().setKnobValue(parameter, secondValue, false);
        const var second = captureEffect(phases, name + "/target-two", panel, effect);
        requireOutputChanged(first, second);

        panel.setEffectEnabled(false, false, true);
        captureEffect(phases, name + "/disabled-again", panel, effect);

        const var beforeMissing = panel.writeJSON();
        REQUIRE_FALSE(panel.readJSON(var()));
        const bool missingRetainsState = JSON::toString(panel.writeJSON())
                == JSON::toString(beforeMissing);
        REQUIRE(missingRetainsState);
        phases->setProperty(name + "/missing-json", panel.writeJSON());

        juce::XmlElement xml("Effects");
        panel.writeXML(&xml);
        phases->setProperty(name + "/xml", xml.toString());
    }

    void captureConstructorDelay(PresetJson::Object& phases) {
        CycleTestHarness harness;
        auto& repo = harness.getRepo();
        ScopedPresetLoadSuppression suppression(repo);
        auto& panel = repo.get<DelayUI>("DelayUI");
        auto& effect = repo.get<CycDelay>("Delay");

        panel.setEffectEnabled(true, false, true);
        const var constructor = captureEffect(phases, "Delay/constructor-enabled", panel, effect, 48);
        REQUIRE(panel.readJSON(panel.writeJSON()));
        const var applied = captureEffect(phases, "Delay/constructor-defaults-applied", panel, effect, 48);
        requireOutputChanged(constructor, applied);
    }

    void captureDefaultCommands(PresetJson::Object& phases) {
        CycleTestHarness harness;
        auto& repo = harness.getRepo();
        ScopedPresetLoadSuppression suppression(repo);
        repo.get<Document>("Document").getDetails().setProductVersion(2.0);

        captureCommands(phases, "Delay", repo.get<DelayUI>("DelayUI"),
                        repo.get<CycDelay>("Delay"), CycDelay::Time, 0.15, 0.25);
        captureCommands(phases, "Reverb", repo.get<ReverbUI>("ReverbUI"),
                        repo.get<ReverbEffect>("ReverbEffect"), ReverbEffect::Wet, 0.15, 0.75);
        captureCommands(phases, "EQ", repo.get<EqualizerUI>("EqualizerUI"),
                        repo.get<Equalizer>("Equalizer"), Equalizer::Band3Gain, 0.25, 0.75);
    }

    void capturePreset(PresetJson::Object& phases, const String& presetName) {
        CycleTestHarness harness;
        auto& repo = harness.getRepo();
        ScopedPresetLoadSuppression suppression(repo);
        auto& document = repo.get<Document>("Document");
        document.registerSavable(&repo.get<CycleEffectsDocument>("CycleEffectsDocument"));

        const File preset(String(CYCLE_SOURCE_DIR) + "/content/presets/" + presetName + ".cyc");
        REQUIRE(preset.existsAsFile());
        REQUIRE(document.open(preset.getFullPathName()));

        captureEffect(phases, presetName + "/Delay", repo.get<DelayUI>("DelayUI"),
                      repo.get<CycDelay>("Delay"));
        captureEffect(phases, presetName + "/Reverb", repo.get<ReverbUI>("ReverbUI"),
                      repo.get<ReverbEffect>("ReverbEffect"));
        captureEffect(phases, presetName + "/EQ", repo.get<EqualizerUI>("EqualizerUI"),
                      repo.get<Equalizer>("Equalizer"));
    }

    void writeOrCompareProof(const var& proof) {
        if (const char* path = std::getenv("AMARANTH_DIRECT_EFFECT_REFERENCE")) {
            const File reference(String::fromUTF8(path));
            REQUIRE(reference.existsAsFile());
            const var expected = JSON::parse(reference);
            REQUIRE(PresetJson::getObject(expected) != nullptr);
            const auto& actualPhases = proof.getDynamicObject()->getProperties();
            REQUIRE(expected.getDynamicObject()->getProperties().size() == actualPhases.size());

            for (int index = 0; index < actualPhases.size(); ++index) {
                const auto phase = actualPhases.getName(index);
                INFO("reference phase=" << phase.toString().toStdString());
                const bool matches = JSON::toString(PresetJson::property(expected, phase))
                        == JSON::toString(actualPhases.getValueAt(index));
                REQUIRE(matches);
            }
        }

        if (const char* path = std::getenv("AMARANTH_DIRECT_EFFECT_PROOF")) {
            REQUIRE(File(String::fromUTF8(path)).replaceWithText(JSON::toString(proof)));
        }
    }
}

TEST_CASE("Direct effects preserve legacy state and real processed samples",
          "[cycle][direct-effect-state][direct-effect-proof][parity]") {
    auto phases = PresetJson::object();
    captureConstructorDelay(phases);
    captureDefaultCommands(phases);
    for (const char* preset : { "Cello", "Blinding", "AfricanHorn" }) {
        capturePreset(phases, preset);
    }
    writeOrCompareProof(PresetJson::toVar(phases));
}
