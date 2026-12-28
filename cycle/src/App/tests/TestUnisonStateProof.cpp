#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>
#include <vector>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>
#include <Audio/AudioHub.h>
#include <Audio/CycleDsp/UnisonCore.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../../Audio/Effects/Unison.h"
#include "../../Audio/ModulationService.h"
#include "../../Audio/SynthAudioSource.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/UnisonUI.h"
#include "../../Util/CycleEnums.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;
    using juce::Array;
    using juce::String;
    using juce::var;

    constexpr int blockSize = 256;
    constexpr int renderBlocks = 12;

    struct LegacyUnison {
        LegacyUnison() :
                repo        (harness.getRepo())
            ,   suppression (repo)
            ,   effect      (repo.get<Unison>("Unison"))
            ,   panel       (repo.get<UnisonUI>("UnisonUI")) {
        }

        CycleTestHarness harness;
        SingletonRepo& repo;
        ScopedPresetLoadSuppression suppression;
        Unison& effect;
        UnisonUI& panel;
    };

    UnisonUI::VoiceSelector& selector(UnisonUI& panel) {
        auto* result = dynamic_cast<UnisonUI::VoiceSelector*>(panel.getComponent(CycleTour::TargUniVoiceSlct));
        REQUIRE(result != nullptr);
        return *result;
    }

    void changeMode(UnisonUI& panel, bool group) {
        auto* mode = dynamic_cast<juce::ComboBox*>(panel.getComponent(CycleTour::TargUniMode));
        REQUIRE(mode != nullptr);
        mode->setSelectedId(group ? UnisonUI::Group : UnisonUI::Single, juce::sendNotificationSync);
    }

    var scalarAudioState(Unison& effect) {
        auto result = PresetJson::object();
        Array<var> voices;
        const int order = effect.getOrder(true);
        for (int index = 0; index < order; ++index) {
            auto voice = PresetJson::object();
            voice->setProperty("detune", effect.getDetune(index));
            voice->setProperty("pan", effect.getPan(index));
            voice->setProperty("phase", effect.getPhase(index));
            voices.add(PresetJson::toVar(voice));
        }
        result->setProperty("order", order);
        result->setProperty("stereo", effect.isStereo());
        result->setProperty("phased", effect.isPhased());
        result->setProperty("voices", var(voices));
        return PresetJson::toVar(result);
    }

    var graphicState(Unison& effect) {
        auto result = PresetJson::object();
        Array<var> voices;
        const auto& group = effect.getGraphicParams();
        for (const auto& data : group.voices) {
            auto voice = PresetJson::object();
            voice->setProperty("fine", data.finePct);
            voice->setProperty("detune", data.fine);
            voice->setProperty("pan", data.pan);
            voice->setProperty("phase", data.phase);
            voices.add(PresetJson::toVar(voice));
        }
        result->setProperty("order", effect.getOrder(false));
        result->setProperty("groupOrder", group.groupModeOrder);
        result->setProperty("width", group.width);
        result->setProperty("panSpread", group.panScale);
        result->setProperty("phaseSpread", group.phaseScale);
        result->setProperty("jitter", group.jitterScale);
        result->setProperty("voices", var(voices));
        return PresetJson::toVar(result);
    }

    void captureCoreLayouts(PresetJson::Object& phases) {
        CycleDsp::UnisonGroupConfiguration configuration;
        configuration.detuneWidthCents = CycleDsp::maximumUnisonDetuneCents * 0.6f;
        configuration.panSpread = 0.75f;
        configuration.phaseSpread = 0.35f;
        configuration.jitter = 0.8f;
        for (int order = 1; order <= CycleDsp::maximumUnisonOrder; ++order) {
            configuration.order = order;
            const auto layout = CycleDsp::UnisonCore::makeGroupLayout(configuration);
            Array<var> voices;
            for (int index = 0; index < layout.order; ++index) {
                const auto& data = layout[index];
                auto voice = PresetJson::object();
                voice->setProperty("fine", data.detunePosition);
                voice->setProperty("detune", data.detuneCents);
                voice->setProperty("pan", data.pan);
                voice->setProperty("phase", data.phaseCycles);
                voices.add(PresetJson::toVar(voice));
            }
            auto phase = PresetJson::object();
            phase->setProperty("order", layout.order);
            phase->setProperty("levelScale", CycleDsp::UnisonCore::voiceLevelScale(order));
            phase->setProperty("voices", var(voices));
            phases->setProperty("core/group-order-" + String(order), PresetJson::toVar(phase));
        }
    }

    void capture(PresetJson::Object& phases, const String& name, LegacyUnison& fixture) {
        INFO("Unison proof phase=" << name.toStdString());
        REQUIRE_FALSE(phases->hasProperty(name));
        REQUIRE(fixture.effect.isEnabled() == fixture.panel.isEffectEnabled());
        auto phase = PresetJson::object();
        juce::XmlElement xml("Effects");
        fixture.panel.writeXML(&xml);
        phase->setProperty("state", fixture.panel.writeJSON());
        phase->setProperty("xml", xml.toString());
        phase->setProperty("graphic", graphicState(fixture.effect));
        phase->setProperty("audio", scalarAudioState(fixture.effect));
        phase->setProperty("selectedVoice", fixture.panel.getCurrentIndex());
        phases->setProperty(name, PresetJson::toVar(phase));
    }

    void capturePublication(PresetJson::Object& phases, const String& name, LegacyUnison& fixture) {
        capture(phases, name + "/before-audio", fixture);
        fixture.effect.audioThreadUpdate();
        capture(phases, name + "/after-audio", fixture);
    }

    var individualState() {
        return juce::JSON::parse(R"({
            "enabled": true, "groupMode": false,
            "knobs": [0.45, 0.7, 0.3, 0.2, 0.15, 0.5, 0.5],
            "voices": [
                {"fine": 0.2, "pan": 0.1, "phase": 0.25},
                {"fine": 0.5, "pan": 0.6, "phase": 0.5},
                {"fine": 0.8, "pan": 0.9, "phase": 0.75}
            ]
        })");
    }

    void editVoice(UnisonUI& panel, int voice, double fine, double pan, double phase) {
        selector(panel).rowClicked(voice);
        auto& group = panel.getParamGroup();
        group.setKnobValue(Unison::Fine, fine, false);
        group.setKnobValue(Unison::Pan, pan, false);
        group.setKnobValue(Unison::Phase, phase, false);
    }

    void captureGroupCommands(PresetJson::Object& phases) {
        LegacyUnison fixture;
        auto& panel = fixture.panel;
        auto& group = panel.getParamGroup();
        capture(phases, "constructor/disabled", fixture);
        panel.setEffectEnabled(true, false, true);
        capturePublication(phases, "constructor/enabled", fixture);
        REQUIRE(panel.readJSON(panel.writeJSON()));
        capturePublication(phases, "constructor/displayed-defaults-applied", fixture);

        for (double value : { 0.25, 0.65, 1.0, 0.15 }) {
            group.setKnobValue(Unison::Order, value, false);
            capturePublication(phases, "group/order-" + String(Unison::calcOrder(value)), fixture);
        }
        for (double value : { 0.2, 0.8 }) {
            group.setKnobValue(Unison::Width, value, false);
            group.setKnobValue(Unison::PanSpread, value, false);
            group.setKnobValue(Unison::Phase, value, false);
            group.setKnobValue(Unison::Jitter, value, false);
            capture(phases, "group/target-" + String(value, 1), fixture);
        }
        panel.setEffectEnabled(false, false, true);
        capturePublication(phases, "group/disabled-retains-voices", fixture);
        panel.setEffectEnabled(true, false, true);
        capturePublication(phases, "group/reenabled", fixture);
        changeMode(panel, false);
        capturePublication(phases, "mode/group-to-individual-retains-surplus", fixture);
        changeMode(panel, true);
        capturePublication(phases, "mode/individual-to-group", fixture);
    }

    void captureIndividualCommands(PresetJson::Object& phases) {
        LegacyUnison fixture;
        auto& panel = fixture.panel;
        REQUIRE(panel.readJSON(individualState()));
        capturePublication(phases, "individual/load-three", fixture);
        const String beforeSelection = juce::JSON::toString(scalarAudioState(fixture.effect));
        selector(panel).rowClicked(2);
        REQUIRE(juce::JSON::toString(scalarAudioState(fixture.effect)) == beforeSelection);
        capture(phases, "individual/select-voice-two", fixture);
        editVoice(panel, 0, 0.15, 0.25, 0.35);
        capture(phases, "individual/voice-zero-target-one", fixture);
        editVoice(panel, 2, 0.85, 0.75, 0.65);
        capture(phases, "individual/voice-two-target", fixture);
        editVoice(panel, 0, 0.3, 0.4, 0.5);
        capture(phases, "individual/voice-zero-target-two", fixture);

        auto* add = dynamic_cast<juce::Button*>(panel.getComponent(CycleTour::TargLayerAddButton));
        auto* remove = dynamic_cast<juce::Button*>(panel.getComponent(CycleTour::TargLayerRemoveButton));
        REQUIRE(add != nullptr);
        REQUIRE(remove != nullptr);
        panel.buttonClicked(add);
        capturePublication(phases, "individual/add-voice", fixture);
        selector(panel).rowClicked(1);
        panel.buttonClicked(remove);
        capturePublication(phases, "individual/remove-middle-voice", fixture);

        std::vector<Unison::UnivoiceData> replacement {
            { 0.2f, 0.3f, 0.4f }, { 0.8f, 0.7f, 0.6f }
        };
        fixture.effect.setVoices(replacement);
        replacement[0] = Unison::UnivoiceData(0.99f, 0.99f, 0.99f);
        capturePublication(phases, "individual/replacement-is-owned-copy", fixture);
        selector(panel).rowClicked(1);
        const var roundtrip = panel.writeJSON();
        capture(phases, "individual/json-roundtrip-source-selection-one", fixture);
        REQUIRE(panel.readJSON(roundtrip));
        capturePublication(phases, "individual/json-roundtrip-restores-selection-zero", fixture);
    }

    void captureRestoreContracts(PresetJson::Object& phases) {
        LegacyUnison fixture;
        auto& panel = fixture.panel;
        REQUIRE(panel.readJSON(individualState()));
        fixture.effect.audioThreadUpdate();
        const String beforeInvalid = juce::JSON::toString(panel.writeJSON());
        REQUIRE_FALSE(panel.readJSON(var()));
        REQUIRE(juce::JSON::toString(panel.writeJSON()) == beforeInvalid);
        capture(phases, "restore/invalid-json-retains-state", fixture);

        const struct RestoreCase {
            const char* name;
            const char* json;
        } cases[] {
            { "json-missing-voices",
              R"({"enabled":true,"groupMode":false,"knobs":[0.6,0.7,0.3,0.2,0.1]})" },
            { "json-empty-arrays",
              R"({"enabled":true,"groupMode":false,"knobs":[],"voices":[]})" },
            { "json-missing-knobs",
              R"({"enabled":true,"groupMode":true})" }
        };
        for (const auto& input : cases) {
            REQUIRE(panel.readJSON(juce::JSON::parse(input.json)));
            capturePublication(phases, "restore/" + String(input.name), fixture);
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
        REQUIRE(panel.readXML(&sparse));
        capturePublication(phases, "restore/xml-ordered-duplicates-and-fallback", fixture);
        juce::XmlElement missing("Effects");
        REQUIRE(panel.readXML(&missing));
        capturePublication(phases, "restore/xml-missing-effect-in-group", fixture);

        effect->setAttribute("mode", false);
        REQUIRE(panel.readXML(&sparse));
        capturePublication(phases, "restore/xml-missing-voice-data-in-individual", fixture);
        const String beforeMissing = juce::JSON::toString(panel.writeJSON());
        REQUIRE(panel.readXML(&missing));
        REQUIRE(juce::JSON::toString(panel.writeJSON()) == beforeMissing);
        capture(phases, "restore/xml-missing-effect-in-individual", fixture);
        effect->createNewChildElement("VoiceData");
        REQUIRE(panel.readXML(&sparse));
        capturePublication(phases, "restore/xml-empty-voice-data-in-individual", fixture);
    }

    void openPreset(LegacyUnison& fixture, const char* name) {
        auto& document = fixture.repo.get<Document>("Document");
        document.registerSavable(&fixture.repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
        const juce::File preset(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(preset.existsAsFile());
        REQUIRE(document.open(preset.getFullPathName()));
    }

    void capturePresets(PresetJson::Object& phases) {
        for (const char* name : { "Cello.cyc", "Blinding.cyc", "AfricanHorn.cyc" }) {
            LegacyUnison fixture;
            openPreset(fixture, name);
            capturePublication(phases, String(name) + "/loaded", fixture);
            fixture.repo.resetSingletons();
            fixture.panel.reconcileLoadedState(false);
            capturePublication(phases, String(name) + "/lifecycle-reconciled", fixture);
        }
    }

    void prepareVoiceAudio(LegacyUnison& fixture) {
        auto& repo = fixture.repo;
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& source = repo.get<SynthAudioSource>("SynthAudioSource");
        auto& settings = repo.get<Settings>("Settings");
        settings.getDocumentSetting(DocSettings::Declick) = 0;
        settings.getDocumentSetting(DocSettings::OversampleFactorRltm) = 1;
        settings.getDocumentSetting(DocSettings::OversampleFactorRend) = 1;
        for (int group : { LayerGroups::GroupVolume, LayerGroups::GroupPitch, LayerGroups::GroupScratch,
                           LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            for (auto& layer : library.getLayerGroup(group).layers) {
                layer.props->active = false;
            }
        }
        for (auto& layer : library.getLayerGroup(LayerGroups::GroupTime).layers) {
            layer.props->active = true;
            layer.props->scratchChan = CommonEnums::Null;
        }
        REQUIRE(library.hasAnyValidLayers(LayerGroups::GroupTime));
        REQUIRE(repo.get<ModulationService>("ModulationService").readJSON(juce::JSON::parse(
                R"({"inputs":[200],"outputs":[400],"mappings":[],"utilities":[]})")));
        source.unisonOrderChanged();
        source.controlFreqChanged();
        source.publishVoiceLengthSeconds(0.25f);
        source.setEnvelopeMeshes(true);
        source.enablementChanged();
        source.prepNewVoice();
        repo.get<AudioHub>("AudioHub").prepareToPlay(blockSize, 44100.0);
        source.prepareToPlay(blockSize, 44100.0);
        source.doAudioThreadUpdates();
    }

    var renderVoiceSequence(bool changeSelection, bool changeTargets, bool groupCadence = false) {
        LegacyUnison fixture;
        openPreset(fixture, "AcidStab.cyc");
        REQUIRE(fixture.panel.readJSON(individualState()));
        fixture.effect.audioThreadUpdate();
        if (groupCadence) {
            changeMode(fixture.panel, true);
        }
        prepareVoiceAudio(fixture);
        auto& source = fixture.repo.get<SynthAudioSource>("SynthAudioSource");
        auto* voice = dynamic_cast<SynthesizerVoice*>(source.synth.getVoice(1));
        REQUIRE(voice != nullptr);
        voice->controllerMoved(Synthesizer::OctaveParam, 0);
        voice->setRandomSeedForTesting(9321);
        voice->startNote(60, 0.75f, source.synth.getSound(0).get(), 8192);
        auto checkpoints = PresetJson::object();
        Array<var> samples;
        samples.ensureStorageAllocated(2 * blockSize * renderBlocks);
        juce::AudioSampleBuffer audio(2, blockSize);
        bool audible = false;

        for (int block = 0; block < renderBlocks; ++block) {
            if (changeSelection && (block == 2 || block == 5)) {
                selector(fixture.panel).rowClicked(block == 2 ? 2 : 0);
            }
            if (changeTargets && (block == 4 || block == 7)) {
                editVoice(fixture.panel, block == 4 ? 1 : 2,
                          block == 4 ? 0.9 : 0.1, 0.3, 0.6);
            }
            if (groupCadence && block == 4) {
                fixture.panel.getParamGroup().setKnobValue(Unison::Order, 0.55, false);
                capture(checkpoints, "held-note/order-command-before-audio", fixture);
            }
            source.doAudioThreadUpdates();
            if (groupCadence && block == 8) {
                voice->stop(false);
                voice->startNote(60, 0.75f, source.synth.getSound(0).get(), 8192);
            }
            audio.clear();
            voice->renderNextBlock(audio, 0, blockSize);
            for (int channel = 0; channel < 2; ++channel) {
                const Buffer<float> output(audio, channel);
                const float energy = output.normL2();
                REQUIRE(std::isfinite(energy));
                audible |= energy > 0.f;
                for (int sample = 0; sample < blockSize; ++sample) {
                    samples.add(double(output[sample]));
                }
            }
            if (block == 0 || block == 2 || block == 4 || block == 7 || block == 8) {
                capture(checkpoints, "block-" + String(block), fixture);
            }
        }
        REQUIRE(audible);
        voice->stop(false);
        auto result = PresetJson::object();
        result->setProperty("samples", var(samples));
        result->setProperty("checkpoints", PresetJson::toVar(checkpoints));
        return PresetJson::toVar(result);
    }

    void captureVoiceAudio(PresetJson::Object& phases) {
        const var control = renderVoiceSequence(false, false);
        const var selection = renderVoiceSequence(true, false);
        const var edited = renderVoiceSequence(true, true);
        const var controlSamples = PresetJson::property(control, "samples");
        const var selectionSamples = PresetJson::property(selection, "samples");
        const var editedSamples = PresetJson::property(edited, "samples");
        REQUIRE(*controlSamples.getArray() == *selectionSamples.getArray());
        REQUIRE(*controlSamples.getArray() != *editedSamples.getArray());
        for (int sample = 0; sample < 4 * 2 * blockSize; ++sample) {
            REQUIRE(controlSamples.getArray()->getReference(sample) == editedSamples.getArray()->getReference(sample));
        }
        phases->setProperty("audio/individual-control", control);
        phases->setProperty("audio/selection-only", selection);
        phases->setProperty("audio/cross-voice-targets", edited);
        phases->setProperty("audio/group-order-publication-and-next-note", renderVoiceSequence(false, false, true));
    }

    void writeOrCompareProof(const var& proof) {
        if (const char* path = std::getenv("AMARANTH_UNISON_REFERENCE")) {
            const juce::File reference(String::fromUTF8(path));
            REQUIRE(reference.existsAsFile());
            const var expected = juce::JSON::parse(reference);
            REQUIRE(expected.getDynamicObject() != nullptr);
            const auto& phases = proof.getDynamicObject()->getProperties();
            REQUIRE(expected.getDynamicObject()->getProperties().size() == phases.size());
            for (int index = 0; index < phases.size(); ++index) {
                const auto phase = phases.getName(index);
                INFO("Unison reference phase=" << phase.toString().toStdString());
                const bool same = juce::JSON::toString(PresetJson::property(expected, phase))
                        == juce::JSON::toString(phases.getValueAt(index));
                REQUIRE(same);
            }
        }
        if (const char* path = std::getenv("AMARANTH_UNISON_PROOF")) {
            REQUIRE(juce::File(String::fromUTF8(path)).replaceWithText(juce::JSON::toString(proof)));
        }
    }
}

TEST_CASE("Original Unison controls preserve state publication and real cross-voice audio sequences",
          "[cycle][unison-state][unison-state-proof][parity]") {
    auto phases = PresetJson::object();
    captureCoreLayouts(phases);
    captureGroupCommands(phases);
    captureIndividualCommands(phases);
    captureRestoreContracts(phases);
    capturePresets(phases);
    captureVoiceAudio(phases);
    writeOrCompareProof(PresetJson::toVar(phases));
}
