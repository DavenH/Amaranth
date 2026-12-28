#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/ViewportNavigation.h>

TEST_CASE("Middle zoom uses the updated width for local X across two world-Y movements",
          "[viewport][middle-zoom]") {
    const ViewportGeometry::Bounds bounds { 128, 128 };
    ZoomRect zoom(0.f, 0.125f, 1.f, 0.5f);
    ViewportNavigation::middleZoom(zoom, bounds, 64, 0.f, 5.f);
    REQUIRE(zoom.w == 0.5f);
    REQUIRE(zoom.x == 0.125f);
    ViewportNavigation::middleZoom(zoom, bounds, 0, 5.f, 7.5f);
    REQUIRE(zoom.w == 0.375f);
    REQUIRE(zoom.x == 0.078125f);
    REQUIRE(zoom.y == 0.125f);
    REQUIRE(zoom.h == 0.5f);
    REQUIRE(zoom.xMinimum == 0.f);
    REQUIRE(zoom.xMaximum == 1.f);
    REQUIRE(zoom.yMinimum == 0.f);
    REQUIRE(zoom.yMaximum == 1.f);
}

TEST_CASE("Middle zoom retains original minimum width and maximum-width origin limits",
          "[viewport][middle-zoom][limits]") {
    const ViewportGeometry::Bounds bounds { 128, 128 };
    ZoomRect minimum;
    ViewportNavigation::middleZoom(minimum, bounds, 0, 0.f, 20.f);
    REQUIRE(minimum.w == 0.001f);
    REQUIRE(minimum.x == 0.f);
    ZoomRect maximum(0.25f, 0.f, 0.5f, 1.f);
    ViewportNavigation::middleZoom(maximum, bounds, 64, 0.f, -20.f);
    REQUIRE(maximum.w == 1.f);
    REQUIRE(maximum.x == 0.f);
}
