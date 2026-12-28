#include <array>
#include <chrono>
#include <cstring>
#include <future>
#include <memory>
#include <thread>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/Doc/PresetJson.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonRepo.h>
#include <Curve/Curve.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/GuideCurveTableDsp.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>

#include "../CycleLayerGroups.h"
#include "../../Audio/GuideCurveRuntime.h"

namespace {
    constexpr int guideGroup = LayerGroups::GroupGuideCurve;
    constexpr int tableSize = GuideCurveProvider::tableSize;
    constexpr int presetMagic = static_cast<int>(0xc0dedbad);
    using Samples = std::array<float, tableSize>;
    using Preparation = GuideCurveRuntime::Preparation;
    using namespace std::chrono_literals;

    struct CurveTableScope {
        CurveTableScope() : ownsTable(Curve::table == nullptr) {
            if (ownsTable) {
                Curve::calcTable();
            }
        }

        ~CurveTableScope() {
            if (ownsTable) {
                Curve::deleteTable();
            }
        }

        bool ownsTable;
    };

    class HeadlessRepo : public SingletonRepo {
    public:
        HeadlessRepo() {
            // instantiate() also constructs GUI services. Only its logging sink is needed here.
            dummyStream = std::make_unique<juce::MemoryOutputStream>();
        }
    };

    bool openText(Document& document, const juce::String& text) {
        juce::MemoryOutputStream compressed;
        {
            juce::GZIPCompressorOutputStream compressor(&compressed, 5);
            const auto utf8 = text.toUTF8();
            compressor.write(utf8, utf8.sizeInBytes());
        }
        juce::MemoryInputStream input(compressed.getData(), compressed.getDataSize(), false);
        return document.open(&input);
    }

