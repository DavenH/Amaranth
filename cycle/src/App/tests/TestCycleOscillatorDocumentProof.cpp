#include <cstdlib>
#include <functional>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/ParameterValueCodec.h>
#include <App/Settings.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "App/tests/Support/CycleTestHarness.h"
#include "App/tests/Support/HeadlessRealSource.h"
#include "Support/OscillatorDocumentTrace.h"
#include "App/CycleEffectsDocument.h"
#include "Audio/OscillatorLayerState.h"
#include "UI/Panels/OscControlPanel.h"
#include "Util/CycleEnums.h"

namespace {
    using juce::String;
    using juce::var;
    using namespace OscillatorDocumentTestSupport;

    var cachedValues(ParameterGroup& group, bool normalized) {
        juce::Array<var> values;
        for (int index = 0; index < group.getNumParams(); ++index) {
            const double value = group.getKnobValue(index);
            values.add(normalized ? juce::jlimit(0.0, 1.0, value) : value);
        }
        return var(values);
    }

    var savedWith(const var& values) {
        auto result = PresetJson::object();
        result->setProperty("knobs", values);
        return PresetJson::toVar(result);
    }

    class CapturedValues final : public ParameterValueCodec::Values {
    public:
        explicit CapturedValues(var values) : values(std::move(values)) {
        }

        int parameterCount() const override { return values.size(); }
        double parameterValue(int index) const override { return double(values[index]); }

    private:
        const var values;
    };

    String modelXML(const var& values) {
        const CapturedValues snapshot(values);
        juce::XmlElement root("Preset");
        ParameterValueCodec::writeXML(*root.createNewChildElement("OscControls"), snapshot);
        return root.toString();
    }

    var controlState(OscControlPanel& panel, SynthAudioSource& source,
                     const ControllerLog& controllers) {
        auto result = PresetJson::object();
        auto& group = panel.getParamGroup();
        juce::Array<var> displays;
        for (int index = 0; index < group.getNumParams(); ++index) {
            displays.add(group.getKnob<juce::Slider>(index)->getValue());
        }
        juce::XmlElement xml("Preset");
        panel.writeXML(&xml);
        result->setProperty("commands", cachedValues(group, false));
        result->setProperty("display", var(displays));
        result->setProperty("saved", panel.writeJSON());
        result->setProperty("xml", xml.toString());
        // This separate projection records the approved MODEL-save expectation, not original output.
        const auto model = cachedValues(group, true);
        result->setProperty("approvedLatestModelSave", savedWith(model));
        result->setProperty("approvedLatestModelXML", modelXML(model));
        result->setProperty("source", sourceState(source));
        result->setProperty("controllerCount", controllers.count);
        return PresetJson::toVar(result);
    }

