#include <array>
#include <cstring>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../src/App/Doc/PresetJson.h"
#include "../src/Curve/Curve.h"
#include "../src/Curve/GuideCurveResources.h"
#include "../src/Curve/Mesh/Vertex.h"

namespace {
    constexpr int tableSize = GuideCurveProvider::tableSize;
    using Samples = std::array<float, tableSize>;
    using Preparation = GuideCurveResources::Preparation;

    struct CurveTableScope {
        CurveTableScope() {
            Curve::calcTable();
        }

        ~CurveTableScope() {
            Curve::deleteTable();
        }
    };

    struct PointMesh {
        PointMesh() :
                mesh("GuideResourceTest") {
        }

        ~PointMesh() {
            mesh.destroy();
        }

        void add(float phase, float amplitude, float curve) {
            auto* vertex = new Vertex();
            vertex->values[Vertex::Phase] = phase;
            vertex->values[Vertex::Amp] = amplitude;
            vertex->values[Vertex::Curve] = curve;
            mesh.addVertex(vertex);
        }

        void populate() {
            add(0.05f, 0.2f, 0.15f);
            add(0.35f, 0.82f, 0.4f);
            add(0.72f, 0.38f, 0.65f);
            add(0.95f, 0.6f, 0.25f);
        }

        Mesh mesh;
    };

    void sampleLegacyTable(Mesh& mesh, Buffer<float> destination) {
        FXRasterizer rasterizer(nullptr, "GuideResourcesLegacyOracle");
        rasterizer.cleanUp();
        rasterizer.setMesh(&mesh);
        rasterizer.performUpdate(Update);
        REQUIRE(rasterizer.canRasterizeWaveform());
        REQUIRE(rasterizer.sampler().isSampleable());
        const float interval = (1.f - 2 * 0.05) / 8191.f;
        rasterizer.sampler().sampleWithInterval(destination, interval, 0.05f);
        destination.add(-0.5f);
    }

    void requireParameters(const GuideCurveTableParameters& actual,
                           const GuideCurveTableParameters& expected) {
        REQUIRE(actual.noiseLevel == Catch::Approx(expected.noiseLevel));
        REQUIRE(actual.verticalOffsetLevel == Catch::Approx(expected.verticalOffsetLevel));
        REQUIRE(actual.phaseOffsetLevel == Catch::Approx(expected.phaseOffsetLevel));
        REQUIRE(actual.seed == expected.seed);
    }

    void requireDefault(const GuideCurveResources& resources, int index) {
        requireParameters(resources.parameters(index), { 0, 0, 0, GuideCurveTableDsp::stableSeed(index) });
    }
}

TEST_CASE("Guide resources retain initial seed and append stable defaults without truncation",
          "[guide][resources][defaults]") {
    GuideCurveResources resources;
    resources.parameters(0) = { 0.25f, 0.16f, 0.49f, 0 };
    REQUIRE(resources.ensureCount(4));
    requireParameters(resources.parameters(0), { 0.25f, 0.16f, 0.49f, 0 });
    for (int index = 1; index < resources.size(); ++index) {
        requireDefault(resources, index);
    }
    REQUIRE_FALSE(resources.ensureCount(2));
    REQUIRE(resources.size() == 4);

    resources.parameters(2) = { 0.36f, 0.81f, 0.04f, 73 };
    resources.remove(1);
    REQUIRE(resources.size() == 3);
    requireParameters(resources.parameters(1), { 0.36f, 0.81f, 0.04f, 73 });
    REQUIRE(resources.parameters(2).seed == GuideCurveTableDsp::stableSeed(3));
    resources.remove(-1);
    resources.remove(resources.size());
    REQUIRE(resources.size() == 3);
    REQUIRE(resources.ensureCount(5));
    requireDefault(resources, 3);
    requireDefault(resources, 4);

    REQUIRE(resources.setBuffers());
    REQUIRE(resources.getTable(0).size() == tableSize);
    REQUIRE(resources.getTable(4).get() == resources.getTable(0).get() + 4 * tableSize);
    REQUIRE_FALSE(resources.setBuffers());
    REQUIRE(resources.preparationCount() == 0);

    GuideCurveResources initial;
    requireParameters(initial.parameters(0), { 0, 0, 0, 0 });
    REQUIRE(initial.parameters(0).seed != GuideCurveTableDsp::stableSeed(0));
}

