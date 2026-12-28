#include <algorithm>
#include <array>
#include <cstring>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/CurveTableLease.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Util/ScopedFunction.h>

#include "Support/CycleTestHarness.h"
#include "../CycleLayerGroups.h"
#include "../CycleTour.h"
#include "../../Audio/GuideCurveRuntime.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../UI/Widgets/Controls/MeshSelector.h"

namespace {
    constexpr int guideGroup = LayerGroups::GroupGuideCurve;
    constexpr int sourceGroup = LayerGroups::GroupTime;
    constexpr int tableSize = GuideCurveProvider::tableSize;
    using Availability = MeshLibrary::Availability;
    using Samples = std::array<float, tableSize>;

    class HeadlessRepo : public SingletonRepo {
    public:
        HeadlessRepo() {
            dummyStream = std::make_unique<juce::MemoryOutputStream>();
        }
    };

    juce::var encodedLayer(bool empty = false, bool withCube = false, int pointCount = 2) {
        Mesh mesh;
        if (withCube) {
            mesh.addCube(new VertCube(&mesh));
        } else if (!empty) {
            for (int index = 0; index < pointCount; ++index) {
                const float progress = static_cast<float>(index) / static_cast<float>(pointCount - 1);
                mesh.addVertex(new Vertex(progress, 0.25f + 0.5f * progress));
            }
        }
        mesh.setVersion(1);
        auto layer = PresetJson::object();
        layer->setProperty("mesh", mesh.writeJSON());
        mesh.destroy();
        return PresetJson::toVar(layer);
    }

    juce::var meshIn(const juce::var& layer) {
        return PresetJson::property(layer, "mesh");
    }

    juce::var verticesIn(const juce::var& layer) {
        return PresetJson::property(meshIn(layer), "vertices");
    }

    juce::var firstCube(const juce::var& layer) {
        return PresetJson::property(meshIn(layer), "cubes").getArray()->getReference(0);
    }

    juce::var groupJSON(int meshType, const juce::Array<juce::var>& layers) {
        auto group = PresetJson::object();
        group->setProperty("meshType", meshType);
        group->setProperty("layers", juce::var(layers));
        return PresetJson::toVar(group);
    }

    juce::var presetRoot(const juce::Array<juce::var>& guides) {
        juce::Array<juce::var> groups;
        for (int index = 0; index < guideGroup; ++index) {
            groups.add(groupJSON(MeshLibrary::TypeMesh, {}));
        }
        groups.add(groupJSON(MeshLibrary::TypeMesh2D, guides));
        auto source = encodedLayer(false, true);
        PresetJson::property(firstCube(source), "guides").getDynamicObject()->setProperty("amp", 0);
        groups.add(groupJSON(MeshLibrary::TypeMesh, { source }));
        groups.add(groupJSON(MeshLibrary::TypeMesh2D, { encodedLayer(true) }));
        auto library = PresetJson::object();
        library->setProperty("groups", juce::var(groups));
        auto preset = PresetJson::object();
        preset->setProperty("meshLibrary", PresetJson::toVar(library));
        auto root = PresetJson::object();
        root->setProperty("format", "amaranth-preset");
        root->setProperty("schemaVersion", 2);
        root->setProperty("preset", PresetJson::toVar(preset));
        return PresetJson::toVar(root);
    }

    juce::var libraryIn(const juce::var& root) {
        return PresetJson::property(PresetJson::property(root, "preset"), "meshLibrary");
    }

    struct Fixture {
        Fixture() :
                constants (&repo)
            ,   watcher   (&repo)
            ,   library   (&repo)
            ,   document  (&repo) {
            constants.setConstant(Constants::DocMagicCode, static_cast<int>(0xc0dedbad));
            repo.addExternal(&constants);
            repo.addExternal(&watcher);
            repo.addExternal(&library);
            repo.addExternal(&document);
            MeshLibrary::GroupBindings bindings;
            bindings.guideCurve = guideGroup;
            bindings.guideCurveSourceGroups.add(sourceGroup);
            library.setGroupBindings(bindings);
            runtime = std::make_unique<GuideCurveRuntime>(&repo);
            repo.addExternal(runtime.get());
            repo.setGuideCurveProvider(runtime.get());
            document.registerSavable(&library);
            document.registerSavable(runtime.get());
        }