    juce::var celloRoot() {
        const juce::File file(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc");
        REQUIRE(file.existsAsFile());
        const auto root = Document::readPresetJSON(file.getFullPathName(), presetMagic);
        REQUIRE(PresetJson::getObject(PresetJson::property(root, "preset")) != nullptr);
        return root;
    }

    juce::var presetSection(const juce::var& root, const char* key) {
        return PresetJson::property(PresetJson::property(root, "preset"), key);
    }

    juce::var layersIn(const juce::var& root, int group = guideGroup) {
        const auto groups = PresetJson::property(presetSection(root, "meshLibrary"), "groups");
        REQUIRE(groups.getArray() != nullptr);
        REQUIRE(groups.getArray()->size() > group);
        const auto layers = PresetJson::property((*groups.getArray())[group], "layers");
        REQUIRE(layers.getArray() != nullptr);
        return layers;
    }

    juce::var replacementRoot(const juce::var& source, int count, bool includeProperties) {
        auto root = juce::JSON::parse(juce::JSON::toString(source));
        auto layers = layersIn(root);
        REQUIRE_FALSE(layers.getArray()->isEmpty());
        const auto prototype = (*layers.getArray())[0];
        while (layers.getArray()->size() < count) {
            layers.getArray()->add(juce::JSON::parse(juce::JSON::toString(prototype)));
        }
        layers.getArray()->removeRange(count, layers.getArray()->size() - count);
        if (!includeProperties) {
            PresetJson::property(root, "preset").getDynamicObject()->removeProperty("guideCurveProps");
        }
        return root;
    }

    struct RuntimeFixture {
        RuntimeFixture() :
                constants(&repo)
            ,   watcher  (&repo)
            ,   library  (&repo)
            ,   document (&repo) {
            constants.setConstant(Constants::DocMagicCode, presetMagic);
            repo.addExternal(&constants);
            repo.addExternal(&watcher);
            repo.addExternal(&library);
            repo.addExternal(&document);
            runtime = std::make_unique<GuideCurveRuntime>(&repo);
            repo.addExternal(runtime.get());
            repo.setGuideCurveProvider(runtime.get());
            document.registerSavable(&library);
            document.registerSavable(runtime.get());
        }

        ~RuntimeFixture() {
            runtime->detach();
            repo.setGuideCurveProvider(nullptr);
        }

        void load(const juce::var& root, int preparedMeshes) {
            const auto fills = runtime->preparationCount();
            const auto bakes = runtime->waveformPreparationCount();
            auto* provider = repo.getGuideCurveProviderPtr();
            REQUIRE(openText(document, juce::JSON::toString(root)));
            REQUIRE(repo.getGuideCurveProviderPtr() == provider);
            REQUIRE(provider == runtime.get());
            REQUIRE(runtime->preparationCount() == fills + preparedMeshes);
            REQUIRE(runtime->waveformPreparationCount() == bakes + preparedMeshes);
            REQUIRE(library.getLayerGroup(guideGroup).size() == preparedMeshes);
        }

        CurveTableScope curves;
        HeadlessRepo repo;
        AppConstants constants;
        EditWatcher watcher;
        MeshLibrary library;
        Document document;
        std::unique_ptr<GuideCurveRuntime> runtime;
    };

    Samples copyTable(GuideCurveProvider& provider, int index) {
        const GuideCurveProvider::ScopedAccess access(&provider);
        Samples samples {};
        const auto table = provider.getTable(index);
        REQUIRE(table.size() == tableSize);
        table.copyTo({ samples.data(), tableSize });
        return samples;
    }

    void requireTable(GuideCurveProvider& provider, int index, const Samples& expected) {
        const auto actual = copyTable(provider, index);
        REQUIRE(std::memcmp(actual.data(), expected.data(), sizeof(Samples)) == 0);
    }

    void requireUnavailableProvider(GuideCurveRuntime& runtime, int index, int expectedDensity = 0) {
        const GuideCurveProvider::ScopedAccess access(&runtime);
        GuideCurveProvider& provider = runtime;
        REQUIRE_FALSE(runtime.isAvailable(index));
        REQUIRE(provider.getTable(index).empty());
        REQUIRE(provider.getTableDensity(index) == expectedDensity);
        for (float progress : { 0.f, 0.5f, 1.f }) {
            REQUIRE(provider.getTableValue(index, progress, {}) == 0.f);
        }
        std::array<float, 64> samples {};
        samples.fill(1.f);
        provider.sampleDownAddNoise(index, { samples.data(), static_cast<int>(samples.size()) }, {});
        for (const float sample : samples) {
            REQUIRE(sample == 0.f);
        }
    }

    Samples fxOracle(Mesh& mesh) {
        FXRasterizer rasterizer(nullptr, "GuideRuntimeIndependentFxOracle");
        rasterizer.setMesh(&mesh);
        rasterizer.performUpdate(Update);
        Samples samples {};
        Buffer<float> destination(samples.data(), tableSize);
        // The pre-extraction FX contract uses double-valued padding before float rounding.
        const float interval = (1.f - 2 * 0.05) / 8191.f;
        rasterizer.sampler().sampleWithInterval(destination, interval, 0.05f);
        destination.add(-0.5f);
        return samples;
    }

    GuideCurveTableParameters decodedParameters(const juce::var& section, int index) {
        const auto guides = PresetJson::property(section, "guides");
        REQUIRE(guides.getArray() != nullptr);
        REQUIRE(guides.getArray()->size() > index);
        const auto guide = (*guides.getArray())[index];
        int seed = PresetJson::intProperty(guide, "noiseSeed", -1);
        if (seed == -1) {
            seed = GuideCurveTableDsp::stableSeed(index);
        }
        return { float(PresetJson::doubleProperty(guide, "noiseLevel")),
                 float(PresetJson::doubleProperty(guide, "offsetLevel")),
                 float(PresetJson::doubleProperty(guide, "phaseLevel")), seed };
    }

    void requireParameters(const GuideCurveTableParameters& actual,
                           const GuideCurveTableParameters& expected) {
        REQUIRE(actual.noiseLevel == expected.noiseLevel);
        REQUIRE(actual.verticalOffsetLevel == expected.verticalOffsetLevel);
        REQUIRE(actual.phaseOffsetLevel == expected.phaseOffsetLevel);
        REQUIRE(actual.seed == expected.seed);
    }

    void requireProviderOutput(GuideCurveProvider& provider, int index, Samples expectedTable,
                               const GuideCurveTableParameters& parameters) {
        const GuideCurveProvider::ScopedAccess access(&provider);
        Samples noise {};
        Samples scratch {};
        Buffer<float> table(expectedTable.data(), tableSize);
        Buffer<float> noiseBuffer(noise.data(), tableSize);
        GuideCurveTableDsp::initializeNoise(noiseBuffer);
        GuideCurveProvider::NoiseContext context;
        context.noiseSeed = 81;
        context.vertOffset = 23;
        context.phaseOffset = 711;
        for (float progress : { 0.f, 0.25f, 0.5f, 0.9f, 1.f }) {
            REQUIRE(provider.getTableValue(index, progress, context)
                    == GuideCurveTableDsp::tableValue(table, noiseBuffer, parameters, progress, context));
        }
        std::array<float, 256> actual {};
        std::array<float, 256> expected {};
        for (int size : { 64, 256 }) {
            provider.sampleDownAddNoise(index, { actual.data(), size }, context);
            GuideCurveTableDsp::sampleDownAddNoise(
                    table, noiseBuffer, { scratch.data(), tableSize }, parameters,
                    { expected.data(), size }, context);
            REQUIRE(std::memcmp(actual.data(), expected.data(), size * sizeof(float)) == 0);
        }
    }

    void requireDurableFxTables(RuntimeFixture& fixture) {
        const GuideCurveProvider::ScopedAccess access(fixture.runtime.get());
        const auto& layers = fixture.library.getLayerGroup(guideGroup).layers;
        for (int index = 0; index < (int) layers.size(); ++index) {
            INFO("guide=" << index);
            REQUIRE(layers[index].mesh != nullptr);
            REQUIRE(fixture.runtime->isAvailable(index));
            requireTable(*fixture.runtime, index, fxOracle(*layers[index].mesh));
        }
    }
}

TEST_CASE("Guide runtime loads real Cello resources without a panel and matches independent FX output",
          "[cycle][guide-runtime][headless][parity]") {
    RuntimeFixture fixture;
    const auto root = celloRoot();
    MeshLibrary expectedLibrary(nullptr);
    REQUIRE(expectedLibrary.readJSON(presetSection(root, "meshLibrary")));
    fixture.load(root, 10);
    REQUIRE(fixture.runtime->size() == 10);
    constexpr int densities[] { 6, 2, 78, 5, 3, 2, 2, 2, 11, 4 };
    const auto props = presetSection(root, "guideCurveProps");
    const GuideCurveProvider::ScopedAccess access(fixture.runtime.get());
    for (int index = 0; index < 10; ++index) {
        INFO("Cello guide=" << index);
        auto* mesh = expectedLibrary.getMesh(guideGroup, index);
        REQUIRE_FALSE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh));
        REQUIRE(fixture.runtime->getTableDensity(index) == densities[index]);
        REQUIRE(juce::JSON::toString(fixture.library.getMesh(guideGroup, index)->writeJSON())
                == juce::JSON::toString(mesh->writeJSON()));
        const auto expected = fxOracle(*mesh);
        const auto parameters = decodedParameters(props, index);
        requireParameters(fixture.runtime->parameters(index), parameters);
        requireTable(*fixture.runtime, index, expected);
        requireProviderOutput(*fixture.runtime, index, expected, parameters);
    }
    REQUIRE(fixture.runtime->preparationCount() == 10);
    REQUIRE(fixture.runtime->waveformPreparationCount() == 10);
    REQUIRE_FALSE(fixture.document.exportSavableJSON("GuideCurveRuntime").isVoid());
    REQUIRE(juce::JSON::toString(presetSection(fixture.document.exportPresetJSON(), "guideCurveProps"))
            == juce::JSON::toString(fixture.runtime->writeJSON()));
}

