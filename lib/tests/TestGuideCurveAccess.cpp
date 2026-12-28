#include <cstring>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/PresetFileReader.h>
#include <App/Doc/PresetJson.h>
#include <App/MeshLibrary.h>
#include <Curve/Curve.h>
#include <Curve/GuideCurveMesh.h>
#include <Curve/GuideCurveResources.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/EnvelopeMaterialization.h>
#include <Curve/Rasterization/EnvelopePlaybackEngine.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h>
#include <Curve/Rasterization/Rasterizer/VoiceRasterizer.h>

namespace {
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

    // Observe the access boundary without replacing resource sampling or waveform DSP.
    class ObservedProvider : public GuideCurveProvider {
    public:
        explicit ObservedProvider(GuideCurveResources& resources) : resources(resources) {}

        void beginAccess() override {
            resources.beginAccess();
            outerEntries += depth == 0 ? 1 : 0;
            ++entries;
            ++depth;
        }

        void endAccess() override {
            --depth;
            ++exits;
            resources.endAccess();
        }

        float getTableValue(int index, float progress, const NoiseContext& context) override {
            recordRead();
            ++scalarReads;
            return resources.getTableValue(index, progress, context);
        }

        void sampleDownAddNoise(int index, Buffer<float> destination, const NoiseContext& context) override {
            recordRead();
            ++blockReads;
            resources.sampleDownAddNoise(index, destination, context);
        }

        Buffer<Float32> getTable(int index) override {
            recordRead();
            return resources.getTable(index);
        }

        int getTableDensity(int index) override {
            recordRead();
            ++densityReads;
            return resources.getTableDensity(index);
        }

        void resetCounters() {
            REQUIRE(depth == 0);
            entries = 0;
            exits = 0;
            outerEntries = 0;
            reads = 0;
            unprotectedReads = 0;
            scalarReads = 0;
            densityReads = 0;
            blockReads = 0;
        }

        void requireCompleteRenderAccess(int maximumEntries = 2) const {
            REQUIRE(depth == 0);
            REQUIRE(outerEntries == 1);
            REQUIRE(entries == exits);
            REQUIRE(entries <= maximumEntries);
            REQUIRE(reads > 0);
            REQUIRE(unprotectedReads == 0);
        }

        int depth {};
        int entries {};
        int exits {};
        int outerEntries {};
        int reads {};
        int unprotectedReads {};
        int scalarReads {};
        int densityReads {};
        int blockReads {};

    private:
        void recordRead() {
            ++reads;
            unprotectedReads += depth <= 0 ? 1 : 0;
        }

        GuideCurveResources& resources;
    };

    struct CelloResources {
        CelloResources() : library(nullptr) {
            const auto file = juce::File(LIB_ROOT).getParentDirectory()
                    .getChildFile("cycle/content/presets/Cello.cyc");
            const auto root = PresetFileReader::read(file.getFullPathName(), static_cast<int>(0xc0dedbad));
            const auto preset = PresetJson::property(root, "preset");
            REQUIRE(library.readJSON(PresetJson::property(preset, "meshLibrary")));
            constexpr int guideGroup = 3;
            const auto& guides = library.getLayerGroup(guideGroup);
            REQUIRE(guides.size() == 10);
            REQUIRE(resources.readJSON(PresetJson::property(preset, "guideCurveProps"), guides.size()));
            resources.setBuffers();
            for (int index = 0; index < guides.size(); ++index) {
                auto* mesh = guides.layers[index].mesh;
                GuideCurveMesh::migrateLegacyPaddingIfNeeded(mesh);
                resources.prepareTable(index, mesh, GuideCurveResources::Preparation::Bulk);
            }
        }

        CurveTableScope curves;
        MeshLibrary library;
        GuideCurveResources resources;
    };

    Rasterization::RasterizationRequest renderRequest() {
        Rasterization::RasterizationRequest request;
        request.dims = Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
        request.morph = MorphPosition(0.5f, 0.75f, 0.5f);
        request.scalingMode = Rasterization::PointScalingMode::Unipolar;
        request.cyclic = true;
        return request;
    }

