#include <array>
#include <cmath>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include "../src/Curve/Curve.h"
#include "../src/Curve/GuideCurveResources.h"
#include "../src/Curve/Mesh/Mesh.h"
#include "Support/LegacyMeshRasterizer.h"
#include "../src/Curve/Rasterization/Policies/Curves/CurvePolicies.h"
#include "../src/Curve/Rasterization/Policies/Curves/WaveformBakePolicy.h"
#include "../src/Curve/Rasterization/Rasterizer/TrilinearMeshRasterizer.h"
#include "../src/Curve/Mesh/VertCube.h"
#include "RasterizerCompare.h"

namespace {
    struct MeshDeleter {
        void operator()(Mesh* mesh) const {
            if (mesh != nullptr) {
                mesh->destroy();
                delete mesh;
            }
        }
    };

    struct CurveTableScope {
        CurveTableScope() {
            if (refCount++ == 0) {
                Curve::calcTable();
            }
        }

        ~CurveTableScope() {
            if (--refCount == 0) {
                Curve::deleteTable();
            }
        }

        inline static int refCount = 0;
    };

    void setCubeAsConstantPoint(
            VertCube* cube,
            float lowPhase,
            float highPhase,
            float lowAmp,
            float highAmp,
            float sharpness) {
        for (int i = 0; i < (int) VertCube::numVerts; ++i) {
            bool time, red, blue;
            VertCube::getPoles(i, time, red, blue);

            Vertex* vertex = cube->getVertex(i);
            vertex->values[Vertex::Time]  = time ? 1.f : 0.f;
            vertex->values[Vertex::Red]   = red  ? 1.f : 0.f;
            vertex->values[Vertex::Blue]  = blue ? 1.f : 0.f;
            vertex->values[Vertex::Phase] = time ? highPhase : lowPhase;
            vertex->values[Vertex::Amp]   = time ? highAmp   : lowAmp;
            vertex->values[Vertex::Curve] = sharpness;
        }
    }

    std::unique_ptr<Mesh, MeshDeleter> createWaveformBakeMesh() {
        std::unique_ptr<Mesh, MeshDeleter> mesh(new Mesh("WaveformBakeMesh"));

        struct CubeData {
            float lowPhase, highPhase;
            float lowAmp, highAmp;
            float sharpness;
        };

        const CubeData cubes[] = {
            { 0.03f, 0.05f, 0.22f, 0.28f, 0.20f },
            { 0.31f, 0.35f, 0.68f, 0.62f, 1.00f },
            { 0.57f, 0.61f, 0.18f, 0.24f, 0.45f },
            { 0.93f, 0.97f, 0.81f, 0.76f, 0.25f },
        };

        for (const auto& cubeData : cubes) {
            auto* cube = new VertCube(mesh.get());
            setCubeAsConstantPoint(cube,
                                   cubeData.lowPhase,
                                   cubeData.highPhase,
                                   cubeData.lowAmp,
                                   cubeData.highAmp,
                                   cubeData.sharpness);
            mesh->addCube(cube);
        }

        return mesh;
    }

    void configureRasterizer(MeshRasterizer& rasterizer, Mesh* mesh) {
        rasterizer.setMesh(mesh);
        rasterizer.setMorphPosition(MorphPosition(0.5f, 0.5f, 0.5f));
        rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
    }
}

TEST_CASE("CurveResolutionPolicy applies low-resolution shortcut", "[rasterization][waveform]") {
    std::vector<Curve> curves;

    for (int i = 0; i < 9; ++i) {
        curves.emplace_back(
                Intercept(float(i), 0.f),
                Intercept(float(i) + 0.5f, 0.f),
                Intercept(float(i) + 1.f, 0.f));
        curves.back().setShouldInterpolate(true);
    }

    Rasterization::CurveResolutionPolicy::Context context;
    context.lowResCurves = true;
    Rasterization::CurveResolutionPolicy().apply(curves, context);

    for (const auto& curve : curves) {
        REQUIRE(curve.resIndex == Curve::resolutions - 1);
    }
}