TEST_CASE("Document completion migrates only guide padding before one bulk preparation",
          "[cycle][guide-runtime][document][migration]") {
    RuntimeFixture fixture;
    auto root = celloRoot();
    auto layers = layersIn(root);
    auto vertices = PresetJson::property(PresetJson::property((*layers.getArray())[0], "mesh"), "vertices");
    REQUIRE(vertices.getArray() != nullptr);
    REQUIRE(vertices.getArray()->size() == 6);
    (*vertices.getArray())[0].getDynamicObject()->setProperty("phase", 0.0);
    (*vertices.getArray())[vertices.getArray()->size() - 1].getDynamicObject()->setProperty("phase", 1.0);
    MeshLibrary expectedLibrary(nullptr);
    REQUIRE(expectedLibrary.readJSON(presetSection(root, "meshLibrary")));
    REQUIRE(GuideCurveMesh::migrateLegacyPaddingIfNeeded(expectedLibrary.getMesh(guideGroup, 0)));
    fixture.load(root, 10);
    REQUIRE(juce::JSON::toString(fixture.library.writeJSON()) == juce::JSON::toString(expectedLibrary.writeJSON()));
    requireDurableFxTables(fixture);
}

TEST_CASE("Missing guide sections retain seeds and surplus parameters through shrink and growth",
          "[cycle][guide-runtime][document][missing]") {
    RuntimeFixture fixture;
    auto root = celloRoot();
    auto guides = PresetJson::property(presetSection(root, "guideCurveProps"), "guides");
    REQUIRE(guides.getArray() != nullptr);
    (*guides.getArray())[0].getDynamicObject()->setProperty("noiseSeed", 0);
    (*guides.getArray())[4].getDynamicObject()->setProperty("noiseSeed", 73);
    fixture.load(root, 10);
    fixture.runtime->setLevels(4, 0.25, 0.5, 0.75);
    const auto saved = juce::JSON::toString(fixture.runtime->writeJSON());
    fixture.load(replacementRoot(root, 2, false), 2);
    REQUIRE(fixture.runtime->size() == 10);
    REQUIRE(juce::JSON::toString(fixture.runtime->writeJSON()) == saved);
    requireDurableFxTables(fixture);
    for (int index = 2; index < 10; ++index) {
        requireUnavailableProvider(*fixture.runtime, index);
    }
    fixture.load(replacementRoot(root, 12, false), 12);
    REQUIRE(fixture.runtime->size() == 12);
    const auto savedParameters = juce::JSON::parse(saved);
    for (int index = 0; index < 10; ++index) {
        requireParameters(fixture.runtime->parameters(index), decodedParameters(savedParameters, index));
    }
    for (int index : { 10, 11 }) {
        requireParameters(fixture.runtime->parameters(index), { 0, 0, 0, GuideCurveTableDsp::stableSeed(index) });
    }
    requireDurableFxTables(fixture);

    auto emptyRoot = replacementRoot(root, 3, true);
    presetSection(emptyRoot, "guideCurveProps").getDynamicObject()->setProperty("guides", PresetJson::array());
    fixture.load(emptyRoot, 3);
    REQUIRE(fixture.runtime->size() == 3);
    for (int index = 0; index < 3; ++index) {
        requireParameters(fixture.runtime->parameters(index), { 0, 0, 0, GuideCurveTableDsp::stableSeed(index) });
    }
    requireDurableFxTables(fixture);
}