    void bindAxisAndComponentGuides(Mesh& mesh) {
        for (auto* cube : mesh.getCubes()) {
            cube->guideCurveAt(Vertex::Amp) = 0;
            cube->guideCurveGainAt(Vertex::Amp) = 0.25f;
            cube->getCompGuideCurve() = 0;
            cube->guideCurveGainAt(Vertex::Time) = 0.5f;
        }
    }

    void prepareVoice(Rasterization::VoiceRasterizer& rasterizer, Mesh& mesh,
                      Rasterization::VoiceCycleState& state, GuideCurveProvider& provider) {
        rasterizer.setMesh(&mesh);
        rasterizer.setState(&state);
        rasterizer.setGuideCurveProvider(&provider);
        rasterizer.setMorphPosition(MorphPosition(0.5f, 0.75f, 0.5f));
        rasterizer.setNoiseSeed(81);
        rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    }

    Rasterization::RasterizationRequest envelopeRequest(bool deferred = false) {
        auto request = renderRequest();
        request.cyclic = false;
        request.xMaximum = 10.f;
        request.noiseSeed = 81;
        request.decoupleComponentDeforms = deferred;
        return request;
    }

    void configureEnvelope(EnvRasterizer& rasterizer, const Rasterization::RasterizationRequest& request) {
        rasterizer.setDims(request.dims);
        rasterizer.setMorphPosition(request.morph);
        rasterizer.setNoiseSeed(request.noiseSeed);
        rasterizer.setDecoupleComponentDfrm(request.decoupleComponentDeforms);
        rasterizer.setWrapsEnds(request.cyclic);
        rasterizer.setLimits(request.xMinimum, request.xMaximum);
    }

    void requireSameSamples(Buffer<float> actual, Buffer<float> expected) {
        REQUIRE_FALSE(actual.empty());
        REQUIRE(actual.size() == expected.size());
        REQUIRE(std::memcmp(actual.get(), expected.get(), actual.size() * sizeof(float)) == 0);
    }
}

TEST_CASE("Trilinear renders scope all guide reads including waveform baking without per-sample access",
          "[guide][access][rasterization][boundary]") {
    CelloResources fixture;
    ObservedProvider provider(fixture.resources);
    const auto request = renderRequest();
    for (int group : { 4, 6 }) {
        INFO("Cello source group=" << group);
        auto* mesh = fixture.library.getCurrentMesh(group);
        REQUIRE(mesh != nullptr);
        REQUIRE(mesh->hasEnoughCubesForCrossSection());
        // Cello has morph-axis guides but no component guides; exercise both consumption phases.
        for (auto* cube : mesh->getCubes()) {
            cube->getCompGuideCurve() = 0;
            cube->guideCurveGainAt(Vertex::Time) = 0.5f;
        }
        Rasterization::TrilinearMeshRasterizer rasterizer;
        rasterizer.setGuideCurveProvider(&provider);
        provider.resetCounters();
        const auto& geometry = rasterizer.renderGeometry({ *mesh, request, 0.f });
        REQUIRE_FALSE(geometry.intercepts.empty());
        provider.requireCompleteRenderAccess();

        provider.resetCounters();
        const auto& actual = rasterizer.renderWaveform({ *mesh, request, 0.f });
        REQUIRE(actual.sampleable);
        provider.requireCompleteRenderAccess();
        REQUIRE(provider.scalarReads > 0);
        REQUIRE(provider.blockReads > 0);
        Rasterization::TrilinearMeshRasterizer oracle;
        oracle.setGuideCurveProvider(&fixture.resources);
        const auto& expected = oracle.renderWaveform({ *mesh, request, 0.f });
        REQUIRE(expected.sampleable);
        requireSameSamples(actual.waveform.waveX, expected.waveform.waveX);
        requireSameSamples(actual.waveform.waveY, expected.waveform.waveY);
    }
}