TEST_CASE("Waveform baking aligns both curve halves at the coarser resolution", "[rasterization][waveform]") {
    std::vector<Curve> curves;
    curves.reserve(2);
    curves.emplace_back(Intercept(-1.f, 0.f), Intercept(0.f, 0.f), Intercept(1.f, 1.f));
    curves.emplace_back(Intercept(0.f, 0.f), Intercept(1.f, 1.f), Intercept(2.f, 0.f));
    Rasterization::WaveformBakePolicy::Context context;
    Rasterization::WaveformBuffers waveform;
    ScopedAlloc<float> memory;

    for (int left = 0; left < Curve::resolutions; ++left) {
        for (int right = 0; right < Curve::resolutions; ++right) {
            CAPTURE(left, right);
            curves[0].setResIndex(left);
            curves[1].setResIndex(right);
            for (auto& curve : curves) {
                const int half = (Curve::resolution / 2) >> curve.resIndex;
                for (int i = 0; i < 2 * half; ++i) {
                    const float t = float(i) / float(half);
                    curve.transformX[i] = 1.25f * curve.b.x + t - 1.f;
                    curve.transformY[i] = curve.b.y - t;
                }
            }

            REQUIRE(Rasterization::WaveformBakePolicy().build(curves, context, [&](int size) {
                waveform.place(memory, size);
                return Rasterization::WaveformBufferRefs(waveform);
            }));
            const int count = (Curve::resolution / 2) >> jmax(left, right);
            REQUIRE(waveform.waveX.size() == count);
            for (int i = 0; i < count; ++i) {
                const float t = float(i) / float(count);
                const float weight = Rasterization::TransferTable::values()[i * Curve::resolution / count];
                REQUIRE(std::abs(waveform.waveX[i] - (t + 0.25f * weight)) < 1.e-6f);
                REQUIRE(std::abs(waveform.waveY[i] - (2.f * weight - 1.f - t)) < 1.e-6f);
            }
        }
    }
}

TEST_CASE("Waveform bake path keeps MeshRasterizer wave snapshots deterministic", "[rasterization][waveform]") {
    CurveTableScope curveTableScope;
    auto mesh = createWaveformBakeMesh();

    MeshRasterizer first("WaveformBakeA");
    MeshRasterizer second("WaveformBakeB");
    configureRasterizer(first, mesh.get());
    configureRasterizer(second, mesh.get());

    first.calcCrossPoints();
    first.makeCopy();
    second.calcCrossPoints();
    second.makeCopy();

    REQUIRE(first.getDiffX().back() == 0.f);
    REQUIRE(first.getSlopes().back() == 0.f);
    RasterizerCompare::requireSnapshotNear(
            RasterizerCompare::capture(second),
            RasterizerCompare::capture(first));
}

TEST_CASE("Empty component guides retain their table at a bounded minimum resolution",
          "[rasterization][waveform][guide][empty][regression]") {
    CurveTableScope curveTableScope;
    auto mesh = createWaveformBakeMesh();
    for (auto* cube : mesh->getCubes()) {
        cube->getCompGuideCurve() = 0;
        cube->guideCurveGainAt(Vertex::Time) = 0.75f;
    }
    Mesh emptyGuide;
    GuideCurveResources resources;
    resources.prepareTable(0, &emptyGuide, GuideCurveResources::Preparation::Bulk);
    REQUIRE(resources.getTableDensity(0) == 0);
    REQUIRE(resources.getTable(0).min() == -0.5f);
    REQUIRE(resources.getTable(0).max() == -0.5f);

    Rasterization::TrilinearMeshRasterizer rasterizer;
    rasterizer.setGuideCurveProvider(&resources);
    for (const bool lowResolution : { false, true }) {
        for (const float time : { 0.2f, 0.8f }) {
            Rasterization::RasterizationRequest request;
            request.dims = Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
            request.morph = MorphPosition(time, 0.5f, 0.5f);
            request.lowResCurves = lowResolution;
            const auto& result = rasterizer.renderWaveform({ *mesh, request, 0.f });
            REQUIRE(result.sampleable);
            REQUIRE(result.curves.size() > 1);
            constexpr int minimumResolution = GuideCurveProvider::tableSize
                    / PreparedGuideCurveTable::maximumResolutionRatio;
            for (size_t index = 0; index + 1 < result.curves.size(); ++index) {
                REQUIRE(result.curves[index].curveRes == minimumResolution);
            }
            REQUIRE(result.waveform.waveX.size() == (result.curves.size() - 1) * minimumResolution);
            REQUIRE(result.waveform.waveX.min() < 0.f);
            REQUIRE(result.waveform.waveX.max() > 1.f);
            REQUIRE(std::isfinite(result.waveform.waveY.min()));
            REQUIRE(std::isfinite(result.waveform.waveY.max()));
        }
    }
    REQUIRE(resources.preparationCount() == 1);
}

