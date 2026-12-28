#include <algorithm>
#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MeshVertexMovement.h>

namespace {

using Values = std::array<float, Vertex::numElements>;

struct Fixture {
    Fixture() : mesh("Movement"), collision(nullptr, CollisionDetector::Time) {
    }

    ~Fixture() {
        mesh.destroy();
    }

    VertCube* cube(float lowPhase, float highPhase) {
        auto* cube = new VertCube(&mesh);
        mesh.addCube(cube);
        for (int index = 0; index < int(VertCube::numVerts); ++index) {
            bool time;
            bool red;
            bool blue;
            VertCube::getPoles(index, time, red, blue);
            auto& vertex = *cube->getVertex(index);
            vertex[Vertex::Time] = float(time);
            vertex[Vertex::Red] = float(red);
            vertex[Vertex::Blue] = float(blue);
            vertex[Vertex::Phase] = time ? highPhase : lowPhase;
            vertex[Vertex::Amp] = 0.5f;
            vertex[Vertex::Curve] = 0.375f;
        }
        return cube;
    }

    void moving(VertCube& cube) {
        xy.clear();
        all.clear();
        for (auto* vertex : cube.lineVerts) {
            xy.emplace_back(vertex, Vertex2(vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]));
        }
        all = xy;
    }

    MeshVertexMovement::Result apply(Vertex& current, const Vertex2& diff, bool collisions) {
        PointListInteraction::MotionFacts facts;
        facts.diff = diff;
        facts.xLimits = { 0.f, 1.9999f };
        facts.yLimits = { 0.f, 1.f };
        facts.selectedCount = 1;
        const auto motion = PointListInteraction::motion(
                { current[Vertex::Phase], current[Vertex::Amp] }, facts);
        MeshVertexMovement::Context context {
            mesh, dimensions, { xy, horizontal, all }, collision, morph, reduction,
            [](Vertex*) { return juce::Range<float>(0.f, 1.9999f); },
            facts.xLimits, facts.yLimits, true, false, true, collisions, false
        };
        return MeshVertexMovement::apply(context, motion);
    }

    std::vector<Values> values() {
        std::vector<Values> result;
        for (auto* vertex : mesh.getVerts()) {
            Values values;
            std::copy_n(vertex->values, values.size(), values.begin());
            result.push_back(values);
        }
        return result;
    }

    Mesh mesh;
    CollisionDetector collision;
    Dimensions dimensions { Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue };
    MorphPosition morph;
    VertCube::ReductionData reduction;
    std::vector<VertexFrame> xy;
    std::vector<VertexFrame> horizontal;
    std::vector<VertexFrame> all;
};

}

TEST_CASE("Mesh vertex movement packets retain ordered aliases through two edits and inverse replay", "[mesh-vertex-movement][packet]") {
    Fixture fixture;
    auto* vertex = new Vertex(0.25f, 0.5f);
    fixture.mesh.addVertex(vertex);
    fixture.xy.emplace_back(vertex, Vertex2(0.25f, 0.5f));
    fixture.xy.emplace_back(vertex, Vertex2(0.25f, 0.5f));
    fixture.all = fixture.xy;
    const auto initial = fixture.values();
    auto first = fixture.apply(*vertex, { 0.125f, 0.0625f }, false);
    REQUIRE(first.valid);
    REQUIRE(first.prepareLocal);
    REQUIRE(first.packet.writes.size() == 4);
    REQUIRE(first.packet.writes[0].vertex == first.packet.writes[2].vertex);
    REQUIRE(first.packet.writes[0].delta.after == first.packet.writes[2].delta.before);
    REQUIRE(vertex->values[Vertex::Phase] == 0.5f);
    REQUIRE(vertex->values[Vertex::Amp] == 0.625f);
    auto second = fixture.apply(*vertex, { -0.0625f, 0.125f }, false);
    REQUIRE(second.valid);
    REQUIRE(second.prepareLocal);
    REQUIRE(vertex->values[Vertex::Phase] == 0.375f);
    REQUIRE(vertex->values[Vertex::Amp] == 0.875f);
    const auto final = fixture.values();
    REQUIRE(second.packet.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(first.packet.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(fixture.values() == initial);
    REQUIRE(first.packet.apply());
    REQUIRE(second.packet.apply());
    REQUIRE(fixture.values() == final);
}

TEST_CASE("Mesh movement retains collision refinement and its original 2D amplitude rule", "[mesh-vertex-movement][collision]") {
    Fixture fixture;
    fixture.cube(0.25f, 0.75f);
    auto* moving = fixture.cube(0.85f, 0.95f);
    fixture.moving(*moving);
    const auto initial = fixture.values();
    auto result = fixture.apply(*moving->getVertex(0), { -0.45f, 0.0625f }, true);
    REQUIRE(result.valid);
    REQUIRE(result.work.collisionSetups == 1);
    REQUIRE(result.work.refinementSteps > 0);
    REQUIRE(result.work.refinementSteps <= 8);
    REQUIRE(result.work.collisionChecks > 1);
    REQUIRE(result.work.phaseCubeVisits == 2);
    REQUIRE(fixture.collision.validate());
    for (auto* vertex : moving->lineVerts) {
        REQUIRE(vertex->values[Vertex::Amp] == 0.625f);
    }
    REQUIRE(moving->getVertex(0)->values[Vertex::Phase] > 0.4f);
    REQUIRE(moving->getVertex(0)->values[Vertex::Phase] < 0.85f);
    const auto final = fixture.values();
    REQUIRE(result.packet.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(fixture.values() == initial);
    REQUIRE(result.packet.apply());
    REQUIRE(fixture.values() == final);
}

TEST_CASE("Mesh phase wrapping follows cube order after lastValid and remains inside one inverse packet", "[mesh-vertex-movement][wrap]") {
    Fixture fixture;
    auto* moving = fixture.cube(0.9f, 1.1f);
    fixture.moving(*moving);
    const auto initial = fixture.values();
    const float old = moving->getVertex(0)->values[Vertex::Phase];
    auto result = fixture.apply(*moving->getVertex(0), { 0.2f, 0.f }, false);
    REQUIRE(result.valid);
    REQUIRE(result.prepareLocal);
    REQUIRE(result.work.phaseCubeVisits == 1);
    REQUIRE(result.packet.writes.size() == 24);
    REQUIRE(fixture.xy.front().lastValid.x > 1.f);
    REQUIRE(moving->getVertex(0)->values[Vertex::Phase] == fixture.xy.front().lastValid.x - 1.f);
    REQUIRE(moving->getVertex(0)->values[Vertex::Phase] < old);
    const auto final = fixture.values();
    REQUIRE(result.packet.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(fixture.values() == initial);
    REQUIRE(result.packet.apply());
    REQUIRE(fixture.values() == final);
}
