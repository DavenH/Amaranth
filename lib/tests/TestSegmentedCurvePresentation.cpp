#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "UI/Presentation/CurvePresentation.h"

TEST_CASE("Numeric segment projection transforms only stop coordinates and opacity without changing source facts",
          "[curve][presentation][segments][projection]") {
    const CurvePresentation::ColouredSegments source {
        Color(0.2f, 0.4f, 0.6f, 0.75f),
        { { 0.25f, Color(0.6f, 0.4f, 0.2f, 0.5f), true },
          { 0.75f, Color(0.4f, 0.2f, 0.6f, 0.5f), false } }, 1.1f
    };
    const ViewportGeometry::Bounds bounds { 640, 160, 3, 3, 2 };
    const ZoomRect zoom(0.1f, 0.2f, 0.5f, 0.8f);
    const auto projected = CurvePresentation::scaleSegments(source, bounds, zoom, 0.6f);
    REQUIRE(projected.stops[0].x == Catch::Approx(193.2f));
    REQUIRE(projected.stops[1].x == Catch::Approx(827.2f));
    REQUIRE(*projected.clipEnd == 1271.f);
    REQUIRE(projected.initialColour.alpha() == Catch::Approx(0.45f));
    REQUIRE(projected.stops[0].keepBefore);
    REQUIRE_FALSE(projected.stops[1].keepBefore);
    REQUIRE(source.stops[0].x == 0.25f);
    REQUIRE(source.initialColour.alpha() == 0.75f);
    REQUIRE(source == source);
    auto changed = source;
    changed.stops[1].keepBefore = true;
    REQUIRE_FALSE(changed == source);
}

TEST_CASE("An unsegmented numeric strip retains its left guard, terminal interpolation and strict baseline crossings",
          "[curve][presentation][segments][geometry]") {
    alignas(64) float x[] { -20, -10, 0, 20, 40, 60 };
    alignas(64) float y[] { 20, 20, 80, 20, 50, 80 };
    alignas(64) float alpha[] { 0.1f, 0.2f, 0.3f, 0.4f, 0.5f, 0.6f };
    const BufferXY xy { { x, 6 }, { y, 6 } };
    const Color colour(0.2f, 0.4f, 0.6f, 0.75f);
    const CurvePresentation::ColouredSegments segments { colour, {}, 50.f };
    const auto product = CurvePresentation::segmentedCurve(xy, { alpha, 6 }, 50.f, true, segments);
    REQUIRE(product.positions.size() == 8);
    REQUIRE(product.positions.front().x == -15.f);
    REQUIRE(product.positions.front().c.alpha() == 0.1f);
    REQUIRE(product.positions[1].x == -10.f);
    REQUIRE(product.positions[2].x == -5.f);
    REQUIRE(product.positions[2].y == 50.f);
    REQUIRE(product.positions[4].x == 10.f);
    REQUIRE(product.positions.back().x == 50.f);
    REQUIRE(product.positions.back().y == 65.f);
    REQUIRE(product.baseAlpha == Catch::Approx(0.15f));
}

TEST_CASE("Numeric segment transitions retain inclusive boundaries and the mature interpolation endpoint behavior",
          "[curve][presentation][segments][endpoints]") {
    alignas(64) float x[] { 0.f, 2.f };
    alignas(64) float y[] { 20.f, 80.f };
    alignas(64) float alpha[] { 0.25f, 0.125f };
    const Color first(0.2f, 0.4f, 0.6f);
    const Color second(0.6f, 0.4f, 0.2f);
    const CurvePresentation::ColouredSegments segments { first, { { 1.f, second, false } }, 1.f };
    const auto product = CurvePresentation::segmentedCurve({ { x, 2 }, { y, 2 } }, { alpha, 2 }, 100.f, false, segments);
    REQUIRE(product.positions.size() == 4);
    REQUIRE(product.positions[2].x == Catch::Approx(1.0001f));
    // Resampling::lerp intentionally treats coordinate 1 as its right endpoint.
    REQUIRE(product.positions[2].y == 80.f);
    REQUIRE(product.positions.back().x == 1.f);
    REQUIRE(product.positions.back().y == 80.f);
    REQUIRE(product.positions.back().c == second.withAlpha(0.25f));
    REQUIRE(CurvePresentation::segmentedCurve({}, {}, 100.f, false, segments).positions.empty());
    const auto single = CurvePresentation::segmentedCurve({ { x, 1 }, { y, 1 } }, { alpha, 1 }, 100.f, false, segments);
    REQUIRE(single.positions.size() == 2);
    REQUIRE(single.positions.front().x == -5.f);
    REQUIRE(single.positions.back().x == 0.f);
}
