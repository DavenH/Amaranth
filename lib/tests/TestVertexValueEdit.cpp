#include <array>
#include <limits>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Mesh/VertexValueEdit.h>
#include <Curve/Mesh/VertCube.h>
#include <Util/NumberUtils.h>

namespace {

struct MeshDeleter {
    void operator()(Mesh* mesh) const {
        mesh->destroy();
        delete mesh;
    }
};

void setPhaseLine(VertCube& cube, float lowPhase, float highPhase) {
    for (int index = 0; index < (int) VertCube::numVerts; ++index) {
        bool time;
        bool red;
        bool blue;
        VertCube::getPoles(index, time, red, blue);

        Vertex* vertex = cube.getVertex(index);
        vertex->values[Vertex::Time] = time ? 1.f : 0.f;
        vertex->values[Vertex::Red] = red ? 1.f : 0.f;
        vertex->values[Vertex::Blue] = blue ? 1.f : 0.f;
        vertex->values[Vertex::Phase] = time ? highPhase : lowPhase;
    }
}

}

TEST_CASE("Vertex value absolute edits preserve normalized clamp and exact undo",
        "[mesh][vertex-value-edit]") {
    Vertex vertex;
    vertex.values[Vertex::Phase] = 1.7f;
    vertex.values[Vertex::Amp] = 0.137f;

    for (float requested : { -0.2f, 0.f, 0.137f, 0.73f, 1.f, 1.2f }) {
        const auto delta = VertexValueEdit::prepareAbsolute(
                vertex, Vertex::Amp, requested, { 0.f, 1.f });
        REQUIRE(delta.has_value());
        REQUIRE(delta->before == 0.137f);
        REQUIRE(delta->after == juce::jlimit(0.f, 1.f, requested));
        REQUIRE(delta->changed() == (requested != 0.137f));
        REQUIRE(VertexValueEdit::apply(vertex, *delta));
        REQUIRE(vertex.values[Vertex::Amp] == delta->after);
        REQUIRE(vertex.values[Vertex::Phase] == 1.7f);
        REQUIRE(VertexValueEdit::apply(vertex, delta->inverse()));
        REQUIRE(vertex.values[Vertex::Amp] == 0.137f);
    }

    const auto fixed = VertexValueEdit::prepareAbsolute(
            vertex, Vertex::Amp, 0.9f, { 0.25f, 0.25f });
    REQUIRE(fixed.has_value());
    REQUIRE(fixed->after == 0.25f);
}

TEST_CASE("Vertex offsets retain legacy slider addition precision and contextual limits",
        "[mesh][vertex-value-edit][legacy-parity]") {
    Vertex vertex;
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        const juce::Range<float> limits = dimension == Vertex::Phase
                ? juce::Range<float>(-0.02f, 1.9999f)
                : juce::Range<float>(0.f, 1.f);
        for (float initial : { 0.f, 0.1f, 0.99f, 1.7f }) {
            for (double offset : { -2.0, -0.123456789, 0.0, 0.123456789, 0.51, 2.0 }) {
                vertex.values[dimension] = initial;
                float expected = initial;
                expected += offset;
                NumberUtils::constrain(expected, limits);

                const auto delta = VertexValueEdit::prepareOffset(
                        vertex, dimension, offset, limits);
                REQUIRE(delta.has_value());
                REQUIRE(delta->after == expected);
                REQUIRE(VertexValueEdit::apply(vertex, *delta));
                REQUIRE(vertex.values[dimension] == expected);
                REQUIRE(VertexValueEdit::apply(vertex, delta->inverse()));
                REQUIRE(vertex.values[dimension] == initial);
            }
        }
    }

    vertex.values[Vertex::Amp] = 0.1f;
    const auto sliderOffset = VertexValueEdit::prepareOffset(
            vertex, Vertex::Amp, 0.123456789, { 0.f, 1.f });
    const auto floatOffset = VertexValueEdit::prepareOffset(
            vertex, Vertex::Amp, (float) 0.123456789, { 0.f, 1.f });
    REQUIRE(sliderOffset.has_value());
    REQUIRE(floatOffset.has_value());
    REQUIRE(sliderOffset->after != floatOffset->after);

    vertex.values[Vertex::Amp] = std::numeric_limits<float>::max();
    const auto overflow = VertexValueEdit::prepareOffset(
            vertex, Vertex::Amp, std::numeric_limits<float>::max(), { 0.f, 1.f });
    REQUIRE(overflow.has_value());
    REQUIRE(overflow->after == 1.f);
}

TEST_CASE("Vertex gesture composition retains its base through clamp reversal and cancellation",
        "[mesh][vertex-value-edit][gesture]") {
    Vertex vertex;
    vertex.values[Vertex::Amp] = 0.137f;
    const auto first = VertexValueEdit::prepareOffset(
            vertex, Vertex::Amp, 2.f, { 0.f, 1.f });
    REQUIRE(first.has_value());
    REQUIRE(VertexValueEdit::apply(vertex, *first));
    const auto second = VertexValueEdit::prepareOffset(
            vertex, Vertex::Amp, -0.25f, { 0.f, 1.f });
    REQUIRE(second.has_value());
    const auto combined = VertexValueEdit::compose(*first, *second);
    REQUIRE(combined.has_value());
    REQUIRE(combined->before == 0.137f);
    REQUIRE(combined->after == 0.75f);
    REQUIRE(VertexValueEdit::apply(vertex, *second));
    REQUIRE_FALSE(VertexValueEdit::apply(vertex, *first));
    REQUIRE(vertex.values[Vertex::Amp] == 0.75f);
    REQUIRE(VertexValueEdit::apply(vertex, combined->inverse()));
    REQUIRE(vertex.values[Vertex::Amp] == 0.137f);
    REQUIRE(VertexValueEdit::apply(vertex, *combined));

    const auto cancelled = VertexValueEdit::compose(*combined, combined->inverse());
    REQUIRE(cancelled.has_value());
    REQUIRE_FALSE(cancelled->changed());
    REQUIRE(VertexValueEdit::apply(vertex, combined->inverse()));
    REQUIRE(VertexValueEdit::apply(vertex, *cancelled));
    REQUIRE(vertex.values[Vertex::Amp] == 0.137f);

    auto stale = *second;
    stale.before = 0.5f;
    REQUIRE_FALSE(VertexValueEdit::compose(*first, stale).has_value());
    auto otherDimension = *second;
    otherDimension.dimension = Vertex::Phase;
    REQUIRE_FALSE(VertexValueEdit::compose(*first, otherDimension).has_value());
}