        ~Fixture() {
            runtime->detach();
            repo.setGuideCurveProvider(nullptr);
        }

        void open(const juce::var& root) {
            juce::MemoryOutputStream compressed;
            {
                juce::GZIPCompressorOutputStream compressor(&compressed, 5);
                REQUIRE(compressor.writeText(juce::JSON::toString(root), false, false, nullptr));
            }
            juce::MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
            REQUIRE(document.open(&input));
        }

        CurveTableLease curves;
        HeadlessRepo repo;
        AppConstants constants;
        EditWatcher watcher;
        MeshLibrary library;
        Document document;
        std::unique_ptr<GuideCurveRuntime> runtime;
    };

    Samples copyTable(GuideCurveRuntime& runtime, int index) {
        const GuideCurveProvider::ScopedAccess access(&runtime);
        Samples samples {};
        const auto table = runtime.getTable(index);
        REQUIRE(table.size() == tableSize);
        table.copyTo({ samples.data(), tableSize });
        return samples;
    }

    Samples originalFxTable(Mesh* mesh) {
        FXRasterizer rasterizer(nullptr, "GuideAvailabilityIndependentFx");
        rasterizer.setMesh(mesh);
        rasterizer.performUpdate(Update);
        Samples samples {};
        Buffer<float> destination(samples.data(), tableSize);
        const float interval = (1.f - 2 * 0.05) / 8191.f;
        rasterizer.sampler().sampleWithInterval(destination, interval, 0.05f);
        destination.add(-0.5f);
        return samples;
    }

    void requireUnchangedTable(GuideCurveRuntime& runtime, int index, const Samples& expected) {
        REQUIRE(runtime.isAvailable(index));
        const auto actual = copyTable(runtime, index);
        REQUIRE(std::memcmp(actual.data(), expected.data(), sizeof(Samples)) == 0);
    }

    void requireUnavailable(GuideCurveRuntime& runtime, int index, int expectedDensity = 0) {
        REQUIRE_FALSE(runtime.isAvailable(index));
        const GuideCurveProvider::ScopedAccess access(&runtime);
        REQUIRE(runtime.getTable(index).empty());
        REQUIRE(runtime.getTableDensity(index) == expectedDensity);
        REQUIRE(runtime.getTableValue(index, 0.25f, {}) == 0.f);
        std::array<float, 64> destination {};
        destination.fill(1.f);
        runtime.sampleDownAddNoise(index, { destination.data(), static_cast<int>(destination.size()) }, {});
        REQUIRE(std::all_of(destination.begin(), destination.end(), [](float value) { return value == 0.f; }));
    }
}

TEST_CASE("Guide add refusal reaches the panel before initialization and button refresh",
          "[cycle][guide-availability][ui][add][refusal]") {
    for (bool nonObject : { false, true }) {
        CAPTURE(nonObject);
        CycleTestSupport::CycleTestHarness harness;
        auto& repo = harness.getRepo();
        CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
        const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");
        REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
        ScopedFunction<GuideCurvePanel> lock(&panel, &GuideCurvePanel::enterClientLock, &GuideCurvePanel::exitClientLock);
        const auto valid = library.writeJSON();
        auto malformed = valid.clone();
        const auto groups = PresetJson::property(malformed, "groups");
        if (nonObject) {
            groups.getArray()->set(guideGroup, 12);
        } else {
            groups.getArray()->getReference(guideGroup).getDynamicObject()->setProperty("layers", false);
        }
        REQUIRE(library.readJSON(malformed));
        const auto before = juce::JSON::toString(library.writeJSON());
        const auto parameters = juce::JSON::toString(runtime.writeJSON());
        const auto fills = runtime.preparationCount();
        const auto bakes = runtime.waveformPreparationCount();
        panel.triggerButton(CycleTour::IdBttnAdd);
        REQUIRE(library.getLayerGroup(guideGroup).size() == 0);
        REQUIRE(juce::JSON::toString(library.writeJSON()) == before);
        REQUIRE(juce::JSON::toString(runtime.writeJSON()) == parameters);
        REQUIRE(runtime.preparationCount() == fills);
        REQUIRE(runtime.waveformPreparationCount() == bakes);
        REQUIRE(library.readJSON(valid));
        const int count = library.getLayerGroup(guideGroup).size();
        panel.triggerButton(CycleTour::IdBttnAdd);
        REQUIRE(library.getLayerGroup(guideGroup).size() == count + 1);
        REQUIRE(library.getMesh(guideGroup, count)->getNumVerts() == 2);
    }
}