TEST_CASE("Guide resource JSON preserves DSP levels and persisted keys with seeded reconciliation",
          "[guide][resources][json]") {
    const auto json = juce::JSON::parse(R"({"guides":[
        {"noiseLevel":0.25,"offsetLevel":0.16,"phaseLevel":0.49,"noiseSeed":17},
        {"noiseSeed":-1}, {"noiseSeed":0}, {"noiseSeed":-2}, {}, {"noiseSeed":999}
    ]})");
    GuideCurveResources resources;
    REQUIRE(resources.readJSON(json, 5));
    REQUIRE(resources.size() == 5);
    requireParameters(resources.parameters(0), { 0.25f, 0.16f, 0.49f, 17 });
    requireDefault(resources, 1);
    REQUIRE(resources.parameters(2).seed == 0);
    REQUIRE(resources.parameters(3).seed == -2);
    requireDefault(resources, 4);

    const auto written = resources.writeJSON();
    const auto* guides = PresetJson::getArray(PresetJson::property(written, "guides"));
    REQUIRE(guides != nullptr);
    REQUIRE(guides->size() == 5);
    REQUIRE((*guides)[0].getDynamicObject()->getProperties().size() == 4);
    REQUIRE((double) (*guides)[0]["offsetLevel"] == Catch::Approx(0.16));
    REQUIRE((double) (*guides)[0]["phaseLevel"] == Catch::Approx(0.49));
    REQUIRE((int) (*guides)[0]["noiseSeed"] == 17);

    GuideCurveResources restored;
    REQUIRE(restored.readJSON(juce::JSON::parse(juce::JSON::toString(written)), 7));
    for (int index = 0; index < resources.size(); ++index) {
        requireParameters(restored.parameters(index), resources.parameters(index));
    }
    requireDefault(restored, 5);
    requireDefault(restored, 6);
    REQUIRE(restored.readJSON(juce::JSON::parse(R"({"guides":[]})"), 2));
    REQUIRE(restored.size() == 2);
    requireDefault(restored, 0);
    requireDefault(restored, 1);
    REQUIRE(restored.readJSON(json, 0));
    REQUIRE(restored.size() == 0);
}

TEST_CASE("Guide resource XML retains legacy tag fallback and canonical property encoding",
          "[guide][resources][xml]") {
    auto legacy = juce::XmlDocument::parse(R"(<Preset><DeformerProps>
        <Properties noiseLevel="0.25" offsetLevel="0.16" phaseLevel="0.49" noiseSeed="17"/>
        <Properties noiseSeed="-1"/><Properties/>
    </DeformerProps></Preset>)");
    REQUIRE(legacy != nullptr);
    GuideCurveResources resources;
    REQUIRE(resources.readXML(legacy.get(), 4));
    requireParameters(resources.parameters(0), { 0.25f, 0.16f, 0.49f, 17 });
    requireDefault(resources, 1);
    requireDefault(resources, 2);
    requireDefault(resources, 3);

    juce::XmlElement written("Preset");
    resources.writeXML(&written);
    const auto* guides = written.getChildByName("GuideCurveProps");
    REQUIRE(guides != nullptr);
    REQUIRE(written.getChildByName("DeformerProps") == nullptr);
    REQUIRE(guides->getNumChildElements() == 4);
    REQUIRE(guides->getChildElement(0)->getNumAttributes() == 4);
    REQUIRE(guides->getChildElement(0)->hasTagName("Properties"));
    REQUIRE(guides->getChildElement(0)->getDoubleAttribute("offsetLevel") == Catch::Approx(0.16));

    GuideCurveResources restored;
    REQUIRE(restored.readXML(&written, 2));
    REQUIRE(restored.size() == 2);
    requireParameters(restored.parameters(0), resources.parameters(0));
    requireParameters(restored.parameters(1), resources.parameters(1));

    legacy->addChildElement(new juce::XmlElement("GuideCurveProps"));
    REQUIRE(restored.readXML(legacy.get(), 2));
    requireDefault(restored, 0);
    requireDefault(restored, 1);
    REQUIRE(restored.readXML(nullptr, 1));
    requireDefault(restored, 0);
}

