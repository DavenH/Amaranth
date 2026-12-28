#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleEnvelopeDefaults.h>
#include <App/CycleLayerGroups.h>
#include <Curve/Curve.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/VertCube.h>
#include <Inter/MorphPositioner.h>

#include "Support/EnvelopeConstructionObservations.h"

namespace {
    using namespace EnvelopeConstructionProof;
    using Kind = CycleEnvelopeDefaults::Kind;
    using OwnedMesh = std::unique_ptr<Mesh, MeshDestroyer>;
    using OwnedEnvelope = std::unique_ptr<EnvelopeMesh, MeshDestroyer>;

    void requireNoGui() {
      #if CYCLE_CONSTRUCTION_HEADLESS
        REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == nullptr);
      #endif
    }

    struct CurveTables {
        CurveTables() : owned(Curve::table == nullptr) {
            if (owned) {
                Curve::calcTable();
            }
        }
        ~CurveTables() {
            if (owned) {
                Curve::deleteTable();
            }
        }
        bool owned;
    };

    struct OffsetSource : MorphPositioner {
        MorphPosition getOffsetPosition(bool withDepths) override {
            REQUIRE(withDepths);
            queries.push_back(0);
            if (observedMesh != nullptr) {
                existingCubes.push_back(observedMesh->getNumCubes());
                existingSustains.push_back(observedMesh->sustainCubes.size());
            }
            return offset;
        }
        bool usesLineDepthFor(int dimension) override {
            REQUIRE(dimension == Vertex::Phase);
            queries.push_back(1);
            return false;
        }
        MorphPosition offset { 0.f, 0.f, 0.f };
        std::vector<int> queries;
        EnvelopeMesh* observedMesh {};
        std::vector<int> existingCubes;
        std::vector<size_t> existingSustains;
    };

    juce::var original() {
        const auto name = juce::SystemStats::getEnvironmentVariable("AMARANTH_ENVELOPE_CONSTRUCTION_BASELINE", {});
        if (name.isEmpty()) {
            SKIP("Set AMARANTH_ENVELOPE_CONSTRUCTION_BASELINE to the sealed original capture");
        }
        REQUIRE(MeshOperationDiagnostics::enabled());
        const juce::File file(name);
        REQUIRE(file.existsAsFile());
        const auto root = juce::JSON::parse(file);
        REQUIRE(PresetJson::stringProperty(root, "schema") == "cycle-envelope-construction-v1");
        return root;
    }

    juce::var phaseNamed(const juce::var& root, const juce::String& name) {
        const auto phases = PresetJson::property(root, "phases");
        REQUIRE(phases.isArray());
        for (const auto& phase : *phases.getArray()) {
            if (PresetJson::stringProperty(phase, "name") == name) {
                return phase;
            }
        }
        FAIL("Missing frozen construction phase: " << name.toStdString());
        return {};
    }

    float valueFromBits(const juce::var& value) {
        const std::uint32_t bits = static_cast<std::uint32_t>(value.toString().getHexValue32());
        float result {};
        std::memcpy(&result, &bits, sizeof(result));
        return result;
    }

    MorphPosition offsetFacts(const juce::var& phase) {
        const auto source = PresetJson::property(PresetJson::property(phase, "before"), "insertionSource");
        const auto position = PresetJson::property(source, "positionBits");
        const auto depth = PresetJson::property(source, "viewDepthBits");
        REQUIRE(position.isArray());
        REQUIRE(depth.isArray());
        MorphPosition result(valueFromBits((*position.getArray())[0]),
                             valueFromBits((*position.getArray())[1]),
                             valueFromBits((*position.getArray())[2]));
        result.timeDepth = valueFromBits((*depth.getArray())[0]);
        result.redDepth = valueFromBits((*depth.getArray())[1]);
        result.blueDepth = valueFromBits((*depth.getArray())[2]);
        return result;
    }

    MorphPosition rasterFacts(const juce::var& rasterizer) {
        const auto morph = PresetJson::property(rasterizer, "morph");
        const auto current = PresetJson::property(morph, "currentBits");
        const auto target = PresetJson::property(morph, "targetBits");
        const auto depth = PresetJson::property(morph, "depthBits");
        REQUIRE(current.isArray());
        REQUIRE(target.isArray());
        REQUIRE(depth.isArray());
        MorphPosition result;
        const int dimensions[] { Vertex::Time, Vertex::Red, Vertex::Blue };
        for (int index = 0; index < 3; ++index) {
            result[dimensions[index]].setValueDirect(valueFromBits((*current.getArray())[index]));
            result[dimensions[index]].setTargetValue(valueFromBits((*target.getArray())[index]));
            result.depthAt(dimensions[index]) = valueFromBits((*depth.getArray())[index]);
        }
        return result;
    }

    void requireSame(const juce::var& actual, const juce::var& expected) {
        REQUIRE(juce::JSON::toString(actual) == juce::JSON::toString(expected));
    }

    void requireCadence(const OffsetSource& source, int cubes) {
        REQUIRE(source.queries.size() == static_cast<size_t>(2 * cubes));
        for (size_t index = 0; index < source.queries.size(); ++index) {
            REQUIRE(source.queries[index] == static_cast<int>(index % 2));
        }
    }

    void requireQueryBoundaries(const OffsetSource& source, const juce::var& expected) {
        const int cubes = PresetJson::property(expected, "cubes").getArray()->size();
        requireCadence(source, cubes);
        const auto sustain = PresetJson::property(expected, "sustain");
        const int markedCube = (*sustain.getArray())[0].toString().getTrailingIntValue();
        REQUIRE(source.existingCubes.size() == static_cast<size_t>(cubes));
        for (int index = 0; index < cubes; ++index) {
            REQUIRE(source.existingCubes[static_cast<size_t>(index)] == index);
            REQUIRE(source.existingSustains[static_cast<size_t>(index)] == (index > markedCube ? 1 : 0));
        }
    }

    void requireDefaultRendering(
            EnvelopeMesh& mesh, const Identities& identities, const juce::var& after,
            const juce::var& nextUpdate, int group) {
        const auto expectedRasters = PresetJson::property(after, "rasterizers");
        const auto expectedRaster = (*expectedRasters.getArray())[group];
        EnvRasterizer rasterizer;
        rasterizer.setMesh(&mesh);
        rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue));
        rasterizer.setMorphPosition(rasterFacts(expectedRaster));
        rasterizer.setCalcDepthDimensions(false);
        rasterizer.update(Update);
        rasterizer.setCalcDepthDimensions(true);
        requireSame(rasterizerState(rasterizer, identities), expectedRaster);
        if (nextUpdate.isObject()) {
            rasterizer.update(Update);
            const auto nextAfter = PresetJson::property(nextUpdate, "after");
            const auto nextRasters = PresetJson::property(nextAfter, "rasterizers");
            requireSame(rasterizerState(rasterizer, identities), (*nextRasters.getArray())[group]);
        }
    }

    void requireDefaultPhase(const juce::var& root, const juce::String& name, Kind kind, int group) {
        INFO("headless original phase=" << name.toStdString());
        const auto phase = phaseNamed(root, name);
        const auto after = PresetJson::property(phase, "after");
        const auto expected = PresetJson::property(after, "target");
        OwnedEnvelope mesh(new EnvelopeMesh(""));
        Identities identities;
        identities.remember("group/" + juce::String(group) + "/layer/0", mesh.get());
        OffsetSource source;
        // These cases explicitly supply zero/full cold facts or enabled range facts;
        // decoding fixture fields is not a second implementation of MorphPanel policy.
        source.offset = offsetFacts(phase);
        source.observedMesh = mesh.get();
        MeshOperationDiagnostics::reset();
        Mesh::resetJsonReadCount();
        REQUIRE(CycleEnvelopeDefaults::initialiseIfNeeded(mesh.get(), kind, source,
                valueFromBits(PresetJson::property(root, "minimumLineLengthBits"))));
        const auto counts = operationCounts(MeshOperationDiagnostics::counts());
        identities.refresh();
        requireSame(meshState(mesh.get(), identities), expected);
        requireSame(counts, PresetJson::property(phase, "counts"));
        requireQueryBoundaries(source, expected);
        const auto nextUpdate = name.startsWith("range/") ? phaseNamed(root, name + "/next-real-update") : juce::var();
        requireDefaultRendering(*mesh, identities, after, nextUpdate, group);
        requireNoGui();
    }
}

