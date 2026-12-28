#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <cstdlib>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Array/Buffer.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>

#include "Support/CycleTestHarness.h"
#include "../CycleTour.h"
#include "../MeshDefaults.h"
#include "../../Audio/Effects/WaveShaper.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../CycleEffectsDocument.h"
#include "../../UI/Effects/WaveshaperUI.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../Util/CycleEnums.h"

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;
    using juce::Array;
    using juce::String;
    using juce::var;

    constexpr int blockSize = 256;

    struct OwnedMesh : Mesh {
        ~OwnedMesh() override { destroy(); }
    };

    struct LegacyWaveshaper {
        LegacyWaveshaper() :
                repo        (harness.getRepo())
            ,   suppression (repo)
            ,   effect      (repo.get<Waveshaper>("Waveshaper"))
            ,   panel       (repo.get<WaveshaperUI>("WaveshaperUI"))
            ,   library     (repo.get<MeshLibrary>("MeshLibrary")) {
        }

        void applyDefaultMesh() {
            auto* mesh = library.getCurrentMesh(LayerGroups::GroupWaveshaper);
            MeshDefaults::initialiseIfNeeded(&repo, LayerGroups::GroupWaveshaper, mesh);
            panel.setMeshAndUpdate(mesh);
        }

        CycleTestHarness harness;
        SingletonRepo& repo;
        ScopedPresetLoadSuppression suppression;
        Waveshaper& effect;
        WaveshaperUI& panel;
        MeshLibrary& library;
    };

    var samples(Buffer<float> buffer) {
        REQUIRE(std::isfinite(buffer.normL2()));
        Array<var> values;
        values.ensureStorageAllocated(buffer.size());
        for (float value : buffer) {
            values.add(double(value));
        }
        return var(values);
    }

    var transferValues(Waveshaper& effect) {
        ScopedAlloc<float> values(Waveshaper::tableResolution);
        values.ramp();
        for (float& value : values) {
            effect.linInterpTable(value);
        }
        return samples(values);
    }

    var rasterizerState(WaveshaperUI& panel) {
        const auto snapshot = panel.getEffectRasterizer()->snapshotView();
        auto result = PresetJson::object();
        result->setProperty("waveX", samples(snapshot.waveX()));
        result->setProperty("waveY", samples(snapshot.waveY()));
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

    var audioOutput(Waveshaper& effect, bool settle) {
        if (settle) {
            effect.updateParametersToTarget();
        }
        juce::AudioSampleBuffer audio(2, blockSize);
        Array<var> blocks;
        for (int block = 0; block < 4; ++block) {
            Buffer<float>(audio, 0).ramp().mul(3.f).add(-1.5f);
            Buffer<float>(audio, 1).sin(0.017f, 0.13f * block).mul(0.7f);
            effect.updateSmoothedParameters(blockSize);
            effect.process(audio);
            blocks.add(samples(Buffer<float>(audio, 0)));
            blocks.add(samples(Buffer<float>(audio, 1)));
        }
        return var(blocks);
    }

    var capture(PresetJson::Object& phases, const String& name, LegacyWaveshaper& fixture,
                bool settle = true) {
        INFO("Waveshaper proof phase=" << name.toStdString());
        REQUIRE_FALSE(phases->hasProperty(name));
        REQUIRE(fixture.effect.isEnabled() == fixture.panel.isEffectEnabled());
        REQUIRE(fixture.repo.getGuideCurveProviderPtr()
                == &fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime"));
        auto phase = PresetJson::object();
        juce::XmlElement xml("Effects");
        fixture.panel.writeXML(&xml);
        phase->setProperty("state", fixture.panel.writeJSON());
        phase->setProperty("xml", xml.toString());
        phase->setProperty("transfer", transferValues(fixture.effect));
        phase->setProperty("rasterizer", rasterizerState(fixture.panel));
        Array<var> edges;
        for (float value : { -1.f, 0.f, 0.00001f, 0.25f, 0.49999f, 0.5f, 0.50001f, 0.75f, 1.f, 2.f }) {
            fixture.effect.linInterpTable(value);
            edges.add(double(value));
        }
        phase->setProperty("edges", var(edges));
        phase->setProperty("factor", fixture.effect.getOversampleFactor());
        phase->setProperty("latency", fixture.effect.getLatencySamples());
        phase->setProperty("audio", audioOutput(fixture.effect, settle));
        ScopedAlloc<float> graphic(blockSize);
        graphic.ramp().add(-0.5f);
        fixture.effect.processVertexBuffer(graphic);
        phase->setProperty("graphic", samples(graphic));
        const var result = PresetJson::toVar(phase);
        phases->setProperty(name, result);
        return result;
    }

    void clickEnable(LegacyWaveshaper& fixture) {
        auto* button = dynamic_cast<juce::Button*>(fixture.panel.getComponent(CycleTour::TargEffectEnable));
        REQUIRE(button != nullptr);
        fixture.panel.buttonClicked(button);
    }

    void captureCommands(PresetJson::Object& phases) {
        LegacyWaveshaper fixture;
        capture(phases, "constructor/empty-disabled", fixture);
        fixture.panel.setEffectEnabled(true);
        capture(phases, "constructor/empty-programmatic-enable", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "constructor/empty-enabled-rasterization", fixture);
        fixture.panel.setEffectEnabled(false);
        fixture.applyDefaultMesh();
        capture(phases, "defaults/mesh-disabled", fixture);
        REQUIRE(fixture.panel.readJSON(fixture.panel.writeJSON()));
        clickEnable(fixture);
        capture(phases, "defaults/applied-and-button-enabled", fixture);
        for (double value : { 0.35, 0.7 }) {
            fixture.panel.getParamGroup().setKnobValue(Waveshaper::Preamp, value, false);
            fixture.panel.getParamGroup().setKnobValue(Waveshaper::Postamp, 1.0 - value, false);
            capture(phases, "commands/target-" + String(value, 2), fixture, false);
            capture(phases, "commands/settled-" + String(value, 2), fixture);
        }
        auto* box = dynamic_cast<juce::ComboBox*>(fixture.panel.getComponent(CycleTour::TargWaveshaperOvsp));
        REQUIRE(box != nullptr);
        for (int id : { 2, 3, 4, 1 }) {
            box->setSelectedId(id, juce::sendNotificationSync);
            capture(phases, "commands/oversample-id-" + String(id), fixture);
        }
        clickEnable(fixture);
        capture(phases, "commands/disabled-retains-table", fixture);
    }

    void captureEmptyAndPreview(PresetJson::Object& phases) {
        OwnedMesh preview;
        OwnedMesh empty;
        LegacyWaveshaper fixture;
        fixture.applyDefaultMesh();
        auto* original = fixture.library.getCurrentMesh(LayerGroups::GroupWaveshaper);
        preview.deepCopy(original);
        preview.getVerts()[1]->values[Vertex::Amp] = 0.7f;
        preview.getVerts()[2]->values[Vertex::Curve] = 0.4f;
        clickEnable(fixture);
        capture(phases, "selection/original", fixture);
        fixture.panel.previewMesh(&preview);
        capture(phases, "selection/preview", fixture);
        fixture.panel.previewMeshEnded(original);
        capture(phases, "selection/preview-cancel", fixture);

        const auto guidesBefore = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
        for (float value : { 0.f, 0.37f, 1.f }) {
            auto& morph = fixture.repo.get<MorphPanel>("MorphPanel");
            morph.setValue(Vertex::Time, value);
            morph.setValue(Vertex::Red, value);
            morph.setValue(Vertex::Blue, 1.f - value);
            fixture.panel.updateDspSync();
            capture(phases, "morph/" + String(value, 2), fixture);
        }
        REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guidesBefore);

        fixture.panel.setMeshAndUpdate(&empty);
        capture(phases, "empty/set-mesh-clears", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "empty/update-rasterizes-unsampleable", fixture);
        fixture.panel.setMeshAndUpdate(nullptr);
        capture(phases, "missing/set-null-clears", fixture);
        fixture.panel.updateDspSync();
        capture(phases, "missing/update-rasterizes-unsampleable", fixture);
        fixture.panel.setMeshAndUpdate(original);
        fixture.library.addLayer(LayerGroups::GroupWaveshaper);
        fixture.library.setCurrentIndex(LayerGroups::GroupWaveshaper, 1);
        capture(phases, "selection/empty-second-layer", fixture);
        fixture.library.setCurrentIndex(LayerGroups::GroupWaveshaper, 0);
        capture(phases, "selection/restore-first-layer", fixture);
    }

    void captureRestoration(PresetJson::Object& phases) {
        LegacyWaveshaper fixture;
        fixture.applyDefaultMesh();
        const var initial = fixture.panel.writeJSON();
        REQUIRE_FALSE(fixture.panel.readJSON(var()));
        REQUIRE(juce::JSON::toString(fixture.panel.writeJSON()) == juce::JSON::toString(initial));
        capture(phases, "restore/invalid-json-retains-state", fixture);
        const struct Restore {
            const char* name;
            const char* json;
            bool accepted;
        } restores[] {
            { "full", R"({"enabled":true,"oversampleFactor":4,"knobs":[0.6,0.4]})", true },
            { "missing-knobs", R"({"enabled":false,"oversampleFactor":2})", false },
            { "missing-flags", R"({"knobs":[0.2]})", true },
            { "empty-object", R"({})", false },
            { "empty-knobs", R"({"enabled":true,"knobs":[]})", true },
            { "extra-knobs", R"({"enabled":true,"knobs":[0.75,0.3,0.9]})", true }
        };
        for (const auto& restore : restores) {
            INFO("restore=" << restore.name);
            REQUIRE(fixture.panel.readJSON(juce::JSON::parse(restore.json)) == restore.accepted);
            capture(phases, "restore/json-" + String(restore.name), fixture);
        }
        juce::XmlElement missing("Effects");
        REQUIRE_FALSE(fixture.panel.readXML(&missing));
        capture(phases, "restore/xml-missing-effect", fixture);
        juce::XmlElement sparse("Effects");
        auto* effect = sparse.createNewChildElement("WaveshaperUI");
        effect->setAttribute("enabled", true);
        effect->setAttribute("oversampleFactor", 8);
        auto* knobs = effect->createNewChildElement("Knobs");
        for (double value : { 0.8, 0.25 }) {
            auto* knob = knobs->createNewChildElement("Knob");
            knob->setAttribute("number", Waveshaper::Postamp);
            knob->setAttribute("value", value);
        }
        knobs->createNewChildElement("Knob")->setAttribute("number", Waveshaper::Preamp);
        REQUIRE(fixture.panel.readXML(&sparse));
        capture(phases, "restore/xml-sparse-duplicates-default-value", fixture);
        effect->deleteAllChildElements();
        REQUIRE(fixture.panel.readXML(&sparse));
        capture(phases, "restore/xml-missing-knobs", fixture);
    }

    void capturePresets(PresetJson::Object& phases) {
        for (const char* name : { "FuzzBass.cyc", "Cello.cyc", "Blinding.cyc", "AfricanHorn.cyc" }) {
            LegacyWaveshaper fixture;
            auto& document = fixture.repo.get<Document>("Document");
            document.registerSavable(&fixture.repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
            const juce::File preset(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
            REQUIRE(preset.existsAsFile());
            REQUIRE(document.open(preset.getFullPathName()));
            capture(phases, String(name) + "/loaded", fixture);
            auto& group = fixture.library.getLayerGroup(LayerGroups::GroupWaveshaper);
            for (auto& layer : group.layers) {
                MeshDefaults::migrateLegacyPaddingIfNeeded(&fixture.repo, LayerGroups::GroupWaveshaper, layer.mesh);
            }
            if (auto* mesh = fixture.library.getCurrentMesh(LayerGroups::GroupWaveshaper)) {
                fixture.panel.setMeshAndUpdate(mesh);
            }
            fixture.panel.updateDspSync();
            capture(phases, String(name) + "/final-prepared", fixture);
        }
    }

    void writeOrCompareProof(const var& proof) {
        if (const char* path = std::getenv("AMARANTH_WAVESHAPER_REFERENCE")) {
            const juce::File reference(String::fromUTF8(path));
            REQUIRE(reference.existsAsFile());
            const var expected = juce::JSON::parse(reference);
            REQUIRE(expected.getDynamicObject() != nullptr);
            const auto& phases = proof.getDynamicObject()->getProperties();
            REQUIRE(expected.getDynamicObject()->getProperties().size() == phases.size());
            for (int index = 0; index < phases.size(); ++index) {
                const auto phase = phases.getName(index);
                INFO("Waveshaper reference phase=" << phase.toString().toStdString());
                const bool equal = juce::JSON::toString(PresetJson::property(expected, phase))
                        == juce::JSON::toString(phases.getValueAt(index));
                REQUIRE(equal);
            }
        }
        if (const char* path = std::getenv("AMARANTH_WAVESHAPER_PROOF")) {
            REQUIRE(juce::File(String::fromUTF8(path)).replaceWithText(juce::JSON::toString(proof)));
        }
    }
}

TEST_CASE("Original Waveshaper controls preserve transfer preparation and processed samples",
          "[cycle][waveshaper-runtime][waveshaper-runtime-proof][parity]") {
    auto phases = PresetJson::object();
    captureCommands(phases);
    captureEmptyAndPreview(phases);
    captureRestoration(phases);
    capturePresets(phases);
    writeOrCompareProof(PresetJson::toVar(phases));
}