    struct OriginalOscillator {
        OriginalOscillator() :
                repo        (harness.getRepo())
            ,   document    (repo.get<Document>("Document"))
            ,   panel       (repo.get<OscControlPanel>("OscControlPanel"))
            ,   source      (repo.get<SynthAudioSource>("SynthAudioSource"))
            ,   suppression (repo)
            ,   graphics    (repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime), false) {
            document.registerSavable(&repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
            const juce::File file(String(CYCLE_SOURCE_DIR) + "/content/presets/Epiano2.cyc");
            REQUIRE(document.open(file.getFullPathName()));
            observer = new ControllerObservingVoice(repo, controllers);
            source.synth.addVoice(observer);
        }

        void set(int index, double value, bool queued = false) {
            panel.getParamGroup().setKnobValue(index, value, false, queued);
        }

        void resetHalf() {
            for (int index = 0; index < OscControlPanel::numSliders; ++index) {
                set(index, 0.5);
            }
            controllers.clear();
        }

        var state() {
            auto result = controlState(panel, source, controllers);
            result.getDynamicObject()->setProperty("exportAlias", document.exportSavableJSON("OscControlPanel"));
            return result;
        }

        var input(double rate) {
            auto result = PresetJson::object();
            result->setProperty("preset", "Epiano2.cyc");
            result->setProperty("configuration", RealSourceTestSupport::captureConfiguration(repo));
            result->setProperty("root", document.exportPresetJSON());
            result->setProperty("sampleRate", rate);
            result->setProperty("seedSalt", source.getVoiceSeedSalt());
            result->setProperty("randomSeed", RealSourceTestSupport::randomSeed);
            result->setProperty("initialModWheel", RealSourceTestSupport::initialModWheel);
            result->setProperty("graphicsRealtime", false);
            result->setProperty("observer", "One additional real SynthesizerVoice delegates controller behavior and stays inactive");
            return PresetJson::toVar(result);
        }

        void prepare(const char* profile, double rate) {
            if (String(profile) == "unison") {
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
            RealSourceTestSupport::prepareSource(repo, rate, RealSourceTestSupport::initialModWheel);
            controllers.clear();
        }

        ControllerLog controllers;
        CycleTestSupport::CycleTestHarness harness;
        SingletonRepo& repo;
        Document& document;
        OscControlPanel& panel;
        SynthAudioSource& source;
        CycleTestSupport::ScopedPresetLoadSuppression suppression;
        juce::ScopedValueSetter<int> graphics;
        ControllerObservingVoice* observer {};
    };

    void dispatchDisplays(OriginalOscillator& fixture) {
        const int before = fixture.controllers.count;
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(50));
        REQUIRE(fixture.controllers.count == before);
    }

    var engineCheckpoint(OriginalOscillator& fixture, int block) {
        auto result = PresetJson::object();
        result->setProperty("block", block);
        result->setProperty("source", sourceState(fixture.source));
        result->setProperty("commands", cachedValues(fixture.panel.getParamGroup(), false));
        result->setProperty("controllerCount", fixture.controllers.count);
        return PresetJson::toVar(result);
    }

    void requireNoDomainWork(const var& trace) {
        for (const char* field : { "meshCopies", "ownerCopies", "jsonWrites", "xmlWrites",
                                   "jsonReads", "guideFills", "guideBakes" }) {
            INFO("work field=" << field);
            REQUIRE(PresetJson::intProperty(trace, field) == 0);
        }
    }

    var captureStartup() {
        ControllerLog controllers;
        const auto input = RealSourceTestSupport::HeadlessRealSource::smokeInput();
        RealSourceTestSupport::HeadlessRealSource runtime(input);
        auto* observer = new ControllerObservingVoice(runtime.repo, controllers);
        runtime.source->synth.addVoice(observer);
        auto result = PresetJson::object();
        result->setProperty("sourceBeforeControls", sourceState(*runtime.source));
        REQUIRE(runtime.source->getOutputGain() == 0.f);
        OscControlPanel panel(&runtime.repo);
        result->setProperty("controlConstructor", controlState(panel, *runtime.source, controllers));
        REQUIRE(panel.getParamGroup().getNumParams() == 0);
        REQUIRE(controllers.count == 0);
        runtime.oscillatorDocument->applyStartupDefaults();
        panel.init();
        result->setProperty("appliedDefaults", controlState(panel, *runtime.source, controllers));
        result->setProperty("startupControllers", controllers.writeJSON());
        REQUIRE(controllers.count == 2);
        REQUIRE(controllers.events[0].controller == Synthesizer::OctaveParam);
        REQUIRE(controllers.events[1].controller == Synthesizer::SpeedParam);
        REQUIRE(runtime.source->getOutputGain() == CycleDsp::outputGain(0.5f));
        REQUIRE(runtime.source->getVoiceLengthSeconds() == float(CycleDsp::voiceLengthSeconds(0.5f)));
        controllers.clear();
        REQUIRE(panel.readJSON(panel.writeJSON()));
        REQUIRE(controllers.count == 2);
        result->setProperty("sameDefaultsAppliedAgain", controlState(panel, *runtime.source, controllers));
        result->setProperty("repeatedControllers", controllers.writeJSON());
        REQUIRE_FALSE(observer->isVoiceActive());
        return PresetJson::toVar(result);
    }

