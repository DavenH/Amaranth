#include <array>
#include <cmath>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Inter/Mesh2DSelection.h>
#include <Inter/MorphPositioner.h>
#include <UI/Presentation/PointOverlayPresentation.h>
#include <UI/Presentation/DepthLinePresentation.h>

namespace {

using Current = Mesh2DSelection::Current;
using Query = Mesh2DSelection::Query;

// Frozen Interactor2D state assembly before extraction. The existing audited
// geometry core remains the authority for the inner distance/corner algorithms.
Mesh2DSelection::Result originalLocate(const Query& query, const Vertex2& pointer, Current current) {
    const auto previous = current;
    if (query.intercepts.empty() && query.viewable.empty()) {
        current.vertex = MeshSelectionGeometry::closestVertex(query.vertices, query.dimensions, query.morph, pointer).vertex;
        return { current, current.vertex != previous.vertex };
    }
    float distance = 1e7f;
    const int intercept = MeshSelectionGeometry::closestInterceptIndex(query.intercepts, pointer.x);
    int free = -1;
    if (intercept >= 0) {
        distance = fabsf(query.intercepts[intercept].x - pointer.x);
    }
    int index {};
    for (const auto& vertex : query.viewable) {
        if (fabsf(vertex.x - pointer.x) < distance) {
            distance = fabsf(vertex.x - pointer.x);
            free = index;
        }
        ++index;
    }
    current.cube = nullptr;
    if (free != -1) {
        current.vertex = query.viewable[free].vert;
        current.freeIndex = free;
        current.interceptIndex = -1;
    } else if (intercept != -1) {
        current.cube = query.intercepts[intercept].cube;
        if (current.cube == nullptr && intercept > 0) {
            current.cube = query.intercepts[intercept - 1].cube;
        }
        current.freeIndex = -1;
        current.interceptIndex = intercept;
        if (current.cube == nullptr) {
            current.vertex = MeshSelectionGeometry::matchPhase(query.vertices, query.dimensions.x,
                    query.intercepts[current.interceptIndex].x, current.vertex).vertex;
        }
    }
    if (intercept != -1) {
        current.curveIndex = MeshSelectionGeometry::closestInterceptIndex(query.intercepts, pointer.x, query.padding);
    }
    if (current.cube != nullptr) {
        current.vertex = MeshSelectionGeometry::closestCorner(*current.cube, query.dimensions, pointer, query.morph, query.viewport);
    }
    return { current, previous.vertex != current.vertex || previous.cube != current.cube
            || intercept != previous.interceptIndex || free != previous.freeIndex };
}

TEST_CASE("Retired raw and free-point aliases are rejected before storage is dereferenced",
          "[mesh][selection][retired-storage]") {
    auto cube = std::make_unique<VertCube>();
    auto vertex = std::make_unique<Vertex>();
    auto* retiredCube = cube.get();
    auto* retiredVertex = vertex.get();
    const std::vector<Vertex*> attached;
    const std::vector<Intercept> intercepts { { 0.25f, 0.5f, retiredCube } };
    const std::vector<DepthVert> free { { 0.25f, 0.5f, retiredVertex, 1.f } };
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    const MorphPosition morph;
    const MeshSelectionGeometry::Viewport viewport { { 100, 100 }, ZoomRect(0.f, 0.f, 1.f, 1.f), 100, 100 };
    const Mesh2DSelection::Admission admission {
        [retiredCube](VertCube* candidate) { return candidate != retiredCube; },
        [retiredVertex](Vertex* candidate) { return candidate != retiredVertex; }
    };
    cube.reset();
    vertex.reset();
    const auto result = Mesh2DSelection::locate(
            { attached, intercepts, free, dimensions, morph, viewport, 0, admission },
            { 0.25f, 0.5f }, { retiredVertex, retiredCube, 0, 0, 0 });
    REQUIRE(result.current.vertex == nullptr);
    REQUIRE(result.current.cube == nullptr);
    const auto clearedHit = Mesh2DSelection::locate(
            { attached, intercepts, free, dimensions, morph, viewport, 0, admission },
            { 0.25f, 0.5f }, { nullptr, nullptr, 0, -1, 0 });
    REQUIRE(clearedHit.current.vertex == nullptr);
    REQUIRE(clearedHit.current.cube == nullptr);
    REQUIRE(clearedHit.changed);
    REQUIRE(Mesh2DSelection::interceptsInBox(intercepts, morph, viewport, { 0, 0, 100, 100 }, {}, admission).empty());
    DepthLinePresentation::Builder builder;
    const std::vector<ColorPoint> lines { { retiredCube, { 0.f, 0.f }, { 0.5f, 0.5f }, { 1.f, 1.f }, Vertex::Time } };
    const auto prepared = builder.prepare(lines, {}, {}, false, {}, admission.cube);
    REQUIRE(prepared.lines.empty());
    REQUIRE(prepared.points.empty());
}

void requireCurrent(const Current& actual, const Current& expected) {
    REQUIRE(actual.vertex == expected.vertex);
    REQUIRE(actual.cube == expected.cube);
    REQUIRE(actual.interceptIndex == expected.interceptIndex);
    REQUIRE(actual.freeIndex == expected.freeIndex);
    REQUIRE(actual.curveIndex == expected.curveIndex);
}

struct Corners {
    Corners() {
        for (int index = 0; index < VertCube::numVerts; ++index) {
            bool time, red, blue;
            cube.getPoles(index, time, red, blue);
            auto& vertex = vertices[static_cast<std::size_t>(index)];
            vertex.values[Vertex::Time] = time ? 1.f : 0.f;
            vertex.values[Vertex::Red] = red ? 1.f : 0.f;
            vertex.values[Vertex::Blue] = blue ? 1.f : 0.f;
            vertex.values[Vertex::Phase] = 0.1f + float(index) * 0.1f;
            vertex.values[Vertex::Amp] = 0.15f + float(index) * 0.09f;
            vertex.addOwner(&cube);
            cube.lineVerts[index] = &vertex;
            pointers.push_back(&vertex);
        }
    }
    VertCube cube;
    std::array<Vertex, 8> vertices;
    std::vector<Vertex*> pointers;
};

struct Positioner final : MorphPositioner {
    MorphPosition getMorphPosition() override {
        MorphPosition morph(base[0], base[1], base[2]);
        morph.time.setSmoothingActivity(smoothing);
        return morph;
    }
    int getPrimaryDimension() override { return primary; }
    float getValue(int dimension) override { return base[slot(dimension)]; }
    float getDepth(int dimension) override { return depths[slot(dimension)]; }
    float getDistortedTime(int channel) override {
        ++scratchQueries;
        lastChannel = channel;
        return 0.73f;
    }
    static int slot(int dimension) {
        return dimension == Vertex::Time ? 0 : dimension == Vertex::Red ? 1 : 2;
    }
    std::array<float, 3> base { 0.2f, 0.1f, 0.3f };
    std::array<float, 3> depths { 0.4f, 0.6f, 0.f };
    int primary { Vertex::Time };
    int scratchQueries {};
    int lastChannel { -1 };
    bool smoothing { true };
};

}

