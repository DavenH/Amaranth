#include <cstdlib>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/SingletonRepo.h>
#include <UI/Widgets/Knob.h>

#include "Support/CycleTestHarness.h"
#include "Support/IrModellerTestSupport.h"
#include "Support/RealSourceTrace.h"
#include "../CycleEffectsDocument.h"
#include "../CycleTour.h"
#include "../Initializer.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Effects/EqualizerUI.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../UI/Effects/ReverbUI.h"
#include "../../UI/Effects/UnisonUI.h"
#include "../../UI/Effects/WaveshaperUI.h"
#include "../../UI/Panels/OscControlPanel.h"

namespace {
    using juce::String;
    using juce::var;

    var seedEffects() {
        return juce::JSON::parse(R"({
            "ImpulseModeller":{"enabled":true,"waveLoaded":false,"wavePath":"","knobs":[0.43,0.5,0.1]},
            "Unison":{"enabled":true,"groupMode":false,"knobs":[0.2,0.7,0.1,0.2,0.05,0.5,0.75],
                      "voices":[{"fine":0.2,"pan":0.1,"phase":0.25},
                                {"fine":0.5,"pan":0.6,"phase":0.5},
                                {"fine":0.8,"pan":0.9,"phase":0.75}]},
            "Waveshaper":{"enabled":true,"oversampleFactor":2,"knobs":[0.45,0.5]},
            "Delay":{"enabled":true,"knobs":[0.3,0.15,0.2,0.25,0.2]},
            "Reverb":{"enabled":true,"knobs":[0.1,0.2,0.8,0.15,0.2]},
            "EQ":{"enabled":true,"knobs":[0.55,0.45,0.5,0.6,0.4,0.1,0.3,0.5,0.7,0.9]}
        })");
    }

    var controlDisplays(ParameterGroup& group) {
        juce::Array<var> values;
        for (int index = 0; index < group.getNumParams(); ++index) {
            values.add(group.getKnob<juce::Slider>(index)->getValue());
        }
        return var(values);
    }

    var presenterState(SingletonRepo& repo) {
        auto result = PresetJson::object();
        result->setProperty("ImpulseModeller", controlDisplays(repo.get<IrModellerUI>("IrModellerUI").getParamGroup()));
        auto& unison = repo.get<UnisonUI>("UnisonUI");
        result->setProperty("Unison", controlDisplays(unison.getParamGroup()));
        result->setProperty("selectedUnisonVoice", unison.getCurrentIndex());
        result->setProperty("Waveshaper", controlDisplays(repo.get<WaveshaperUI>("WaveshaperUI").getParamGroup()));
        result->setProperty("Delay", controlDisplays(repo.get<DelayUI>("DelayUI").getParamGroup()));
        result->setProperty("Reverb", controlDisplays(repo.get<ReverbUI>("ReverbUI").getParamGroup()));
        result->setProperty("EQ", controlDisplays(repo.get<EqualizerUI>("EqualizerUI").getParamGroup()));
        return PresetJson::toVar(result);
    }

    struct OriginalEffects {
        OriginalEffects() :
                repo        (harness.getRepo())
            ,   suppression (repo)
            ,   document    (repo.get<Document>("Document"))
            ,   effects     (repo.get<CycleEffectsDocument>("CycleEffectsDocument")) {
            document.registerSavable(&effects);
            const juce::File file(String(CYCLE_SOURCE_DIR) + "/content/presets/Epiano2.cyc");
            REQUIRE(document.open(file.getFullPathName()));
        }

        var input() {
            auto result = PresetJson::object();
            result->setProperty("configuration", RealSourceTestSupport::captureConfiguration(repo));
            result->setProperty("root", document.exportPresetJSON());
            auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
            result->setProperty("seedSalt", repo.get<Initializer>("Initializer").getInstanceId());
            result->setProperty("gain", double(source.getOutputGain()));
            result->setProperty("length", double(source.getVoiceLengthSeconds()));
            const auto knobs = PresetJson::property(repo.get<OscControlPanel>("OscControlPanel").writeJSON(), "knobs");
            result->setProperty("octave", double(OscControlPanel::scaleOctave(
                    static_cast<float>(double(knobs[OscControlPanel::Octave])))));
            return PresetJson::toVar(result);
        }

        void seed() {
            REQUIRE(effects.readJSON(seedEffects()));
            auto& panel = repo.get<UnisonUI>("UnisonUI");
            auto* selector = dynamic_cast<UnisonUI::VoiceSelector*>(panel.getComponent(CycleTour::TargUniVoiceSlct));
            REQUIRE(selector != nullptr);
            selector->rowClicked(2);
        }

        CycleTestSupport::CycleTestHarness harness;
        SingletonRepo& repo;
        CycleTestSupport::ScopedPresetLoadSuppression suppression;
        Document& document;
        CycleEffectsDocument& effects;
    };

    var captureCase(const char* name, const juce::File& wave) {
        INFO("original aggregate effects case=" << name);
        OriginalEffects fixture;
        const auto input = fixture.input();
        fixture.seed();
        const auto before = fixture.effects.writeJSON();
        const auto displaysBefore = presenterState(fixture.repo);
        const bool xml = String(name).startsWith("xml/");
        const double version = String(name).contains("pre-1.5") ? 1.4 : 1.9;
        fixture.document.getDetails().setProductVersion(version);
        var json = seedEffects();
        juce::XmlElement request("Preset");
        fixture.effects.writeXML(&request);
        auto* effects = request.getChildByName("Effects");
        REQUIRE(effects != nullptr);
        bool accepted;
        if (xml) {
            if (String(name) == "xml/no-effects") {
                request.deleteAllChildElements();
            } else if (String(name) == "xml/empty-effects") {
                effects->deleteAllChildElements();
            } else if (String(name) == "xml/missing-waveshaper") {
                effects->removeChildElement(effects->getChildByName("WaveshaperUI"), true);
            } else if (String(name) == "xml/missing-delay") {
                effects->removeChildElement(effects->getChildByName("DelayUI"), true);
            } else if (String(name) == "xml/wave-file") {
                auto* ir = effects->getChildByName("IrModellerUI");
                ir->setAttribute("waveLoaded", true);
                ir->setAttribute("wavePath", wave.getFullPathName());
            }
            accepted = fixture.effects.readXML(&request);
        } else {
            if (String(name) == "json/invalid-root") {
                json = var();
            } else if (String(name) == "json/missing-ir") {
                json.getDynamicObject()->removeProperty("ImpulseModeller");
            } else if (String(name) == "json/missing-unison") {
                json.getDynamicObject()->removeProperty("Unison");
            } else if (String(name) == "json/waveshaper-without-knobs") {
                PresetJson::property(json, "Waveshaper").getDynamicObject()->removeProperty("knobs");
            }
            accepted = fixture.effects.readJSON(json);
        }
        auto result = PresetJson::object();
        result->setProperty("input", input);
        result->setProperty("seed", seedEffects());
        result->setProperty("productVersion", version);
        result->setProperty("kind", xml ? "xml" : "json");
        if (xml) {
            result->setProperty("request", request.toString());
        } else {
            result->setProperty("request", json);
        }
        result->setProperty("accepted", accepted);
        result->setProperty("before", before);
        result->setProperty("displaysBefore", displaysBefore);
        result->setProperty("after", fixture.effects.writeJSON());
        result->setProperty("displaysAfter", presenterState(fixture.repo));
        juce::XmlElement saved("Preset");
        fixture.effects.writeXML(&saved);
        result->setProperty("xml", saved.toString());
        result->setProperty("exportAlias", fixture.document.exportSavableJSON("EffectGuiRegistry"));
        result->setProperty("exportSection", PresetJson::property(
                PresetJson::property(fixture.document.exportPresetJSON(), "preset"), "effects"));
        RealSourceTestSupport::prepareSource(fixture.repo, 44100.0, RealSourceTestSupport::initialModWheel);
        fixture.repo.get<SynthAudioSource>("SynthAudioSource").updateParametersToTargetForTesting();
        result->setProperty("audio", RealSourceTestSupport::renderTrace(fixture.repo));
        result->setProperty("afterAudio", fixture.effects.writeJSON());
        return PresetJson::toVar(result);
    }
}

