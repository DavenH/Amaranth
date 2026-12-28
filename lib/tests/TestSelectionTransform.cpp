#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Inter/SelectionTransform.h>

namespace {

using SelectionViewport = MeshSelectionGeometry::Viewport;

// Frozen numeric doDragCorner recipe from before extraction. Toolkit reads are
// literal facts; this oracle does not call the new frame or position methods.
Vertex2 originalPosition(int handle, bool centred, Vertex2 origin, Vertex2 start, Vertex2 current,
        juce::Rectangle<int> box, const SelectionViewport& viewport, const SelectionTransform::Pivots& pivots) {
    Vertex2 displacement = current - start;
    float factor = 1.f;
    float pivot {};
    if (handle != 4) {
        displacement.x /= viewport.zoom.w;
        displacement.y /= viewport.zoom.h;
    }
    if (handle == 0 || handle == 2) {
        const float width = box.getWidth() / float(viewport.bounds.width);
        factor = handle == 0 ? 1.f - displacement.x / width : 1.f + displacement.x / width;
        pivot = pivots[centred ? 4 : (handle == 0 ? 2 : 0)].x;
    } else if (handle == 1 || handle == 3) {
        const float height = (viewport.bounds.height - box.getHeight()) / float(viewport.bounds.height) - 1.f;
        factor = handle == 1 ? 1.f + displacement.y / height : 1.f - displacement.y / height;
        pivot = pivots[centred ? 4 : (handle == 1 ? 1 : 3)].y;
        if (fabsf(factor) < 0.001f) {
            factor = factor < 0.f ? -0.001f : 0.001f;
        }
    }
    if (handle == 4) {
        origin.x += displacement.x;
        origin.y += displacement.y;
    } else if (handle == 0 || handle == 2) {
        origin.x = (origin.x - pivot) * factor + pivot;
    } else {
        origin.y = (origin.y - pivot) * factor + pivot;
    }
    if (handle == 0 || handle == 2 || handle == 4) {
        origin.x = juce::jlimit(0.f, 1.f, origin.x);
    }
    if (handle == 1 || handle == 3 || handle == 4) {
        origin.y = juce::jlimit(0.f, 1.f, origin.y);
    }
    return origin;
}

}

TEST_CASE("Selection affine blocks preserve original ordered arithmetic and sparse limits",
          "[interaction][selection-transform][original-parity]") {
    const SelectionViewport viewport { { 600, 260, 6, 4, 5 }, ZoomRect(0.13f, 0.07f, 0.75f, 0.8f), 600, 260 };
    const std::vector<SelectionTransform::PivotPoint> points {
        { { 0.0525f, 0.5f }, true }, { { 0.211775f, 0.51152f }, true },
        { { 0.289729f, 0.239631f }, true }, { { 0.8f, 0.9f }, false }
    };
    const auto pivots = SelectionTransform::pivots(points);
    REQUIRE(pivots[0].x == 0.0525f);
    REQUIRE(pivots[2].x == 0.8f);
    REQUIRE(pivots[1].y == 0.9f);
    REQUIRE(pivots[3].y == 0.239631f);
    REQUIRE(pivots[4].x == ((0.0525f + 0.211775f) + 0.289729f) * (1.f / 3.f));
    REQUIRE(pivots[4].y == ((0.5f + 0.51152f) + 0.239631f) * (1.f / 3.f));
    const juce::Rectangle<int> box(17, 32, 170, 92);
    const Vertex2 start(0.21f, 0.4f);
    const Vertex2 current(0.235f, 0.37f);
    std::array<float, 257> x {};
    std::array<float, 257> y {};
    Buffer<float>(x.data(), static_cast<int>(x.size())).ramp(-0.1f, 0.005f);
    Buffer<float>(y.data(), static_cast<int>(y.size())).ramp(1.2f, -0.005f);
    std::array<float, 257> targetX {};
    std::array<float, 257> targetY {};
    BufferXY target;
    target.x = { targetX.data(), static_cast<int>(targetX.size()) };
    target.y = { targetY.data(), static_cast<int>(targetY.size()) };
    for (int handle = 0; handle < 5; ++handle) {
        for (bool centred : { false, true }) {
            CAPTURE(handle, centred);
            const auto frame = SelectionTransform::frame(handle, centred, start, current, box, viewport, pivots);
            REQUIRE(frame.affectedX == (handle == 0 || handle == 2 || handle == 4));
            REQUIRE(frame.affectedY == (handle == 1 || handle == 3 || handle == 4));
            SelectionTransform::apply(frame, { x.data(), static_cast<int>(x.size()) },
                    { y.data(), static_cast<int>(y.size()) }, target, { 0.f, 1.f }, { 0.f, 1.f });
            for (int index = 0; index < static_cast<int>(x.size()); ++index) {
                const Vertex2 origin(x[index], y[index]);
                const auto expected = originalPosition(handle, centred, origin, start, current, box, viewport, pivots);
                const auto sparse = SelectionTransform::position(frame, origin, { 0.f, 1.f }, { 0.f, 1.f });
                CAPTURE(index);
                REQUIRE(targetX[index] == expected.x);
                REQUIRE(targetY[index] == expected.y);
                REQUIRE(sparse.x == expected.x);
                REQUIRE(sparse.y == expected.y);
            }
        }
    }
}