TEST_CASE("Guide selector replacements repair quarantine and prepare only the selected slot",
          "[cycle][guide-availability][ui][selector][replacement][persistence]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
    const juce::File preset(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");
    REQUIRE(repo.get<Document>("Document").open(preset.getFullPathName()));
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    auto& runtime = repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    auto& panel = repo.get<GuideCurvePanel>("GuideCurvePanel");
    ScopedFunction<GuideCurvePanel> lock(&panel, &GuideCurvePanel::enterClientLock, &GuideCurvePanel::exitClientLock);
    auto malformed = library.writeJSON();
    const auto groups = PresetJson::property(malformed, "groups");
    const auto layers = PresetJson::property(groups.getArray()->getReference(guideGroup), "layers");
    layers.getArray()->getReference(0).getDynamicObject()->setProperty("mesh", false);
    REQUIRE(library.readJSON(malformed));
    library.setCurrentIndex(guideGroup, 0);
    panel.rasterizeAllTables();
    REQUIRE(library.getLayer(guideGroup, 0).availability == Availability::Quarantined);
    requireUnavailable(runtime, 0);
    const auto second = copyTable(runtime, 1);
    const auto third = copyTable(runtime, 2);
    const auto parameters = juce::JSON::toString(runtime.writeJSON());
    auto* selector = dynamic_cast<MeshSelector<Mesh>*>(panel.getComponent(CycleTour::TargDfrmMeshSlct));
    REQUIRE(selector != nullptr);
    const auto directory = juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("cycle-guide-selection", juce::String(), false);
    REQUIRE(directory.createDirectory().wasOk());
    ScopedLambda cleanup([] {}, [&] { directory.deleteRecursively(); });
    const auto file = directory.getChildFile("replacement.mesh");
    juce::PopupMenu menu;
    Samples expected {};
    for (int donor : { 1, 2 }) {
        CAPTURE(donor);
        juce::XmlElement xml("GuideSelection");
        library.getMesh(guideGroup, donor)->writeXML(&xml);
        juce::MemoryOutputStream bytes;
        {
            juce::GZIPCompressorOutputStream compressed(&bytes, 5);
            REQUIRE(compressed.writeText(xml.toString(), false, false, nullptr));
        }
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        if (donor == 1) {
            REQUIRE(selector->addFilesInDirectory(directory, menu));
        }
        selector->setOriginalMesh(panel.getCurrentMesh());
        const auto fills = runtime.preparationCount();
        const auto bakes = runtime.waveformPreparationCount();
        selector->itemWasSelected(1);
        const auto& repaired = library.getLayer(guideGroup, 0);
        REQUIRE(repaired.availability == Availability::Available);
        REQUIRE(repaired.safeForGuidePreparation);
        REQUIRE(repaired.rejectedJSON.isVoid());
        expected = originalFxTable(repaired.mesh);
        requireUnchangedTable(runtime, 0, expected);
        requireUnchangedTable(runtime, 1, second);
        requireUnchangedTable(runtime, 2, third);
        REQUIRE(runtime.preparationCount() == fills + 1);
        REQUIRE(runtime.waveformPreparationCount() == bakes);
        REQUIRE(juce::JSON::toString(runtime.writeJSON()) == parameters);
    }
    const auto saved = library.writeJSON();
    const auto savedGroups = PresetJson::property(saved, "groups");
    const auto savedLayers = PresetJson::property(savedGroups.getArray()->getReference(guideGroup), "layers");
    const auto encoded = meshIn(savedLayers.getArray()->getReference(0));
    REQUIRE(encoded.getDynamicObject() != nullptr);
    REQUIRE(juce::JSON::toString(encoded) == juce::JSON::toString(library.getMesh(guideGroup, 0)->writeJSON()));
    REQUIRE(library.readJSON(saved));
    panel.rasterizeAllTables();
    REQUIRE(library.getLayer(guideGroup, 0).availability == Availability::Available);
    REQUIRE(library.getLayer(guideGroup, 0).rejectedJSON.isVoid());
    requireUnchangedTable(runtime, 0, expected);
}

TEST_CASE("Production guide completion skips all damaged slots including unreferenced ones",
          "[cycle][guide-availability][quarantine][preparation][migration]") {
    Fixture fixture;
    auto topology = encodedLayer(false, true);
    PresetJson::property(firstCube(topology), "vertexIds").getArray()->set(0, 999);
    auto numeric = encodedLayer();
    verticesIn(numeric).getArray()->getReference(0).getDynamicObject()->setProperty("amp", 1e100);
    auto padded = encodedLayer();
    verticesIn(padded).getArray()->getReference(0).getDynamicObject()->setProperty("phase", 0.05f);
    verticesIn(padded).getArray()->getReference(1).getDynamicObject()->setProperty("phase", 0.95f);
    auto incomplete = encodedLayer();
    verticesIn(incomplete).getArray()->getReference(0).getDynamicObject()->removeProperty("weight");
    auto references = encodedLayer(false, true);
    PresetJson::property(firstCube(references), "guides").getDynamicObject()->setProperty("phase", 256);
    const juce::Array<juce::var> layers {
        encodedLayer(), topology, encodedLayer(true), numeric, 12, padded,
        PresetJson::toVar(PresetJson::object()), incomplete, references
    };
    const auto root = presetRoot(layers);
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    fixture.open(root);
    const auto& guides = fixture.library.getLayerGroup(guideGroup);
    REQUIRE(guides.size() == layers.size());
    REQUIRE(fixture.runtime->preparationCount() == fills + 3);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 3);
    REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Amp) == 0);
    const auto savedGroups = PresetJson::property(fixture.library.writeJSON(), "groups");
    const auto savedLayers = PresetJson::property(savedGroups.getArray()->getReference(guideGroup), "layers");
    for (int index : { 1, 3, 4, 6, 7, 8 }) {
        CAPTURE(index);
        REQUIRE(guides.layers[static_cast<size_t>(index)].availability == Availability::Quarantined);
        requireUnavailable(*fixture.runtime, index);
        REQUIRE(juce::JSON::toString(savedLayers.getArray()->getReference(index))
                == juce::JSON::toString(layers.getReference(index)));
    }
    for (int index : { 1, 7, 8 }) {
        REQUIRE(fixture.library.getMesh(guideGroup, index)->getVerts().front()->values[Vertex::Phase] == 0.f);
        REQUIRE(fixture.library.getMesh(guideGroup, index)->getVersion() == 1);
    }
    REQUIRE(fixture.library.getMesh(guideGroup, 8)->getCubes().front()->guideCurveAt(Vertex::Phase) == -1);
    REQUIRE(fixture.library.getMesh(guideGroup, 0)->getVerts().front()->values[Vertex::Phase] == 0.05f);
    REQUIRE(fixture.library.getMesh(guideGroup, 5)->getVerts().front()->values[Vertex::Phase] == 0.05f);
    for (int index : { 0, 2, 5 }) {
        REQUIRE(fixture.runtime->isAvailable(index));
        const auto actual = copyTable(*fixture.runtime, index);
        const auto expected = originalFxTable(fixture.library.getMesh(guideGroup, index));
        REQUIRE(std::memcmp(actual.data(), expected.data(), sizeof(Samples)) == 0);
    }
    const auto empty = copyTable(*fixture.runtime, 2);
    REQUIRE(std::all_of(empty.begin(), empty.end(), [](float value) { return value == -0.5f; }));
    REQUIRE(fixture.runtime->getTableDensity(2) == 0);
    REQUIRE(fixture.library.getMesh(guideGroup, 2)->getNumVerts() == 0);
    requireUnavailable(*fixture.runtime, -1);
    requireUnavailable(*fixture.runtime, layers.size());
    requireUnavailable(*fixture.runtime, 256);

    FXRasterizer prepared(nullptr, "QuarantineCannotFill");
    prepared.setMesh(fixture.library.getMesh(guideGroup, 0));
    prepared.performUpdate(Update);
    for (int index : { 1, 3, 4, 6, 7, 8 }) {
        fixture.runtime->fillPreparedTable(index, prepared.sampler(), 2, true, GuideCurveRuntime::Preparation::Single);
    }
    REQUIRE(fixture.runtime->preparationCount() == fills + 3);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 3);
    fixture.runtime->prepareAllTables();
    REQUIRE(fixture.runtime->preparationCount() == fills + 6);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 6);
}