TEST_CASE("Vertex value edits reject invalid or nonfinite input without mutating data",
        "[mesh][vertex-value-edit][validation]") {
    Vertex vertex;
    vertex.values[Vertex::Amp] = 0.137f;
    const float nan = std::numeric_limits<float>::quiet_NaN();
    const float infinity = std::numeric_limits<float>::infinity();

    for (float invalid : { nan, infinity, -infinity }) {
        REQUIRE_FALSE(VertexValueEdit::prepareAbsolute(
                vertex, Vertex::Amp, invalid, { 0.f, 1.f }).has_value());
        REQUIRE_FALSE(VertexValueEdit::prepareOffset(
                vertex, Vertex::Amp, invalid, { 0.f, 1.f }).has_value());
        REQUIRE_FALSE(VertexValueEdit::prepareOffset(
                vertex, Vertex::Amp, (double) invalid, { 0.f, 1.f }).has_value());
        const VertexValueDelta forged { Vertex::Amp, 0.137f, invalid };
        REQUIRE_FALSE(VertexValueEdit::canApply(vertex, forged));
        REQUIRE_FALSE(VertexValueEdit::apply(vertex, forged));
        REQUIRE_FALSE(VertexValueEdit::compose(forged, forged.inverse()).has_value());
        REQUIRE(vertex.values[Vertex::Amp] == 0.137f);
    }

    for (int dimension : { -1, (int) Vertex::numElements }) {
        REQUIRE_FALSE(VertexValueEdit::prepareAbsolute(
                vertex, dimension, 0.5f, { 0.f, 1.f }).has_value());
        REQUIRE_FALSE(VertexValueEdit::prepareOffset(
                vertex, dimension, 0.1f, { 0.f, 1.f }).has_value());
        REQUIRE_FALSE(VertexValueEdit::apply(vertex, { dimension, 0.137f, 0.5f }));
    }

    for (const auto limits : { juce::Range<float>(nan, 1.f),
            juce::Range<float>(-infinity, 1.f), juce::Range<float>(0.f, infinity) }) {
        REQUIRE_FALSE(VertexValueEdit::prepareAbsolute(
                vertex, Vertex::Amp, 0.5f, limits).has_value());
        REQUIRE_FALSE(VertexValueEdit::prepareOffset(
                vertex, Vertex::Amp, 0.1f, limits).has_value());
    }

    vertex.values[Vertex::Amp] = nan;
    REQUIRE_FALSE(VertexValueEdit::prepareAbsolute(
            vertex, Vertex::Amp, 0.5f, { 0.f, 1.f }).has_value());
    REQUIRE_FALSE(VertexValueEdit::prepareOffset(
            vertex, Vertex::Amp, 0.1f, { 0.f, 1.f }).has_value());
    REQUIRE_FALSE(VertexValueEdit::canApply(vertex, { Vertex::Amp, nan, 0.5f }));
}

TEST_CASE("Legacy expanded-target rejection restores real mesh geometry with inverse scalar edits",
        "[mesh][vertex-value-edit][legacy-parity][collision]") {
    std::unique_ptr<Mesh, MeshDeleter> mesh(new Mesh("ScalarCollisionRollback"));
    auto* fixed = new VertCube(mesh.get());
    setPhaseLine(*fixed, 0.25f, 0.75f);
    mesh->addCube(fixed);
    auto* moving = new VertCube(mesh.get());
    setPhaseLine(*moving, 0.85f, 0.95f);
    mesh->addCube(moving);

    CollisionDetector detector(nullptr, CollisionDetector::Time);
    detector.setCurrentSelection(mesh.get(), moving);
    REQUIRE(detector.validate());

    std::array<float, VertCube::numVerts> before {};
    std::vector<Vertex*> targets;
    for (int index = 0; index < (int) VertCube::numVerts; ++index) {
        before[(size_t) index] = moving->getVertex(index)->values[Vertex::Phase];
        targets.push_back(moving->getVertex(index));
    }
    targets.push_back(targets.front());

    std::vector<VertexValueDelta> changes;
    for (Vertex* target : targets) {
        const auto delta = VertexValueEdit::prepareOffset(
                *target, Vertex::Phase, -0.5, { 0.f, 1.9999f });
        REQUIRE(delta.has_value());
        REQUIRE(VertexValueEdit::apply(*target, *delta));
        changes.push_back(*delta);
    }
    detector.setCurrentSelection(mesh.get(), targets);
    REQUIRE_FALSE(detector.validate());

    for (size_t index = changes.size(); index > 0; --index) {
        REQUIRE(VertexValueEdit::apply(*targets[index - 1], changes[index - 1].inverse()));
    }
    REQUIRE(detector.validate());
    for (int index = 0; index < (int) VertCube::numVerts; ++index) {
        REQUIRE(moving->getVertex(index)->values[Vertex::Phase] == before[(size_t) index]);
        REQUIRE(moving->getVertex(index)->owners.contains(moving));
    }
}
