#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/DepthVert.h>
#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/Vertex.h>
#include <Inter/Dimensions.h>
#include <Inter/PanelState.h>
#include <UI/Presentation/PointOverlayPresentation.h>

namespace {

namespace Presentation = PointOverlayPresentation;

// Frozen Panel::highlightSelectedVerts gathering. The moving frame takes
// precedence over selected storage, and Phase wraps once rather than modulo.
std::vector<Vertex2> originalSelected(const std::vector<Vertex*>& selected,
                                     const std::vector<VertexFrame>& moving,
                                     const Dimensions& dimensions, bool wraps) {
    std::vector<Vertex2> result;
    const int count = static_cast<int>(moving.empty() ? selected.size() : moving.size());
    for (int index = 0; index < count; ++index) {
        const auto& vertex = moving.empty() ? *selected[index] : *moving[index].vert;
        if (vertex.values[Vertex::Amp] < 0.f) {
            continue;
        }
        float values[] { vertex.values[dimensions.x], vertex.values[dimensions.y] };
        const int axes[] { dimensions.x, dimensions.y };
        if (wraps) {
            for (int axis = 0; axis < 2; ++axis) {
                if (values[axis] > 1.f && axes[axis] == Vertex::Phase) {
                    values[axis] -= 1.f;
                }
            }
        }
        result.emplace_back(values[0], values[1]);
    }
    return result;
}

}

TEST_CASE("Authored point gathering retains moving precedence wrapping order and independent viewable positions",
          "[point-overlay][presentation][original]") {
    std::array<Vertex, 3> vertices;
    vertices[0].values[Vertex::Phase] = 2.3f;
    vertices[0].values[Vertex::Amp] = 0.25f;
    vertices[1].values[Vertex::Phase] = 0.2f;
    vertices[1].values[Vertex::Amp] = -0.1f;
    vertices[2].values[Vertex::Phase] = 0.7f;
    vertices[2].values[Vertex::Amp] = 0.8f;
    const std::vector<Vertex*> selected { &vertices[0], &vertices[1], &vertices[2] };
    const std::array<std::vector<VertexFrame>, 2> frames {{
        {}, { { &vertices[2], {} }, { &vertices[0], {} }, { &vertices[1], {} } }
    }};
    Presentation::Points points;
    for (bool wraps : { false, true }) {
        for (const Dimensions dimensions : { Dimensions(Vertex::Phase, Vertex::Amp),
                                              Dimensions(Vertex::Amp, Vertex::Phase) }) {
            for (const auto& moving : frames) {
                const auto expected = originalSelected(selected, moving, dimensions, wraps);
                Presentation::copySelected(points, selected, moving, dimensions, wraps,
                        [](const Vertex& vertex) { return vertex.values[Vertex::Amp] >= 0.f; });
                REQUIRE(points.size() == expected.size());
                for (int index = 0; index < points.size(); ++index) {
                    CAPTURE(index, wraps, dimensions.x);
                    REQUIRE(points.x[index] == expected[index].x);
                    REQUIRE(points.y[index] == expected[index].y);
                }
            }
        }
    }
    const std::vector<DepthVert> viewable { { 0.12f, 0.36f, &vertices[0] }, { 0.4f, 0.6f, &vertices[2] } };
    Presentation::copyViewable(points, viewable);
    REQUIRE(points.x == std::vector<float> { 0.12f, 0.4f });
    REQUIRE(points.y == std::vector<float> { 0.36f, 0.6f });
    Presentation::copySelected(points, {}, {}, Dimensions(Vertex::Phase, Vertex::Amp), true);
    REQUIRE(points.empty());
}

TEST_CASE("Authored overlay preserves original intercept line current lookup point sizes and ordered colours",
          "[point-overlay][presentation][original]") {
    const std::vector<Intercept> intercepts { { 0.1f, 0.2f }, { 0.7f, 0.8f }, { 0.9f, 0.4f } };
    const std::vector<DepthVert> viewable { { 0.3f, 0.6f, nullptr } };
    Presentation::Points points;
    Presentation::copyIntercepts(points, intercepts);
    REQUIRE(points.x == std::vector<float> { 0.1f, 0.7f, 0.9f });
    REQUIRE(points.y == std::vector<float> { 0.2f, 0.8f, 0.4f });
    Presentation::interceptLine(points, intercepts, true);
    REQUIRE(points.x == std::vector<float> { 0.9f - 1.f, 0.1f, 0.7f, 0.9f, 0.1f + 1.f });
    REQUIRE(points.y == std::vector<float> { 0.4f, 0.2f, 0.8f, 0.4f, 0.2f });
    REQUIRE(Presentation::currentPoint(intercepts, viewable, 1, 0, false) == Vertex2(0.7f, 0.8f));
    REQUIRE(Presentation::currentPoint(intercepts, viewable, 1, 0, true) == Vertex2(0.1f, 0.2f));
    REQUIRE(Presentation::currentPoint(intercepts, viewable, -1, 0, true) == Vertex2(0.3f, 0.6f));
    REQUIRE_FALSE(Presentation::currentPoint(intercepts, viewable, 4, -1, false));
    REQUIRE_FALSE(Presentation::currentPoint(intercepts, viewable, -1, -1, false));
    Presentation::interceptLine(points, {}, true);
    REQUIRE(points.empty());

    for (int scale : { 1, 2, 4 }) {
        float white = 2.f;
        float selected = 3.f;
        float black = 5.f;
        float highlight = 7.f;
        for (int remaining = scale; remaining >= 2; remaining /= 2) {
            white += 2.f;
            selected += 2.f;
            black += 3.f;
            highlight += 4.f;
        }
        const auto passes = Presentation::passes(Presentation::sizes(scale, 0.75f));
        const std::array<Presentation::Group, 6> groups {{ Presentation::Group::Current,
            Presentation::Group::Intercepts, Presentation::Group::Intercepts, Presentation::Group::Viewable,
            Presentation::Group::Viewable, Presentation::Group::Selected }};
        const std::array<float, 6> diameters {{ highlight, black, white, black, white, selected }};
        const std::array<Color, 6> colours {{ { 1.f, 0.8f, 0.f }, { 0.f, 0.f, 0.f }, { 1.f, 1.f, 1.f },
            { 0.f, 0.f, 0.f }, { 1.f, 1.f, 1.f }, { 0.8f, 0.f, 0.55f } }};
        for (std::size_t index = 0; index < passes.size(); ++index) {
            REQUIRE(passes[index].group == groups[index]);
            REQUIRE(passes[index].diameter == diameters[index] * 0.75f);
            REQUIRE(passes[index].colour == colours[index]);
        }
    }
    REQUIRE(Presentation::densityScale(1.f) == 0.65f);
    REQUIRE(Presentation::densityScale(1.5f) == 0.75f);
    REQUIRE(Presentation::densityScale(3.f) == 1.f);
    REQUIRE(Presentation::visible(false, false));
    REQUIRE(Presentation::visible(true, true));
    REQUIRE_FALSE(Presentation::visible(true, false));
}