    var captureCodecs() {
        OriginalOscillator fixture;
        auto result = PresetJson::object();
        const std::pair<const char*, const char*> jsonCases[] {
                { "json/invalid", "null" },
                { "json/missing-knobs", "{}" },
                { "json/non-array", "{\"knobs\":17}" },
                { "json/empty", "{\"knobs\":[]}" },
                { "json/prefix", "{\"knobs\":[0.31]}" },
                { "json/objects-and-surplus", "{\"knobs\":[{\"value\":0.62},{},{\"value\":0.44},0.8]}" },
                { "json/raw-outside-unit", "{\"knobs\":[-0.25,1.25,1.25]}" },
                { "json/coercions", "{\"knobs\":[true,\"0.75\",null]}" } };
        for (const auto& item : jsonCases) {
            fixture.resetHalf();
            auto entry = PresetJson::object();
            const auto request = juce::JSON::parse(item.second);
            entry->setProperty("request", request);
            entry->setProperty("before", fixture.state());
            entry->setProperty("accepted", fixture.panel.readJSON(request));
            entry->setProperty("after", fixture.state());
            entry->setProperty("controllers", fixture.controllers.writeJSON());
            result->setProperty(item.first, PresetJson::toVar(entry));
        }
        const std::pair<const char*, const char*> xmlCases[] {
                { "xml/missing-controls", "<Preset/>" },
                { "xml/missing-knobs", "<Preset><OscControls/></Preset>" },
                { "xml/empty", "<Preset><OscControls><Knobs/></OscControls></Preset>" },
                { "xml/ordered-sparse-repeated", "<Preset><OscControls><Knobs>"
                  "<Knob number='2' value='0.42'/><Knob number='0' value='0.65'/>"
                  "<Knob number='1' value='0.7'/><Knob number='2' value='0.42'/>"
                  "<Knob number='2'/><Knob number='-1' value='0.1'/>"
                  "<Knob number='9' value='0.2'/><Knob value='0.4'/><Other/>"
                  "</Knobs></OscControls></Preset>" } };
        for (const auto& item : xmlCases) {
            fixture.resetHalf();
            auto request = juce::parseXML(item.second);
            REQUIRE(request != nullptr);
            auto entry = PresetJson::object();
            entry->setProperty("request", request->toString());
            entry->setProperty("before", fixture.state());
            entry->setProperty("accepted", fixture.panel.readXML(request.get()));
            entry->setProperty("after", fixture.state());
            entry->setProperty("controllers", fixture.controllers.writeJSON());
            result->setProperty(item.first, PresetJson::toVar(entry));
        }
        return PresetJson::toVar(result);
    }

    var captureLive(const char* profile, double rate) {
        REQUIRE(MeshOperationDiagnostics::enabled());
        OriginalOscillator fixture;
        fixture.prepare(profile, rate);
        auto result = PresetJson::object();
        result->setProperty("input", fixture.input(rate));
        result->setProperty("profile", profile);
        auto steps = PresetJson::object();
        const auto command = [&](int block) {
            switch (block) {
                case 4:
                case 7:
                    fixture.set(OscControlPanel::Speed, block == 4 ? 0.21 : 0.58);
                    fixture.set(OscControlPanel::Volume, block == 4 ? 0.79 : 0.22);
                    steps->setProperty("targets/" + String(block), fixture.state());
                    break;
                case 8:
                    fixture.set(OscControlPanel::Octave, 0.7);
                    break;
                case 9:
                    fixture.set(OscControlPanel::Speed, 0.61, true);
                    fixture.set(OscControlPanel::Volume, 0.23, true);
                    steps->setProperty("queued/before-sample-length", fixture.state());
                    break;
                case 10: {
                    const int before = fixture.controllers.count;
                    fixture.panel.setLengthInSeconds(1.234f);
                    REQUIRE(fixture.controllers.count == before);
                    steps->setProperty("queued/after-sample-length", fixture.state());
                    break;
                }
                case 12:
                    steps->setProperty("queued/before-flush", fixture.state());
                    dispatchDisplays(fixture);
                    steps->setProperty("queued/after-flush", fixture.state());
                    break;
                case 16: {
                    const int before = fixture.controllers.count;
                    fixture.set(OscControlPanel::Speed,
                            fixture.panel.getParamGroup().getKnobValue(OscControlPanel::Speed));
                    REQUIRE(fixture.controllers.count == before + 1);
                    steps->setProperty("same-value-dispatch", fixture.state());
                    break;
                }
                case 24:
                    fixture.set(OscControlPanel::Octave, 0.2);
                    break;
                default:
                    break;
            }
        };
        const auto trace = renderSourceTrace(fixture.repo, fixture.controllers, *fixture.observer,
                command, [&](int block) { return engineCheckpoint(fixture, block); });
        requireNoDomainWork(trace);
        REQUIRE(fixture.controllers.count == 6);
        result->setProperty("steps", PresetJson::toVar(steps));
        result->setProperty("trace", trace);
        return PresetJson::toVar(result);
    }