TEST_CASE("Absent guide sections can carry all prior parameters without copying DSP resources",
          "[guide][resources][persistence][ownership]") {
    GuideCurveResources previous;
    previous.ensureCount(5);
    previous.setBuffers();
    for (int index = 0; index < previous.size(); ++index) {
        previous.parameters(index) = { 0.25f, 0.16f, 0.49f, 31 + index };
        previous.prepareTable(index, nullptr, Preparation::Single);
    }

    GuideCurveResources candidate;
    candidate.copyParametersFrom(previous);
    REQUIRE_FALSE(candidate.ensureCount(2));
    REQUIRE(candidate.size() == 5);
    for (int index = 0; index < candidate.size(); ++index) {
        requireParameters(candidate.parameters(index), previous.parameters(index));
        REQUIRE(candidate.getTable(index).empty());
        REQUIRE(candidate.getTableDensity(index) == 0);
    }
    REQUIRE(candidate.preparationCount() == 0);
    REQUIRE(previous.preparationCount() == 5);
    REQUIRE(candidate.ensureCount(7));
    requireDefault(candidate, 5);
    requireDefault(candidate, 6);
    candidate.setBuffers();
    REQUIRE(candidate.getTable(0).get() != previous.getTable(0).get());
    candidate.prepareTable(0, nullptr, Preparation::Bulk);
    REQUIRE(previous.getTable(0).min() == 0.5f);
    REQUIRE(candidate.getTable(0).max() == -0.5f);

    REQUIRE(candidate.readJSON(juce::JSON::parse(R"({"guides":[]})"), 2));
    REQUIRE(candidate.size() == 2);
    requireDefault(candidate, 0);
    requireDefault(candidate, 1);
    REQUIRE(previous.parameters(4).seed == 35);
}

TEST_CASE("Guide resource preparation matches the unchanged FX sampling oracle",
          "[guide][resources][preparation][parity]") {
    CurveTableScope curveTable;
    PointMesh first;
    first.populate();
    PointMesh second;
    second.add(0.05f, 0.8f, 0.3f);
    second.add(0.95f, 0.1f, 0.7f);
    GuideCurveResources resources;
    resources.ensureCount(2);
    resources.setBuffers();
    Samples expected {};
    Buffer<float> expectedBuffer(expected.data(), tableSize);

    for (Preparation preparation : { Preparation::Bulk, Preparation::Single }) {
        resources.prepareTable(0, &first.mesh, preparation);
        resources.prepareTable(1, &second.mesh, preparation);
        for (int index = 0; index < 2; ++index) {
            Mesh& mesh = index == 0 ? first.mesh : second.mesh;
            sampleLegacyTable(mesh, expectedBuffer);
            REQUIRE(std::memcmp(expected.data(), resources.getTable(index).get(), sizeof(expected)) == 0);
            REQUIRE(resources.getTableDensity(index) == mesh.getNumVerts());
        }
    }
    REQUIRE(resources.preparationCount() == 4);

    first.add(0.55f, 0.93f, 0.2f);
    REQUIRE(resources.getTableDensity(0) == 4);
    resources.prepareTable(0, &first.mesh, Preparation::Single);
    sampleLegacyTable(first.mesh, expectedBuffer);
    REQUIRE(std::memcmp(expected.data(), resources.getTable(0).get(), sizeof(expected)) == 0);
    REQUIRE(resources.getTableDensity(0) == 5);
    REQUIRE(resources.preparationCount() == 5);
    REQUIRE(resources.waveformPreparationCount() == 5);
}