TEST_CASE("Prepared 2D hits preserve original hidden corner free tie null-cube fallback and raw change facts",
          "[selection][mesh-2d-selection][original]") {
    Corners corners;
    Vertex free(0.51f, 0.8f);
    free.values[Vertex::Time] = 0.4f;
    free.values[Vertex::Red] = 0.2f;
    free.values[Vertex::Blue] = 0.3f;
    auto vertices = corners.pointers;
    vertices.push_back(&free);
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    const MorphPosition morph(0.4f, 0.2f, 0.3f);
    const std::vector<Intercept> intercepts {
        { -0.2f, 0.1f, nullptr }, { 0.25f, 0.3f, &corners.cube },
        { 0.5f, 0.6f, nullptr }, { 0.7f, 0.8f, &corners.cube }, { 1.2f, 0.2f, nullptr }
    };
    const std::vector<DepthVert> viewable { { 0.51f, 0.8f, &free, 0.8f }, { 0.7f, 0.8f, &free, 0.5f } };
    for (const auto viewport : {
            MeshSelectionGeometry::Viewport { { 600, 260, 3, 7, 2 }, {}, 600, 260 },
            MeshSelectionGeometry::Viewport { { 600, 260, 3, 7, 2 }, ZoomRect(0.2f, 0.1f, 0.6f, 0.8f), 1000, 480 } }) {
        const Query query { vertices, intercepts, viewable, dimensions, morph, viewport, 2 };
        Current previous;
        previous.vertex = corners.pointers[0];
        for (const Vertex2 pointer : { Vertex2(-0.2f, 0.2f), Vertex2(0.5f, 0.6f), Vertex2(0.51f, 0.2f),
                                       Vertex2(0.51f, 0.9f), Vertex2(0.7f, 0.8f), Vertex2(1.2f, 0.1f) }) {
            const auto expected = originalLocate(query, pointer, previous);
            const auto actual = Mesh2DSelection::locate(query, pointer, previous);
            requireCurrent(actual.current, expected.current);
            REQUIRE(actual.changed == expected.changed);
            previous = actual.current;
        }
        const auto firstFree = Mesh2DSelection::locate(query, { 0.51f, 0.2f }, {});
        REQUIRE(firstFree.current.vertex == &free);
        REQUIRE(firstFree.current.interceptIndex == -1);
        const auto repeated = Mesh2DSelection::locate(query, { 0.51f, 0.2f }, firstFree.current);
        requireCurrent(repeated.current, firstFree.current);
        REQUIRE(repeated.changed);
        const auto tied = Mesh2DSelection::locate(query, { 0.7f, 0.8f }, {});
        REQUIRE(tied.current.interceptIndex == 3);
        REQUIRE(tied.current.freeIndex == -1);
    }
    const MeshSelectionGeometry::Viewport viewport { { 600, 260, 3, 7, 2 }, {}, 600, 260 };
    const std::vector<Intercept> nullIntercept { { free.values[Vertex::Phase], free.values[Vertex::Amp] } };
    const std::vector<DepthVert> noFree;
    const Query nullQuery { vertices, nullIntercept, noFree, dimensions, morph, viewport, 0 };
    const auto matched = Mesh2DSelection::locate(nullQuery, { 0.51f, 0.2f }, {});
    REQUIRE(matched.current.vertex == &free);
    REQUIRE(matched.current.cube == nullptr);
    const std::vector<Intercept> empty;
    const Query fallback { vertices, empty, noFree, dimensions, morph, viewport, 0 };
    const auto actual = Mesh2DSelection::locate(fallback, { 0.51f, 0.2f }, matched.current);
    const auto expected = originalLocate(fallback, { 0.51f, 0.2f }, matched.current);
    requireCurrent(actual.current, expected.current);
    REQUIRE(actual.changed == expected.changed);
}

