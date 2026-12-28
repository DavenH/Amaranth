#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>
#include <memory>

#include <App/CycleAudioPlayback.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "Support/CycleTestHarness.h"
#include "Support/IrModellerTestSupport.h"
#include "Support/IrImportGraphicReference.h"
#include "../CycleTour.h"
#include "../FileManager.h"
#include "../MeshDefaults.h"
#include "../../Audio/Effects/IrModeller.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/IrModellerUI.h"
#include "../../Util/CycleEnums.h"

namespace {
    using IrModellerTestSupport::floatBytes;
    using IrModellerTestSupport::KnownWaves;
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;
    using juce::Array;
    using juce::File;
    using juce::String;
    using juce::var;

    constexpr int graphicBlockSize = 128;
    constexpr int maximumBaselineImpulseLength = 8192;

    struct OwnedMesh : Mesh {
        ~OwnedMesh() override { destroy(); }
    };

    struct LegacyIrModeller {
        LegacyIrModeller() :
                repo        (harness.getRepo())
            ,   suppression (repo)
            ,   effect      (repo.get<IrModeller>("IrModeller"))
            ,   panel       (repo.get<IrModellerUI>("IrModellerUI"))
            ,   library     (repo.get<MeshLibrary>("MeshLibrary")) {
            effect.bufferSizeChanged(blockSize);
        }

        void applyDefaultMesh() {
            auto* mesh = library.getCurrentMesh(LayerGroups::GroupIrModeller);
            MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupIrModeller, mesh);
            panel.setMeshAndUpdate(mesh, false);
        }

        void applyDisplayedDefaults() {
            REQUIRE(panel.readJSON(panel.writeJSON()));
        }

        void edit(int parameter, double value) {
            auto* slider = panel.getParamGroup().getKnob<juce::Slider>(parameter);
            REQUIRE(slider != nullptr);
            slider->setValue(value, juce::sendNotificationSync);
        }

