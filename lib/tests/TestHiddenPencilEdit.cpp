#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Algo/Resampling.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Inter/HiddenPencilEdit.h>

namespace {

using Values = std::array<std::array<float, Vertex::numElements>, VertCube::numVerts>;
using Direction = VertexValueBatch::Direction;

std::uint32_t bits(float value) {
    std::uint32_t result {};
    std::memcpy(&result, &value, sizeof(result));
    return result;
}

struct Fixture {
    Fixture() {
        for (int index = 0; index < int(VertCube::numVerts); ++index) {
            bool time;
            bool red;
            bool blue;
            VertCube::getPoles(index, time, red, blue);
            auto& vertex = vertices[std::size_t(index)];
            vertex.values[Vertex::Time] = float(time);
            vertex.values[Vertex::Red] = float(red);
            vertex.values[Vertex::Blue] = float(blue);
            vertex.values[Vertex::Phase] = time ? 0.7f : 0.2f;
            vertex.values[Vertex::Amp] = 0.1f + float(index) * 0.1f;
            vertex.values[Vertex::Curve] = 0.375f;
            vertex.addOwner(&cube);
            cube.lineVerts[index] = &vertex;
        }
    }

    Values values() const {
        Values result {};
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            std::copy_n(vertices[index].values, Vertex::numElements, result[index].begin());
        }
        return result;
    }

    PencilInteraction::HiddenEditContext context(const std::vector<Intercept>& intercepts,
            const std::vector<Vertex2>& path) {
        return { intercepts, dimensions, path, MorphPosition(0.8f, 0.15f, 0.9f), { 0.65f, 0.9f },
                { { 600, 260 }, ZoomRect(), 608, 268 }, { 0.f, 1.f },
                [this](VertCube* owner, Vertex* vertex) {
                    return MeshSelectionGeometry::linkedTargets(owner, vertex, dimensions, { true, true, true });
                } };
    }

    VertCube cube;
    std::array<Vertex, VertCube::numVerts> vertices;
    Dimensions dimensions { Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue };
};

void requireValues(const Values& actual, const Values& expected) {
    for (std::size_t point = 0; point < actual.size(); ++point) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            CAPTURE(point, dimension);
            REQUIRE(bits(actual[point][dimension]) == bits(expected[point][dimension]));
        }
    }
}

}

TEST_CASE("Hidden Pencil retains ordered callback aliases clamping and a two-update inverse",
          "[interaction][pencil][hidden-edit]") {
    Fixture actual;
    const std::vector<Intercept> intercepts { { 0.f, 0.75f, &actual.cube }, { 0.5f, 0.f, &actual.cube },
            { 0.f, 0.75f, &actual.cube }, { 0.25f, 0.5f, nullptr }, { 1.1f, 0.6f, &actual.cube } };
    const std::vector<Vertex2> forward { { 0.f, 0.5f }, { 1.f, 0.5f } };
    const std::vector<Vertex2> reverse { { 1.f, 1.f }, { 0.f, 1.f } };
    const auto targets = [&actual](VertCube*, Vertex*) {
        return juce::Array<Vertex*> { &actual.vertices[0], &actual.vertices[4], &actual.vertices[0] };
    };
    const auto initial = actual.values();
    const auto copies = MeshOperationDiagnostics::counts();
    auto firstContext = actual.context(intercepts, forward);
    firstContext.expand = targets;
    auto first = PencilInteraction::hiddenEdit(firstContext);
    REQUIRE(first.valid);
    REQUIRE(first.touched);
    REQUIRE(first.work.interceptVisits == 5);
    REQUIRE(first.work.interpolatedPoints == 4);
    REQUIRE(first.work.cornerQueries == 3);
    REQUIRE(first.work.targetVisits == 9);
    REQUIRE(first.work.writes == first.work.targetVisits);
    REQUIRE(first.packet.writes.size() == 8);
    // Deltas -0.25, +0.5, -0.25 visit {0, 4, 0} in that order.
    auto expectedFirst = initial;
    expectedFirst[0][Vertex::Amp] = 0.5f;
    expectedFirst[4][Vertex::Amp] = 0.5f;
    requireValues(actual.values(), expectedFirst);
    const auto firstValues = actual.values();
    auto secondContext = actual.context(intercepts, reverse);
    secondContext.expand = targets;
    auto second = PencilInteraction::hiddenEdit(secondContext);
    REQUIRE(second.valid);
    REQUIRE(second.touched);
    REQUIRE(second.work.interceptVisits == first.work.interceptVisits);
    REQUIRE(second.work.targetVisits == first.work.targetVisits);
    REQUIRE(second.work.writes == 9);
    REQUIRE(second.packet.writes.size() == 4);
    auto expectedFinal = firstValues;
    expectedFinal[0][Vertex::Amp] = 1.f;
    expectedFinal[4][Vertex::Amp] = 1.f;
    requireValues(actual.values(), expectedFinal);
    const auto final = actual.values();
    for (int replay = 0; replay < 2; ++replay) {
        REQUIRE(second.packet.apply(Direction::Inverse));
        requireValues(actual.values(), firstValues);
        REQUIRE(first.packet.apply(Direction::Inverse));
        requireValues(actual.values(), initial);
        REQUIRE(first.packet.apply());
        REQUIRE(second.packet.apply());
        requireValues(actual.values(), final);
    }
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.vertexCopies == copies.vertexCopies);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
}

