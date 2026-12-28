#include <atomic>
#include <cstdlib>
#include <thread>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/CycleMorphDocument.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Doc/PresetMigrator.h>
#include <App/Settings.h>
#include <Audio/Multisample.h>
#include <Audio/PitchedSample.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <UI/Panels/ZoomPanel.h>

#include "Support/CycleTestHarness.h"
#include "Support/MorphDocumentTrace.h"
#include "Support/OscillatorDocumentTrace.h"
#include "Support/OriginalSurfaceFixture.h"
#include "../CycleEffectsDocument.h"
#include "../CycleTour.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/AudioSourceRepo.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Audio/WavAudioSource.h"
#include "../../Curve/Rasterization/Policies/Graphic/GraphicPolicies.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/PlaybackPanel.h"
#include "../../UI/VisualDsp.h"
#include "../../UI/Widgets/MidiKeyboard.h"
#include "../../Util/CycleEnums.h"

// The debugger observes public-caller phases and private range returns without changing either.
extern "C" {
  #if defined(__GNUC__)
    __attribute__((noinline))
  #endif
    void amaranthMorphProofPhase(const char* name) {
        juce::ignoreUnused(name);
        std::atomic_signal_fence(std::memory_order_seq_cst);
    }
}

namespace {
    using juce::String;
    using juce::var;
    using namespace MorphDocumentTestSupport;
    constexpr int dimensions[] { Vertex::Time, Vertex::Red, Vertex::Blue };
    constexpr int rangeSettings[] { AppSettings::UseYellowDepth, AppSettings::UseRedDepth, AppSettings::UseBlueDepth };

    var objectWith(const char* name, const var& value) {
        auto result = PresetJson::object();
        result->setProperty(name, value);
        return PresetJson::toVar(result);
    }

    juce::File workDirectory() {
        const char* path = std::getenv("AMARANTH_MORPH_DOCUMENT_WORK");
        REQUIRE(path != nullptr);
        const juce::File directory(String::fromUTF8(path));
        REQUIRE(directory.isDirectory());
        return directory;
    }

    juce::File writeWave(const char* name) {
        const auto file = workDirectory().getChildFile(name);
        REQUIRE_FALSE(file.existsAsFile());
        juce::AudioBuffer<float> audio(1, 8192);
        Buffer<float>(audio, 0).set(0.25f);
        juce::WavAudioFormat format;
        auto stream = file.createOutputStream();
        REQUIRE(stream != nullptr);
        std::unique_ptr<juce::AudioFormatWriter> writer(
                format.createWriterFor(stream.release(), 44100.0, 1, 16, {}, 0));
        REQUIRE(writer != nullptr);
        REQUIRE(writer->writeFromAudioSampleBuffer(audio, 0, audio.getNumSamples()));
        return file;
    }


    struct OriginalMorph {
        OriginalMorph() :
                repo        (harness.getRepo())
            ,   document    (repo.get<Document>("Document"))
            ,   morph       (repo.get<MorphPanel>("MorphPanel"))
            ,   source      (repo.get<SynthAudioSource>("SynthAudioSource"))
            ,   modulation  (repo.get<ModulationService>("ModulationService"))
            ,   settings    (repo.get<Settings>("Settings"))
            ,   suppression (repo)
            ,   graphics    (settings.getGlobalSetting(AppSettings::UpdateGfxRealtime), false)
            ,   routes      (source) {
            document.registerSavable(&repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
            modulation.bindSink(routes, source.getLock());
        }

        ~OriginalMorph() {
            modulation.bindSink(source, source.getLock());
        }

        void reset() {
            REQUIRE(morph.readJSON(juce::JSON::parse(
                    "{\"position\":{\"time\":0.17,\"red\":0.37,\"blue\":0.23},\"pan\":0.41,"
                    "\"viewDepth\":{\"time\":0.31,\"red\":0.25,\"blue\":0.2},"
                    "\"insertDepth\":{\"time\":0.7,\"red\":0.8,\"blue\":0.9},\"primaryAxis\":0,"
                    "\"linking\":{\"time\":true,\"red\":false,\"blue\":true},"
                    "\"rangeEnabled\":{\"time\":true,\"red\":true,\"blue\":true}}")));
            routes.clear();
        }

        void load() {
            const juce::File file(String(CYCLE_SOURCE_DIR) + "/content/presets/Epiano2.cyc");
            REQUIRE(document.open(file.getFullPathName()));
        }

        void prepare(const char* profile = "filter", double rate = 44100.0) {
            load();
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
            modulation.addInput(ModulationService::ModWheel);
            modulation.addDestination(ModulationService::TimeSurfId);
            modulation.setMapping(ModulationService::ModWheel, ModulationService::TimeSurfId, ModulationService::BlueDim);
            REQUIRE(modulation.dimensionFor(ModulationService::ModWheel,
                    ModulationService::TimeSurfId) == ModulationService::BlueDim);
            RealSourceTestSupport::prepareSource(repo, rate, RealSourceTestSupport::initialModWheel);
            routes.clear();
        }

        var state() {
            auto result = PresetJson::object();
            result->setProperty("saved", morph.writeJSON());
            juce::XmlElement xml("Preset");
            morph.writeXML(&xml);
            result->setProperty("xml", xml.toString());
            result->setProperty("exportAlias", document.exportSavableJSON("MorphPanel"));
            result->setProperty("automation", morph.exportAutomationState());
            result->setProperty("position", positionState(morph.getMorphPosition()));
            result->setProperty("offsetWithoutDepths", positionState(morph.getOffsetPosition(false)));
            result->setProperty("offsetWithDepths", positionState(morph.getOffsetPosition(true)));
            const float minimumLength = static_cast<float>(repo.get<AppConstants>("AppConstants")
                    .getRealAppConstant(Constants::MinLineLength));
            result->setProperty("constrainedInsertion", positionState(MeshCubeConstruction::constrainInsertionBox(
                    morph.getOffsetPosition(true), minimumLength)));
            juce::Array<var> values;
            juce::Array<var> depths;
            juce::Array<var> uses;
            for (int dimension : dimensions) {
                values.add(morph.getValue(dimension));
                depths.add(morph.getDepth(dimension));
                uses.add(morph.usesLineDepthFor(dimension));
            }
            result->setProperty("values", var(values));
            result->setProperty("viewDepth", var(depths));
            result->setProperty("usesDepth", var(uses));
            result->setProperty("phaseUsesDepth", morph.usesLineDepthFor(Vertex::Phase));
            result->setProperty("axis", morph.getPrimaryDimension());
            result->setProperty("primaryViewDepth", morph.getPrimaryViewDepth());
            result->setProperty("currentMidiKey", morph.getCurrentMidiKey());
            result->setProperty("auditionKey", repo.get<MidiKeyboard>("MidiKeyboard").getAuditionKey());
            result->setProperty("pan", morph.getPanSlider()->getValue());
            result->setProperty("feedback", feedbackState(modulation.feedback()));
            result->setProperty("routes", routes.writeJSON());
            result->setProperty("sourceSeedSalt", source.getVoiceSeedSalt());
            return PresetJson::toVar(result);
        }

        void flush() {
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(30));
        }

