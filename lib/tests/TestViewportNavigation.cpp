#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "UI/Presentation/ViewportNavigation.h"

TEST_CASE("Viewport wheel policy preserves direction axis smooth steps and caller zoom ratio", "[viewport][navigation]") {
    using namespace ViewportNavigation;
    const auto horizontal = wheelAction(0.2f, false, false, false);
    REQUIRE(horizontal.kind == WheelKind::ZoomIn);
    REQUIRE_FALSE(horizontal.vertical);
    REQUIRE(horizontal.ratio == ViewportGeometry::defaultZoomRatio);
    const auto vertical = wheelAction(-0.2f, false, false, true);
    REQUIRE(vertical.kind == WheelKind::ZoomOut);
    REQUIRE(vertical.vertical);
    REQUIRE(vertical.ratio == horizontal.ratio);
    REQUIRE(wheelAction(0, false, false, true).kind == WheelKind::None);
    const auto smooth = wheelAction(0.01f, true, false, true, 8.f);
    REQUIRE(smooth.kind == WheelKind::ZoomIn);
    REQUIRE(smooth.vertical);
    REQUIRE(smooth.ratio == Catch::Approx(2.f));
    REQUIRE(wheelAction(0.2f, false, false, false, 8.f).ratio == 8.f);
}

TEST_CASE("Shift wheel keeps original fixed pan sign and double precision operation order", "[viewport][navigation]") {
    ZoomRect zoom(0.123456f, 0, 0.4378123f, 1);
    for (float delta : { 0.001f, 0.7f, -0.001f, -0.7f, 0.f }) {
        CAPTURE(delta);
        const auto action = ViewportNavigation::wheelAction(delta, true, true, true);
        REQUIRE(action.kind == ViewportNavigation::WheelKind::Pan);
        REQUIRE(action.panFraction == 0.05 * (delta > 0 ? 1 : -1));
        const float original = float(zoom.x + zoom.w * 0.05 * (delta > 0 ? 1 : -1));
        REQUIRE(ViewportNavigation::panStart(zoom, action) == original);
        zoom.x = original;
    }
}