TEST_CASE("Guide table fills reuse prepared FX samplers across updates without owner bakes",
          "[guide][resources][preparation][parity][complexity]") {
    CurveTableScope curveTable;
    PointMesh mesh;
    mesh.populate();
    GuideCurveResources resources;
    resources.prepareTable(0, &mesh.mesh, Preparation::Bulk);
    REQUIRE(resources.waveformPreparationCount() == 1);
    FXRasterizer displayRasterizer(nullptr, "GuideResourcesPreparedSampler");
    displayRasterizer.setMesh(&mesh.mesh);
    Samples expected {};
    Samples previous {};
    Buffer<float> expectedBuffer(expected.data(), tableSize);

    for (Preparation preparation : { Preparation::Bulk, Preparation::Single }) {
        const uint64_t fillsBefore = resources.preparationCount();
        const uint64_t bakesBefore = resources.waveformPreparationCount();
        for (int update = 0; update < 2; ++update) {
            mesh.mesh.getVerts()[1]->values[Vertex::Amp] -= 0.1f;
            displayRasterizer.performUpdate(Update);
            REQUIRE(displayRasterizer.sampler().isSampleable());
            sampleLegacyTable(mesh.mesh, expectedBuffer);

            resources.fillPreparedTable(0, displayRasterizer.sampler(), mesh.mesh.getNumVerts(),
                                        displayRasterizer.canRasterizeWaveform(), preparation);
            REQUIRE(std::memcmp(expected.data(), resources.getTable(0).get(), sizeof(expected)) == 0);
            REQUIRE(resources.getTableDensity(0) == mesh.mesh.getNumVerts());
            REQUIRE(resources.preparationCount() == fillsBefore + update + 1);
            REQUIRE(resources.waveformPreparationCount() == bakesBefore);
            if (update > 0) {
                REQUIRE(std::memcmp(previous.data(), resources.getTable(0).get(), sizeof(previous)) != 0);
            }
            resources.getTable(0).copyTo({ previous.data(), tableSize });
        }
    }
    REQUIRE(resources.preparationCount() == 5);
    REQUIRE(resources.waveformPreparationCount() == 1);
}

TEST_CASE("Bulk and single guide preparation preserve distinct null and empty fallbacks",
          "[guide][resources][preparation][empty]") {
    CurveTableScope curveTable;
    PointMesh populated;
    populated.populate();
    PointMesh empty;
    GuideCurveResources resources;

    for (Mesh* mesh : { (Mesh*) nullptr, &empty.mesh }) {
        resources.prepareTable(0, &populated.mesh, Preparation::Single);
        resources.prepareTable(0, mesh, Preparation::Bulk);
        REQUIRE(resources.getTable(0).min() == -0.5f);
        REQUIRE(resources.getTable(0).max() == -0.5f);
        REQUIRE(resources.getTableDensity(0) == 0);
        resources.prepareTable(0, mesh, Preparation::Single);
        REQUIRE(resources.getTable(0).min() == 0.5f);
        REQUIRE(resources.getTable(0).max() == 0.5f);
        REQUIRE(resources.getTableDensity(0) == 0);
    }
    populated.mesh.destroy();
    populated.add(0.5f, 0.2f, 0.3f);
    resources.prepareTable(0, &populated.mesh, Preparation::Single);
    REQUIRE(resources.getTable(0).min() == 0.5f);
    REQUIRE(resources.getTable(0).max() == 0.5f);
    REQUIRE(resources.getTableDensity(0) == 1);
    REQUIRE(resources.preparationCount() == 7);
    resources.prepareTable(-1, nullptr, Preparation::Bulk);
    resources.prepareTable(1, nullptr, Preparation::Single);
    REQUIRE(resources.preparationCount() == 7);
    REQUIRE(resources.waveformPreparationCount() == 7);

    FXRasterizer emptyRasterizer(nullptr, "GuideResourcesEmptySampler");
    emptyRasterizer.setMesh(&empty.mesh);
    emptyRasterizer.performUpdate(Update);
    REQUIRE_FALSE(emptyRasterizer.canRasterizeWaveform());
    REQUIRE_FALSE(emptyRasterizer.sampler().isSampleable());
    for (Preparation preparation : { Preparation::Bulk, Preparation::Single }) {
        resources.fillPreparedTable(0, emptyRasterizer.sampler(), empty.mesh.getNumVerts(),
                                    emptyRasterizer.canRasterizeWaveform(), preparation);
        const float expected = preparation == Preparation::Bulk ? -0.5f : 0.5f;
        REQUIRE(resources.getTable(0).min() == expected);
        REQUIRE(resources.getTable(0).max() == expected);
        REQUIRE(resources.getTableDensity(0) == 0);
        REQUIRE(resources.waveformPreparationCount() == 7);
    }
    REQUIRE(resources.preparationCount() == 9);
    resources.fillPreparedTable(-1, emptyRasterizer.sampler(), 0, false, Preparation::Bulk);
    resources.fillPreparedTable(1, emptyRasterizer.sampler(), 0, false, Preparation::Single);
    REQUIRE(resources.preparationCount() == 9);
    REQUIRE(resources.waveformPreparationCount() == 7);
}