TEST_CASE("Malformed guide groups preserve their group and slot positions without preparing defaults",
          "[cycle][guide-availability][group][persistence]") {
    for (int defect = 0; defect < 4; ++defect) {
        CAPTURE(defect);
        Fixture fixture;
        fixture.open(presetRoot({ encodedLayer(), encodedLayer(true) }));
        REQUIRE(fixture.runtime->isAvailable(0));
        auto root = presetRoot({ encodedLayer(), encodedLayer() });
        const auto groups = PresetJson::property(libraryIn(root), "groups");
        auto group = groups.getArray()->getReference(guideGroup);
        if (defect == 0) {
            groups.getArray()->set(guideGroup, juce::var());
        } else if (defect == 1) {
            group.getDynamicObject()->setProperty("layers", false);
        } else if (defect == 2) {
            group.getDynamicObject()->setProperty("meshType", 99);
        } else {
            group.getDynamicObject()->setProperty("meshType", "damaged");
        }
        const auto rejected = groups.getArray()->getReference(guideGroup).clone();
        const auto fills = fixture.runtime->preparationCount();
        const auto bakes = fixture.runtime->waveformPreparationCount();
        fixture.open(root);
        REQUIRE(fixture.library.getNumGroups() == groups.getArray()->size());
        REQUIRE(fixture.library.getLayerGroup(guideGroup).availability == Availability::Quarantined);
        REQUIRE(fixture.library.getLayerGroup(guideGroup).size() == (defect >= 2 ? 2 : 0));
        REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getNumCubes() == 1);
        REQUIRE(fixture.library.getMesh(sourceGroup + 1, 0)->getNumVerts() == 0);
        REQUIRE(fixture.runtime->preparationCount() == fills);
        REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
        requireUnavailable(*fixture.runtime, 0);
        requireUnavailable(*fixture.runtime, 1);
        const auto saved = PresetJson::property(fixture.library.writeJSON(), "groups");
        REQUIRE(juce::JSON::toString(saved.getArray()->getReference(guideGroup)) == juce::JSON::toString(rejected));
        juce::XmlElement xml("Preset");
        REQUIRE_THROWS(fixture.library.writeXML(&xml));
        if (defect < 2) {
            const auto meshes = juce::JSON::toString(fixture.library.writeJSON());
            const auto parameters = juce::JSON::toString(fixture.runtime->writeJSON());
            REQUIRE_FALSE(fixture.library.canMutateLayers(guideGroup));
            fixture.runtime->removeParametersForLayer(1);
            REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(guideGroup, 0));
            REQUIRE_FALSE(fixture.library.layerRemoved(guideGroup, 0));
            REQUIRE_FALSE(fixture.library.addLayer(guideGroup));
            fixture.library.moveLayer(guideGroup, 0, 1);
            REQUIRE(juce::JSON::toString(fixture.library.writeJSON()) == meshes);
            REQUIRE(juce::JSON::toString(fixture.runtime->writeJSON()) == parameters);
            REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Amp) == 0);
        }
    }
}