TEST_CASE("Trilinear access unwinds on empty geometry and on an interrupted render",
          "[guide][access][rasterization][lifetime]") {
    CelloResources fixture;
    ObservedProvider provider(fixture.resources);
    Rasterization::TrilinearMeshRasterizer rasterizer;
    rasterizer.setGuideCurveProvider(&provider);
    const auto request = renderRequest();
    Mesh empty;
    const auto& result = rasterizer.renderWaveform({ empty, request, 0.f });
    REQUIRE_FALSE(result.sampleable);
    REQUIRE(provider.depth == 0);
    REQUIRE(provider.entries == provider.exits);
    REQUIRE(provider.outerEntries == 1);
    REQUIRE(provider.reads == 0);

    struct InterruptedRender {};
    provider.resetCounters();
    auto* mesh = fixture.library.getCurrentMesh(4);
    REQUIRE(mesh != nullptr);
    REQUIRE_THROWS_AS(rasterizer.renderWaveform(
            { *mesh, request, 0.f },
            [](VertCube*) -> VertCube* { throw InterruptedRender {}; }), InterruptedRender);
    REQUIRE(provider.depth == 0);
    REQUIRE(provider.entries == provider.exits);
    REQUIRE(provider.outerEntries == 1);
    REQUIRE(provider.entries <= 2);
}

TEST_CASE("Chained voice prime and subsequent calls scope scalar and component guide reads",
          "[guide][access][voice][chained]") {
    CelloResources fixture;
    ObservedProvider provider(fixture.resources);
    auto* mesh = fixture.library.getCurrentMesh(4);
    REQUIRE(mesh != nullptr);
    bindAxisAndComponentGuides(*mesh);
    Rasterization::VoiceCycleState state;
    Rasterization::VoiceCycleState oracleState;
    Rasterization::VoiceRasterizer rasterizer;
    Rasterization::VoiceRasterizer oracle;
    prepareVoice(rasterizer, *mesh, state, provider);
    prepareVoice(oracle, *mesh, oracleState, fixture.resources);
    bool primed = false;
    for (float phase : { 0.85f, 0.85f, 0.45f }) {
        INFO("prime=" << !primed << " phase=" << phase);
        provider.resetCounters();
        const auto& actual = rasterizer.renderChained(phase);
        provider.requireCompleteRenderAccess(1);
        REQUIRE(provider.scalarReads > 0);
        const auto& expected = oracle.renderChained(phase);
        REQUIRE(actual.sampleable == expected.sampleable);
        REQUIRE(state.backIcpts == oracleState.backIcpts);
        if (primed) {
            REQUIRE(actual.sampleable);
            REQUIRE(provider.densityReads > 0);
            REQUIRE(provider.blockReads > 0);
            requireSameSamples(actual.waveform.waveX, expected.waveform.waveX);
            requireSameSamples(actual.waveform.waveY, expected.waveform.waveY);
        } else {
            REQUIRE_FALSE(actual.sampleable);
            REQUIRE(state.backIcpts.size() >= 2);
        }
        primed = true;
    }
}