TEST_CASE("Guide provider delegates scalar and block DSP without preparing or reallocating tables",
          "[guide][resources][dsp][parity][complexity]") {
    CurveTableScope curveTable;
    PointMesh mesh;
    mesh.populate();
    GuideCurveResources resources;
    resources.prepareTable(0, &mesh.mesh, Preparation::Bulk);
    Samples table {};
    Samples noise {};
    Samples scratch {};
    Samples expected {};
    Samples actual {};
    Buffer<float> tableBuffer(table.data(), tableSize);
    Buffer<float> noiseBuffer(noise.data(), tableSize);
    Buffer<float> scratchBuffer(scratch.data(), tableSize);
    sampleLegacyTable(mesh.mesh, tableBuffer);
    GuideCurveTableDsp::initializeNoise(noiseBuffer);
    float* storage = resources.getTable(0).get();

    for (int effects = 0; effects < 8; ++effects) {
        const GuideCurveTableParameters parameters {
            (effects & 1) ? 0.23f : 0.f,
            (effects & 2) ? 0.51f : 0.f,
            (effects & 4) ? 0.73f : 0.f,
            117
        };
        resources.parameters(0) = parameters;
        for (int seed : { 0, 81, tableSize - 1 }) {
            GuideCurveProvider::NoiseContext context;
            context.noiseSeed = seed;
            context.phaseOffset = 711;
            context.vertOffset = 23;
            for (float progress : { 0.f, 0.125f, 0.5f, 1.f }) {
                REQUIRE(resources.getTableValue(0, progress, context)
                        == GuideCurveTableDsp::tableValue(tableBuffer, noiseBuffer, parameters, progress, context));
            }
            for (int size : { 17, 32, 256, 1000, 8192 }) {
                GuideCurveTableDsp::sampleDownAddNoise(
                        tableBuffer, noiseBuffer, scratchBuffer, parameters,
                        { expected.data(), size }, context);
                resources.sampleDownAddNoise(0, { actual.data(), size }, context);
                REQUIRE(std::memcmp(expected.data(), actual.data(), (size_t) size * sizeof(float)) == 0);
            }
        }
    }
    REQUIRE(resources.preparationCount() == 1);
    REQUIRE(resources.getTable(0).get() == storage);
    REQUIRE_FALSE(resources.setBuffers());

    GuideCurveProvider::NoiseContext context;
    for (int index : { -1, 1 }) {
        REQUIRE(resources.getTable(index).empty());
        REQUIRE(resources.getTableDensity(index) == 0);
        REQUIRE(resources.getTableValue(index, 0.5f, context) == 0.f);
        Buffer<float>(actual.data(), tableSize).set(1.f);
        resources.sampleDownAddNoise(index, { actual.data(), tableSize }, context);
        REQUIRE(Buffer<float>(actual.data(), tableSize).normL1() == 0.f);
    }
}