TEST_CASE("Unsupported guide groups retain mutable positional slots through removal and final reset",
          "[cycle][guide-availability][quarantine][mutation][persistence]") {
    Fixture fixture;
    auto survivor = encodedLayer();
    meshIn(survivor).getDynamicObject()->setProperty("name", "survivor");
    auto root = presetRoot({ encodedLayer(), survivor });
    const auto groups = PresetJson::property(libraryIn(root), "groups");
    groups.getArray()->getReference(guideGroup).getDynamicObject()->setProperty("meshType", 99);
    const auto sources = PresetJson::property(groups.getArray()->getReference(sourceGroup), "layers");
    PresetJson::property(firstCube(sources.getArray()->getReference(0)), "guides").getDynamicObject()->setProperty("phase", 1);
    fixture.open(root);
    REQUIRE(fixture.library.canMutateLayers(guideGroup));
    for (int index : { 0, 1 }) {
        REQUIRE(fixture.library.getMesh(guideGroup, index) != nullptr);
        requireUnavailable(*fixture.runtime, index);
    }
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    fixture.runtime->removeParametersForLayer(0);
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(guideGroup, 0));
    REQUIRE(fixture.library.layerRemoved(guideGroup, 0));
    fixture.library.layerChanged(guideGroup, 0);
    REQUIRE(fixture.library.getLayerGroup(guideGroup).size() == 1);
    REQUIRE(fixture.library.getMesh(guideGroup, 0) != nullptr);
    REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Phase) == 0);
    REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Amp) == -1);
    const auto savedGroups = PresetJson::property(fixture.library.writeJSON(), "groups");
    const auto savedGroup = savedGroups.getArray()->getReference(guideGroup);
    const auto savedLayers = PresetJson::property(savedGroup, "layers");
    REQUIRE(PresetJson::intProperty(savedGroup, "meshType") == 99);
    REQUIRE(savedLayers.getArray()->size() == 1);
    REQUIRE(juce::JSON::toString(savedLayers.getArray()->getReference(0)) == juce::JSON::toString(survivor));
    PresetJson::property(root, "preset").getDynamicObject()->setProperty("meshLibrary", fixture.library.writeJSON());
    fixture.open(root);
    requireUnavailable(*fixture.runtime, 0);
    REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Phase) == 0);

    fixture.runtime->removeParametersForLayer(0);
    REQUIRE(fixture.library.removeLayerKeepingOne(guideGroup, 0));
    REQUIRE(fixture.library.layerRemoved(guideGroup, 0));
    fixture.library.layerChanged(guideGroup, 0);
    REQUIRE(fixture.library.getLayerGroup(guideGroup).size() == 1);
    REQUIRE(fixture.library.getMesh(guideGroup, 0) != nullptr);
    REQUIRE(fixture.library.getMesh(guideGroup, 0)->getNumVerts() == 0);
    REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Phase) == -1);
    fixture.runtime->prepareAllTables();
    REQUIRE(fixture.runtime->preparationCount() == fills);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
    PresetJson::property(root, "preset").getDynamicObject()->setProperty("meshLibrary", fixture.library.writeJSON());
    fixture.open(root);
    REQUIRE(fixture.library.getLayerGroup(guideGroup).size() == 1);
    requireUnavailable(*fixture.runtime, 0);
    REQUIRE(fixture.library.getMesh(sourceGroup, 0)->getCubes().front()->guideCurveAt(Vertex::Phase) == -1);
}