    var fallbackJSON(const var& model, bool explicitValues) {
        juce::Array<var> knobs;
        for (int index = 0; index < OscControlPanel::numSliders; ++index) {
            auto value = PresetJson::object();
            if (explicitValues) {
                value->setProperty("value", model[index]);
            }
            knobs.add(PresetJson::toVar(value));
        }
        return savedWith(var(knobs));
    }

    std::unique_ptr<juce::XmlElement> fallbackXML(const var& model, bool explicitValues) {
        auto root = std::make_unique<juce::XmlElement>("Preset");
        auto* knobs = root->createNewChildElement("OscControls")->createNewChildElement("Knobs");
        for (int index : { OscControlPanel::Volume, OscControlPanel::Speed }) {
            auto* knob = knobs->createNewChildElement("Knob");
            knob->setAttribute("number", index);
            if (explicitValues) {
                knob->setAttribute("value", double(model[index]));
            }
        }
        return root;
    }

    var captureFallback(bool xml, bool approvedEquivalent) {
        REQUIRE(MeshOperationDiagnostics::enabled());
        OriginalOscillator fixture;
        fixture.prepare("filter", 44100.0);
        auto result = PresetJson::object();
        result->setProperty("input", fixture.input(44100.0));
        result->setProperty("approvedEquivalent", approvedEquivalent);
        result->setProperty("contract", "MODEL/latest accepted values; equivalent oracle uses explicit original commands, not altered production");
        auto steps = PresetJson::object();
        const auto command = [&](int block) {
            if (block == 4) {
                fixture.set(OscControlPanel::Speed, 0.61, true);
                fixture.set(OscControlPanel::Volume, 0.23, true);
                steps->setProperty("queued", fixture.state());
            } else if (block == 7) {
                const auto model = cachedValues(fixture.panel.getParamGroup(), true);
                if (xml) {
                    const auto request = fallbackXML(model, approvedEquivalent);
                    steps->setProperty("request", request->toString());
                    REQUIRE(fixture.panel.readXML(request.get()));
                } else {
                    const auto request = fallbackJSON(model, approvedEquivalent);
                    steps->setProperty("request", request);
                    REQUIRE(fixture.panel.readJSON(request));
                }
                steps->setProperty("after-fallback", fixture.state());
            } else if (block == 12) {
                dispatchDisplays(fixture);
                steps->setProperty("after-flush", fixture.state());
            }
        };
        const auto trace = renderSourceTrace(fixture.repo, fixture.controllers, *fixture.observer,
                command, [&](int block) { return engineCheckpoint(fixture, block); });
        requireNoDomainWork(trace);
        result->setProperty("steps", PresetJson::toVar(steps));
        result->setProperty("trace", trace);
        return PresetJson::toVar(result);
    }

