#include <array>

#include <catch2/generators/catch_generators.hpp>
#include <catch2/catch_test_macros.hpp>

#include "Graph/GraphCompiler.h"
#include "Graph/GraphNodeFactory.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Trimesh/Dsp/TrimeshOscillatorCycleRenderer.h"
#include "Nodes/Trimesh/Model/TrimeshMeshFactory.h"
#include "Nodes/Trimesh/Model/TrimeshNodeModel.h"
#include "Runtime/SpectralFrameSourceRenderer.h"

namespace CycleV2 {

TEST_CASE("Only Guide 4 assigned still receives note offsets in oscillator sources",
        "[cycle-v2][runtime][guide-noise][unison]") {
    const auto field = GENERATE(GuideCurveField::Time, GuideCurveField::Amplitude);
    const int dimension = field == GuideCurveField::Time ? Vertex::Time : Vertex::Amp;
    CAPTURE(dimension);
    auto mesh = TrimeshMeshFactory::createDefaultMesh("SparseGuide");
    mesh->getCubes()[3]->guideCurveGainAt(dimension) = 0.5f;
    NodeGraph graph;
    Node node = GraphNodeFactory().createNode(NodeKind::TrilinearMesh, "mesh", {});
    node.model = TrimeshNodeModelState::copyOf(*mesh, 2);
    graph.addNode(std::move(node));
    mesh->destroy();

    FlatCurveModel curve;
    REQUIRE(curve.replaceVertices({ { 1, 0.05f, 0.25f, 1.f }, { 2, 0.95f, 0.75f, 1.f } }));
    for (int i = 1; i <= 4; ++i) {
        GuideCurveResource guide;
        guide.id = "guide" + String(i);
        guide.shortLabel = "G" + String(i);
        guide.model = CurveNodeModelState::copyOf(curve, 2);
        guide.dcOffset = 0.4f;
        REQUIRE(graph.addGuideCurve(std::move(guide)));
    }
    REQUIRE(graph.assignGuideCurve({ "guide4", "mesh", { 3, field } }));
    auto compiled = GraphCompiler().compile(graph);
    REQUIRE(compiled.succeeded());
    REQUIRE(compiled.plan.steps.size() == 1);
    auto& step = compiled.plan.steps.front();
    REQUIRE_FALSE(step.outputs.empty());
    auto configuration = std::dynamic_pointer_cast<const TrimeshConfiguration>(step.configuration.value);
    REQUIRE(configuration != nullptr);
    REQUIRE(configuration->mesh->getCubes()[3]->guideCurveAt(dimension) == 3);
    constexpr int size = 256;
    using Frame = std::array<float, size>;
    Frame right {};

    SECTION("Chained voices have independent stable offsets at identical pitch and phase") {
        TrimeshOscillatorCycleRenderer renderer;
        REQUIRE(renderer.prepare(configuration, 2));
        const auto render = [&](uint32_t seed) {
            renderer.reset();
            renderer.setVoiceLifecycleSeed(seed);
            std::array<Frame, 2> lanes {};
            for (int lane = 0; lane < 2; ++lane) {
                renderer.renderCycle({ lane, size, 1.0 / size },
                        { lanes[(size_t) lane].data(), size }, { right.data(), size });
            }
            return lanes;
        };
        const auto first = render(101);
        REQUIRE(first == render(101));
        REQUIRE(first[0] != first[1]);
        const auto retriggered = render(202);
        REQUIRE(first[0] != retriggered[0]);
    }

    SECTION("Shared spectral sources keep offsets across source noise draws") {
        const auto domain = GENERATE(PortDomain::TimeSignal,
                PortDomain::SpectralMagnitudeSignal, PortDomain::SpectralPhaseSignal);
        CAPTURE((int) domain);
        step.outputs.front().domain = domain;
        auto source = SpectralFrameSourceRenderer::create(compiled.plan, step, size);
        REQUIRE(source != nullptr);
        Random random(111);
        CycleDsp::SpectralFrameCapture capture(nullptr, 0, 0, 60);
        SpectralFrameSourceRenderRequest request;
        request.frameSize = size;
        request.activeHarmonicCount = size / 2;
        request.midiNote = 60;
        request.random = &random;
        request.capture = &capture;
        Frame scale;
        scale.fill(1.f);
        request.phaseHarmonicScale = { scale.data(), size / 2 };
        const int count = source->isTimeSource() ? size : size / 2 + 1;
        const auto render = [&] {
            Frame samples {};
            source->render(request, { samples.data(), count }, { right.data(), count });
            return samples;
        };
        source->setVoiceLifecycleSeeds(101, 101, 101);
        const auto first = render();
        REQUIRE(first == render());
        source->setVoiceLifecycleSeeds(202, 202, 202);
        REQUIRE(first != render());
    }
}

}