        CycleTestSupport::CycleTestHarness harness;
        SingletonRepo& repo;
        Document& document;
        MorphPanel& morph;
        SynthAudioSource& source;
        ModulationService& modulation;
        Settings& settings;
        CycleTestSupport::ScopedPresetLoadSuppression suppression;
        juce::ScopedValueSetter<int> graphics;
        RouteRecorder routes;
    };

    var defaults() {
        OriginalMorph fixture;
        auto result = PresetJson::object();
        result->setProperty("initialized", fixture.state());
        MorphPanel second(&fixture.repo);
        // Pre-init depth/midiRange arrays are undefined: deliberately do not read or encode them.
        result->setProperty("constructorControlsOnly", juce::Array<var> {
                second.getTimeSlider()->getValue(), second.getKeySlider()->getValue(),
                second.getMorphSlider()->getValue(), second.getPanSlider()->getValue() });
        second.init();
        result->setProperty("secondInitialized", second.writeJSON());
        result->setProperty("firstAfterSecondInit", fixture.state());
        fixture.morph.setValue(Vertex::Blue, 0.73f);
        result->setProperty("firstChanged", fixture.state());
        result->setProperty("oldIndependentSecond", second.writeJSON());
        REQUIRE(fixture.routes.count == 0);
        return PresetJson::toVar(result);
    }