TEST_CASE("Guide reordering cannot resurrect tables after editing and single preparation in another slot",
          "[cycle][guide-availability][stale][reorder][sequence]") {
    Fixture fixture;
    fixture.open(presetRoot({ encodedLayer(), encodedLayer(false, false, 6), encodedLayer(false, false, 4) }));
    const auto original = copyTable(*fixture.runtime, 0);
    const auto third = copyTable(*fixture.runtime, 2);
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    fixture.library.moveLayer(guideGroup, 0, 1);
    requireUnavailable(*fixture.runtime, 0, 6);
    requireUnavailable(*fixture.runtime, 1, 2);
    requireUnchangedTable(*fixture.runtime, 2, third);
    auto* edited = fixture.library.getMesh(guideGroup, 1);
    for (auto* vertex : edited->getVerts()) {
        vertex->values[Vertex::Amp] = 0.875f;
    }
    FXRasterizer prepared(nullptr, "ReorderedEditedGuide");
    prepared.setMesh(edited);
    prepared.performUpdate(Update);
    fixture.runtime->fillPreparedTable(1, prepared.sampler(), edited->getNumVerts(),
                                       prepared.canRasterizeWaveform(), GuideCurveRuntime::Preparation::Single);
    const auto expected = originalFxTable(edited);
    REQUIRE(expected != original);
    REQUIRE(fixture.runtime->isAvailable(1));
    REQUIRE(copyTable(*fixture.runtime, 1) == expected);
    requireUnchangedTable(*fixture.runtime, 2, third);
    fixture.library.moveLayer(guideGroup, 0, 1);
    requireUnavailable(*fixture.runtime, 0, 2);
    requireUnavailable(*fixture.runtime, 1, 6);
    requireUnchangedTable(*fixture.runtime, 2, third);
    REQUIRE(fixture.runtime->preparationCount() == fills + 1);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
    fixture.runtime->prepareAllTables();
    REQUIRE(fixture.runtime->isAvailable(0));
    REQUIRE(fixture.runtime->isAvailable(1));
    REQUIRE(copyTable(*fixture.runtime, 0) == expected);
    REQUIRE(fixture.runtime->getTableDensity(0) == 2);
    REQUIRE(fixture.runtime->getTableDensity(1) == 6);
    const auto preparedFills = fixture.runtime->preparationCount();
    const auto preparedBakes = fixture.runtime->waveformPreparationCount();
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(guideGroup, 1));
    requireUnchangedTable(*fixture.runtime, 0, expected);
    requireUnavailable(*fixture.runtime, 1, 4);
    requireUnavailable(*fixture.runtime, 2);
    REQUIRE(fixture.runtime->preparationCount() == preparedFills);
    REQUIRE(fixture.runtime->waveformPreparationCount() == preparedBakes);
}