TEST_CASE("Same-slot guide replacement rejects the prior table until the replacement is prepared",
          "[cycle][guide-runtime][replacement][availability]") {
    RuntimeFixture fixture;
    constexpr int index = 1;
    const auto root = replacementRoot(celloRoot(), 2, true);
    fixture.load(root, 2);
    REQUIRE(fixture.runtime->isAvailable(index));
    const auto previous = copyTable(*fixture.runtime, index);
    fixture.runtime->setLevels(index, 0.25, 0.5, 0.75);
    const auto parameters = fixture.runtime->parameters(index);
    auto replacement = replacementRoot(root, 2, false);
    const auto layers = layersIn(replacement);
    const auto vertices = PresetJson::property(PresetJson::property((*layers.getArray())[index], "mesh"), "vertices");
    REQUIRE(vertices.getArray() != nullptr);
    REQUIRE_FALSE(vertices.getArray()->isEmpty());
    const float amplitude = previous[tableSize / 2] < 0.f ? 0.875f : 0.125f;
    for (const auto& vertex : *vertices.getArray()) {
        vertex.getDynamicObject()->setProperty("amp", amplitude);
    }

    auto* provider = fixture.repo.getGuideCurveProviderPtr();
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    REQUIRE(fixture.library.readJSON(presetSection(replacement, "meshLibrary")));
    REQUIRE(fixture.library.getLayerGroup(guideGroup).size() == 2);
    REQUIRE(fixture.runtime->size() == 2);
    requireUnavailableProvider(*fixture.runtime, index, fixture.library.getMesh(guideGroup, index)->getNumVerts());
    REQUIRE(fixture.runtime->preparationCount() == fills);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
    const auto expected = fxOracle(*fixture.library.getMesh(guideGroup, index));
    REQUIRE(previous != expected);

    fixture.runtime->prepareAllTables();
    REQUIRE(fixture.repo.getGuideCurveProviderPtr() == provider);
    REQUIRE(fixture.runtime->isAvailable(index));
    REQUIRE(fixture.runtime->preparationCount() == fills + 2);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 2);
    requireParameters(fixture.runtime->parameters(index), parameters);
    requireTable(*provider, index, expected);
    requireProviderOutput(*provider, index, expected, parameters);
}