    var codecs() {
        OriginalMorph fixture;
        auto result = PresetJson::object();
        const std::pair<const char*, const char*> jsonCases[] {
                { "json/null", "null" }, { "json/array", "[]" }, { "json/empty", "{}" },
                { "json/sparse", "{\"position\":{\"blue\":0.735},\"viewDepth\":{\"red\":0.125}}" },
                { "json/coercions", "{\"position\":{\"time\":true,\"red\":\"0.123456789\",\"blue\":null},\"pan\":\"0.123456789\"}" },
                { "json/outside", "{\"position\":{\"time\":-0.25,\"red\":1.25,\"blue\":2},\"pan\":-1,\"viewDepth\":{\"time\":-0.25,\"red\":1.25},\"insertDepth\":{\"blue\":2}}" },
                { "json/nested-types", "{\"position\":17,\"viewDepth\":[],\"linking\":null}" },
                { "json/flags", "{\"primaryAxis\":2,\"linking\":{\"red\":true},\"rangeEnabled\":{\"blue\":false}}" },
                { "json/legacy-id", "{\"modMappingId\":4}" } };
        for (const auto& item : jsonCases) {
            fixture.reset();
            auto entry = PresetJson::object();
            const auto request = juce::JSON::parse(item.second);
            entry->setProperty("before", fixture.state());
            entry->setProperty("request", request);
            entry->setProperty("accepted", fixture.morph.readJSON(request));
            entry->setProperty("after", fixture.state());
            REQUIRE(fixture.routes.count == 0);
            result->setProperty(item.first, PresetJson::toVar(entry));
        }
        const std::pair<const char*, const char*> xmlCases[] {
                { "xml/missing", "<Preset/>" }, { "xml/empty", "<Preset><MorphPanel/></Preset>" },
                { "xml/sparse", "<Preset><MorphPanel blue='0.735' redViewDepth='0.125'/></Preset>" },
                { "xml/flags-without-yellow-guard", "<Preset><MorphPanel linkRed='1' useRedDepth='0' useBlueDepth='0'/></Preset>" },
                { "xml/flags-with-yellow-guard", "<Preset><MorphPanel linkYellow='0' linkRed='1' useBlueDepth='0'/></Preset>" },
                { "xml/outside", "<Preset><MorphPanel time='-0.25' red='1.25' pan='2' timeViewDepth='-0.25' blueInsertDepth='2'/></Preset>" },
                { "xml/axis", "<Preset><MorphPanel currentMorphAxis='1'/></Preset>" },
                { "xml/legacy-direct", "<Preset><ModMapping red='0.66' pan='0.27' modMappingId='4'/></Preset>" },
                { "xml/tag-precedence", "<Preset><ModMapping blue='0.88'/><MorphPanel blue='0.22'/></Preset>" } };
        for (const auto& item : xmlCases) {
            fixture.reset();
            auto request = juce::parseXML(item.second);
            REQUIRE(request != nullptr);
            auto entry = PresetJson::object();
            entry->setProperty("before", fixture.state());
            entry->setProperty("request", request->toString());
            entry->setProperty("accepted", fixture.morph.readXML(request.get()));
            entry->setProperty("after", fixture.state());
            REQUIRE(fixture.routes.count == 0);
            result->setProperty(item.first, PresetJson::toVar(entry));
        }
        fixture.reset();
        const auto beforeMissing = fixture.morph.writeJSON();
        auto root = fixture.document.exportPresetJSON();
        auto preset = PresetJson::property(root, "preset");
        preset.getDynamicObject()->removeProperty("morphPanel");
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream compressor(&compressed, 5);
            REQUIRE(compressor.writeText(juce::JSON::toString(root), false, false, nullptr));
        }
        juce::MemoryInputStream stream(compressed.getData(), compressed.getDataSize(), false);
        REQUIRE(fixture.document.open(&stream));
        RealSourceTestSupport::compareTrace(fixture.morph.writeJSON(), beforeMissing);
        result->setProperty("document/missing-section", fixture.state());
        return PresetJson::toVar(result);
    }

    var migrations() {
        OriginalMorph fixture;
        auto result = PresetJson::object();
        const std::pair<const char*, const char*> requests[] {
                { "empty-current", "<Preset><MorphPanel/></Preset>" },
                { "sparse-current", "<Preset><MorphPanel red='0.66' useRedDepth='1'/></Preset>" },
                { "legacy-mapping", "<Preset><ModMapping red='0.66' modMappingId='4'/></Preset>" },
                { "tag-precedence", "<Preset><ModMapping modMappingId='4'/><MorphPanel blue='0.72'/></Preset>" } };
        for (const auto& item : requests) {
            auto request = juce::parseXML(item.second);
            REQUIRE(request != nullptr);
            auto entry = PresetJson::object();
            fixture.reset();
            REQUIRE(fixture.morph.readXML(request.get()));
            entry->setProperty("directXML", fixture.state());
            fixture.reset();
            DocumentDetails details;
            details.setProductVersion(1.1);
            const auto migrated = PresetMigrator::migrateV1XmlToCurrentJson(request.get(), details);
            const auto section = RealSourceTestSupport::section(migrated, "morphPanel");
            entry->setProperty("migratedSection", section);
            REQUIRE(fixture.morph.readJSON(section));
            entry->setProperty("migratedJSON", fixture.state());
            result->setProperty(item.first, PresetJson::toVar(entry));
        }
        return PresetJson::toVar(result);
    }

    var positionsAndDepths() {
        OriginalMorph fixture;
        fixture.reset();
        auto result = PresetJson::object();
        for (int axis : dimensions) {
            fixture.settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = axis;
            for (int mask = 0; mask < 8; ++mask) {
                for (int index = 0; index < 3; ++index) {
                    fixture.settings.getGlobalSetting(rangeSettings[index]) = (mask >> index) & 1;
                }
                const auto offset = fixture.morph.getOffsetPosition(true);
                REQUIRE(offset.red.getCurrentValue() == 0.f);
                REQUIRE(offset.blue.getCurrentValue() == 0.f);
                REQUIRE(fixture.morph.getOffsetPosition(false).redDepth == 0.f);
                result->setProperty(String(axis) + "/" + String(mask), fixture.state());
            }
        }
        fixture.reset();
        fixture.morph.setDepth(Vertex::Red, 0.123456789f);
        result->setProperty("both-depths", fixture.state());
        fixture.morph.setViewDepth(Vertex::Red, 0.0f);
        result->setProperty("view-only", fixture.state());
        fixture.morph.setKeyValueForNote(96);
        result->setProperty("graphic-note", fixture.state());
        fixture.morph.setValue(Vertex::Time, -0.25f);
        fixture.morph.setValue(Vertex::Blue, 1.25f);
        result->setProperty("quiet-clamping", fixture.state());
        REQUIRE(fixture.routes.count == 0);
        return PresetJson::toVar(result);
    }

    var flags() {
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto result = PresetJson::object();
        const int buttons[] { CycleTour::IdBttnLinkY, CycleTour::IdBttnLinkR, CycleTour::IdBttnLinkB,
                              CycleTour::IdBttnRangeY, CycleTour::IdBttnRangeR, CycleTour::IdBttnRangeB };
        for (int button : buttons) {
            fixture.morph.triggerClick(button);
            result->setProperty("panel-button/" + String(button), fixture.state());
        }
        for (int command : { KeyboardInputHandler::CommandToggleYellowLink,
                             KeyboardInputHandler::CommandToggleRedLink, KeyboardInputHandler::CommandToggleBlueLink }) {
            REQUIRE(fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler").perform(
                    juce::ApplicationCommandTarget::InvocationInfo(command)));
            result->setProperty("keyboard/" + String(command), fixture.state());
        }
        for (int id : { CycleTour::IdYellow, CycleTour::IdRed, CycleTour::IdBlue }) {
            CycleTour::Action action;
            action.type = CycleTour::SetUseRange;
            action.id = id;
            action.data1 = 1;
            fixture.repo.get<CycleTour>("CycleTour").performAction(action);
            result->setProperty("tour-range/" + String(id), fixture.state());
        }
        for (int axis : { Vertex::Red, Vertex::Blue, Vertex::Time }) {
            fixture.repo.get<MainPanel>("MainPanel").setPrimaryDimension(axis, false);
            result->setProperty("main-axis/" + String(axis), fixture.state());
        }
        return PresetJson::toVar(result);
    }

    var quietAndLive() {
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto result = PresetJson::object();
        const auto before = workState(fixture.repo);
        fixture.morph.setValue(Vertex::Blue, 0.41f);
        result->setProperty("quiet", fixture.state());
        REQUIRE(fixture.routes.count == 0);
        fixture.morph.updateModPosition(Vertex::Blue, 0.41f);
        const int first = fixture.routes.count;
        REQUIRE(first > 0);
        result->setProperty("live-first", fixture.state());
        fixture.morph.updateModPosition(Vertex::Blue, 0.41f);
        REQUIRE(fixture.routes.count == 2 * first);
        result->setProperty("live-repeated", fixture.state());
        fixture.morph.setValue(Vertex::Red, 0.2f);
        fixture.morph.updateModPosition(Vertex::Red, 0.7f);
        REQUIRE(fixture.routes.count == 2 * first);
        result->setProperty("red-direct-call-order", fixture.state());
        fixture.morph.getKeySlider()->setValue(0.2, juce::sendNotificationSync);
        result->setProperty("red-slider-call-order", fixture.state());
        const auto saved = fixture.morph.writeJSON();
        fixture.morph.redDimUpdated(0.91f);
        fixture.morph.blueDimUpdated(0.82f);
        fixture.flush();
        RealSourceTestSupport::compareTrace(fixture.morph.writeJSON(), saved);
        REQUIRE(fixture.routes.count == 2 * first);
        result->setProperty("feedback-indicators-only", fixture.state());
        fixture.settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = Vertex::Blue;
        fixture.morph.updateCurrentSliderNoCallback(0.19f);
        REQUIRE(fixture.routes.count == 2 * first);
        result->setProperty("playback-origin-quiet", fixture.state());
        result->setProperty("work", workDifference(before, workState(fixture.repo)));
        return PresetJson::toVar(result);
    }

    var asynchronous() {
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto result = PresetJson::object();
        constexpr double first = 0.123456789123;
        constexpr double latest = 0.371234567891;
        auto intent = PresetJson::object();
        intent->setProperty("firstDouble", first);
        intent->setProperty("latestDouble", latest);
        intent->setProperty("latestFloat", double(float(latest)));
        intent->setProperty("latestModelCoordinateAtOriginalCodecPrecision", double(float(latest)));
        intent->setProperty("latestModelPanAtOriginalCodecPrecision", latest);
        intent->setProperty("authority", "Approved: latest accepted MODEL values, never a projection readback");
        result->setProperty("approvedIntentNotOriginalOutput", PresetJson::toVar(intent));
        fixture.morph.getMorphSlider()->setValue(first, juce::sendNotificationAsync);
        result->setProperty("first-before-dispatch", fixture.state());
        fixture.morph.getMorphSlider()->setValue(latest, juce::sendNotificationAsync);
        fixture.morph.getPanSlider()->setValue(latest, juce::sendNotificationAsync);
        REQUIRE(fixture.routes.count == 0);
        result->setProperty("latest-before-dispatch", fixture.state());
        fixture.flush();
        const int deliveries = fixture.routes.count;
        REQUIRE(deliveries > 0);
        result->setProperty("latest-after-dispatch", fixture.state());
        REQUIRE(fixture.morph.getMorphSlider()->getValue() == double(float(latest)));
        REQUIRE(fixture.morph.getPanSlider()->getValue() == latest);
        fixture.morph.getMorphSlider()->setValue(latest, juce::sendNotificationAsync);
        const auto missing = juce::JSON::parse("{\"position\":{}}");
        REQUIRE(fixture.morph.readJSON(missing));
        result->setProperty("json-missing-before-dispatch", fixture.state());
        fixture.flush();
        result->setProperty("json-missing-after-dispatch", fixture.state());
        fixture.morph.triggerValue(Vertex::Blue, 0.64f);
        result->setProperty("trigger-before-dispatch", fixture.state());
        fixture.flush();
        result->setProperty("trigger-after-dispatch", fixture.state());
        fixture.morph.getMorphSlider()->setValue(latest, juce::sendNotificationAsync);
        const auto xml = juce::parseXML("<Preset><MorphPanel/></Preset>");
        REQUIRE(xml != nullptr);
        REQUIRE(fixture.morph.readXML(xml.get()));
        result->setProperty("xml-missing-before-dispatch", fixture.state());
        fixture.flush();
        result->setProperty("xml-missing-after-dispatch", fixture.state());
        return PresetJson::toVar(result);
    }

    struct EndpointNotifications final : juce::Slider::Listener {
        void sliderValueChanged(juce::Slider* slider) override {
            if (time != nullptr && slider == time) {
                ++timeCount;
                timeValue = slider->getValue();
                return;
            }
            const int index = slider == red ? 0 : 1;
            ++counts[std::size_t(index)];
            values[std::size_t(index)] = slider->getValue();
        }

        juce::Slider* red {};
        juce::Slider* time {};
        int timeCount {};
        double timeValue {};
        std::array<int, 2> counts {};
        std::array<double, 2> values {};
    };

    void attachCommandObservers(OriginalMorph& fixture, EndpointNotifications& notifications,
                                std::array<OriginalSurfaceAuthoring::Updates, 4>& stages) {
        auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
        const std::array<Updateable*, 4> processors {
            updater.getTimeProcessor(), updater.getEnvProcessor(), updater.getFFTProcessor(), updater.getFXProcessor()
        };
        for (std::size_t index = 0; index < processors.size(); ++index) {
            processors[index]->addListener(&stages[index]);
        }
        REQUIRE(fixture.repo.get<VisualDsp>("VisualDsp").getEnvelopeResolution()
                == fixture.repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels());
        REQUIRE(fixture.repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() > 0);
        notifications.red = fixture.morph.getKeySlider();
        notifications.red->addListener(&notifications);
        fixture.morph.getMorphSlider()->addListener(&notifications);
    }

    var commandPhase(OriginalMorph& fixture, CycleMorphDocument& owner, PlaybackPanel& playback,
                     const EndpointNotifications& notifications,
                     const std::array<OriginalSurfaceAuthoring::Updates, 4>& stages, const String& phase) {
        amaranthMorphProofPhase(phase.toRawUTF8());
        const auto state = owner.snapshot();
        juce::Array<var> accepted, floats, sliderValues, callbacks, callbackValues, canonical;
        for (const double value : state.values) {
            accepted.add(value);
        }
        for (const int dimension : dimensions) {
            floats.add(owner.getValue(dimension));
        }
        sliderValues.add(fixture.morph.getKeySlider()->getValue());
        sliderValues.add(fixture.morph.getMorphSlider()->getValue());
        for (std::size_t index = 0; index < notifications.counts.size(); ++index) {
            callbacks.add(notifications.counts[index]);
            callbackValues.add(notifications.values[index]);
        }
        for (const auto& stage : stages) {
            canonical.add(juce::Array<var> { juce::int64(stage.updates),
                    juce::int64(stage.reductions), juce::int64(stage.restores) });
        }
        auto row = PresetJson::object();
        row->setProperty("phase", phase);
        row->setProperty("acceptedDoubleTimeRedBluePan", accepted);
        row->setProperty("ownerFloatTimeRedBlue", floats);
        row->setProperty("sliderRedBlue", sliderValues);
        row->setProperty("sliderCallbacksRedBlue", callbacks);
        row->setProperty("lastCallbackValueRedBlue", callbackValues);
        row->setProperty("generation", juce::int64(state.generation));
        row->setProperty("primary", state.primaryAxis);
        row->setProperty("viewStage", fixture.settings.getGlobalSettingValue(AppSettings::ViewStage));
        row->setProperty("realtime", fixture.settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime));
        row->setProperty("width", fixture.repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels());
        row->setProperty("progress", playback.getProgress());
        row->setProperty("routes", fixture.routes.writeJSON());
        row->setProperty("canonicalTimeEnvFftFxUpdateReduceRestore", canonical);
        row->setProperty("work", workState(fixture.repo));
        return PresetJson::toVar(row);
    }

    var endpointCommands() {
        // Updateable has no removeListener; observers outlive repository teardown.
        std::array<OriginalSurfaceAuthoring::Updates, 4> stages;
        EndpointNotifications notifications;
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto& main = fixture.repo.get<MainPanel>("MainPanel");
        main.setSize(1920, 1016);
        fixture.flush();
        const juce::ScopedValueSetter<int> messages(
                fixture.settings.getGlobalSetting(AppSettings::IgnoringMessages), false);
        const juce::ScopedValueSetter<int> edits(
                fixture.settings.getGlobalSetting(AppSettings::IgnoringEditMessages), false);
        // Only this sidecar restores ordinary UI propagation after the existing
        // fixture's suppressed load; the old async recipe is untouched.
        main.setPrimaryDimension(Vertex::Red, true);
        main.setPrimaryDimension(Vertex::Time, true);
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(250));
        auto& owner = fixture.repo.get<CycleMorphDocument>("CycleMorphDocument");
        auto& playback = fixture.repo.get<PlaybackPanel>("PlaybackPanel");
        attachCommandObservers(fixture, notifications, stages);
        auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
        struct Endpoint {
            const char* name;
            int command;
            int key;
            int modifiers;
            int dimension;
            double value;
        };
        const std::array<Endpoint, 4> endpoints {{
            { "red-home", KeyboardInputHandler::CommandRedToStart, juce::KeyPress::homeKey,
                    juce::ModifierKeys::shiftModifier, Vertex::Red, 0.0 },
            { "red-end", KeyboardInputHandler::CommandRedToEnd, juce::KeyPress::endKey,
                    juce::ModifierKeys::shiftModifier, Vertex::Red, 1.0 },
            { "blue-home", KeyboardInputHandler::CommandBlueToStart, juce::KeyPress::homeKey,
                    juce::ModifierKeys::commandModifier, Vertex::Blue, 0.0 },
            { "blue-end", KeyboardInputHandler::CommandBlueToEnd, juce::KeyPress::endKey,
                    juce::ModifierKeys::commandModifier, Vertex::Blue, 1.0 }
        }};
        auto result = PresetJson::object();
        juce::Array<var> phases;
        const auto begin = [&] {
            fixture.reset();
            fixture.flush();
            fixture.routes.clear();
            notifications.counts = {};
            notifications.values = {};
            for (auto& stage : stages) {
                stage = {};
            }
        };
        const auto capture = [&](const String& phase) {
            phases.add(commandPhase(fixture, owner, playback, notifications, stages, phase));
        };
        const auto dispatch = [&](const Endpoint& endpoint) {
            const juce::KeyPress key(endpoint.key, juce::ModifierKeys(endpoint.modifiers), 0);
            REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(key) == endpoint.command);
            REQUIRE(keyboard.keyPressed(key, &fixture.morph));
            REQUIRE(owner.commandValue(endpoint.dimension) == endpoint.value);
        };
        const std::array<int, 2> noNotifications {};
        var oneBlueEndDelivery;
        for (const auto& endpoint : endpoints) {
            begin();
            capture(String(endpoint.name) + "-before");
            dispatch(endpoint);
            REQUIRE(fixture.routes.count == 0);
            REQUIRE(notifications.counts == noNotifications);
            capture(String(endpoint.name) + "-return");
            fixture.flush();
            const std::array<int, 2> expected { endpoint.dimension == Vertex::Red ? 1 : 0,
                                               endpoint.dimension == Vertex::Blue ? 1 : 0 };
            REQUIRE(notifications.counts == expected);
            capture(String(endpoint.name) + "-drained");
            const auto generation = owner.snapshot().generation;
            const auto routes = fixture.routes.writeJSON();
            dispatch(endpoint);
            REQUIRE(owner.snapshot().generation == generation);
            capture(String(endpoint.name) + "-equal-return");
            fixture.flush();
            REQUIRE(notifications.counts == expected);
            RealSourceTestSupport::compareTrace(objectWith("routes", fixture.routes.writeJSON()),
                    objectWith("routes", routes));
            capture(String(endpoint.name) + "-equal-drained");
            if (endpoint.command == KeyboardInputHandler::CommandBlueToEnd) {
                REQUIRE(fixture.routes.count > 0);
                oneBlueEndDelivery = fixture.routes.writeJSON();
            }
        }
        for (const bool distinctAxes : { false, true }) {
            begin();
            const String name(distinctAxes ? "distinct-axes" : "same-axis");
            dispatch(endpoints[distinctAxes ? 1 : 2]);
            capture(name + "-first-return");
            dispatch(endpoints[3]);
            REQUIRE(fixture.routes.count == 0);
            REQUIRE(notifications.counts == noNotifications);
            capture(name + "-latest-return");
            fixture.flush();
            const std::array<int, 2> expected { distinctAxes ? 1 : 0, 1 };
            REQUIRE(notifications.counts == expected);
            REQUIRE(notifications.values[1] == double(owner.getValue(Vertex::Blue)));
            if (!distinctAxes) {
                RealSourceTestSupport::compareTrace(objectWith("routes", fixture.routes.writeJSON()),
                        objectWith("routes", oneBlueEndDelivery));
            }
            capture(name + "-drained");
        }
        begin();
        dispatch(endpoints[3]);
        capture("quiet-owner-intervention-endpoint-return");
        fixture.morph.setValue(Vertex::Blue, 0.43f);
        REQUIRE(fixture.routes.count == 0);
        capture("quiet-owner-intervention-before-drain");
        fixture.flush();
        const std::array<int, 2> oneBlueNotification { 0, 1 };
        REQUIRE(notifications.counts == oneBlueNotification);
        REQUIRE(notifications.values[1] == double(owner.getValue(Vertex::Blue)));
        capture("quiet-owner-intervention-drained");
        result->setProperty("schema", "OriginalMorphEndpointSidecar.v1");
        result->setProperty("prefix", "OriginalMorph Epiano2/filter44100; actual1920x1016 Main; suppressed load then ordinary UI propagation; original default updater throttling; Time primary");
        result->setProperty("canonicalQualification", "Updateable pre-update hooks; not direct preparations or GPU/display frames");
        result->setProperty("routeQualification", "Slider callbacks count one coalesced control delivery; RouteRecorder rows are the real Blue fanout, not one row per command");
        result->setProperty("phases", phases);
        return PresetJson::toVar(result);
    }

    var navigationCommands() {
        std::array<OriginalSurfaceAuthoring::Updates, 4> stages;
        EndpointNotifications notifications;
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto& main = fixture.repo.get<MainPanel>("MainPanel");
        main.setSize(1920, 1016);
        fixture.flush();
        const juce::ScopedValueSetter<int> messages(
                fixture.settings.getGlobalSetting(AppSettings::IgnoringMessages), false);
        const juce::ScopedValueSetter<int> edits(
                fixture.settings.getGlobalSetting(AppSettings::IgnoringEditMessages), false);
        main.setPrimaryDimension(Vertex::Red, true);
        main.setPrimaryDimension(Vertex::Time, true);
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(250));
        auto& owner = fixture.repo.get<CycleMorphDocument>("CycleMorphDocument");
        auto& playback = fixture.repo.get<PlaybackPanel>("PlaybackPanel");
        auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
        auto& wave = fixture.repo.get<Waveform3D>("Waveform3D");
        auto* zoom = wave.getZoomPanel();
        REQUIRE(zoom != nullptr);
        REQUIRE_FALSE(fixture.repo.get<CycleTour>("CycleTour").isLive());
        attachCommandObservers(fixture, notifications, stages);
        notifications.time = fixture.morph.getTimeSlider();
        notifications.time->addListener(&notifications);
        auto& watcher = fixture.repo.get<EditWatcher>("EditWatcher");
        auto& undo = watcher.getUndoManager();
        juce::Array<var> phases;
        const auto clear = [&] {
            fixture.routes.clear();
            notifications.counts = {};
            notifications.values = {};
            notifications.timeCount = 0;
            notifications.timeValue = 0.0;
            for (auto& stage : stages) {
                stage = {};
            }
        };
        const auto begin = [&](int primary, bool changedZoom) {
            fixture.reset();
            main.setPrimaryDimension(primary, true);
            // Main's existing primary/layout path posts a 200ms resize timer.
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(250));
            zoom->zoomToFull();
            if (changedZoom) {
                zoom->zoomIn(false, wave.getWidth() / 2, wave.getHeight() / 2);
            }
            fixture.flush();
            CAPTURE(primary, changedZoom, zoom->rect.w, zoom->rect.xMinimum, zoom->rect.xMaximum);
            REQUIRE(zoom->rect.w > 0.f);
            if (changedZoom) {
                REQUIRE(zoom->rect.w < 1.f);
            } else {
                REQUIRE(zoom->rect.w == 1.f);
            }
            clear();
        };
        const auto capture = [&](const String& phase, int dimension, const juce::KeyPress& key) {
            auto row = commandPhase(fixture, owner, playback, notifications, stages, phase);
            row.getDynamicObject()->setProperty("dimension", dimension);
            row.getDynamicObject()->setProperty("keyCode", key.getKeyCode());
            row.getDynamicObject()->setProperty("modifiers", key.getModifiers().getRawFlags());
            row.getDynamicObject()->setProperty("waveform3DZoom", juce::Array<var> {
                    zoom->rect.x, zoom->rect.y, zoom->rect.w, zoom->rect.h });
            row.getDynamicObject()->setProperty("sliderTime", notifications.time->getValue());
            row.getDynamicObject()->setProperty("sliderCallbacksTime", notifications.timeCount);
            row.getDynamicObject()->setProperty("lastCallbackValueTime", notifications.timeValue);
            row.getDynamicObject()->setProperty("history", juce::Array<var> {
                    watcher.getHaveEdited(), undo.canUndo(), undo.canRedo(),
                    undo.getNumberOfUnitsTakenUpByStoredCommands(), undo.getNumActionsInCurrentTransaction() });
            phases.add(row);
        };
        const auto dispatch = [&](const juce::KeyPress& key) {
            REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(key)
                    == KeyboardInputHandler::CommandNavigateMorph);
            REQUIRE(keyboard.keyPressed(key, &fixture.morph));
        };
        const std::array<int, 3> modifiers { 0, juce::ModifierKeys::shiftModifier, juce::ModifierKeys::commandModifier };
        const std::array<int, 4> keys {
            juce::KeyPress::pageUpKey, juce::KeyPress::pageDownKey, juce::KeyPress::leftKey, juce::KeyPress::rightKey
        };
        for (const bool changedZoom : { false, true }) {
            for (std::size_t axis = 0; axis < modifiers.size(); ++axis) {
                for (const int code : keys) {
                    if (changedZoom && (code == juce::KeyPress::pageUpKey || code == juce::KeyPress::leftKey)) {
                        continue;
                    }
                    const int dimension = dimensions[axis];
                    // Full-span cases include secondary movement; changed-span
                    // cases move each actual primary, including Red and Blue.
                    begin(changedZoom ? dimension : Vertex::Time, changedZoom);
                    const juce::KeyPress key(code, juce::ModifierKeys(modifiers[axis]), 0);
                    const String name = String(changedZoom ? "zoomed" : "full") + "-axis" + String(dimension)
                            + "-key" + String(code);
                    const auto before = owner.snapshot();
                    const float progress = playback.getProgress();
                    const auto copies = MeshOperationDiagnostics::counts();
                    const auto reads = Mesh::getJsonReadCount();
                    const auto historyUnits = undo.getNumberOfUnitsTakenUpByStoredCommands();
                    const auto historyActions = undo.getNumActionsInCurrentTransaction();
                    const bool edited = watcher.getHaveEdited();
                    capture(name + "-before", dimension, key);
                    dispatch(key);
                    REQUIRE(owner.commandValue(dimension) != before.values[axis]);
                    REQUIRE(playback.getProgress() == (dimension == before.primaryAxis ? owner.getValue(dimension) : progress));
                    for (std::size_t other = 0; other < 3; ++other) {
                        if (other != axis) {
                            REQUIRE(owner.commandValue(dimensions[other]) == before.values[other]);
                        }
                    }
                    capture(name + "-return", dimension, key);
                    fixture.flush();
                    capture(name + "-drained", dimension, key);
                    const auto after = MeshOperationDiagnostics::counts();
                    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
                    REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
                    REQUIRE(after.jsonWrites == copies.jsonWrites);
                    REQUIRE(after.xmlWrites == copies.xmlWrites);
                    REQUIRE(Mesh::getJsonReadCount() == reads);
                    REQUIRE(undo.getNumberOfUnitsTakenUpByStoredCommands() == historyUnits);
                    REQUIRE(undo.getNumActionsInCurrentTransaction() == historyActions);
                    REQUIRE(watcher.getHaveEdited() == edited);
                }
            }
        }
        begin(Vertex::Blue, false);
        fixture.morph.triggerValue(Vertex::Blue, 0.99f);
        fixture.flush();
        clear();
        const juce::KeyPress clamp(juce::KeyPress::pageDownKey,
                juce::ModifierKeys(juce::ModifierKeys::commandModifier), 0);
        capture("clamp-before", Vertex::Blue, clamp);
        dispatch(clamp);
        REQUIRE(owner.commandValue(Vertex::Blue) == 1.0);
        capture("clamp-return", Vertex::Blue, clamp);
        fixture.flush();
        capture("clamp-drained", Vertex::Blue, clamp);
        const auto generation = owner.snapshot().generation;
        dispatch(clamp);
        REQUIRE(owner.commandValue(Vertex::Blue) == 1.0);
        REQUIRE(owner.snapshot().generation == generation);
        capture("equal-return", Vertex::Blue, clamp);
        fixture.flush();
        capture("equal-drained", Vertex::Blue, clamp);
        auto result = PresetJson::object();
        result->setProperty("schema", "OriginalMorphNavigationSidecar.v1");
        result->setProperty("prefix", "OriginalMorph Epiano2/filter44100; actual1920x1016 Main; suppressed load then ordinary propagation; real zoomToFull/zoomIn; no Tour, fabricated selection or forced preparation");
        result->setProperty("qualification", "Actual command defaults, owner values, primary-only immediate progress and no mesh copy/codec/history work; Updateable pre-update hooks and real source RouteRecorder fanout are not GPU/display frames or one event per command. Delayed stage/no-op effects are observed, not pre-assumed equivalence.");
        result->setProperty("phases", phases);
        return PresetJson::toVar(result);
    }

    var graphicScratch() {
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto result = PresetJson::object();
        const auto saved = fixture.morph.writeJSON();
        Cycle::Rasterization::GraphicMorphPositionPolicy::Context context;
        context.panelMorph = fixture.morph.getMorphPosition();
        context.scratchChannel = 0;
        context.scratchPosition = 0.875f;
        for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            context.layerGroup = group;
            for (int axis : dimensions) {
                context.currentMorphAxis = axis;
                result->setProperty("policy/" + String(group) + "/" + String(axis),
                        positionState(Cycle::Rasterization::GraphicMorphPositionPolicy().resolve(context)));
            }
        }
        for (int axis : dimensions) {
            fixture.settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = axis;
            result->setProperty("original-distorted-time-fallback/" + String(axis),
                    fixture.morph.getDistortedTime(CommonEnums::Null));
        }
        fixture.settings.getGlobalSetting(AppSettings::CurrentMorphAxis) = Vertex::Time;
        RealSourceTestSupport::compareTrace(fixture.morph.writeJSON(), saved);
        result->setProperty("base-after-graphic-queries", fixture.state());
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        visual.rasterizeAllEnvs(129);
        const auto& scratch = visual.getScratchContext(0);
        REQUIRE(scratch.gridBuffer.size() == 129);
        const juce::MemoryBlock scratchBytes(scratch.gridBuffer.get(),
                static_cast<size_t>(scratch.gridBuffer.size()) * sizeof(float));
        result->setProperty("genuineScratchGrid", scratchBytes.toBase64Encoding());
        for (float time : { 0.17f, 0.43f, 0.81f }) {
            fixture.morph.setValue(Vertex::Time, time);
            auto point = PresetJson::object();
            point->setProperty("authoredTime", fixture.morph.getYellow());
            point->setProperty("distortedTime", fixture.morph.getDistortedTime(0));
            point->setProperty("saved", fixture.morph.writeJSON());
            result->setProperty("genuine-distorted/" + String(time), PresetJson::toVar(point));
        }
        result->setProperty("scratchInputContract", "The explicit policy-input cases, the actual empty-grid fallback, and the genuine VisualDsp-prepared 129-point grid are separate observations");
        return PresetJson::toVar(result);
    }

    var multisampleRanges() {
        OriginalMorph fixture;
        fixture.reset();
        const auto wave = writeWave("morph-range-input.wav");
        auto& samples = fixture.repo.get<Multisample>("Multisample");
        auto result = PresetJson::object();
        for (int mask = 0; mask < 8; ++mask) {
            samples.clear();
            for (int index = 0; index < 3; ++index) {
                fixture.settings.getGlobalSetting(rangeSettings[index]) = (mask >> index) & 1;
            }
            const String phase = "range-mask-" + String(mask);
            amaranthMorphProofPhase(phase.toRawUTF8());
            REQUIRE(samples.addSample(wave, 60) != nullptr);
            auto entry = PresetJson::object();
            entry->setProperty("insertionFacts", fixture.state());
            entry->setProperty("publicAddSampleResult", sampleState(samples));
            entry->setProperty("privateRangeReturn", "Recorded independently by debugger at genuine getModRanges return before fillRanges changes the imported ranges");
            result->setProperty(String(mask), PresetJson::toVar(entry));
        }
        amaranthMorphProofPhase("ranges-complete");
        return PresetJson::toVar(result);
    }

    var yellowCost() {
        OriginalMorph fixture;
        fixture.reset();
        const auto wave = writeWave("morph-yellow-input.wav");
        auto& samples = fixture.repo.get<Multisample>("Multisample");
        auto* wav = fixture.repo.get<AudioSourceRepo>("AudioSourceRepo").getWavAudioSource().get();
        REQUIRE(wav != nullptr);
        wav->prepareToPlay(64, 44100.0);
        PositionReads reads(fixture.morph);
        fixture.repo.setMorphPositioner(&reads);
        struct RestorePositioner {
            SingletonRepo& repo;
            MorphPositioner& source;
            ~RestorePositioner() { repo.setMorphPositioner(&source); }
        } restore { fixture.repo, fixture.morph };
        auto result = PresetJson::object();
        for (int count : { 1, 16 }) {
            juce::Array<var> encoded;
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
            REQUIRE(samples.readJSON(objectWith("samples", var(encoded))));
            REQUIRE(samples.size() == count);
            reads.clear();
            const auto before = workState(fixture.repo);
            juce::Array<var> phases;
            for (float value : { 0.17f, 0.83f, 0.83f }) {
                fixture.morph.setValue(Vertex::Time, value);
                wav->positionChanged();
                // Writes finish before this worker starts; no concurrent widget access is certified.
                std::thread audio([&] {
                    juce::AudioSampleBuffer output(2, 64);
                    output.clear();
                    juce::MidiBuffer midi;
                    for (int block = 0; block < 8; ++block) {
                        wav->processBlock(output, midi);
                    }
                });
                audio.join();
                phases.add(sampleState(samples));
            }
            auto entry = PresetJson::object();
            entry->setProperty("calls", reads.writeJSON());
            entry->setProperty("work", workDifference(before, workState(fixture.repo)));
            entry->setProperty("samplePositions", var(phases));
            REQUIRE(PresetJson::intProperty(reads.writeJSON(), "yellow") == 3);
            REQUIRE(PresetJson::intProperty(reads.writeJSON(), "positions") == 0);
            result->setProperty(String(count), PresetJson::toVar(entry));
        }
        result->setProperty("contract", "One original getYellow per pending-offset drain, not per sample or idle block. The counting wrapper is atomic instrumentation; the original Slider getter is not atomic. Original Multisample scanning still scales with sample count.");
        return PresetJson::toVar(result);
    }

    var movementCost() {
        OriginalMorph fixture;
        fixture.prepare();
        fixture.reset();
        auto result = PresetJson::object();
        for (int extra : { 0, 64 }) {
            if (extra > 0) {
                for (int index = 0; index < extra; ++index) {
                    fixture.repo.get<MeshLibrary>("MeshLibrary").addLayer(LayerGroups::GroupGuideCurve);
                }
            }
            fixture.routes.clear();
            auto row = PresetJson::object();
            auto before = workState(fixture.repo);
            fixture.morph.sliderDragStarted(fixture.morph.getMorphSlider());
            row->setProperty("pointerDown", workDifference(before, workState(fixture.repo)));
            before = workState(fixture.repo);
            for (float value : { 0.21f, 0.64f, 0.64f }) {
                fixture.morph.updateModPosition(Vertex::Blue, value);
            }
            row->setProperty("movement", workDifference(before, workState(fixture.repo)));
            before = workState(fixture.repo);
            fixture.morph.sliderDragEnded(fixture.morph.getMorphSlider());
            row->setProperty("commit", workDifference(before, workState(fixture.repo)));
            row->setProperty("routes", fixture.routes.writeJSON());
            row->setProperty("saved", fixture.morph.writeJSON());
            result->setProperty(String(extra), PresetJson::toVar(row));
            fixture.flush();
        }
        return PresetJson::toVar(result);
    }

    var fullSource(const char* profile, double rate) {
        using OscillatorDocumentTestSupport::ControllerLog;
        using OscillatorDocumentTestSupport::ControllerObservingVoice;
        OriginalMorph fixture;
        fixture.prepare(profile, rate);
        ControllerLog controllers;
        auto* observer = new ControllerObservingVoice(fixture.repo, controllers);
        fixture.source.synth.addVoice(observer);
        auto result = PresetJson::object();
        auto input = PresetJson::object();
        input->setProperty("root", fixture.document.exportPresetJSON());
        input->setProperty("configuration", RealSourceTestSupport::captureConfiguration(fixture.repo));
        input->setProperty("sourceSeedSalt", fixture.source.getVoiceSeedSalt());
        input->setProperty("randomSeed", RealSourceTestSupport::randomSeed);
        input->setProperty("initialModWheel", RealSourceTestSupport::initialModWheel);
        input->setProperty("sampleRate", rate);
        input->setProperty("profile", profile);
        result->setProperty("input", PresetJson::toVar(input));
        auto steps = PresetJson::object();
        const auto command = [&](int block) {
            fixture.routes.phase = block;
            if (block == 4) {
                const int before = fixture.routes.count;
                fixture.morph.setValue(Vertex::Blue, 0.41f);
                REQUIRE(fixture.routes.count == before);
                steps->setProperty("quiet-held", fixture.state());
            } else if (block == 7 || block == 9) {
                fixture.morph.updateModPosition(Vertex::Blue, 0.73f);
                steps->setProperty("live-held/" + String(block), fixture.state());
            } else if (block == 12) {
                const auto saved = fixture.morph.writeJSON();
                fixture.morph.redDimUpdated(0.91f);
                fixture.morph.blueDimUpdated(0.12f);
                fixture.flush();
                RealSourceTestSupport::compareTrace(fixture.morph.writeJSON(), saved);
            } else if (block == 24) {
                const int before = fixture.routes.count;
                fixture.morph.setValue(Vertex::Blue, 0.19f);
                REQUIRE(fixture.routes.count == before);
                steps->setProperty("quiet-before-fresh", fixture.state());
            } else if (block == 40) {
                fixture.morph.updateModPosition(Vertex::Blue, 0.31f);
                steps->setProperty("live-fresh", fixture.state());
            }
        };
        const auto checkpoint = [&](int block) {
            auto value = PresetJson::object();
            value->setProperty("block", block);
            value->setProperty("morph", fixture.morph.writeJSON());
            value->setProperty("routeCount", fixture.routes.count);
            value->setProperty("feedback", feedbackState(fixture.modulation.feedback()));
            value->setProperty("source", OscillatorDocumentTestSupport::sourceState(fixture.source));
            return PresetJson::toVar(value);
        };
        result->setProperty("trace", OscillatorDocumentTestSupport::renderSourceTrace(
                fixture.repo, controllers, *observer, command, checkpoint));
        result->setProperty("steps", PresetJson::toVar(steps));
        result->setProperty("routes", fixture.routes.writeJSON());
        return PresetJson::toVar(result);
    }

    var capture(const String& name) {
        amaranthMorphProofPhase(name.toRawUTF8());
        if (name == "defaults") {
            return defaults();
        }
        if (name == "codecs") {
            return codecs();
        }
        if (name == "migrations") {
            return migrations();
        }
        if (name == "positions-depths") {
            return positionsAndDepths();
        }
        if (name == "flags") {
            return flags();
        }
        if (name == "quiet-live") {
            return quietAndLive();
        }
        if (name == "async") {
            return asynchronous();
        }
        if (name == "graphic-scratch") {
            return graphicScratch();
        }
        if (name == "multisample-ranges") {
            return multisampleRanges();
        }
        if (name == "yellow-cost") {
            return yellowCost();
        }
        if (name == "movement-cost") {
            return movementCost();
        }
        const auto parts = juce::StringArray::fromTokens(name, "/", "");
        REQUIRE(parts.size() == 3);
        return fullSource(parts[1].toRawUTF8(), parts[2].getDoubleValue());
    }
}