        CycleTestHarness harness;
        SingletonRepo& repo;
        ScopedPresetLoadSuppression suppression;
        IrModeller& effect;
        IrModellerUI& panel;
        MeshLibrary& library;
        int blockSize { 128 };
    };


    var rasterizerState(LegacyIrModeller& fixture) {
        const auto snapshot = fixture.panel.getEffectRasterizer()->snapshotView();
        auto result = PresetJson::object();
        result->setProperty("waveX", floatBytes(snapshot.waveX()));
        result->setProperty("waveY", floatBytes(snapshot.waveY()));
        result->setProperty("sampleable", snapshot.isSampleable());
        result->setProperty("padding", snapshot.paddingSize());
        Array<var> intercepts;
        for (const auto& intercept : snapshot.intercepts()) {
            Array<var> values { double(intercept.x), double(intercept.y), double(intercept.shp) };
            intercepts.add(var(values));
        }
        result->setProperty("intercepts", var(intercepts));
        return PresetJson::toVar(result);
    }

    var renderAudio(LegacyIrModeller& fixture, bool settle) {
        auto& effect = fixture.effect;
        const int length = juce::jmax(effect.getImpulseLength(), effect.getGraphicImpulse().size());
        INFO("Original 2x rasterization must fit the existing 16384-sample audio pool; length=" << length);
        REQUIRE(length <= maximumBaselineImpulseLength);
        if (settle) {
            effect.updateParametersToTarget();
        }
        const int blocks = juce::jmax(8, (length + fixture.blockSize - 1) / fixture.blockSize + 2);
        juce::AudioSampleBuffer audio(2, fixture.blockSize);
        Array<var> output;
        double energy {};
        for (int block = 0; block < blocks; ++block) {
            audio.clear();
            if (block == 0) {
                audio.setSample(0, 0, 1.f);
                audio.setSample(1, 0, 0.5f);
            }
            effect.updateSmoothedParameters(fixture.blockSize);
            effect.process(audio);
            for (int channel = 0; channel < 2; ++channel) {
                Buffer<float> samples(audio, channel);
                const float norm = samples.normL2();
                REQUIRE(std::isfinite(norm));
                energy += norm;
                output.add(floatBytes(samples));
            }
        }
        auto result = PresetJson::object();
        result->setProperty("blockSize", fixture.blockSize);
        result->setProperty("blocks", var(output));
        result->setProperty("energy", energy);
        return PresetJson::toVar(result);
    }

    var renderGraphics(IrModeller& effect) {
        effect.updateGraphicConvState(graphicBlockSize, false);
        ScopedAlloc<float> input(graphicBlockSize);
        Array<var> output;
        for (int block = 0; block < 2; ++block) {
            input.ramp().add(-0.5f);
            effect.processVertexBuffer(input);
            REQUIRE(std::isfinite(input.normL2()));
            output.add(floatBytes(input));
        }
        return var(output);
    }

    var capture(PresetJson::Object& phases, const String& name, LegacyIrModeller& fixture,
                bool settle = true) {
        INFO("IR Modeller proof phase=" << name.toStdString());
        REQUIRE_FALSE(phases->hasProperty(name));
        auto result = PresetJson::object();
        juce::XmlElement xml("Effects");
        fixture.panel.writeXML(&xml);
        result->setProperty("state", fixture.panel.writeJSON());
        result->setProperty("xml", xml.toString());
        result->setProperty("beforeAudio", ConvTest::state(fixture.effect));
        result->setProperty("settledBeforeRender", settle);
        result->setProperty("audio", renderAudio(fixture, settle));
        result->setProperty("afterAudio", ConvTest::state(fixture.effect));
        result->setProperty("stateAfterAudio", fixture.panel.writeJSON());
        // VisualDsp renders this effect only for desired enablement.
        if (fixture.effect.willBeEnabled()) {
            result->setProperty("graphicOutput", renderGraphics(fixture.effect));
        }
        result->setProperty("afterGraphics", ConvTest::state(fixture.effect));
        result->setProperty("rasterizer", rasterizerState(fixture));
        auto* mesh = fixture.library.getEffectiveMesh(LayerGroups::GroupIrModeller);
        result->setProperty("mesh", mesh != nullptr ? mesh->writeJSON() : var());
        const var phase = PresetJson::toVar(result);
        phases->setProperty(name, phase);
        return phase;
    }

    void clickEnable(LegacyIrModeller& fixture) {
        auto* controls = fixture.panel.getPanelControls();
        REQUIRE(controls != nullptr);
        fixture.panel.buttonClicked(&controls->enableCurrent);
    }

    void captureCommands(PresetJson::Object& phases) {
        LegacyIrModeller fixture;
        capture(phases, "constructor/cold", fixture);
        fixture.panel.setEffectEnabled(true);
        capture(phases, "constructor/enabled-without-applied-length", fixture);
        fixture.panel.setEffectEnabled(false);
        capture(phases, "constructor/programmatic-disable", fixture);
        fixture.applyDefaultMesh();
        capture(phases, "defaults/mesh-before-controls", fixture);
        fixture.applyDisplayedDefaults();
        capture(phases, "defaults/displayed-controls-applied", fixture);
        clickEnable(fixture);
        const var enabled = capture(phases, "enable/button", fixture);
        REQUIRE(PresetJson::doubleProperty(PresetJson::property(enabled, "audio"), "energy") > 0.0);
        for (int index = 0; index < 2; ++index) {
            fixture.edit(IrModeller::Length, IrModeller::calcKnobValue(index == 0 ? 512 : 2048));
            fixture.edit(IrModeller::Postamp, index == 0 ? 0.35 : 0.65);
            fixture.edit(IrModeller::Highpass, index == 0 ? 0.2 : 0.6);
            capture(phases, "commands/inline-target-" + String(index + 1), fixture, false);
        }
        fixture.edit(IrModeller::Length, IrModeller::calcKnobValue(1024));
        fixture.edit(IrModeller::Length, IrModeller::calcKnobValue(4096));
        capture(phases, "commands/two-length-targets-before-audio", fixture);
        fixture.edit(IrModeller::Length, IrModeller::calcKnobValue(1024));
        fixture.edit(IrModeller::Length, IrModeller::calcKnobValue(4096));
        capture(phases, "commands/return-to-applied-length-before-audio", fixture);
        fixture.edit(IrModeller::Length, IrModeller::calcKnobValue(8192));
        capture(phases, "commands/length-8192", fixture);
        fixture.blockSize = 64;
        fixture.effect.bufferSizeChanged(fixture.blockSize);
        fixture.effect.samplerateChanged(48000);
        capture(phases, "host/block-64-rate-48000", fixture);
        fixture.blockSize = 256;
        fixture.effect.bufferSizeChanged(fixture.blockSize);
        fixture.effect.samplerateChanged(44100);
        capture(phases, "host/block-256-rate-44100", fixture);
        clickEnable(fixture);
        capture(phases, "enable/disabled-retains-resources", fixture);
        clickEnable(fixture);
        capture(phases, "enable/reenabled", fixture);
    }

    void captureSelection(PresetJson::Object& phases) {
        OwnedMesh preview;
        OwnedMesh singleton;
        singleton.addVertex(new Vertex(0.5f, 0.5f));
        LegacyIrModeller fixture;
        fixture.applyDefaultMesh();
        fixture.applyDisplayedDefaults();
        auto* original = fixture.library.getCurrentMesh(LayerGroups::GroupIrModeller);
        preview.deepCopy(original);
        preview.getVerts()[4]->values[Vertex::Amp] = 0.7f;
        fixture.panel.setEffectEnabled(true);
        capture(phases, "selection/original", fixture);
        fixture.panel.previewMesh(&preview);
        capture(phases, "selection/preview", fixture);
        fixture.panel.previewMeshEnded(original);
        capture(phases, "selection/preview-cancel", fixture);
        fixture.library.addLayer(LayerGroups::GroupIrModeller);
        fixture.library.setCurrentIndex(LayerGroups::GroupIrModeller, 1);
        capture(phases, "selection/empty-layer", fixture);
        fixture.library.setCurrentIndex(LayerGroups::GroupIrModeller, 0);
        capture(phases, "selection/restored-layer", fixture);
        fixture.library.setCurrentMesh(LayerGroups::GroupIrModeller, nullptr);
        capture(phases, "selection/missing-current-mesh", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "selection/missing-current-mesh-sync", fixture);
        fixture.library.setCurrentMesh(LayerGroups::GroupIrModeller, original);
        capture(phases, "selection/restored-after-missing", fixture);
        fixture.panel.setMeshAndUpdate(&singleton, false);
        capture(phases, "selection/singleton-provider", fixture);
        fixture.panel.setMeshAndUpdate(original, false);
        capture(phases, "selection/restored-after-singleton", fixture);
    }

    void captureCodecs(PresetJson::Object& phases) {
        LegacyIrModeller fixture;
        fixture.applyDefaultMesh();
        fixture.applyDisplayedDefaults();
        fixture.edit(IrModeller::Highpass, 0.4);
        fixture.edit(IrModeller::Postamp, 0.6);
        const var before = fixture.panel.writeJSON();
        REQUIRE_FALSE(fixture.panel.readJSON(var()));
        REQUIRE(juce::JSON::toString(fixture.panel.writeJSON()) == juce::JSON::toString(before));
        capture(phases, "codec/invalid-json-retains-state", fixture);
        const struct Restore {
            const char* name;
            const char* json;
        } restores[] {
            { "full", R"({"enabled":true,"waveLoaded":false,"wavePath":"ignored.wav","knobs":[0.45,0.7,0.3]})" },
            { "missing-knobs", R"({"enabled":false})" },
            { "empty-object", R"({})" },
            { "partial-knobs", R"({"enabled":true,"knobs":[0.3]})" },
            { "empty-knobs", R"({"enabled":true,"knobs":[]})" },
            { "object-knobs", R"({"knobs":[{}, {"value":0.4}, {"value":0.2}, 0.9]})" }
        };
        for (const auto& restore : restores) {
            REQUIRE(fixture.panel.readJSON(juce::JSON::parse(restore.json)));
            capture(phases, "codec/json-" + String(restore.name), fixture);
        }
        juce::XmlElement missing("Effects");
        const String beforeMissing = juce::JSON::toString(fixture.panel.writeJSON());
        REQUIRE(fixture.panel.readXML(&missing));
        REQUIRE(juce::JSON::toString(fixture.panel.writeJSON()) == beforeMissing);
        capture(phases, "codec/xml-missing-effect-retains-state", fixture);
        juce::XmlElement sparse("Effects");
        auto* effect = sparse.createNewChildElement("IrModellerUI");
        effect->setAttribute("enabled", true);
        auto* knobs = effect->createNewChildElement("Knobs");
        for (double value : { 0.25, 0.75 }) {
            auto* knob = knobs->createNewChildElement("Knob");
            knob->setAttribute("number", IrModeller::Postamp);
            knob->setAttribute("value", value);
        }
        auto* length = knobs->createNewChildElement("Knob");
        length->setAttribute("number", IrModeller::Length);
        length->setAttribute("value", IrModeller::calcKnobValue(1024));
        knobs->createNewChildElement("Knob")->setAttribute("number", IrModeller::Highpass);
        knobs->createNewChildElement("Knob")->setAttribute("number", 99);
        REQUIRE(fixture.panel.readXML(&sparse));
        capture(phases, "codec/xml-ordered-duplicates-and-fallback", fixture);
        effect->deleteAllChildElements();
        REQUIRE(fixture.panel.readXML(&sparse));
        capture(phases, "codec/xml-missing-knobs", fixture);
    }

    var waveState(const File& file, bool loaded) {
        auto result = PresetJson::object();
        result->setProperty("enabled", true);
        result->setProperty("waveLoaded", loaded);
        result->setProperty("wavePath", file.getFullPathName());
        result->setProperty("knobs", var(Array<var> { 0.3, 0.6, 0.2 }));
        return PresetJson::toVar(result);
    }

    void loadThroughOriginalUi(LegacyIrModeller& fixture, const File& file) {
        REQUIRE(fixture.effect.getWrapper().load(file.getFullPathName()) == 0);
        fixture.panel.setWaveImpulsePath(file.getFullPathName());
        fixture.panel.loadWaveFile();
    }

    void captureWaveFiles(PresetJson::Object& phases, const KnownWaves& files) {
        LegacyIrModeller fixture;
        fixture.applyDefaultMesh();
        fixture.applyDisplayedDefaults();
        fixture.panel.setEffectEnabled(true);
        capture(phases, "wave/mesh-source", fixture);
        loadThroughOriginalUi(fixture, files.mono);
        capture(phases, "wave/mono-import-before-explicit-refresh", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "wave/mono-refreshed", fixture);
        loadThroughOriginalUi(fixture, files.stereo);
        capture(phases, "wave/stereo-import-before-explicit-refresh", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "wave/stereo-refreshed", fixture);
        for (double value : { 0.2, 0.7 }) {
            fixture.edit(IrModeller::Highpass, value);
            fixture.edit(IrModeller::Postamp, 1.0 - value);
            capture(phases, "wave/target-" + String(value, 1), fixture, false);
        }
        fixture.panel.setEffectEnabled(false);
        capture(phases, "wave/disabled-retains-decoded-wave", fixture);
        fixture.panel.setEffectEnabled(true);
        REQUIRE(fixture.effect.getWrapper().load(files.missing.getFullPathName()) == -3);
        capture(phases, "wave/missing-file-retains-decoded-wave", fixture);
        REQUIRE(fixture.effect.getWrapper().load(files.invalid.getFullPathName()) == -1);
        capture(phases, "wave/invalid-file-retains-decoded-wave", fixture);
        REQUIRE(fixture.panel.readJSON(waveState(files.missing, true)));
        capture(phases, "wave/json-missing-file-after-existing-wave", fixture);
        REQUIRE(fixture.panel.readJSON(waveState(files.mono, false)));
        capture(phases, "wave/json-false-loaded-flag-after-existing-wave", fixture);
        auto* remove = dynamic_cast<juce::Button*>(fixture.panel.getComponent(CycleTour::TargImpUnloadWav));
        REQUIRE(remove != nullptr);
        fixture.panel.buttonClicked(remove);
        capture(phases, "wave/unload-button-before-audio", fixture);
        capture(phases, "wave/unloaded-mesh-source", fixture);
        REQUIRE(fixture.panel.readJSON(waveState(files.stereo, true)));
        capture(phases, "wave/json-load-keeps-persisted-path-distinct", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "wave/json-load-refreshed", fixture);
    }

    void captureXmlWaveLoad(PresetJson::Object& phases, const KnownWaves& files) {
        LegacyIrModeller fixture;
        fixture.applyDefaultMesh();
        fixture.applyDisplayedDefaults();
        juce::XmlElement registry("Effects");
        auto* effect = registry.createNewChildElement("IrModellerUI");
        effect->setAttribute("enabled", true);
        effect->setAttribute("waveLoaded", true);
        effect->setAttribute("wavePath", files.mono.getFullPathName());
        REQUIRE(fixture.panel.readXML(&registry));
        capture(phases, "wave/xml-load-without-knobs", fixture);
        effect->setAttribute("wavePath", files.missing.getFullPathName());
        REQUIRE(fixture.panel.readXML(&registry));
        capture(phases, "wave/xml-missing-file-retains-wave", fixture);
        effect->setAttribute("waveLoaded", false);
        REQUIRE(fixture.panel.readXML(&registry));
        capture(phases, "wave/xml-false-loaded-flag-retains-wave", fixture);
    }

    void captureInputs(PresetJson::Object& phases, const KnownWaves& files) {
        for (const auto& file : { files.mono, files.stereo }) {
            juce::MemoryBlock data;
            REQUIRE(file.loadFileAsData(data));
            auto result = PresetJson::object();
            result->setProperty("path", file.getFullPathName());
            result->setProperty("wavBytes", data.toBase64Encoding());
            phases->setProperty("input/" + file.getFileName(), PresetJson::toVar(result));
        }
    }

    void capturePresets(PresetJson::Object& phases) {
        for (const char* name : { "FuzzBass.cyc", "Cello.cyc", "Blinding.cyc", "AfricanHorn.cyc" }) {
            LegacyIrModeller fixture;
            auto& document = fixture.repo.get<Document>("Document");
            document.registerSavable(&fixture.repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
            const File preset(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
            REQUIRE(preset.existsAsFile());
            auto& fileManager = fixture.repo.get<FileManager>("FileManager");
            fileManager.setCurrentPresetName(preset.getFullPathName());
          #if !PLUGIN_MODE
            fixture.repo.get<CycleAudioPlayback>("CycleAudioPlayback")
                    .requestPresetLoad(CycleAudioPlayback::Intent::SelectSynth);
          #endif
            REQUIRE(document.open(preset.getFullPathName()));
            capture(phases, String(name) + "/document-loaded", fixture);
            fileManager.doPostPresetLoad();
            ScopedPresetLoadSuppression postLoadSuppression(fixture.repo);
            capture(phases, String(name) + "/file-manager-post-load", fixture);
        }
    }

    void writeOrCompareProof(const var& proof) {
        if (const char* path = std::getenv("AMARANTH_IR_MODELLER_REFERENCE")) {
            const File reference(String::fromUTF8(path));
            REQUIRE(reference.existsAsFile());
            const var expected = IrImportGraphicReference::qualifiedProof(juce::JSON::parse(reference));
            REQUIRE(expected.getDynamicObject() != nullptr);
            const auto& phases = proof.getDynamicObject()->getProperties();
            REQUIRE(expected.getDynamicObject()->getProperties().size() == phases.size());
            for (int index = 0; index < phases.size(); ++index) {
                const auto name = phases.getName(index);
                INFO("IR Modeller reference phase=" << name.toString().toStdString());
                const bool equal = juce::JSON::toString(PresetJson::property(expected, name))
                        == juce::JSON::toString(phases.getValueAt(index));
                REQUIRE(equal);
            }
        }
        if (const char* path = std::getenv("AMARANTH_IR_MODELLER_PROOF")) {
            REQUIRE(File(String::fromUTF8(path)).replaceWithText(juce::JSON::toString(proof)));
        }
    }
}

TEST_CASE("Original IR Modeller controls preserve resource preparation persistence and processed sample bytes",
          "[cycle][ir-modeller-runtime][ir-modeller-runtime-proof][parity]") {
    KnownWaves waves;
    auto phases = PresetJson::object();
    captureInputs(phases, waves);
    captureCommands(phases);
    captureSelection(phases);
    captureCodecs(phases);
    captureWaveFiles(phases, waves);
    captureXmlWaveLoad(phases, waves);
    capturePresets(phases);
    writeOrCompareProof(PresetJson::toVar(phases));
}
