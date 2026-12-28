#include <algorithm>
#include <array>
#include <limits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/MeshSelectionTransform.h>
#include <Inter/VertexPropertyEditing.h>

namespace {

using Values = std::array<float, Vertex::numElements>;
using Direction = VertexValueBatch::Direction;

struct Fixture {
    Fixture() : mesh("SelectionTransform"), collision(nullptr, CollisionDetector::Time) {}
    ~Fixture() { mesh.destroy(); }

    VertCube* cube(float low, float high) {
        auto* cube = new VertCube(&mesh);
        mesh.addCube(cube);
        for (int index = 0; index < int(VertCube::numVerts); ++index) {
            bool time;
            bool red;
            bool blue;
            VertCube::getPoles(index, time, red, blue);
            auto* vertex = cube->getVertex(index);
            vertex->values[Vertex::Time] = float(time);
            vertex->values[Vertex::Red] = float(red);
            vertex->values[Vertex::Blue] = float(blue);
            vertex->values[Vertex::Phase] = time ? high : low;
            vertex->values[Vertex::Amp] = 0.5f;
            vertex->values[Vertex::Curve] = 0.375f;
        }
        return cube;
    }

    std::vector<Values> values() const {
        std::vector<Values> result(mesh.getVerts().size());
        for (std::size_t index = 0; index < result.size(); ++index) {
            std::copy_n(mesh.getVerts()[index]->values, Vertex::numElements, result[index].begin());
        }
        return result;
    }

    Mesh mesh;
    CollisionDetector collision;
};

SelectionTransform::Frame moving(float x, float y) {
    SelectionTransform::Frame result;
    result.handle = 4;
    result.affectedX = true;
    result.affectedY = true;
    result.displacement = Vertex2(x, y);
    return result;
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

}

TEST_CASE("Hidden marquee follows intercept order adjusted morph and repeated owners without scanning points",
          "[mesh-selection-transform][marquee]") {
    Fixture fixture;
    auto* first = fixture.cube(0.2f, 0.3f);
    auto* second = fixture.cube(0.5f, 0.6f);
    const MeshSelectionGeometry::Viewport viewport { { 200, 100 }, ZoomRect(), 240, 120 };
    const std::vector<Intercept> intercepts {
        { 0.55f, 0.4f, second }, { 0.25f, 0.5f, first }, { 0.56f, 0.45f, second },
        { 0.4f, 0.5f, nullptr }, { 0.95f, 0.95f, first }
    };
    const MorphPosition adjusted(0.9f, 0.1f, 0.9f);
    std::size_t lookups {};
    const auto hits = Mesh2DSelection::interceptsInBox(intercepts, adjusted, viewport, { 30, 30, 100, 45 },
            [&](Vertex* vertex) {
        ++lookups;
        return int(std::find(fixture.mesh.getVerts().begin(), fixture.mesh.getVerts().end(), vertex)
                - fixture.mesh.getVerts().begin());
    });
    REQUIRE(hits.size() == 3);
    REQUIRE(lookups == hits.size());
    REQUIRE(hits[0].vertex == second->findClosestVertex(adjusted));
    REQUIRE(hits[1].vertex == first->findClosestVertex(adjusted));
    REQUIRE(hits[2].vertex == hits[0].vertex);
    for (const auto& hit : hits) {
        REQUIRE(fixture.mesh.getVerts()[std::size_t(hit.index)] == hit.vertex);
    }
    const auto raw = Mesh2DSelection::interceptsInBox(intercepts, MorphPosition(0.f, 0.f, 0.f),
            viewport, { 30, 30, 100, 45 });
    REQUIRE(raw[0].vertex != hits[0].vertex);
    REQUIRE(raw[0].index == -1);
    const auto endpoint = SelectionTransform::pivotPoint(Vertex2(1.f, 0.5f), true, false);
    REQUIRE(endpoint.position.x == 0.f);
    REQUIRE_FALSE(endpoint.includeInCentre);
    REQUIRE(SelectionTransform::pivotPoint(Vertex2(1.f, 0.5f), false).position.x == 1.f);
}

TEST_CASE("Quiet handle packets retain aliases proposed-coordinate limits and two absolute-origin updates",
          "[mesh-selection-transform][packet]") {
    Fixture fixture;
    auto* cube = fixture.cube(0.25f, 0.5f);
    auto* vertex = cube->getVertex(0);
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp);
    std::vector<VertexFrame> frames;
    frames.emplace_back(vertex, Vertex2(0.25f, 0.5f));
    frames.emplace_back(vertex, Vertex2(0.25f, 0.5f));
    MeshSelectionTransform::Context context {
        dimensions, frames, fixture.collision,
        [](Vertex* current, const Vertex2& proposed) {
            REQUIRE(current->values[Vertex::Phase] == proposed.x);
            REQUIRE(current->values[Vertex::Amp] == proposed.y);
            return juce::Range<float>(0.f, 1.9999f);
        }, { 0.f, 1.9999f }, { 0.f, 1.f }, false
    };
    const auto initial = fixture.values();
    const auto copies = MeshOperationDiagnostics::counts();
    auto first = MeshSelectionTransform::apply(context, moving(0.2f, 0.125f));
    REQUIRE(first.valid);
    REQUIRE(first.prepareLocal);
    REQUIRE(first.loweredDetail);
    REQUIRE(first.work.frameVisits == 2);
    REQUIRE(first.work.phaseQueries == 2);
    REQUIRE(first.packet.writes.size() == 8);
    REQUIRE(vertex->values[Vertex::Phase] == 0.25f + 0.2f);
    const auto firstValues = fixture.values();
    auto second = MeshSelectionTransform::apply(context, moving(0.3f, -0.0625f));
    REQUIRE(second.valid);
    REQUIRE(vertex->values[Vertex::Phase] == 0.25f + 0.3f);
    REQUIRE(vertex->values[Vertex::Amp] == 0.5f - 0.0625f);
    const auto final = fixture.values();
    for (int replay = 0; replay < 2; ++replay) {
        REQUIRE(second.packet.apply(Direction::Inverse));
        REQUIRE(fixture.values() == firstValues);
        REQUIRE(first.packet.apply(Direction::Inverse));
        REQUIRE(fixture.values() == initial);
        REQUIRE(first.packet.apply());
        REQUIRE(second.packet.apply());
        REQUIRE(fixture.values() == final);
    }
    frames.emplace_back(nullptr, Vertex2(0.2f, 0.3f));
    auto invalid = MeshSelectionTransform::apply(context, moving(0.6f, 0.25f));
    REQUIRE_FALSE(invalid.valid);
    REQUIRE(invalid.packet.writes.empty());
    REQUIRE(fixture.values() == final);
    frames.pop_back();
    for (auto& frame : frames) {
        frame.origin = Vertex2(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]);
    }
    for (int index = 0; index < 32; ++index) {
        fixture.cube(0.7f, 0.8f);
    }
    const auto zero = MeshSelectionTransform::apply(context, moving(0.f, 0.f));
    REQUIRE(zero.valid);
    REQUIRE(zero.prepareLocal);
    REQUIRE(zero.loweredDetail);
    REQUIRE(zero.work.frameVisits == 2);
    REQUIRE(zero.work.phaseQueries == 2);
    REQUIRE_FALSE(zero.collisionRejected);
    requireNoCopies(copies);
}