TEST_CASE("Explicit guide sections replace surplus entries while direct codecs still prepare immediately",
          "[cycle][guide-runtime][document][codec]") {
    RuntimeFixture fixture;
    const auto root = celloRoot();
    fixture.load(root, 10);
    fixture.load(replacementRoot(root, 2, true), 2);
    REQUIRE(fixture.runtime->size() == 2);
    const auto expected = fixture.runtime->writeJSON();
    auto fills = fixture.runtime->preparationCount();
    auto bakes = fixture.runtime->waveformPreparationCount();
    fixture.runtime->setLevels(0, 0.25, 0.5, 0.75);
    REQUIRE(fixture.runtime->readJSON(expected));
    REQUIRE(fixture.runtime->preparationCount() == fills + 2);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 2);
    juce::XmlElement xml("Preset");
    fixture.runtime->writeXML(&xml);
    fills = fixture.runtime->preparationCount();
    bakes = fixture.runtime->waveformPreparationCount();
    fixture.runtime->setLevels(0, 0.75, 0.5, 0.25);
    REQUIRE(fixture.runtime->readXML(&xml));
    REQUIRE(fixture.runtime->preparationCount() == fills + 2);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 2);
    REQUIRE(juce::JSON::toString(fixture.runtime->writeJSON()) == juce::JSON::toString(expected));
    requireDurableFxTables(fixture);
    fixture.load(replacementRoot(root, 12, true), 12);
    REQUIRE(fixture.runtime->size() == 12);
    const auto originalParameters = presetSection(root, "guideCurveProps");
    for (int index = 0; index < 10; ++index) {
        requireParameters(fixture.runtime->parameters(index), decodedParameters(originalParameters, index));
    }
    for (int index : { 10, 11 }) {
        requireParameters(fixture.runtime->parameters(index), { 0, 0, 0, GuideCurveTableDsp::stableSeed(index) });
    }
    requireDurableFxTables(fixture);
}

