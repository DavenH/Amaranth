#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/EnvelopeMesh.h>

#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>

#include "Support/CycleTestHarness.h"
#include "../EnvRasterizerServices.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../Audio/ModulationService.h"
#include "../CycleMeshDocument.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../Util/CycleEnums.h"

static_assert(!std::is_base_of_v<Savable, Envelope2D>);
static_assert(!std::is_base_of_v<Document::Listener, Envelope2D>);

namespace {
    using CycleTestSupport::CycleTestHarness;
    using CycleTestSupport::ScopedPresetLoadSuppression;

    var section(const var& root, const char* key) {
        return PresetJson::property(PresetJson::property(root, "preset"), key);
    }

    var copyJson(const var& source) {
        return JSON::parse(JSON::toString(source));
    }

    var preset(const char* name) {
        const File file(String(CYCLE_SOURCE_DIR) + "/content/presets/" + name);
        REQUIRE(file.existsAsFile());
        return Document::readPresetJSON(file.getFullPathName(), static_cast<int>(0xc0dedbad));
    }

    var group(const var& root, const char* name) {
        return PresetJson::property(PresetJson::property(section(root, "envelopeProps"), "groups"), name);
    }

    bool openRoot(Document& document, const var& root) {
        MemoryOutputStream compressed;
        {
            GZIPCompressorOutputStream compressor(&compressed, 5);
            const auto text = JSON::toString(root);
            REQUIRE(compressor.writeText(text, false, false, nullptr));
        }
        MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
        return document.open(&input);
    }

    Savable& envelopes(SingletonRepo& repo) {
        return repo.get<CycleMeshDocument>("CycleMeshDocument");
    }

    var values(Buffer<float> buffer) {
        Array<var> result;
        for (float value : buffer) {
            result.add(double(value));
        }
        return var(result);
    }

    var publication(SingletonRepo& repo) {
        auto result = PresetJson::object();
        EnvRasterizer* rasterizers[] {
            &repo.get<EnvVolumeRast>("EnvVolumeRast").get(),
            &repo.get<EnvPitchRast>("EnvPitchRast").get(),
            &repo.get<EnvScratchRast>("EnvScratchRast").get()
        };
        const char* names[] { "volume", "pitch", "scratch" };
        for (int index = 0; index < 3; ++index) {
            const auto snapshot = rasterizers[index]->snapshotView();
            auto entry = PresetJson::object();
            entry->setProperty("x", values(snapshot.waveX()));
            entry->setProperty("y", values(snapshot.waveY()));
            entry->setProperty("sampleable", snapshot.isSampleable());
            result->setProperty(names[index], PresetJson::toVar(entry));
        }
        return PresetJson::toVar(result);
    }

    struct Fixture {
        Fixture() :
                repo        (harness.getRepo())
            ,   suppression (repo)
            ,   document    (repo.get<Document>("Document"))
            ,   library     (repo.get<MeshLibrary>("MeshLibrary")) {
        }

        void capture(PresetJson::Object& phases, const String& name, uint64_t reads = 0) {
            INFO("envelope document phase=" << name.toStdString());
            auto entry = PresetJson::object();
            XmlElement xml("Preset");
            envelopes(repo).writeXML(&xml);
            entry->setProperty("envelopes", envelopes(repo).writeJSON());
            entry->setProperty("library", library.writeJSON());
            entry->setProperty("xml", xml.toString());
            entry->setProperty("publication", publication(repo));
            entry->setProperty("meshReadAttempts", static_cast<int64>(reads));
            auto& modulation = repo.get<ModulationService>("ModulationService");
            entry->setProperty("modulation", modulation.writeJSON());
            entry->setProperty("invalidOutputs", static_cast<int>(modulation.loadDiagnostics().invalidOutputs));
            entry->setProperty("invalidMappings", static_cast<int>(modulation.loadDiagnostics().invalidMappings));
            phases->setProperty(name, PresetJson::toVar(entry));
        }

        void load(PresetJson::Object& phases, const String& name, const var& root) {
            const auto before = Mesh::getJsonReadCount();
            REQUIRE(openRoot(document, root));
            capture(phases, name, Mesh::getJsonReadCount() - before);
        }