TEST_CASE("Shared point initialization and Time span match the pre-cut original bits and owners",
          "[cycle][envelope-construction-core][frozen]") {
    requireNoGui();
    const auto root = original();
    OwnedMesh mesh(new Mesh("direct-primitives"));
    auto* cube = new VertCube(mesh.get());
    mesh->addCube(cube);
    Identities identities;
    identities.remember("standalone/direct-primitives", mesh.get());
    MorphPosition box(0.375f, 0.2f, 0.6f);
    box.timeDepth = 0.25f;
    box.redDepth = 0.3f;
    box.blueDepth = 0.4f;
    MeshCubeConstruction::initialisePoint(*cube, box, 1.125f, -0.f);
    const auto initialized = phaseNamed(root, "primitive/real-initVertsWithDepthDims");
    requireSame(meshState(mesh.get(), identities), PresetJson::property(PresetJson::property(initialized, "after"), "target"));
    EnvelopeMesh::spanFullTime(*cube);
    const auto extended = phaseNamed(root, "primitive/real-envelope-adjustAddedLine");
    requireSame(meshState(mesh.get(), identities), PresetJson::property(PresetJson::property(extended, "after"), "target"));
    requireNoGui();
}

TEST_CASE("Headless defaults share the original recipe exact mesh render and query cadence",
          "[cycle][envelope-construction-core][frozen][defaults]") {
    requireNoGui();
    const auto root = original();
    CurveTables tables;
    struct Purpose {
        Kind kind;
        int group;
        const char* name;
    };
    const Purpose purposes[] {
            { Kind::Volume, LayerGroups::GroupVolume, "volume" },
            { Kind::Pitch, LayerGroups::GroupPitch, "pitch" },
            { Kind::Scratch, LayerGroups::GroupScratch, "scratch" } };
    for (const auto& purpose : purposes) {
        for (const char* context : { "volume", "pitch", "scratch", "wave-pitch" }) {
            requireDefaultPhase(root, "fresh/" + juce::String(purpose.name) + "/from-" + context,
                                purpose.kind, purpose.group);
        }
        for (const char* range : { "nonzero", "clipped" }) {
            requireDefaultPhase(root, "range/" + juce::String(range) + "/" + purpose.name,
                                purpose.kind, purpose.group);
        }
    }
    requireNoGui();
}