TEST_CASE("Envelope facade and direct materialization scope geometry and waveform guide reads",
          "[guide][access][envelope][materialization]") {
    CelloResources fixture;
    ObservedProvider provider(fixture.resources);
    auto* mesh = fixture.library.getEnvMesh(0, 0);
    REQUIRE(mesh != nullptr);
    bindAxisAndComponentGuides(*mesh);
    const auto request = envelopeRequest();
    EnvRasterizer rasterizer(&provider);
    EnvRasterizer oracle(&fixture.resources);
    configureEnvelope(rasterizer, request);
    configureEnvelope(oracle, request);
    rasterizer.renderGeometryOnly(mesh);
    provider.requireCompleteRenderAccess();
    REQUIRE(provider.scalarReads > 0);
    provider.resetCounters();
    rasterizer.renderWaveformOnly(mesh);
    provider.requireCompleteRenderAccess();
    REQUIRE(provider.scalarReads > 0);
    REQUIRE(provider.blockReads > 0);
    oracle.renderWaveformOnly(mesh);
    const auto expected = oracle.preparedPlaybackView();
    REQUIRE(rasterizer.preparedResult().sampleable);
    REQUIRE(expected.display.sampleable);
    requireSameSamples(rasterizer.preparedResult().waveform.waveX, expected.display.waveform.waveX);
    requireSameSamples(rasterizer.preparedResult().waveform.waveY, expected.display.waveform.waveY);

    Rasterization::RenderResult display;
    Rasterization::RenderResult loop;
    VertCube::ReductionData reduction;
    provider.resetCounters();
    const auto materialized = Rasterization::materializeEnvelope(
            *mesh, request, &provider, {}, Rasterization::EnvelopePaddingContext::NormalState,
            display, loop, reduction);
    REQUIRE(materialized.sampleable);
    provider.requireCompleteRenderAccess(1);
    REQUIRE(provider.scalarReads > 0);
    REQUIRE(provider.blockReads > 0);
    requireSameSamples(display.waveform.waveX, expected.display.waveform.waveX);
    requireSameSamples(display.waveform.waveY, expected.display.waveform.waveY);
}

TEST_CASE("Deferred envelope playback scopes the complete component guide read per call",
          "[guide][access][envelope][playback][deferred]") {
    CelloResources fixture;
    ObservedProvider provider(fixture.resources);
    auto* mesh = fixture.library.getEnvMesh(0, 0);
    REQUIRE(mesh != nullptr);
    bindAxisAndComponentGuides(*mesh);
    const auto request = envelopeRequest(true);
    EnvRasterizer rasterizer(&provider);
    EnvRasterizer oracle(&fixture.resources);
    configureEnvelope(rasterizer, request);
    configureEnvelope(oracle, request);
    rasterizer.renderWaveformOnly(mesh);
    provider.requireCompleteRenderAccess();
    oracle.renderWaveformOnly(mesh);
    const auto prepared = rasterizer.preparedPlaybackView();
    const auto expected = oracle.preparedPlaybackView();
    REQUIRE(prepared.display.sampleable);
    REQUIRE_FALSE(prepared.display.guideCurveRegions.empty());
    REQUIRE(prepared.sustainIndex >= 0);
    const double boundary = prepared.display.intercepts[prepared.sustainIndex].x;
    double position = 0.;
    double delta = 0.;
    for (const auto& region : prepared.display.guideCurveRegions) {
        if (region.start.x >= 0.f && region.end.x > region.start.x && region.end.x <= boundary) {
            position = (double(region.start.x) + region.end.x) / 2.;
            delta = (double(region.end.x) - region.start.x) / 1024.;
            break;
        }
    }
    REQUIRE(position > 0.);
    REQUIRE(delta > 0.);
    Rasterization::EnvelopePlaybackEngine playback;
    Rasterization::EnvelopePlaybackEngine oraclePlayback;
    for (auto* engine : { &playback, &oraclePlayback }) {
        engine->ensureVoiceCount(1);
        engine->setOneSamplePerCycle(true);
        engine->noteOn();
    }
    MeshLibrary::EnvProps props;
    props.active = true;
    REQUIRE(playback.renderToBuffer(prepared, 1, position, 1, props, 1.f));
    REQUIRE(oraclePlayback.renderToBuffer(expected, 1, position, 1, props, 1.f));
    for (int samples : { 1, 64 }) {
        provider.resetCounters();
        REQUIRE(playback.renderToBuffer(prepared, samples, delta, 1, props, 1.f));
        provider.requireCompleteRenderAccess(1);
        REQUIRE(provider.scalarReads > 0);
        REQUIRE(oraclePlayback.renderToBuffer(expected, samples, delta, 1, props, 1.f));
        REQUIRE(playback.sustainLevel(1) == oraclePlayback.sustainLevel(1));
        REQUIRE(playback.samplePosition(1) == oraclePlayback.samplePosition(1));
    }
}