TEST_CASE("Failed decoding and rejected document roots preserve the live guide provider",
          "[cycle][guide-runtime][document][rejection]") {
    RuntimeFixture fixture;
    const auto root = celloRoot();
    fixture.load(root, 10);
    const auto parameters = juce::JSON::toString(fixture.runtime->writeJSON());
    const auto meshes = juce::JSON::toString(fixture.library.writeJSON());
    const auto table = copyTable(*fixture.runtime, 0);
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    auto* provider = fixture.repo.getGuideCurveProviderPtr();
    for (const char* invalid : { "{not-json", "{\"format\":\"amaranth-preset\",\"preset\":42}" }) {
        REQUIRE_FALSE(openText(fixture.document, invalid));
        REQUIRE(fixture.repo.getGuideCurveProviderPtr() == provider);
        REQUIRE(fixture.runtime->preparationCount() == fills);
        REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
        REQUIRE(juce::JSON::toString(fixture.runtime->writeJSON()) == parameters);
        REQUIRE(juce::JSON::toString(fixture.library.writeJSON()) == meshes);
        requireTable(*provider, 0, table);
    }
    fixture.load(replacementRoot(root, 2, false), 2);
    REQUIRE(fixture.repo.getGuideCurveProviderPtr() == provider);
    requireDurableFxTables(fixture);
}

TEST_CASE("Loaded empty guides retain bulk minus half and prepared single plus half fallbacks",
          "[cycle][guide-runtime][empty][preparation]") {
    RuntimeFixture fixture;
    auto root = replacementRoot(celloRoot(), 1, true);
    auto layers = layersIn(root);
    Mesh empty;
    (*layers.getArray())[0].getDynamicObject()->setProperty("mesh", empty.writeJSON());
    fixture.load(root, 1);
    REQUIRE(fixture.runtime->isAvailable(0));
    Samples expected {};
    Buffer<float>(expected.data(), tableSize).set(-0.5f);
    requireTable(*fixture.runtime, 0, expected);
    FXRasterizer prepared(nullptr, "EmptyPreparedGuide");
    prepared.setMesh(fixture.library.getMesh(guideGroup, 0));
    prepared.performUpdate(Update);
    REQUIRE_FALSE(prepared.canRasterizeWaveform());
    for (Preparation preparation : { Preparation::Single, Preparation::Bulk }) {
        const auto fills = fixture.runtime->preparationCount();
        const auto bakes = fixture.runtime->waveformPreparationCount();
        fixture.runtime->fillPreparedTable(0, prepared.sampler(), 0, false, preparation);
        Buffer<float>(expected.data(), tableSize).set(preparation == Preparation::Single ? 0.5f : -0.5f);
        requireTable(*fixture.runtime, 0, expected);
        REQUIRE(fixture.runtime->preparationCount() == fills + 1);
        REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
        const GuideCurveProvider::ScopedAccess access(fixture.runtime.get());
        REQUIRE(fixture.runtime->getTableDensity(0) == 0);
    }
}

TEST_CASE("Guide resource removal preserves index zero and shifts nonzero seeds without bakes",
          "[cycle][guide-runtime][removal]") {
    RuntimeFixture fixture;
    REQUIRE(fixture.runtime->parameters(0).seed == 0);
    fixture.runtime->setLevels(0, 0.25, 0.5, 0.75);
    fixture.runtime->readMissingJSON();
    requireParameters(fixture.runtime->parameters(0), { 0.25f, 0.5f, 0.75f, 0 });
    auto root = celloRoot();
    auto guides = PresetJson::property(presetSection(root, "guideCurveProps"), "guides");
    REQUIRE(guides.getArray() != nullptr);
    (*guides.getArray())[0].getDynamicObject()->setProperty("noiseSeed", 0);
    (*guides.getArray())[3].getDynamicObject()->setProperty("noiseSeed", 73);
    fixture.load(root, 10);
    const auto saved = fixture.runtime->writeJSON();
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(guideGroup, 0));
    fixture.runtime->removeParametersForLayer(0);
    REQUIRE(fixture.runtime->size() == 10);
    REQUIRE(juce::JSON::toString(fixture.runtime->writeJSON()) == juce::JSON::toString(saved));
    REQUIRE_FALSE(fixture.library.removeLayerKeepingOne(guideGroup, 2));
    fixture.runtime->removeParametersForLayer(2);
    REQUIRE(fixture.runtime->size() == 9);
    for (int index = 0; index < 9; ++index) {
        requireParameters(fixture.runtime->parameters(index), decodedParameters(saved, index < 2 ? index : index + 1));
    }

    REQUIRE(fixture.runtime->preparationCount() == fills);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
    fixture.runtime->prepareAllTables();
    REQUIRE(fixture.runtime->preparationCount() == fills + 8);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes + 8);
    requireDurableFxTables(fixture);
}