TEST_CASE("Point-only waveform preparation preserves samples and omits integral work",
        "[rasterization][waveform][parity][complexity]") {
    CurveTableScope curveTableScope;
    auto mesh = createWaveformBakeMesh();
    Rasterization::TrilinearMeshRasterizer full;
    Rasterization::TrilinearMeshRasterizer points;
    Rasterization::WaveformBakeWork fullWork;
    Rasterization::WaveformBakeWork pointWork;
    std::array<float, 512> expected {};
    std::array<float, 512> actual {};

    for (bool cyclic : { false, true }) {
        for (bool interpolate : { false, true }) {
            for (float time : { 0.f, 0.37f, 0.81f, 1.f }) {
                Rasterization::RasterizationRequest request;
                request.morph = MorphPosition(time, 0.5f, 0.5f);
                request.cyclic = cyclic;
                request.calcDepthDimensions = false;
                request.interpolateCurves = interpolate;
                request.waveformWork = &fullWork;
                auto& reference = full.renderWaveform({ *mesh, request, 0.f });
                request.prepareIntegrals = false;
                request.waveformWork = &pointWork;
                auto& output = points.renderWaveform({ *mesh, request, 0.f });
                REQUIRE(reference.sampleable);
                REQUIRE(output.sampleable);
                REQUIRE(reference.waveform.waveX.normDiffL2(output.waveform.waveX) == 0.f);
                REQUIRE(reference.waveform.waveY.normDiffL2(output.waveform.waveY) == 0.f);
                REQUIRE(reference.waveform.slope.normDiffL2(output.waveform.slope) == 0.f);
                REQUIRE(output.waveform.area.empty());
                REQUIRE_FALSE(reference.waveform.area.empty());
                full.sampler().sampleWithInterval({ expected.data(), 512 }, 1.0 / 512.0, 0.0);
                points.sampler().sampleWithInterval({ actual.data(), 512 }, 1.0 / 512.0, 0.0);
                REQUIRE(actual == expected);

                // Restoring integral sampling through an incremental request must rebuild its storage.
                request.prepareIntegrals = true;
                request.waveformWork = nullptr;
                Rasterization::CurveWaveformBuilder().rebakeAffectedRange(output, request, 0, 1);
                REQUIRE(reference.waveform.area.normDiffL2(output.waveform.area) == 0.f);
                REQUIRE(reference.waveform.waveY.normDiffL2(output.waveform.waveY) == 0.f);
            }
        }
    }
    REQUIRE(fullWork.waveformSegments > 0);
    REQUIRE(fullWork.integralSegments == fullWork.waveformSegments);
    REQUIRE(pointWork.waveformSegments == fullWork.waveformSegments);
    REQUIRE(pointWork.integralSegments == 0);
}

TEST_CASE("Knot-only bakes preserve harmonic samples and restore derivative storage on demand",
        "[rasterization][waveform][parity][complexity]") {
    CurveTableScope curveTableScope;
    auto mesh = createWaveformBakeMesh();
    Rasterization::TrilinearMeshRasterizer full;
    Rasterization::TrilinearMeshRasterizer sparse;
    Rasterization::WaveformBakeWork work;
    Rasterization::CurveWaveformBuilder builder;
    float positions[] { 0.031f, 0.1f, 0.31f, 0.333f, 0.333f, 0.65f, 0.92f };
    std::array<float, 7> expected {};
    std::array<float, 7> actual {};

    for (bool interpolate : { false, true }) {
        Rasterization::RasterizationRequest request;
        request.morph = MorphPosition(0.37f, 0.5f, 0.5f);
        request.cyclic = false;
        request.interpolateCurves = interpolate;
        auto& reference = full.renderWaveform({ *mesh, request, 0.f });
        full.sampler().sampleAtIntervals({ positions, 7 }, { expected.data(), 7 });
        REQUIRE(expected[1] != 0.f);

        request.prepareIntegrals = false;
        request.intervalSampleCount = 7;
        request.waveformWork = &work;
        auto& output = sparse.renderWaveform({ *mesh, request, 0.f });
        for (int pass = 0; pass < 2; ++pass) {
            if (pass == 1) {
                builder.rebakeAffectedRange(output, request, 0, 1);
            }
            REQUIRE(output.waveform.diffX.empty());
            REQUIRE(output.waveform.slope.empty());
            REQUIRE(output.waveform.area.empty());
            sparse.sampler().sampleAtIntervals({ positions, 7 }, { actual.data(), 7 });
            REQUIRE(actual == expected);
        }

        request.waveformWork = nullptr;
        request.intervalSampleCount = output.waveform.waveX.size();
        builder.rebakeAffectedRange(output, request, 0, 1);
        REQUIRE(output.waveform.slope.size() == reference.waveform.slope.size());
        REQUIRE(output.waveform.slope.normDiffL2(reference.waveform.slope) == 0.f);
        REQUIRE(output.waveform.area.empty());
    }
    REQUIRE(work.waveformSegments > 0);
    REQUIRE(work.preparedSlopes == 0);
    REQUIRE(work.integralSegments == 0);
}