        CycleTestHarness harness;
        SingletonRepo& repo;
        ScopedPresetLoadSuppression suppression;
        Document& document;
        MeshLibrary& library;
    };

    void captureDocuments(PresetJson::Object& phases) {
        Fixture fixture;
        for (const char* name : { "Cello.cyc", "Epiano2.cyc", "CalmingKeys.cyc", "31BMI.cyc" }) {
            fixture.load(phases, String("preset/") + name, preset(name));
        }

        auto root = preset("Cello.cyc");
        const auto source = preset("CalmingKeys.cyc");
        for (const char* name : { "volume", "pitch", "scratch", "wavePitch" }) {
            group(root, name).getDynamicObject()->setProperty("layers",
                    copyJson(PresetJson::property(group(source, name), "layers")));
            group(root, name).getDynamicObject()->setProperty("currentLayer", 999);
        }
        section(root, "envelopeProps").getDynamicObject()->setProperty("currentGroup", LayerGroups::GroupScratch);
        fixture.load(phases, "document/conflicting-all-four", root);

        root = preset("Cello.cyc");
        PresetJson::property(root, "preset").getDynamicObject()->removeProperty("envelopeProps");
        fixture.load(phases, "document/missing-envelope-carries-group", root);
        PresetJson::property(root, "preset").getDynamicObject()->setProperty("envelopeProps", 42);
        fixture.load(phases, "document/invalid-envelope-no-refresh", root);
        PresetJson::property(root, "preset").getDynamicObject()->setProperty("envelopeProps", PresetJson::toVar(PresetJson::object()));
        fixture.load(phases, "document/missing-groups-no-refresh", root);
        section(root, "envelopeProps").getDynamicObject()->setProperty("groups", PresetJson::toVar(PresetJson::object()));
        fixture.load(phases, "document/empty-groups-refresh", root);

        const char* payloads[] {
            R"({"groups":{"volume":{}}})",
            R"({"groups":{"pitch":{"layers":[]},"scratch":7}})",
            R"({"groups":{"volume":{"layers":[{}]},"scratch":{"layers":[{"properties":{"scale":-4}}],"currentLayer":-9}}})",
            R"({"groups":{"volume":{"layers":false},"wavePitch":{"layers":[{}]}},"currentGroup":1})"
        };
        for (int index = 0; index < 4; ++index) {
            PresetJson::property(root, "preset").getDynamicObject()->setProperty("envelopeProps", JSON::parse(payloads[index]));
            fixture.load(phases, "document/sparse-" + String(index), root);
        }
    }

    void captureDirectCodecs(PresetJson::Object& phases) {
        Fixture fixture;
        fixture.load(phases, "direct/base", preset("Cello.cyc"));
        fixture.library.setCurrentIndex(LayerGroups::GroupScratch, 2);
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::CurrentEnvGroup) = LayerGroups::GroupPitch;
        auto sparse = JSON::parse(R"({"groups":{"scratch":{"layers":[{},{}]}}})");
        REQUIRE(envelopes(fixture.repo).readJSON(sparse));
        fixture.capture(phases, "direct/json-index-and-group-fallback");
        REQUIRE_FALSE(envelopes(fixture.repo).readJSON(JSON::parse(R"({"currentGroup":0})")));
        fixture.capture(phases, "direct/json-invalid-retains");
        envelopes(fixture.repo).readMissingJSON();
        fixture.capture(phases, "direct/json-missing-refresh");