TEST_CASE("Guide density follows durable reordered layers rather than preview or prepared density",
          "[cycle][guide-runtime][density][preview]") {
    RuntimeFixture fixture;
    fixture.load(celloRoot(), 10);
    const auto fills = fixture.runtime->preparationCount();
    const auto bakes = fixture.runtime->waveformPreparationCount();
    const auto parameters = juce::JSON::toString(fixture.runtime->writeJSON());
    const GuideCurveProvider::ScopedAccess access(fixture.runtime.get());
    const juce::ScopedLock libraryLock(fixture.library.getLock());
    fixture.library.moveLayer(guideGroup, 0, 1);
    REQUIRE(fixture.runtime->getTableDensity(0) == 2);
    REQUIRE(fixture.runtime->getTableDensity(1) == 6);
    auto* durable = fixture.library.getCurrentMesh(guideGroup);
    auto* preview = fixture.library.getMesh(guideGroup, 2);
    fixture.library.beginPreviewMesh(guideGroup, preview);
    REQUIRE(fixture.library.getEffectiveMesh(guideGroup) == preview);
    REQUIRE(fixture.runtime->getTableDensity(0) == durable->getNumVerts());
    REQUIRE(fixture.runtime->preparationCount() == fills);
    FXRasterizer prepared(nullptr, "PreviewPreparedGuide");
    prepared.setMesh(preview);
    prepared.performUpdate(Update);
    fixture.runtime->fillPreparedTable(0, prepared.sampler(), preview->getNumVerts(),
                                       prepared.canRasterizeWaveform(), Preparation::Single);
    REQUIRE(fixture.runtime->getTableDensity(0) == 2);
    requireTable(*fixture.runtime, 0, fxOracle(*preview));
    fixture.library.endPreviewMesh(guideGroup);
    REQUIRE(fixture.library.getEffectiveMesh(guideGroup) == durable);
    REQUIRE(fixture.runtime->getTableDensity(0) == 2);
    REQUIRE(fixture.runtime->preparationCount() == fills + 1);
    REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
    REQUIRE(juce::JSON::toString(fixture.runtime->writeJSON()) == parameters);
}

TEST_CASE("Two prepared guide edits reuse one fill each with work independent of unrelated resources",
          "[cycle][guide-runtime][preparation][complexity][parity]") {
    for (int unrelated : { 0, 64 }) {
        INFO("unrelated guide resources=" << unrelated);
        RuntimeFixture fixture;
        fixture.load(celloRoot(), 10);
        for (int index = 0; index < unrelated; ++index) {
            fixture.library.addLayer(guideGroup);
            fixture.library.addLayer(LayerGroups::GroupTime);
        }
        fixture.runtime->prepareAllTables();
        const auto untouched = copyTable(*fixture.runtime, 9);
        auto previous = copyTable(*fixture.runtime, 0);
        auto* mesh = fixture.library.getMesh(guideGroup, 0);
        REQUIRE(mesh->getNumVerts() == 6);
        FXRasterizer prepared(nullptr, "LivePreparedGuide");
        prepared.setMesh(mesh);
        const GuideCurveProvider::ScopedAccess access(fixture.runtime.get());
        auto* storage = fixture.runtime->getTable(0).get();
        for (float amplitude : { 0.23f, 0.77f }) {
            const auto fills = fixture.runtime->preparationCount();
            const auto bakes = fixture.runtime->waveformPreparationCount();
            const auto decodes = Mesh::getJsonReadCount();
            mesh->getVerts()[1]->values[Vertex::Amp] = amplitude;
            prepared.performUpdate(Update);
            REQUIRE(prepared.sampler().isSampleable());
            fixture.runtime->fillPreparedTable(0, prepared.sampler(), mesh->getNumVerts(),
                                               prepared.canRasterizeWaveform(), Preparation::Single);
            REQUIRE(fixture.runtime->preparationCount() == fills + 1);
            REQUIRE(fixture.runtime->waveformPreparationCount() == bakes);
            REQUIRE(Mesh::getJsonReadCount() == decodes);
            REQUIRE(fixture.runtime->getTable(0).get() == storage);
            const auto expected = fxOracle(*mesh);
            REQUIRE(expected != previous);
            requireTable(*fixture.runtime, 0, expected);
            requireProviderOutput(*fixture.runtime, 0, expected, fixture.runtime->parameters(0));
            requireTable(*fixture.runtime, 9, untouched);
            previous = expected;
        }
    }
}