TEST_CASE("Handle collision uses the existing cache and restores the whole frame without refinement or wrap",
          "[mesh-selection-transform][collision]") {
    Fixture fixture;
    fixture.cube(0.25f, 0.75f);
    auto* movingCube = fixture.cube(0.85f, 0.95f);
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    std::vector<VertexFrame> frames;
    const auto capture = [&] {
        frames.clear();
        for (auto* vertex : movingCube->lineVerts) {
            frames.emplace_back(vertex, Vertex2(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]));
        }
    };
    capture();
    MeshSelectionTransform::Context context {
        dimensions, frames, fixture.collision,
        [](Vertex*, const Vertex2&) { return juce::Range<float>(0.f, 1.9999f); },
        { 0.f, 1.9999f }, { 0.f, 1.f }, true
    };
    const auto initial = fixture.values();
    auto fresh = MeshSelectionTransform::apply(context, moving(-0.45f, 0.125f));
    REQUIRE(fresh.valid);
    REQUIRE_FALSE(fresh.collisionRejected);
    REQUIRE(fresh.prepareLocal);
    REQUIRE(fresh.packet.apply(Direction::Inverse));
    REQUIRE(fixture.values() == initial);
    capture();
    VertexPropertyEditing scalar;
    VertexPropertyEditing::Applicability applicable;
    applicable.fill(true);
    scalar.summarize({ movingCube->getVertex(0) }, applicable, true);
    REQUIRE(scalar.setValue(Vertex::Amp, 0.5,
            { frames, &fixture.mesh, fixture.collision, { 0.f, 1.f }, true }).accepted());
    const auto copies = MeshOperationDiagnostics::counts();
    const auto rejected = MeshSelectionTransform::apply(context, moving(-0.45f, 0.125f));
    REQUIRE(rejected.valid);
    REQUIRE(rejected.collisionRejected);
    REQUIRE_FALSE(rejected.prepareLocal);
    REQUIRE(rejected.loweredDetail);
    REQUIRE(rejected.work.collisionChecks == 1);
    REQUIRE(rejected.work.rollbackFrameVisits == 8);
    REQUIRE(fixture.values() == initial);
    for (const auto& frame : frames) {
        REQUIRE(frame.lastValid == frame.origin);
    }
    REQUIRE(rejected.packet.apply(Direction::Inverse));
    REQUIRE(fixture.values() == initial);
    REQUIRE(rejected.packet.apply());
    REQUIRE(fixture.values() == initial);
    REQUIRE(fixture.collision.validate());
    requireNoCopies(copies);
}