        XmlElement missing("Preset");
        REQUIRE_FALSE(envelopes(fixture.repo).readXML(&missing));
        fixture.capture(phases, "direct/xml-missing-retains");
        auto xml = XmlDocument::parse(R"(<Preset><EnvelopeProps scratchCurrentIndex="9"><ScratchProps scale="8" dynamic="1"/></EnvelopeProps></Preset>)");
        REQUIRE(xml != nullptr);
        // Start with no displaced ownership: the old XML reader leaked replaced layers.
        // Lifetime repair is tested separately, not frozen as desired behavior.
        for (int id : { LayerGroups::GroupVolume, LayerGroups::GroupPitch,
                        LayerGroups::GroupScratch, LayerGroups::GroupWavePitch }) {
            auto& target = fixture.library.getLayerGroup(id);
            for (auto& layer : target.layers) {
                fixture.library.destroyLayer(layer, false);
            }
            target.layers.clear();
        }
        REQUIRE(envelopes(fixture.repo).readXML(xml.get()));
        fixture.capture(phases, "direct/xml-retains-selected-group-defaults-other-groups");
        const auto migrated = PresetMigrator::migrateXmlToCurrentJson(xml.get(), fixture.document.getDetails());
        REQUIRE(envelopes(fixture.repo).readJSON(section(migrated, "envelopeProps")));
        fixture.capture(phases, "direct/migrated-xml-defaults-selected-group");
    }

    void captureTemporalModulation(PresetJson::Object& phases) {
        for (bool grow : { true, false }) {
            Fixture fixture;
            auto root = preset("Cello.cyc");
            const auto groups = PresetJson::property(section(root, "meshLibrary"), "groups");
            const auto base = PresetJson::property((*groups.getArray())[LayerGroups::GroupScratch], "layers");
            base.getArray()->removeRange(grow ? 1 : 2, base.getArray()->size());
            const auto replacement = PresetJson::property(group(root, "scratch"), "layers");
            replacement.getArray()->removeRange(grow ? 2 : 1, replacement.getArray()->size());
            auto& modulation = fixture.repo.get<ModulationService>("ModulationService");
            const int target = CycleDsp::ModulationModel::layoutFromPreset(root).encode(LayerGroups::GroupScratch, 1);
            auto matrix = JSON::parse(R"({"inputs":[200],"outputs":[400],"mappings":[],"utilities":[0.375]})");
            PresetJson::property(matrix, "outputs").getArray()->add(target);
            auto mapping = PresetJson::object();
            mapping->setProperty("in", 200);
            mapping->setProperty("out", target);
            mapping->setProperty("dim", 2);
            PresetJson::property(matrix, "mappings").getArray()->add(PresetJson::toVar(mapping));
            PresetJson::property(root, "preset").getDynamicObject()->setProperty("modMatrix", matrix);
            fixture.load(phases, grow ? "temporal/growth-rejects-before-replacement"
                                     : "temporal/shrink-accepts-before-replacement", root);
            REQUIRE(fixture.library.getLayerGroup(LayerGroups::GroupScratch).size() == (grow ? 2 : 1));
            REQUIRE(modulation.loadDiagnostics().invalidMappings == (grow ? 1 : 0));
        }
    }

    var capturePhases() {
        auto phases = PresetJson::object();
        captureDocuments(phases);
        captureDirectCodecs(phases);
        captureTemporalModulation(phases);
        return PresetJson::toVar(phases);
    }

    void writeProof(const var& proof) {
        const auto output = SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_DOCUMENT_PROOF", {});
        if (output.isNotEmpty()) {
            const auto baseline = SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_DOCUMENT_BASELINE", {});
            const File outputFile(output);
            REQUIRE((baseline.isEmpty() || outputFile != File(baseline)));
            REQUIRE(outputFile.replaceWithText(JSON::toString(proof, true)));
        }
    }

    void compareProof(const var& proof, const var& expected) {
        for (const auto& phase : proof.getDynamicObject()->getProperties()) {
            INFO("frozen envelope phase=" << phase.name.toString().toStdString());
            REQUIRE(JSON::toString(phase.value) == JSON::toString(PresetJson::property(expected, phase.name)));
        }
        REQUIRE(proof.getDynamicObject()->getProperties().size() == expected.getDynamicObject()->getProperties().size());
    }
}

TEST_CASE("Envelope document restoration exercises real presets direct codecs and temporal modulation",
          "[cycle][envelope-document][semantics]") {
    writeProof(capturePhases());
}

TEST_CASE("Envelope document restoration preserves the independently frozen original phases",
          "[cycle][envelope-document-proof][parity]") {
    const auto baseline = SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_DOCUMENT_BASELINE", {});
    if (baseline.isEmpty()) {
        SKIP("Set AMARANTH_ENVELOPE_DOCUMENT_BASELINE to the frozen pre-extraction envelope artifact");
    }
    const File baselineFile(baseline);
    REQUIRE(baselineFile.existsAsFile());
    const auto expected = JSON::parse(baselineFile);
    REQUIRE(expected.getDynamicObject() != nullptr);
    const auto proof = capturePhases();
    compareProof(proof, expected);
    writeProof(proof);
}