TEST_CASE("Hidden Pencil retains repeated-X touched intent and rolls back an invalid later target",
          "[interaction][pencil][hidden-edit]") {
    Fixture fixture;
    const std::vector<Vertex2> vertical { { 0.4f, 0.2f }, { 0.4f, 0.8f } };
    const std::vector<Intercept> hit { { 0.4f, 0.5f, &fixture.cube } };
    const auto initial = fixture.values();
    auto repeated = PencilInteraction::hiddenEdit(fixture.context(hit, vertical));
    REQUIRE(repeated.valid);
    REQUIRE(repeated.touched);
    REQUIRE(repeated.work.interpolatedPoints == 1);
    REQUIRE(repeated.work.targetVisits == 8);
    for (std::size_t index = 0; index < initial.size(); ++index) {
        const float difference = Resampling::lerp(0.4f, 0.2f, 0.4f, 0.8f, 0.4f) - 0.5f;
        const float expected = juce::jlimit(0.f, 1.f,
                initial[index][Vertex::Amp] + difference);
        REQUIRE(bits(fixture.vertices[index].values[Vertex::Amp]) == bits(expected));
    }
    REQUIRE(repeated.packet.apply(Direction::Inverse));
    requireValues(fixture.values(), initial);

    const std::vector<Vertex2> shortPath;
    const auto empty = PencilInteraction::hiddenEdit(fixture.context(hit, shortPath));
    REQUIRE(empty.valid);
    REQUIRE_FALSE(empty.touched);
    REQUIRE(empty.work.interceptVisits == 0);
    const std::vector<Intercept> nullHit { { 0.4f, 0.5f, nullptr } };
    const auto null = PencilInteraction::hiddenEdit(fixture.context(nullHit, vertical));
    REQUIRE(null.valid);
    REQUIRE_FALSE(null.touched);
    REQUIRE(null.work.interceptVisits == 1);
    REQUIRE(null.work.cornerQueries == 0);
    auto emptyTargets = fixture.context(hit, vertical);
    emptyTargets.expand = [](VertCube*, Vertex*) { return juce::Array<Vertex*>(); };
    const auto touched = PencilInteraction::hiddenEdit(emptyTargets);
    REQUIRE(touched.valid);
    REQUIRE(touched.touched);
    REQUIRE(touched.packet.writes.empty());
    REQUIRE(touched.work.writes == 0);

    const std::vector<Vertex2> level { { 0.1f, 0.5f }, { 0.7f, 0.5f } };
    const auto equal = PencilInteraction::hiddenEdit(fixture.context(hit, level));
    REQUIRE(equal.valid);
    REQUIRE(equal.touched);
    REQUIRE(equal.packet.writes.empty());
    REQUIRE(equal.work.writes == 8);
    auto missingExpansion = fixture.context(hit, vertical);
    missingExpansion.expand = {};
    const auto unavailable = PencilInteraction::hiddenEdit(missingExpansion);
    REQUIRE_FALSE(unavailable.valid);
    REQUIRE(unavailable.packet.writes.empty());
    const std::vector<Intercept> twice { { 0.4f, 0.1f, &fixture.cube }, { 0.4f, 0.1f, &fixture.cube } };
    auto invalidContext = fixture.context(twice, vertical);
    const auto expand = invalidContext.expand;
    int calls {};
    invalidContext.expand = [&](VertCube* cube, Vertex* vertex) {
        if (++calls == 2) {
            return juce::Array<Vertex*> { nullptr };
        }
        return expand(cube, vertex);
    };
    const auto invalid = PencilInteraction::hiddenEdit(invalidContext);
    REQUIRE_FALSE(invalid.valid);
    REQUIRE_FALSE(invalid.touched);
    REQUIRE(invalid.work.writes > 0);
    REQUIRE(invalid.packet.writes.empty());
    requireValues(fixture.values(), initial);
}