TEST_CASE("Guide removal remaps valid retained source channels without repairing damaged raw channels",
          "[cycle][guide-availability][quarantine][remap][persistence]") {
    Fixture fixture;
    juce::Array<juce::var> guides;
    for (int index = 0; index < 8; ++index) {
        auto guide = encodedLayer();
        for (const auto& vertex : *verticesIn(guide).getArray()) {
            vertex.getDynamicObject()->setProperty("amp", 0.1f * static_cast<float>(index + 1));
        }
        guides.add(guide);
    }
    auto root = presetRoot(guides);
    const auto groups = PresetJson::property(libraryIn(root), "groups");
    const auto sources = PresetJson::property(groups.getArray()->getReference(sourceGroup), "layers");
    const auto channels = PresetJson::property(firstCube(sources.getArray()->getReference(0)), "guides");
    channels.getDynamicObject()->setProperty("phase", 7);
    channels.getDynamicObject()->setProperty("amp", 256);
    fixture.open(root);
    const auto target = copyTable(*fixture.runtime, 7);
    REQUIRE(fixture.library.getLayer(sourceGroup, 0).availability == Availability::Quarantined);
    fixture.runtime->removeParametersForLayer(2);
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(guideGroup, 2));
    REQUIRE(fixture.library.layerRemoved(guideGroup, 2));
    fixture.library.layerChanged(guideGroup, 2);
    const auto* live = fixture.library.getMesh(sourceGroup, 0)->getCubes().front();
    REQUIRE(live->guideCurveAt(Vertex::Phase) == 6);
    REQUIRE(live->guideCurveAt(Vertex::Amp) == -1);
    REQUIRE(fixture.library.getLayerGroup(guideGroup).sources[6].contains(sourceGroup));
    fixture.runtime->prepareAllTables();
    REQUIRE(copyTable(*fixture.runtime, 6) == target);
    const auto saved = fixture.library.writeJSON();
    const auto savedGroups = PresetJson::property(saved, "groups");
    const auto savedSources = PresetJson::property(savedGroups.getArray()->getReference(sourceGroup), "layers");
    const auto savedChannels = PresetJson::property(firstCube(savedSources.getArray()->getReference(0)), "guides");
    REQUIRE(PresetJson::intProperty(savedChannels, "phase") == 6);
    REQUIRE(PresetJson::intProperty(savedChannels, "amp") == 256);
    PresetJson::property(root, "preset").getDynamicObject()->setProperty("meshLibrary", saved);
    fixture.open(root);
    REQUIRE(fixture.library.getLayerGroup(guideGroup).size() == 7);
    const auto* reloaded = fixture.library.getMesh(sourceGroup, 0)->getCubes().front();
    REQUIRE(reloaded->guideCurveAt(Vertex::Phase) == 6);
    REQUIRE(reloaded->guideCurveAt(Vertex::Amp) == -1);
    REQUIRE(fixture.runtime->isAvailable(reloaded->guideCurveAt(Vertex::Phase)));
    REQUIRE(copyTable(*fixture.runtime, reloaded->guideCurveAt(Vertex::Phase)) == target);
    REQUIRE(fixture.library.getLayer(sourceGroup, 0).availability == Availability::Quarantined);
}

