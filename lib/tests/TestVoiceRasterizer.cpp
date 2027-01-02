#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Curve/Curve.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Rasterization/Rasterizer/VoiceRasterizer.h>
#include <Audio/CycleDsp/OscillatorLaneRasterizer.h>

#include <atomic>
#include <cstdlib>
#include <new>

namespace {
    thread_local bool countVoiceRenderAllocations = false;
    std::atomic<size_t> voiceRenderAllocationCount {};
}

void* operator new(std::size_t size) {
    if (countVoiceRenderAllocations) {
        ++voiceRenderAllocationCount;
    }
    if (void* memory = std::malloc(size)) {
        return memory;
    }
    throw std::bad_alloc();
}

void* operator new[](std::size_t size) {
    return ::operator new(size);
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete[](void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, std::size_t) noexcept { std::free(memory); }
void operator delete[](void* memory, std::size_t) noexcept { std::free(memory); }

namespace {
    using Catch::Approx;

    struct CurveTableScope {
        CurveTableScope() {
            Curve::calcTable();
        }

        ~CurveTableScope() {
            Curve::deleteTable();
        }
    };

    class ScopedVoiceRenderAllocationCount {
    public:
        ScopedVoiceRenderAllocationCount() {
            voiceRenderAllocationCount = 0;
            countVoiceRenderAllocations = true;
        }

        ~ScopedVoiceRenderAllocationCount() {
            countVoiceRenderAllocations = false;
        }

        size_t count() const { return voiceRenderAllocationCount.load(); }
    };

    void setCubeAsVoicePoint(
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
            vertex->values[Vertex::Time] = time ? 1.f : 0.f;
            vertex->values[Vertex::Red] = red ? 1.f : 0.f;
            vertex->values[Vertex::Blue] = blue ? 1.f : 0.f;
            vertex->values[Vertex::Phase] = time ? highPhase : lowPhase;
            vertex->values[Vertex::Amp] = time ? highAmp : lowAmp;
            vertex->values[Vertex::Curve] = sharpness;
        }
    }

    void addVoiceCube(
            Mesh& mesh,
            float lowPhase,
            float highPhase,
            float lowAmp,
            float highAmp,
            float sharpness) {
        auto* cube = new VertCube(&mesh);
        setCubeAsVoicePoint(cube, lowPhase, highPhase, lowAmp, highAmp, sharpness);
        mesh.addCube(cube);
    }
}