TEST_CASE("Selection edge collapse preserves axis rules and press-time pixel corners",
          "[interaction][selection-transform][corners]") {
    const SelectionViewport viewport { { 256, 256 }, ZoomRect(), 256, 256 };
    const auto pivots = SelectionTransform::pivots({ { { 0.2f, 0.3f }, true }, { { 0.6f, 0.8f }, true } });
    const juce::Rectangle<int> box(32, 48, 64, 64);
    const auto horizontal = SelectionTransform::frame(0, false, { 0.5f, 0.5f }, { 0.75f, 0.5f }, box, viewport, pivots);
    REQUIRE(horizontal.scale == 0.f);
    const auto vertical = SelectionTransform::frame(1, false, { 0.5f, 0.5f }, { 0.5f, 0.75f }, box, viewport, pivots);
    REQUIRE(vertical.scale == 0.001f);
    const auto reversed = SelectionTransform::frame(1, false,
            { 0.5f, 0.5f }, { 0.5f, 0.7500001f }, box, viewport, pivots);
    REQUIRE(reversed.scale == -0.001f);
    const auto constrained = SelectionTransform::position(vertical, { 1.2f, 0.4f }, { 0.f, 1.f }, { 0.1f, 0.7f });
    REQUIRE(constrained.x == 1.2f);
    REQUIRE(constrained.y == 0.7f);
    std::array<Vertex2, 4> origins;
    origins[0] = Vertex2(32.f, 48.f);
    origins[1] = Vertex2(32.f, 112.f);
    origins[2] = Vertex2(96.f, 112.f);
    origins[3] = Vertex2(96.f, 48.f);
    std::array<Vertex2, 4> transformed;
    SelectionTransform::transformCorners(vertical, origins.data(), transformed.data(), transformed.size(), viewport);
    const float pixelPivot = ViewportGeometry::scaleY(vertical.pivot, viewport.bounds, viewport.zoom);
    for (std::size_t index = 0; index < transformed.size(); ++index) {
        REQUIRE(transformed[index].x == origins[index].x);
        REQUIRE(transformed[index].y == juce::jlimit(0.f, 256.f,
                (origins[index].y - pixelPivot) * vertical.scale + pixelPivot));
    }
}