TEST_CASE("Original aggregate effects persistence captures all six states and genuine full-source audio",
          "[cycle][effects-document][effects-document-proof][parity]") {
    if (std::getenv("AMARANTH_EFFECTS_DOCUMENT_PROOF") == nullptr
            && std::getenv("AMARANTH_EFFECTS_DOCUMENT_REFERENCE") == nullptr) {
        SKIP("Explicit aggregate effects baseline capture/comparison requested through AMARANTH_EFFECTS_DOCUMENT_* only");
    }
    IrModellerTestSupport::KnownWaves waves;
    auto proof = PresetJson::object();
    for (const char* name : {
            "json/full", "json/invalid-root", "json/missing-ir", "json/missing-unison",
            "json/waveshaper-without-knobs", "json/pre-1.5",
            "xml/full", "xml/no-effects", "xml/empty-effects", "xml/missing-waveshaper",
            "xml/missing-delay", "xml/wave-file", "xml/pre-1.5" }) {
        proof->setProperty(name, captureCase(name, waves.mono));
    }
    if (const char* path = std::getenv("AMARANTH_EFFECTS_DOCUMENT_REFERENCE")) {
        const auto expected = juce::JSON::parse(juce::File(String::fromUTF8(path)));
        REQUIRE(expected.getDynamicObject() != nullptr);
        REQUIRE(expected.getDynamicObject()->getProperties().size() == proof->getProperties().size());
        const auto& cases = proof->getProperties();
        for (int index = 0; index < cases.size(); ++index) {
            INFO("aggregate reference case=" << cases.getName(index).toString().toStdString());
            const bool equal = juce::JSON::toString(cases.getValueAt(index))
                    == juce::JSON::toString(PresetJson::property(expected, cases.getName(index)));
            REQUIRE(equal);
        }
    }
    if (const char* path = std::getenv("AMARANTH_EFFECTS_DOCUMENT_PROOF")) {
        const juce::File file(String::fromUTF8(path));
        REQUIRE_FALSE(file.existsAsFile());
        REQUIRE(file.replaceWithText(juce::JSON::toString(PresetJson::toVar(proof))));
    }
}