TEST_CASE("Shared voice rasterizer builds chained slice intercepts", "[rasterization][voice]") {
    CurveTableScope curveTable;
    Mesh mesh("VoiceSliceMesh");
    addVoiceCube(mesh, 0.20f, 0.80f, 0.25f, 0.75f, 0.35f);
    addVoiceCube(mesh, 0.10f, 0.40f, 0.10f, 0.30f, 0.55f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.setMesh(&mesh);
    rasterizer.setState(&state);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    rasterizer.setMorphPosition(MorphPosition(0.50f, 0.50f, 0.50f));

    rasterizer.renderChained(0.85f);
    rasterizer.renderChained(0.85f);
    rasterizer.publishCurrentResult();

    auto snapshot = rasterizer.snapshotView();
    const auto& intercepts = snapshot.intercepts();
    REQUIRE(intercepts.size() == 2);
    REQUIRE(intercepts[0].x == Approx(0.10f));
    REQUIRE(intercepts[0].y == Approx(-0.60f));
    REQUIRE(intercepts[0].shp == Approx(0.55f));
    REQUIRE(intercepts[1].x == Approx(0.35f));
    REQUIRE(intercepts[1].y == Approx(0.f));
    REQUIRE(intercepts[1].shp == Approx(0.35f));

    mesh.destroy();
}

TEST_CASE("Chained voice uses independent rail shapes before wrapping phase", "[rasterization][voice][rail]") {
    CurveTableScope curveTable;
    Mesh mesh("BentVoice");
    addVoiceCube(mesh, 0.20f, 0.80f, 0.25f, 0.75f, 0.35f);
    addVoiceCube(mesh, 0.01f, 0.01f, 0.99f, 0.99f, 0.55f);
    const Amaranth::ControlBend fast({ 0.25, 0.75 }, 0.6);
    const Amaranth::ControlBend slow({ 0.75, 0.25 }, 0.6);
    mesh.getCubes().front()->setRailBend(Vertex::Time, { fast, slow });
    mesh.getCubes().back()->setRailBend(Vertex::Red, { slow, fast, true, true });

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.setMesh(&mesh);
    rasterizer.setState(&state);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    rasterizer.setMorphPosition(MorphPosition(0.5f, 0.5f, 0.5f));
    rasterizer.renderChained(0.85f);
    rasterizer.renderChained(0.85f);
    rasterizer.publishCurrentResult();

    auto snapshot = rasterizer.snapshotView();
    const auto& intercepts = snapshot.intercepts();
    REQUIRE(intercepts.size() == 2);
    REQUIRE(intercepts[0].x == Approx(0.05 + 0.6 * fast.value(0.5)));
    REQUIRE(intercepts[0].y == Approx(slow.value(0.5) - 0.5));
    REQUIRE(intercepts[1].x == Approx(0.86 + RailBend::lift * (slow.value(0.5) - 0.5)));
    REQUIRE(intercepts[1].y == Approx(1.f));
    mesh.destroy();
}

TEST_CASE("Oscillator lane facade primes and samples the mature chained rasterizer",
        "[rasterization][voice][oscillator-lane]") {
    CurveTableScope curveTable;
    Mesh mesh("OscillatorLaneMesh");
    addVoiceCube(mesh, 0.10f, 0.60f, 0.20f, 0.80f, 0.35f);
    addVoiceCube(mesh, 0.55f, 0.95f, 0.80f, 0.30f, 0.55f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.prepare(
            Rasterization::VoiceRasterizerPreparation::forMesh(mesh),
            { &state });
    const CycleDsp::ChainedRasterizationRequest request {
            &mesh,
            &state,
            MorphPosition(0.5f, 0.5f, 0.5f),
            0.2f,
            0.01,
            7
    };
    std::array<float, 100> samples {};

    CycleDsp::OscillatorLaneRasterizer::prime(rasterizer, request);
    CycleDsp::OscillatorLaneRasterizer::render(
            rasterizer,
            request,
            Buffer<float>(samples.data(), (int) samples.size()));

    REQUIRE(state.callCount == 2);
    REQUIRE(rasterizer.diagnostics().capacityFailureCount == 0);
    REQUIRE(std::any_of(samples.begin(), samples.end(), [](float sample) {
        return sample != 0.f;
    }));
    REQUIRE(state.spillover > -1.0);
    REQUIRE(state.spillover < 1.0);

    size_t allocationCount = 0;
    {
        ScopedVoiceRenderAllocationCount allocations;
        CycleDsp::OscillatorLaneRasterizer::render(
                rasterizer,
                request,
                Buffer<float>(samples.data(), (int) samples.size()));
        allocationCount = allocations.count();
    }
    REQUIRE(allocationCount == 0);

    mesh.destroy();
}

TEST_CASE("Oscillator lane facade preserves the mature fixed-frame transition",
        "[rasterization][voice][oscillator-lane][spectral-frame]") {
    CurveTableScope curveTable;
    Mesh mesh("OscillatorFixedFrameMesh");
    addVoiceCube(mesh, 0.10f, 0.60f, 0.20f, 0.80f, 0.35f);
    addVoiceCube(mesh, 0.55f, 0.95f, 0.80f, 0.30f, 0.55f);

    Rasterization::VoiceCycleState expectedState;
    Rasterization::VoiceCycleState actualState;
    Rasterization::VoiceRasterizer expectedRasterizer;
    Rasterization::VoiceRasterizer actualRasterizer;
    const auto preparation = Rasterization::VoiceRasterizerPreparation::forMesh(mesh);
    expectedRasterizer.prepare(preparation, { &expectedState });
    actualRasterizer.prepare(preparation, { &actualState });
    const MorphPosition morph(0.5f, 0.5f, 0.5f);
    constexpr int frameSize = 128;
    constexpr double interval = 1.0 / (double) frameSize;
    std::array<float, frameSize> expected {};
    std::array<float, frameSize> actual {};

    expectedRasterizer.setMesh(&mesh);
    expectedRasterizer.setMorphPosition(morph);
    expectedRasterizer.setNoiseSeed(11);
    expectedRasterizer.setWrapsEnds(true);
    expectedRasterizer.setInterceptPadding((float) interval * 2.f);
    expectedRasterizer.renderOrdinary(&mesh, 0.15f);
    const auto sampler = expectedRasterizer.sampler();
    REQUIRE(sampler.isSampleable());
    if (expectedRasterizer.doesIntegralSampling()) {
        sampler.samplePerfectly(
                interval,
                Buffer<float>(expected.data(), frameSize),
                0.0);
    } else {
        sampler.sampleWithInterval(
                Buffer<float>(expected.data(), frameSize),
                interval,
                0.0);
    }

    const CycleDsp::FixedFrameRasterizationRequest request {
            &mesh,
            morph,
            0.15f,
            11
    };
    REQUIRE(CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
            actualRasterizer,
            request,
            Buffer<float>(actual.data(), frameSize)));
    REQUIRE(actual == expected);

    size_t allocationCount = 0;
    {
        ScopedVoiceRenderAllocationCount allocations;
        REQUIRE(CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(
                actualRasterizer,
                request,
                Buffer<float>(actual.data(), frameSize)));
        allocationCount = allocations.count();
    }
    REQUIRE(allocationCount == 0);

    mesh.destroy();
}

TEST_CASE("Harmonic oscillator lanes preserve the soft sine on both render paths",
        "[rasterization][voice][harmonic]") {
    CurveTableScope curveTable;
    Mesh mesh("HarmonicLane");
    addVoiceCube(mesh, 0.125f, 0.125f, 0.5f, 0.5f, 0.f);
    addVoiceCube(mesh, 0.375f, 0.375f, 1.f, 1.f, 0.f);
    addVoiceCube(mesh, 0.625f, 0.625f, 0.5f, 0.5f, 0.f);
    addVoiceCube(mesh, 0.875f, 0.875f, 0.f, 0.f, 0.f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    constexpr int size = 128;
    float samples[size] {};
    size_t count = 0;
    SECTION("Fixed frame") {
        CycleDsp::FixedFrameRasterizationRequest request { &mesh };
        ScopedVoiceRenderAllocationCount allocations;
        CycleDsp::OscillatorLaneRasterizer::renderFixedFrame(rasterizer, request, { samples, size });
        count = allocations.count();
    }
    SECTION("Chained cycles") {
        CycleDsp::ChainedRasterizationRequest request { &mesh, &state };
        request.angleDelta = 1. / size;
        CycleDsp::OscillatorLaneRasterizer::prime(rasterizer, request);
        // The first cycle begins with the voice's silent pre-note history.
        CycleDsp::OscillatorLaneRasterizer::render(rasterizer, request, { samples, size });
        ScopedVoiceRenderAllocationCount allocations;
        CycleDsp::OscillatorLaneRasterizer::render(rasterizer, request, { samples, size });
        count = allocations.count();
    }
    mesh.destroy();
    REQUIRE(count == 0);
    for (int i = 0; i < size; ++i) {
        CAPTURE(i);
        const double phase = double(i) / size - 0.125;
        const double expected = 2. / MathConstants<double>::pi * std::sin(MathConstants<double>::twoPi * phase);
        REQUIRE(samples[i] == Approx(expected).margin(1.e-6));
    }
}

TEST_CASE("Voice rendering selects each result without publishing", "[rasterization][voice]") {
    CurveTableScope curveTable;
    Mesh mesh("VoiceRenderBoundaryMesh");
    addVoiceCube(mesh, 0.20f, 0.80f, 0.25f, 0.75f, 0.35f);
    addVoiceCube(mesh, 0.10f, 0.40f, 0.10f, 0.30f, 0.55f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.setMesh(&mesh);
    rasterizer.setState(&state);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    rasterizer.setMorphPosition(MorphPosition(0.50f, 0.50f, 0.50f));

    rasterizer.renderChained(0.85f);
    const auto& chained = rasterizer.renderChained(0.85f);
    REQUIRE(chained.sampleable);
    REQUIRE(rasterizer.sampler().sampleAt(0.25)
            == Approx(Rasterization::VoiceRasterizer::sampler(chained).sampleAt(0.25)));
    {
        auto unpublished = rasterizer.snapshotView();
        REQUIRE(unpublished.intercepts().empty());
        REQUIRE_FALSE(unpublished.isSampleable());
    }

    const auto& ordinary = rasterizer.renderOrdinary(&mesh, 0.15f);
    REQUIRE(ordinary.sampleable);
    REQUIRE(rasterizer.sampler().sampleAt(0.25)
            == Approx(Rasterization::VoiceRasterizer::sampler(ordinary).sampleAt(0.25)));
    {
        auto stillUnpublished = rasterizer.snapshotView();
        REQUIRE(stillUnpublished.intercepts().empty());
    }

    rasterizer.publishCurrentResult();
    {
        auto published = rasterizer.snapshotView();
        REQUIRE(published.isSampleable() == ordinary.sampleable);
        REQUIRE(published.intercepts().size() == ordinary.intercepts.size());
    }

    const auto& chainedAgain = rasterizer.renderChained(0.45f);
    REQUIRE(rasterizer.sampler().sampleAt(0.25)
            == Approx(Rasterization::VoiceRasterizer::sampler(chainedAgain).sampleAt(0.25)));

    mesh.destroy();
}

TEST_CASE("Prepared voice renders reuse result storage", "[rasterization][voice]") {
    CurveTableScope curveTable;
    Mesh mesh("VoiceRenderStorageMesh");
    addVoiceCube(mesh, 0.20f, 0.80f, 0.25f, 0.75f, 0.35f);
    addVoiceCube(mesh, 0.10f, 0.40f, 0.10f, 0.30f, 0.55f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.setMesh(&mesh);
    rasterizer.setState(&state);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    rasterizer.setMorphPosition(MorphPosition(0.50f, 0.50f, 0.50f));

    const std::initializer_list<float> phases { 0.20f, 0.35f, 0.55f, 0.75f };
    for (float phase : phases) {
        rasterizer.renderOrdinary(&mesh, phase);
    }

    const auto& ordinary = rasterizer.renderOrdinary(&mesh, 0.10f);
    const auto* ordinaryInterceptStorage = ordinary.intercepts.data();
    const auto* ordinaryCurveStorage = ordinary.curves.data();
    const auto* ordinaryWaveformStorage = ordinary.waveform.waveX.get();
    for (float phase : phases) {
        const auto& next = rasterizer.renderOrdinary(&mesh, phase);
        REQUIRE(next.intercepts.data() == ordinaryInterceptStorage);
        REQUIRE(next.curves.data() == ordinaryCurveStorage);
        REQUIRE(next.waveform.waveX.get() == ordinaryWaveformStorage);
    }

    rasterizer.renderChained(0.10f);
    rasterizer.renderChained(0.20f);
    rasterizer.renderChained(0.30f);
    for (float phase : phases) {
        rasterizer.renderChained(phase);
    }

    const auto& chained = rasterizer.renderChained(0.30f);
    const auto* chainedInterceptStorageA = chained.intercepts.data();
    const Intercept* chainedInterceptStorageB = nullptr;
    const auto* chainedCurveStorage = chained.curves.data();
    const auto* chainedWaveformStorage = chained.waveform.waveX.get();
    for (float phase : phases) {
        const auto& next = rasterizer.renderChained(phase);
        if (next.intercepts.data() != chainedInterceptStorageA && chainedInterceptStorageB == nullptr) {
            chainedInterceptStorageB = next.intercepts.data();
        }
        REQUIRE((next.intercepts.data() == chainedInterceptStorageA
                || next.intercepts.data() == chainedInterceptStorageB));
        REQUIRE(next.curves.data() == chainedCurveStorage);
        REQUIRE(next.waveform.waveX.get() == chainedWaveformStorage);
    }
    REQUIRE(chainedInterceptStorageB != nullptr);

    mesh.destroy();
}

TEST_CASE("Prepared voice rendering performs no heap allocation", "[rasterization][voice][realtime]") {
    CurveTableScope curveTable;
    Mesh mesh("VoiceAllocationMesh");
    addVoiceCube(mesh, 0.20f, 0.80f, 0.25f, 0.75f, 0.35f);
    addVoiceCube(mesh, 0.10f, 0.40f, 0.10f, 0.30f, 0.55f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    SECTION("Linked and independent bends") {
        const Amaranth::ControlBend bend({ 0.2, 0.8 }, 0.5);
        mesh.getCubes()[0]->setRailBend(Vertex::Time, { bend, bend });
        mesh.getCubes()[1]->setRailBend(Vertex::Time, { bend, {} });
    }
    SECTION("Straight rails") {}
    // Hidden dimensions own storage, so copying the request would allocate.
    rasterizer.setDims(Dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue));
    rasterizer.setMesh(&mesh);
    rasterizer.setState(&state);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(mesh), { &state });
    rasterizer.renderChained(0.10f);
    rasterizer.renderChained(0.20f);
    rasterizer.resetDiagnostics();

    size_t allocationCount = 0;
    {
        ScopedVoiceRenderAllocationCount allocations;
        rasterizer.renderOrdinary(&mesh, 0.30f);
        rasterizer.renderChained(0.40f);
        rasterizer.renderChained(0.50f);
        allocationCount = allocations.count();
    }

    REQUIRE(allocationCount == 0);
    REQUIRE(rasterizer.diagnostics().sliceCount == 3);
    REQUIRE(rasterizer.diagnostics().sortCount == 3);
    REQUIRE(rasterizer.diagnostics().bakeCount == 3);
    REQUIRE(rasterizer.diagnostics().publicationCount == 0);
    rasterizer.publishCurrentResult();
    REQUIRE(rasterizer.diagnostics().publicationCount == 1);
    mesh.destroy();
}

TEST_CASE("Voice topology growth waits for prepared capacity", "[rasterization][voice][realtime]") {
    CurveTableScope curveTable;
    Mesh original("OriginalVoiceMesh");
    Mesh enlarged("EnlargedVoiceMesh");
    addVoiceCube(original, 0.20f, 0.80f, 0.25f, 0.75f, 0.35f);
    addVoiceCube(original, 0.10f, 0.40f, 0.10f, 0.30f, 0.55f);
    enlarged.deepCopy(&original);
    addVoiceCube(enlarged, 0.30f, 0.60f, 0.20f, 0.80f, 0.45f);

    Rasterization::VoiceCycleState state;
    Rasterization::VoiceRasterizer rasterizer;
    rasterizer.setMesh(&original);
    rasterizer.setState(&state);
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(original), { &state });
    rasterizer.renderChained(0.10f);
    const auto& valid = rasterizer.renderChained(0.20f);
    REQUIRE(valid.sampleable);
    const float previousSample = rasterizer.sampler().sampleAt(0.25f);

    rasterizer.setMesh(&enlarged);
    const auto& rejected = rasterizer.renderChained(0.30f);
    REQUIRE(rejected.sampleable);
    REQUIRE(rasterizer.sampler().sampleAt(0.25f) == Approx(previousSample));
    REQUIRE(rasterizer.diagnostics().capacityFailureCount == 1);

    state.reset();
    rasterizer.prepare(Rasterization::VoiceRasterizerPreparation::forMesh(enlarged), { &state });
    rasterizer.renderChained(0.30f);
    REQUIRE(rasterizer.renderChained(0.40f).sampleable);

    original.destroy();
    enlarged.destroy();
}