TEST_CASE("Guide availability refuses loading replaced and surplus stale tables while retaining parameters",
          "[cycle][guide-availability][stale][sequence]") {
    Fixture fixture;
    const auto full = presetRoot({ encodedLayer(), encodedLayer(), encodedLayer() });
    fixture.open(full);
    REQUIRE(fixture.runtime->isAvailable(0));
    REQUIRE(fixture.runtime->isAvailable(2));
    fixture.runtime->setLevels(2, 0.25, 0.5, 0.75);
    fixture.runtime->documentAboutToLoad();
    requireUnavailable(*fixture.runtime, 0, 2);
    fixture.runtime->readMissingJSON();
    fixture.runtime->documentHasLoaded();
    REQUIRE(fixture.runtime->isAvailable(0));

    fixture.open(presetRoot({ encodedLayer(true) }));
    REQUIRE(fixture.runtime->size() == 3);
    REQUIRE(fixture.runtime->parameters(2).noiseLevel == 0.25f);
    REQUIRE(fixture.runtime->isAvailable(0));
    requireUnavailable(*fixture.runtime, 1);
    requireUnavailable(*fixture.runtime, 2);
    const auto empty = copyTable(*fixture.runtime, 0);
    REQUIRE(std::all_of(empty.begin(), empty.end(), [](float value) { return value == -0.5f; }));

    const auto generation = fixture.library.getLoadGeneration();
    REQUIRE(fixture.library.readJSON(libraryIn(full)));
    REQUIRE(fixture.library.getLoadGeneration() != generation);
    requireUnavailable(*fixture.runtime, 0, 2);
    requireUnavailable(*fixture.runtime, 2, 2);
    fixture.runtime->prepareAllTables();
    REQUIRE(fixture.runtime->isAvailable(0));
    REQUIRE(fixture.runtime->isAvailable(2));
    fixture.runtime->detach();
    requireUnavailable(*fixture.runtime, 0);
    requireUnavailable(*fixture.runtime, 2);
}