    void approveQueuedSave(var state) {
        auto* object = state.getDynamicObject();
        REQUIRE(object != nullptr);
        object->setProperty("saved", PresetJson::property(state, "approvedLatestModelSave"));
        object->setProperty("xml", PresetJson::property(state, "approvedLatestModelXML"));
        object->setProperty("exportAlias", PresetJson::property(state, "approvedLatestModelSave"));
    }

    var approvedExpected(const var& reference, const String& name) {
        if (name.startsWith("live/")) {
            auto expected = PresetJson::property(reference, name).clone();
            auto steps = PresetJson::property(expected, "steps");
            for (const char* phase : { "queued/before-sample-length", "queued/after-sample-length",
                                       "queued/before-flush" }) {
                approveQueuedSave(PresetJson::property(steps, phase));
            }
            return expected;
        }
        if (name.startsWith("fallback/")) {
            const String equivalent = name.upToLastOccurrenceOf("/", true, false) + "approved-equivalent";
            auto expected = PresetJson::property(reference, equivalent).clone();
            auto steps = PresetJson::property(expected, "steps");
            approveQueuedSave(PresetJson::property(steps, "queued"));
            // Only the missing request changes authority. Its resulting PCM/state must exactly
            // match a separate original scene driven by explicit latest-value commands.
            if (name.endsWith("original")) {
                const auto original = PresetJson::property(reference, name);
                steps.getDynamicObject()->setProperty("request",
                        PresetJson::property(PresetJson::property(original, "steps"), "request"));
                expected.getDynamicObject()->setProperty("approvedEquivalent", false);
            }
            return expected;
        }
        return PresetJson::property(reference, name);
    }

    var captureCase(const String& name) {
        if (name == "startup") {
            return captureStartup();
        }
        if (name == "codecs") {
            return captureCodecs();
        }
        if (name.startsWith("live/")) {
            const auto parts = juce::StringArray::fromTokens(name, "/", "");
            return captureLive(parts[1].toRawUTF8(), parts[2].getDoubleValue());
        }
        return captureFallback(name.contains("/xml/"), name.endsWith("approved-equivalent"));
    }
}

TEST_CASE("Extracted oscillator owner preserves frozen control and source output with explicit approved deltas",
          "[cycle][oscillator-document-proof][parity]") {
    const char* output = std::getenv("AMARANTH_OSCILLATOR_DOCUMENT_WRITE_REFERENCE");
    const char* reference = std::getenv("AMARANTH_OSCILLATOR_DOCUMENT_REFERENCE");
    if (output == nullptr && reference == nullptr) {
        SKIP("Explicit pre-extraction capture/comparison requested through AMARANTH_OSCILLATOR_DOCUMENT_* only");
    }
    auto result = PresetJson::object();
    const char* selected = std::getenv("AMARANTH_OSCILLATOR_DOCUMENT_CASE");
    for (const char* name : { "startup", "codecs", "live/filter/44100", "live/filter/48000",
                            "live/unison/44100", "live/unison/48000", "fallback/json/original",
                            "fallback/json/approved-equivalent", "fallback/xml/original",
                            "fallback/xml/approved-equivalent" }) {
        if (selected != nullptr && String(selected) != name) {
            continue;
        }
        INFO("original oscillator document case=" << name);
        result->setProperty(name, captureCase(name));
    }
    REQUIRE(result->getProperties().size() > 0);
    if (reference != nullptr) {
        const juce::File file(String::fromUTF8(reference));
        REQUIRE(file.existsAsFile());
        const auto expected = juce::JSON::parse(file);
        const auto& cases = result->getProperties();
        for (int index = 0; index < cases.size(); ++index) {
            const auto key = cases.getName(index);
            INFO("original repeat=" << key.toString().toStdString());
            RealSourceTestSupport::compareTrace(cases.getValueAt(index), approvedExpected(expected, key.toString()));
        }
    }
    if (output != nullptr) {
        const juce::File file(String::fromUTF8(output));
        REQUIRE_FALSE(file.existsAsFile());
        REQUIRE(file.replaceWithText(juce::JSON::toString(PresetJson::toVar(result))));
    }
}
