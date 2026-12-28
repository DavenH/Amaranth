#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Curve/Curve.h>
#include <Curve/CurveTableLease.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Inter/CurveReshapeStrategy.h>
#include <Inter/MeshSelectionGeometry.h>

namespace {

struct PreparedCurve {
    PreparedCurve() : rasterizer(nullptr, "ReshapeFramePreparedFx") {
        for (auto& vertex : vertices) {
            vertex.values[Vertex::Curve] = 0.25f;
            points.push_back(&vertex);
        }
        rasterizer.setVertices(&points);
        rasterizer.performUpdate(Update);
    }

    CurveTableLease tables;
    std::array<Vertex, 4> vertices { Vertex(0.08f, 0.2f), Vertex(0.35f, 0.82f),
                                    Vertex(0.72f, 0.38f), Vertex(0.94f, 0.6f) };
    std::vector<Vertex*> points;
    FXRasterizer rasterizer;
};

}

TEST_CASE("Curve reshape follows the gesture direction toward its selected control",
        "[interaction][curve][reshape]") {
    constexpr float controlY = 0.7f;
    constexpr float zoom = 1.f;
    constexpr float dragScale = 1.f;
    constexpr float curveScale = 0.9f;

    const float upwardToward = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.3f, 0.4f, controlY, zoom, dragScale, curveScale);
    const float upwardAway = CurveReshapeStrategy::sharpnessDelta(
            0.8f, 0.8f, 0.9f, controlY, zoom, dragScale, curveScale);
    const float downwardToward = CurveReshapeStrategy::sharpnessDelta(
            0.9f, 0.9f, 0.8f, controlY, zoom, dragScale, curveScale);
    const float downwardAway = CurveReshapeStrategy::sharpnessDelta(
            0.4f, 0.4f, 0.3f, controlY, zoom, dragScale, curveScale);

    REQUIRE(upwardToward > 0.f);
    REQUIRE(upwardAway < 0.f);
    REQUIRE(downwardToward > 0.f);
    REQUIRE(downwardAway < 0.f);
}

TEST_CASE("Curve reshape reverses and preserves scale", "[interaction][curve][reshape]") {
    const float toward = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.3f, 0.4f, 0.7f, 4.f, 2.f, 0.9f);
    const float reverse = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.4f, 0.3f, 0.7f, 4.f, 2.f, 0.9f);
    const float stationary = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.4f, 0.4f, 0.7f, 4.f, 2.f, 0.9f);

    REQUIRE(toward == Catch::Approx(0.1f));
    REQUIRE(reverse == Catch::Approx(-toward));
    REQUIRE(stationary == 0.f);
}

TEST_CASE("Curve reshape keeps sharpening after crossing its selected control",
        "[interaction][curve][reshape]") {
    const float beforeCrossing = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.5f, 0.65f, 0.6f, 1.f, 1.f, 0.9f);
    const float afterCrossing = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.65f, 0.8f, 0.6f, 1.f, 1.f, 0.9f);
    const float reverseAfterCrossing = CurveReshapeStrategy::sharpnessDelta(
            0.3f, 0.8f, 0.7f, 0.6f, 1.f, 1.f, 0.9f);

    REQUIRE(beforeCrossing > 0.f);
    REQUIRE(afterCrossing > 0.f);
    REQUIRE(reverseAfterCrossing < 0.f);
    REQUIRE(CurveReshapeStrategy::applySharpnessDelta(0.95f, afterCrossing) == 1.f);
}

TEST_CASE("Curve reshape clamps retained sharpness", "[interaction][curve][reshape]") {
    REQUIRE(CurveReshapeStrategy::applySharpnessDelta(0.9f, 0.2f) == 1.f);
    REQUIRE(CurveReshapeStrategy::applySharpnessDelta(0.1f, -0.2f) == 0.f);
    REQUIRE(CurveReshapeStrategy::applySharpnessDelta(0.4f, 0.f) == 0.4f);
}

TEST_CASE("Curve reshape does not compensate an axis whose paired vertex moves",
        "[interaction][curve][reshape]") {
    REQUIRE(CurveReshapeStrategy::hiddenDimensionScale(true, 0.5f, 0.f, 1.f) == 1.f);
    REQUIRE(CurveReshapeStrategy::hiddenDimensionScale(false, 0.5f, 0.f, 1.f) == 2.f);
    REQUIRE(CurveReshapeStrategy::hiddenDimensionScale(false, 0.f, 0.f, 1.f) == 1.f);
}