TEST_CASE("Default guards preserve populated markers and never query the insertion source",
          "[cycle][envelope-construction-core][guards]") {
    requireNoGui();
    OwnedEnvelope mesh(new EnvelopeMesh("guarded"));
    OffsetSource source;
    REQUIRE_FALSE(CycleEnvelopeDefaults::initialiseIfNeeded(nullptr, Kind::Volume, source, 0.001f));
    mesh->addVertex(new Vertex(0.23f, 0.41f));
    REQUIRE_FALSE(CycleEnvelopeDefaults::initialiseIfNeeded(mesh.get(), Kind::Volume, source, 0.001f));
    REQUIRE(source.queries.empty());
    REQUIRE(mesh->getNumVerts() == 1);
    REQUIRE(mesh->getNumCubes() == 0);
    OwnedEnvelope populated(new EnvelopeMesh("populated"));
    OffsetSource construction;
    REQUIRE(CycleEnvelopeDefaults::initialiseIfNeeded(populated.get(), Kind::Pitch, construction, 0.001f));
    populated->loopCubes.insert(populated->getCubes().front());
    populated->sustainCubes.insert(populated->getCubes().front());
    Identities identities;
    identities.remember("populated", populated.get());
    const auto before = meshState(populated.get(), identities);
    REQUIRE_FALSE(CycleEnvelopeDefaults::initialiseIfNeeded(populated.get(), Kind::Scratch, source, 0.001f));
    REQUIRE(source.queries.empty());
    requireSame(meshState(populated.get(), identities), before);
    requireNoGui();
}

TEST_CASE("Fresh construction is constant-work with unrelated meshes and does not serialize or copy owners",
          "[cycle][envelope-construction-core][complexity]") {
    requireNoGui();
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Enable mesh diagnostics to measure construction work");
    }
    juce::var first;
    for (int count : { 0, 64 }) {
        std::vector<OwnedMesh> unrelated;
        for (int index = 0; index < count; ++index) {
            OwnedMesh mesh(new Mesh("unrelated"));
            for (int vertex = 0; vertex < 256; ++vertex) {
                mesh->addVertex(new Vertex(0.25f, 0.75f));
            }
            unrelated.push_back(std::move(mesh));
        }
        OwnedEnvelope mesh(new EnvelopeMesh("fresh"));
        OffsetSource source;
        MeshOperationDiagnostics::reset();
        Mesh::resetJsonReadCount();
        REQUIRE(CycleEnvelopeDefaults::initialiseIfNeeded(mesh.get(), Kind::Volume, source, 0.001f));
        const auto counts = operationCounts(MeshOperationDiagnostics::counts());
        for (const auto& property : counts.getDynamicObject()->getProperties()) {
            REQUIRE(static_cast<juce::int64>(property.value) == 0);
        }
        requireCadence(source, mesh->getNumCubes());
        if (count == 0) {
            first = counts;
        } else {
            requireSame(counts, first);
        }
    }
    requireNoGui();
}

TEST_CASE("Numeric envelope snapshots survive producer teardown without extending topology ownership",
          "[cycle][envelope-construction-core][lifetime]") {
    requireNoGui();
    CurveTables tables;
    Rasterization::SnapshotView retained;
    juce::var beforeX;
    juce::var beforeY;
    {
        OwnedEnvelope mesh(new EnvelopeMesh("lifetime"));
        OffsetSource source;
        REQUIRE(CycleEnvelopeDefaults::initialiseIfNeeded(mesh.get(), Kind::Scratch, source, 0.001f));
        EnvRasterizer rasterizer;
        rasterizer.setMesh(mesh.get());
        rasterizer.setCalcDepthDimensions(false);
        rasterizer.update(Update);
        retained = rasterizer.snapshotView();
        REQUIRE(retained.isSampleable());
        const auto x = retained.waveX();
        const auto y = retained.waveY();
        beforeX = floatBits(x.get(), x.size());
        beforeY = floatBits(y.get(), y.size());
    }
    // Only numeric buffers are retained; intercept cube pointers are not dereferenced.
    const auto x = retained.waveX();
    const auto y = retained.waveY();
    requireSame(floatBits(x.get(), x.size()), beforeX);
    requireSame(floatBits(y.get(), y.size()), beforeY);
    requireNoGui();
}