TEST_CASE("Morph production projection matches frozen original codecs callers ranges and source audio",
          "[cycle][morph-document-proof][parity]") {
    const char* output = std::getenv("AMARANTH_MORPH_DOCUMENT_OUTPUT");
    const char* reference = std::getenv("AMARANTH_MORPH_DOCUMENT_REFERENCE");
    if (output == nullptr && reference == nullptr) {
        SKIP("Explicit pre-extraction capture only through AMARANTH_MORPH_DOCUMENT_* inputs");
    }
    REQUIRE(MeshOperationDiagnostics::enabled());
    const char* selected = std::getenv("AMARANTH_MORPH_DOCUMENT_CASE");
    auto result = PresetJson::object();
    for (const char* name : { "defaults", "codecs", "migrations", "positions-depths", "flags", "quiet-live",
                              "async", "graphic-scratch", "multisample-ranges", "yellow-cost", "movement-cost",
                              "audio/filter/44100", "audio/filter/48000", "audio/unison/44100", "audio/unison/48000" }) {
        if (selected != nullptr && String(selected) != name) {
            continue;
        }
        INFO("original morph case=" << name);
        result->setProperty(name, capture(name));
    }
    REQUIRE(result->getProperties().size() > 0);
    if (reference != nullptr) {
        const auto expected = juce::JSON::parse(juce::File(String::fromUTF8(reference)));
        const char* intentPath = std::getenv("AMARANTH_MORPH_DOCUMENT_APPROVED");
        REQUIRE(intentPath != nullptr);
        const auto approved = juce::JSON::parse(juce::File(String::fromUTF8(intentPath)));
        const auto& cases = result->getProperties();
        for (int index = 0; index < cases.size(); ++index) {
            const auto key = cases.getName(index);
            INFO("original morph repeat=" << key.toString().toStdString());
            const auto wanted = approvedModelExpected(PresetJson::property(expected, key), key.toString(), approved);
            RealSourceTestSupport::compareTrace(cases.getValueAt(index), wanted);
        }
    }
    if (output != nullptr) {
        const juce::File file(String::fromUTF8(output));
        REQUIRE_FALSE(file.existsAsFile());
        REQUIRE(file.replaceWithText(juce::JSON::toString(PresetJson::toVar(result))));
    }
}

TEST_CASE("Original morph endpoint keys accept immediately and coalesce actual control delivery",
          "[cycle][original-morph-endpoints][.]") {
    const char* output = std::getenv("AMARANTH_MORPH_ENDPOINT_OUTPUT");
    REQUIRE(output != nullptr);
    REQUIRE(MeshOperationDiagnostics::enabled());
    const auto result = endpointCommands();
    const juce::File file(String::fromUTF8(output));
    REQUIRE_FALSE(file.existsAsFile());
    REQUIRE(file.replaceWithText(juce::JSON::toString(result)));
}

TEST_CASE("Original global morph navigation records actual zoom steps primary progress and equal commands",
          "[cycle][original-morph-navigation][.]") {
    const char* output = std::getenv("AMARANTH_MORPH_NAVIGATION_OUTPUT");
    REQUIRE(output != nullptr);
    REQUIRE(MeshOperationDiagnostics::enabled());
    const auto result = navigationCommands();
    const juce::File file(String::fromUTF8(output));
    REQUIRE_FALSE(file.existsAsFile());
    REQUIRE(file.replaceWithText(juce::JSON::toString(result)));
}