TEST_CASE("Raw hidden ranges preserve ownerless durable order alpha recurrence and separate adjusted interaction morph",
          "[selection][mesh-2d-selection][morph][viewable]") {
    Positioner positioner;
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    std::array<Vertex, 5> owned;
    const std::array<std::array<float, 3>, 5> positions {{
        { 0.2f, 0.1f, 0.3f }, { 0.4f, 0.4f, 0.3f }, { 0.6f, 0.7f, 0.3f },
        { 0.19f, 0.2f, 0.3f }, { 0.3f, 0.2f, 0.3f }
    }};
    VertCube owner;
    std::vector<Vertex*> vertices;
    for (std::size_t index = 0; index < owned.size(); ++index) {
        auto& vertex = owned[index];
        vertex.values[Vertex::Time] = positions[index][0];
        vertex.values[Vertex::Red] = positions[index][1];
        vertex.values[Vertex::Blue] = positions[index][2];
        vertex.values[Vertex::Phase] = float(index) * 0.2f;
        vertex.values[Vertex::Amp] = 0.2f + float(index) * 0.1f;
        vertices.push_back(&vertex);
    }
    owned[4].addOwner(&owner);
    const auto ranges = Mesh2DSelection::captureDepthRanges(dimensions, positioner);
    REQUIRE(ranges.size() == 3);
    std::vector<DepthVert> actual;
    Mesh2DSelection::prepareViewable(actual, vertices, dimensions, ranges);
    std::vector<DepthVert> expected;
    for (auto* vertex : vertices) {
        bool contained = true;
        for (const auto& range : ranges) {
            contained &= vertex->values[range.dimension] >= range.base
                    && vertex->values[range.dimension] <= range.base + range.depth;
        }
        if (contained && vertex->getNumOwners() == 0) {
            float alpha = 1.f;
            for (const auto& range : ranges) {
                if (range.depth != 0.f) {
                    alpha *= (vertex->values[range.dimension] - range.base) / range.depth;
                }
                alpha *= alpha;
                alpha = juce::jmax(0.f, 1.f - juce::jmin(1.f, alpha));
            }
            expected.emplace_back(vertex->values[dimensions.x], vertex->values[dimensions.y], vertex, alpha);
        }
    }
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        REQUIRE(actual[index].vert == expected[index].vert);
        REQUIRE(actual[index].x == expected[index].x);
        REQUIRE(actual[index].y == expected[index].y);
        REQUIRE(actual[index].alpha == expected[index].alpha);
    }
    REQUIRE(actual.size() == 3);
    for (bool smoothing : { false, true }) {
        positioner.smoothing = smoothing;
        for (int primary : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            positioner.primary = primary;
            for (bool ignored : { false, true }) {
                for (bool scratches : { false, true }) {
                    CAPTURE(smoothing, primary, ignored, scratches);
                    const int queries = positioner.scratchQueries;
                    const auto morph = Mesh2DSelection::interactionMorph(positioner, ignored, scratches, 2);
                    const bool adjusted = scratches && primary == Vertex::Time;
                    const float target = adjusted ? 0.73f : ignored ? 0.f : positioner.base[0];
                    REQUIRE(morph.time.getCurrentValue() == positioner.base[0]);
                    REQUIRE(morph.time.getPastCurrentValue() == positioner.base[0]);
                    REQUIRE(morph.time.getTargetValue() == target);
                    REQUIRE(float(morph.time) == (smoothing ? positioner.base[0] : target));
                    REQUIRE(float(morph.red) == positioner.base[1]);
                    REQUIRE(float(morph.blue) == positioner.base[2]);
                    REQUIRE(positioner.scratchQueries == queries + int(adjusted));
                }
            }
        }
    }
    positioner.primary = Vertex::Time;
    const int queries = positioner.scratchQueries;
    REQUIRE(float(Mesh2DSelection::interactionMorph(positioner, false, true, std::nullopt).time) == positioner.base[0]);
    REQUIRE(float(Mesh2DSelection::interactionMorph(positioner, false, true, -1).time) == positioner.base[0]);
    REQUIRE(positioner.scratchQueries == queries);
    std::vector<DepthVert> untouched { { 0.1f, 0.2f, &owned[0] } };
    Mesh2DSelection::prepareViewable(untouched, {}, dimensions, ranges);
    REQUIRE(untouched.size() == 1);
    REQUIRE(untouched.front().vert == &owned[0]);
}