TEST_CASE("Marquee selection accumulates ordered hits and projects immutable coordinates through the original box",
          "[interaction][selection-transform][marquee]") {
    const SelectionViewport viewport { { 100, 100 }, ZoomRect(), 100, 100 };
    const Dimensions dimensions(Vertex::Phase, Vertex::Amp);
    Vertex first(0.2f, 0.8f);
    Vertex second(0.4f, 0.6f);
    Vertex third(0.6f, 0.4f);
    Vertex fourth(0.8f, 0.2f);
    const std::vector<Vertex*> vertices { &first, &second, &third, &fourth };
    std::vector<Vertex*> selected;
    const auto expanded = SelectionTransform::marquee({ 70, 70 }, { 10, 10 });
    REQUIRE(expanded == juce::Rectangle<int>(10, 10, 60, 60));
    REQUIRE(SelectionTransform::marquee({ 10.49f, 20.49f }, { 20.51f, 30.51f })
            == juce::Rectangle<int>(10, 20, 10, 10));
    const auto matches = MeshSelectionGeometry::pointsInBox(vertices, dimensions, viewport, expanded);
    std::vector<Vertex*> hits;
    for (std::size_t index = 0; index < matches.size(); ++index) {
        REQUIRE(matches[index].index == static_cast<int>(index));
        REQUIRE(matches[index].vertex == vertices[index]);
        hits.push_back(matches[index].vertex);
    }
    REQUIRE(hits == std::vector<Vertex*> { &first, &second, &third });
    REQUIRE(SelectionTransform::mergeSelection(selected, hits, false));
    const auto shrunk = SelectionTransform::marquee({ 10, 10 }, { 35, 35 });
    const auto remainingHits = MeshSelectionGeometry::pointsInBox(vertices, dimensions, viewport, shrunk);
    REQUIRE(remainingHits.size() == 1);
    REQUIRE(remainingHits.front().index == 0);
    const std::vector<Vertex*> remaining { remainingHits.front().vertex };
    REQUIRE(remaining == std::vector<Vertex*> { &first });
    REQUIRE_FALSE(SelectionTransform::mergeSelection(selected, remaining, false));
    REQUIRE(selected == hits);
    REQUIRE(SelectionTransform::mergeSelection(selected, remaining, true));
    REQUIRE(selected == std::vector<Vertex*> { &second, &third });
    REQUIRE_FALSE(SelectionTransform::mergeSelection(selected, remaining, true));
    const std::array<float, 2> x { 0.4f, 0.6f };
    const std::array<float, 2> y { 0.6f, 0.4f };
    const auto owning = MeshSelectionGeometry::selectionBox({ x.data(), static_cast<int>(x.size()) },
            { y.data(), static_cast<int>(y.size()) }, viewport);
    const auto borrowed = MeshSelectionGeometry::selectionBox(selected, dimensions, false, viewport);
    REQUIRE(owning.bounds == juce::Rectangle<int>(30, 30, 40, 40));
    REQUIRE(owning.bounds == borrowed.bounds);
    REQUIRE(owning.active);
    REQUIRE(owning.valid);
    for (std::size_t index = 0; index < owning.corners.size(); ++index) {
        REQUIRE(owning.corners[index].x == borrowed.corners[index].x);
        REQUIRE(owning.corners[index].y == borrowed.corners[index].y);
    }
    const auto boundary = MeshSelectionGeometry::pointsInBox(vertices, dimensions, viewport, { 20, 20, 40, 40 });
    REQUIRE(boundary.size() == 2);
    REQUIRE(boundary[0].vertex == &first);
    REQUIRE(boundary[0].index == 0);
    REQUIRE(boundary[1].vertex == &second);
    REQUIRE(boundary[1].index == 1);
}

TEST_CASE("Selection limits use the unclamped proposal against previously prepared free-point phases",
          "[interaction][selection-transform][proposed-phase]") {
    Vertex vertex(0.5f, 0.6f);
    const std::vector<Intercept> intercepts { { 0.2f, 0.3f }, { 0.5f, 0.6f }, { 0.8f, 0.4f } };
    SelectionTransform::Frame frame;
    frame.handle = 4;
    frame.affectedX = true;
    frame.affectedY = true;
    frame.displacement = Vertex2(0.4f, 0.f);
    const auto proposed = SelectionTransform::proposal(frame, { 0.5f, 0.6f });
    const auto previousLimits = MeshSelectionGeometry::adjacentPhaseLimits(
            &vertex, intercepts, Vertex::Phase, 1.f, { 0.f, 1.f });
    REQUIRE(previousLimits.getEnd() == 0.8f - 0.0005f);
    const auto limits = MeshSelectionGeometry::adjacentPhaseLimitsAt(
            &vertex, intercepts, proposed.x, 1.f, { 0.f, 1.f });
    REQUIRE(limits == juce::Range<float>(0.f, 1.f));
    const auto result = SelectionTransform::limitPosition(frame, proposed, limits, { 0.f, 1.f });
    REQUIRE(result.x == proposed.x);
    REQUIRE(result.x > previousLimits.getEnd());
    REQUIRE(vertex.values[Vertex::Phase] == 0.5f);
    const auto otherIntercept = MeshSelectionGeometry::adjacentPhaseLimitsAt(
            &vertex, intercepts, 0.8f, 1.f, { 0.f, 1.f });
    REQUIRE(otherIntercept.getStart() == 0.5f + 0.0005f);
    REQUIRE(otherIntercept.getEnd() == 1.f);
    vertex.values[Vertex::Phase] = proposed.x;
    REQUIRE(MeshSelectionGeometry::adjacentPhaseLimits(
            &vertex, intercepts, Vertex::Phase, 1.f, { 0.f, 1.f }) == limits);
}