TEST_CASE("Scoped provider access excludes resource rebind for the complete borrowed-table read",
          "[cycle][guide-runtime][access][concurrency]") {
    auto fixture = std::make_shared<RuntimeFixture>();
    fixture->load(celloRoot(), 10);
    const auto expected = copyTable(*fixture->runtime, 0);
    for (int index = 0; index < 64; ++index) {
        fixture->library.addLayer(guideGroup);
    }
    auto attemptingRebind = std::make_shared<std::promise<void>>();
    auto rebound = std::make_shared<std::promise<bool>>();
    auto attempting = attemptingRebind->get_future();
    auto completed = rebound->get_future();
    std::thread writer;
    bool writerStarted = false;
    bool excluded = false;
    bool tableUnchanged = false;
    std::array<float, 256> beforeBlock {};
    std::array<float, 256> duringBlock {};
    std::array<float, 5> beforeScalars {};
    std::array<float, 5> duringScalars {};
    constexpr float progresses[] { 0.f, 0.25f, 0.5f, 0.9f, 1.f };
    const GuideCurveProvider::NoiseContext context;
    {
        const GuideCurveProvider::ScopedAccess access(fixture->runtime.get());
        const auto borrowed = fixture->runtime->getTable(0);
        fixture->runtime->sampleDownAddNoise(0, { beforeBlock.data(), 256 }, context);
        for (int index = 0; index < 5; ++index) {
            beforeScalars[index] = fixture->runtime->getTableValue(0, progresses[index], context);
        }
        writer = std::thread([fixture, attemptingRebind, rebound] {
            attemptingRebind->set_value();
            rebound->set_value(fixture->runtime->ensureGuideCount());
        });
        writerStarted = attempting.wait_for(2s) == std::future_status::ready;
        excluded = completed.wait_for(50ms) == std::future_status::timeout;
        if (writerStarted && excluded) {
            tableUnchanged = std::memcmp(borrowed.get(), expected.data(), sizeof(Samples)) == 0;
            fixture->runtime->sampleDownAddNoise(0, { duringBlock.data(), 256 }, context);
            for (int index = 0; index < 5; ++index) {
                duringScalars[index] = fixture->runtime->getTableValue(0, progresses[index], context);
            }
        }
    }
    const bool finished = completed.wait_for(2s) == std::future_status::ready;
    if (finished) {
        writer.join();
    } else {
        // The worker owns its fixture/barriers so a broken gate fails without hanging or dangling references.
        writer.detach();
    }
    REQUIRE(writerStarted);
    REQUIRE(excluded);
    REQUIRE(tableUnchanged);
    REQUIRE(beforeBlock == duringBlock);
    REQUIRE(beforeScalars == duringScalars);
    REQUIRE(finished);
    REQUIRE(completed.get());
    REQUIRE(fixture->runtime->size() == 74);
    const GuideCurveProvider::ScopedAccess access(fixture->runtime.get());
    REQUIRE_FALSE(fixture->runtime->isAvailable(73));
    REQUIRE(fixture->runtime->getTable(73).empty());
    REQUIRE(fixture->runtime->getTableValue(73, 0.5f, {}) == 0.f);
}