TEST_CASE("Prepared reshape frames preserve current padding and nearest-intercept fallback facts",
          "[interaction][curve][reshape][frame]") {
    PreparedCurve prepared;
    const auto snapshot = prepared.rasterizer.snapshotView();
    const auto& curves = snapshot.curves();
    const auto& intercepts = snapshot.intercepts();
    const int padding = snapshot.paddingSize();
    const auto current = CurveReshapeStrategy::frame(curves, intercepts, 1, padding, 0.08f, 0.3f);
    REQUIRE(current);
    REQUIRE(current->curveIndex == 1 + padding);
    REQUIRE(current->controlY == intercepts[1].y);
    REQUIRE(current->scaleY == curves[1 + padding].tp.scaleY);
    const auto fallback = CurveReshapeStrategy::frame(curves, intercepts, -1, padding, 0.71f, 0.3f);
    REQUIRE(fallback);
    REQUIRE(fallback->curveIndex == 2 + padding);
    REQUIRE(fallback->controlY == 0.3f);
    REQUIRE(fallback->scaleY == curves[2 + padding].tp.scaleY);
    const int afterIntercepts = static_cast<int>(intercepts.size());
    const auto padded = CurveReshapeStrategy::frame(curves, intercepts, afterIntercepts, padding, 0.08f, 0.3f);
    REQUIRE(padded);
    REQUIRE(padded->curveIndex == afterIntercepts + padding);
    REQUIRE(padded->controlY == 0.3f);
    REQUIRE_FALSE(CurveReshapeStrategy::frame(curves, intercepts,
            static_cast<int>(curves.size()), padding, 0.08f, 0.3f));
    REQUIRE_FALSE(CurveReshapeStrategy::frame({}, intercepts, 1, padding, 0.08f, 0.3f));
    REQUIRE_FALSE(CurveReshapeStrategy::frame(curves, {}, -1, padding, 0.08f, 0.3f));
}

TEST_CASE("Curve reshape rereads control height and scale after a successor numeric preparation",
          "[interaction][curve][reshape][frame]") {
    PreparedCurve prepared;
    const auto before = prepared.rasterizer.snapshotView();
    const auto first = CurveReshapeStrategy::frame(before.curves(), before.intercepts(),
            1, before.paddingSize(), 0.35f, 0.82f);
    REQUIRE(first);
    const float firstDelta = CurveReshapeStrategy::sharpnessDelta(0.5f, 0.5f, 0.54f,
            first->controlY, 1.f, 1.f, first->scaleY);
    prepared.vertices[1].values[Vertex::Curve] = CurveReshapeStrategy::applySharpnessDelta(0.25f, firstDelta);
    prepared.vertices[1].values[Vertex::Amp] = 0.42f;
    prepared.rasterizer.performUpdate(Update);
    const auto after = prepared.rasterizer.snapshotView();
    const auto second = CurveReshapeStrategy::frame(after.curves(), after.intercepts(),
            1, after.paddingSize(), 0.35f, 0.42f);
    REQUIRE(second);
    REQUIRE(first->controlY == 0.82f);
    REQUIRE(second->controlY == after.intercepts()[1].y);
    REQUIRE(second->controlY == 0.42f);
    REQUIRE(second->scaleY == after.curves()[1 + after.paddingSize()].tp.scaleY);
    REQUIRE(second->scaleY != first->scaleY);
    const float secondDelta = CurveReshapeStrategy::sharpnessDelta(0.5f, 0.54f, 0.58f,
            second->controlY, 1.f, 1.f, second->scaleY);
    REQUIRE(firstDelta > 0.f);
    REQUIRE(secondDelta < 0.f);
    REQUIRE(prepared.vertices[1].values[Vertex::Curve] > 0.25f);
    const float reshaped = CurveReshapeStrategy::applySharpnessDelta(
            prepared.vertices[1].values[Vertex::Curve], secondDelta);
    REQUIRE(reshaped < prepared.vertices[1].values[Vertex::Curve]);
}