TEST_CASE("Selected hidden frames preserve aliases link order and cube-filtered owning point paint",
          "[selection][mesh-2d-selection][point-overlay][links]") {
    Corners corners;
    Vertex free(0.45f, 0.6f);
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
    const MorphPosition rawMorph(0.2f, 0.4f, 0.6f);
    const std::vector<Vertex*> selected { corners.pointers[0], nullptr, corners.pointers[1], &free };
    for (const MeshSelectionGeometry::Links links : { MeshSelectionGeometry::Links {},
            MeshSelectionGeometry::Links { true, false, false }, MeshSelectionGeometry::Links { true, true, true } }) {
        VertCube::ReductionData originalReduction;
        std::vector<Vertex*> expected;
        for (auto* vertex : selected) {
            if (vertex == nullptr) {
                continue;
            }
            auto* cube = vertex->getNumOwners() == 0 ? nullptr
                    : MeshSelectionGeometry::closestOwner(*vertex, rawMorph, false, originalReduction);
            const auto targets = MeshSelectionGeometry::linkedTargets(cube, vertex, dimensions, links);
            expected.insert(expected.end(), targets.begin(), targets.end());
        }
        VertCube::ReductionData reduction;
        std::vector<VertexFrame> frames;
        Mesh2DSelection::prepareSelectedFrames(frames, selected, dimensions, rawMorph, links, false, reduction);
        REQUIRE(frames.size() == expected.size());
        for (std::size_t index = 0; index < frames.size(); ++index) {
            REQUIRE(frames[index].vert == expected[index]);
            REQUIRE(frames[index].origin == Vertex2(expected[index]->values[dimensions.x], expected[index]->values[dimensions.y]));
            REQUIRE(frames[index].lastValid == frames[index].origin);
        }
        if (links.time && links.red && links.blue) {
            REQUIRE(frames.size() == 17);
            REQUIRE(frames[0].vert == frames[8].vert);
        }
    }
    const std::vector<Intercept> intercepts { { -0.2f, 0.3f }, { 0.4f, 0.6f, &corners.cube },
                                             { 0.8f, 0.2f }, { 1.1f, 0.7f, &corners.cube } };
    PointOverlayPresentation::Points points;
    PointOverlayPresentation::copyIntercepts(points, intercepts, true);
    REQUIRE(points.x == std::vector<float> { 0.4f, 1.1f });
    REQUIRE(points.y == std::vector<float> { 0.6f, 0.7f });
    PointOverlayPresentation::copyIntercepts(points, intercepts);
    REQUIRE(points.size() == 4);
}