TEST_CASE("Curve reshape ordered packets retain aliases through two movements and exact replay",
          "[interaction][curve][reshape][packet]") {
    Vertex first(0.25f, 0.4f);
    Vertex second(0.75f, 0.6f);
    first.values[Vertex::Curve] = 0.25f;
    second.values[Vertex::Curve] = 0.75f;
    const auto values = [](const Vertex& vertex) {
        std::array<float, Vertex::numElements> result;
        std::copy_n(vertex.values, result.size(), result.begin());
        return result;
    };
    const auto beforeFirst = values(first);
    const auto beforeSecond = values(second);
    const juce::Array<Vertex*> targets { &first, &second, &first };
    const auto one = CurveReshapeStrategy::applyDelta(targets, 0.125f);
    REQUIRE(one);
    REQUIRE(one->writes.size() == 3);
    REQUIRE(one->writes[0].vertex == one->writes[2].vertex);
    REQUIRE(one->writes[0].delta.after == one->writes[2].delta.before);
    REQUIRE(first.values[Vertex::Curve] == 0.5f);
    REQUIRE(second.values[Vertex::Curve] == 0.875f);
    const auto two = CurveReshapeStrategy::applyDelta(targets, 0.25f);
    REQUIRE(two);
    REQUIRE(two->writes.size() == 3);
    REQUIRE(first.values[Vertex::Curve] == 1.f);
    REQUIRE(second.values[Vertex::Curve] == 1.f);
    const auto finalFirst = values(first);
    const auto finalSecond = values(second);
    REQUIRE(two->apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(one->apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(values(first) == beforeFirst);
    REQUIRE(values(second) == beforeSecond);
    REQUIRE(one->apply());
    REQUIRE(two->apply());
    REQUIRE(values(first) == finalFirst);
    REQUIRE(values(second) == finalSecond);
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        if (dimension != Vertex::Curve) {
            REQUIRE(first.values[dimension] == beforeFirst[static_cast<std::size_t>(dimension)]);
            REQUIRE(second.values[dimension] == beforeSecond[static_cast<std::size_t>(dimension)]);
        }
    }
    const auto unchanged = CurveReshapeStrategy::applyDelta(targets, 0.125f);
    REQUIRE(unchanged);
    REQUIRE(unchanged->writes.empty());

    first.values[Vertex::Curve] = 0.25f;
    const auto beforeFailure = values(first);
    REQUIRE_FALSE(CurveReshapeStrategy::applyDelta({ &first, nullptr, &first }, 0.125f));
    REQUIRE(values(first) == beforeFailure);
    second.values[Vertex::Curve] = std::numeric_limits<float>::quiet_NaN();
    REQUIRE_FALSE(CurveReshapeStrategy::applyDelta(targets, 0.125f));
    REQUIRE(values(first) == beforeFailure);
}

TEST_CASE("Curve reshape scale retains the live adjusted corner query and raw hidden-axis factors",
          "[interaction][curve][reshape][hidden]") {
    Mesh mesh("ReshapeScale");
    struct Cleanup {
        Mesh& mesh;
        ~Cleanup() { mesh.destroy(); }
    } cleanup { mesh };
    auto* cube = new VertCube(&mesh);
    mesh.addCube(cube);
    for (int index = 0; index < int(VertCube::numVerts); ++index) {
        bool time;
        bool red;
        bool blue;
        VertCube::getPoles(index, time, red, blue);
        auto* vertex = cube->getVertex(index);
        vertex->values[Vertex::Time] = time ? 0.9f : 0.1f;
        vertex->values[Vertex::Red] = red ? (time ? 0.85f : 0.6f) : (time ? 0.25f : 0.15f);
        vertex->values[Vertex::Blue] = blue ? 0.8f : 0.25f;
        vertex->values[Vertex::Phase] = time ? 0.85f : 0.15f;
        vertex->values[Vertex::Amp] = float(index) * 0.125f;
    }
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    const MeshSelectionGeometry::Viewport viewport { { 600, 260, 0, 0, 0 }, ZoomRect(), 600, 260 };
    const MorphPosition interaction(0.5f, 0.425f, 0.6f);
    const MorphPosition raw(0.23f, 0.5f, 0.65f);
    Vertex* previousCorner = nullptr;
    for (float x : { 0.1f, 0.9f }) {
        const Vertex2 pointer(x, 0.1f);
        auto* near = MeshSelectionGeometry::closestCorner(*cube, dimensions, pointer, interaction, viewport);
        if (previousCorner != nullptr) {
            REQUIRE(near != previousCorner);
        }
        previousCorner = near;
        for (int mask = 0; mask < 8; ++mask) {
            float expected = 1.f;
            std::vector<int> rawReads;
            for (int axis = 0; axis < dimensions.numHidden(); ++axis) {
                const int dimension = dimensions.hidden[static_cast<std::size_t>(axis)];
                const auto* far = cube->getOtherVertexAlong(dimension, near);
                const float position = raw[dimension].getCurrentValue();
                const float distance = std::max(fabsf(position - near->values[dimension]),
                                               fabsf(position - far->values[dimension]));
                const float factor = distance < 0.0001f ? 1.f
                        : fabsf(near->values[dimension] - far->values[dimension]) / distance;
                expected *= (mask & (1 << axis)) != 0 ? 1.f : factor;
            }
            const CurveReshapeStrategy::ScaleContext context {
                dimensions, pointer, interaction, viewport,
                [&](int dimension) {
                    rawReads.push_back(dimension);
                    return raw[dimension].getCurrentValue();
                },
                [&](int dimension) {
                    const auto axis = std::find(dimensions.hidden.begin(), dimensions.hidden.end(), dimension)
                            - dimensions.hidden.begin();
                    return (mask & (1 << axis)) != 0;
                }
            };
            REQUIRE(CurveReshapeStrategy::movementScale(cube, context) == expected);
            REQUIRE(rawReads == dimensions.hidden);
        }
        const Vertex2 otherY(x, 0.95f);
        REQUIRE(MeshSelectionGeometry::closestCorner(*cube, dimensions, otherY, interaction, viewport) == near);
    }
    const Vertex2 pointer(0.5f, 0.5f);
    REQUIRE(CurveReshapeStrategy::movementScale(nullptr,
            { dimensions, pointer, interaction, viewport, {}, {} }) == 1.f);
}
