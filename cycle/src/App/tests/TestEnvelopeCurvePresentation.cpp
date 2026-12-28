#include <array>
#include <cmath>


#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>


#include <Util/CommonEnums.h>

#include "Support/Envelope2DRecipeOracle.h"
#include "../../UI/Presentation/EnvelopeCurvePresentation.h"

namespace {

namespace Presentation = EnvelopeCurvePresentation;
using Catch::Approx;

void requireOracle(const CurvePresentation::Product& actual, const Envelope2DRecipeOracle::Frame& expected) {
    REQUIRE(actual.baseY == expected.baseY);
    REQUIRE(actual.baseAlpha == expected.baseAlpha);
    REQUIRE(actual.positions.size() == expected.positions.size());
    for (size_t i = 0; i < expected.positions.size(); ++i) {
        CAPTURE(i);
        REQUIRE(actual.positions[i].x == Approx(expected.positions[i].x).margin(0.00001f));
        REQUIRE(actual.positions[i].y == Approx(expected.positions[i].y).margin(0.00001f));
        REQUIRE(actual.positions[i].c == expected.positions[i].c);
    }
}

}

TEST_CASE("Envelope presentation preserves the guarded source start independently of the generic Panel2D section",
          "[cycle][envelope][presentation][guard]") {
    for (int zero : { 0, 1, 4, 5, 8, 19 }) {
        const auto section = Presentation::sourceSection(20, zero);
        REQUIRE(section.start == juce::jmax(0, zero - 4));
        REQUIRE(section.size == 20 - section.start);
    }
    REQUIRE(Presentation::sourceSection(0, 0).size == 0);
    REQUIRE(Presentation::sourceSection(4, 20).size == 0);

}

TEST_CASE("Envelope single-strip recipe matches the frozen pre-extraction stream in active and bipolar states",
          "[cycle][envelope][presentation][frozen-oracle]") {
    alignas(64) float x[] { -30, -20, -10, 0, 20, 40, 60, 80, 100, 120, 140 };
    alignas(64) float y[] { 25, 75, 25, 25, 75, 25, 50, 75, 25, 75, 25 };
    alignas(64) float alpha[] { 0.1f, 0.2f, 0.3f, 0.4f, 0.35f, 0.3f, 0.25f, 0.2f, 0.15f, 0.1f, 0.05f };
    const BufferXY xy { Buffer<float>(x, 11), Buffer<float>(y, 11) };
    const ViewportGeometry::Bounds bounds { 100, 100 };
    const std::array<Presentation::LoopPoints, 5> loops {
        Presentation::LoopPoints { 0.25f, 0.75f }, { -1.f, 0.75f }, { -1.f, -1.f },
        { 0.f, 1.f }, { 0.25f, 0.25f }
    };
    for (const bool active : { false, true }) {
        for (const bool bipolar : { false, true }) {
            for (const auto points : loops) {
                for (const float end : { 0.1f, 0.65f, 1.1f, 1.4f }) {
                    CAPTURE(active, bipolar, points.loopStart, points.sustain, end);
                    const auto colours = Presentation::colours(points, end, active);
                    const auto segments = CurvePresentation::scaleSegments(colours, bounds, {});
                    const auto actual = CurvePresentation::segmentedCurve(xy, { alpha, 11 }, 50.f, bipolar, segments);
                    const auto expected = Envelope2DRecipeOracle::frame(
                            xy, { alpha, 11 }, points.loopStart * 100, points.sustain * 100,
                            end * 100, 50.f, bipolar, active, points.loopStart >= 0);
                    requireOracle(actual, expected);
                }
            }
        }
    }
}

TEST_CASE("Envelope release clipping and sustain interpolation remain one original stream rather than joined fills",
          "[cycle][envelope][presentation][sustain][clip]") {
    alignas(64) float x[] { 0, 40, 80, 120 };
    alignas(64) float y[] { 20, 60, 20, 60 };
    alignas(64) float alpha[] { 0.125f, 0.25f, 0.375f, 0.5f };
    const BufferXY xy { { x, 4 }, { y, 4 } };
    auto segments = Presentation::colours({ 0.25f, 0.65f }, 1.f, true);
    segments = CurvePresentation::scaleSegments(segments, { 100, 100 }, {});
    const auto actual = CurvePresentation::segmentedCurve(xy, { alpha, 4 }, 50.f, false, segments);
    REQUIRE(actual.positions.size() == 8);
    REQUIRE(actual.positions[0].x == -5.f);
    REQUIRE(actual.positions[0].c == Color(0.5f, 0.71f, 1.f, 0.125f));
    REQUIRE(actual.positions[2].x == 25.f);
    REQUIRE(actual.positions[3].x == Approx(25.0001f));
    REQUIRE(actual.positions[3].c == Color(0.6f, 0.45f, 0.25f, 0.125f));
    // There is deliberately no old-colour point at the sustain coordinate.
    REQUIRE(actual.positions[5].x == Approx(65.0001f));
    REQUIRE(actual.positions[5].c == Color(0.5f, 0.2f, 0.25f, 0.25f));
    REQUIRE(actual.positions.back().x == 100.f);
    REQUIRE(actual.positions.back().y == 40.f);
    REQUIRE(actual.baseAlpha == Approx(0.15f));

    const auto inactive = Presentation::colours({}, 1.f, false);
    REQUIRE(inactive.initialColour.alpha() == 0.45f);
    REQUIRE(inactive.stops[0].colour.alpha() == 0.45f);
    REQUIRE(inactive.stops[1].colour.alpha() == 0.45f);
}

TEST_CASE("Envelope navigation past both colour changes selects release safely with the original lead-in alpha",
          "[cycle][envelope][presentation][release][bounds]") {
    alignas(64) float x[] { -30, -20, -10, 0, 20, 40 };
    alignas(64) float y[] { 25, 75, 25, 75, 25, 75 };
    alignas(64) float alpha[] { 0.125f, 0.25f, 0.375f, 0.5f, 0.625f, 0.75f };
    const BufferXY xy { { x, 6 }, { y, 6 } };
    for (const float sustain : { -40.f, 25.f }) {
        const CurvePresentation::ColouredSegments segments {
            Color(0.5f, 0.71f, 1.f, 0.75f),
            { { -50.f, Color(0.6f, 0.45f, 0.25f), true }, { sustain, Color(0.5f, 0.2f, 0.25f), false } }, 30.f
        };
        const auto actual = CurvePresentation::segmentedCurve(xy, { alpha, 6 }, 50.f, true, segments);
        const auto expected = Envelope2DRecipeOracle::frame(xy, { alpha, 6 }, -50, sustain, 30, 50, true, true);
        const Color initial = sustain < 0 ? Color(0.5f, 0.2f, 0.25f, 0.125f) : Color(0.6f, 0.45f, 0.25f, 0.125f);
        REQUIRE(actual.positions.front().c == initial);
        requireOracle(actual, expected);
    }
}

TEST_CASE("Envelope grid and release tint retain original world math and production-pixel bounds",
          "[cycle][envelope][presentation][grid][background]") {
    REQUIRE_FALSE(Presentation::horizontalGrid(false));
    const auto grid = Presentation::horizontalGrid(true);
    REQUIRE(grid->major.empty());
    REQUIRE(grid->minor.size() == 16);
    float level = 1.f;
    for (float value : grid->minor) {
        level *= 0.5f;
        const float original = logf(30.f * level + 1.f) / logf(31.f);
        REQUIRE(value == Approx(original).margin(0.000001f));
    }
    ZoomRect zoom;
    zoom.w = 1.25f;
    const auto tint = Presentation::background({ 640, 160, 3, 3, 2 }, zoom);
    REQUIRE(tint.has_value());
    REQUIRE(tint->x1 == Approx(509.2f));
    REQUIRE(tint->x2 == 637.f);
    REQUIRE(tint->y1 == 158.f);
    REQUIRE(tint->y2 == 2.f);
    REQUIRE(tint->colour == Color(0.17f, 0.1f, 0.14f, 0.3f));
    zoom.w = 0.5f;
    REQUIRE_FALSE(Presentation::background({ 640, 160, 3, 3, 2 }, zoom));
    const auto viewport = Presentation::viewport();
    REQUIRE(viewport.verticalPadding == 2);
    REQUIRE(viewport.paddingLeft == 3);
    REQUIRE(viewport.paddingRight == 3);
    REQUIRE(viewport.grid.timeRelevant);
    REQUIRE_FALSE(viewport.zoomAnchors.right);
    REQUIRE(viewport.initialZoom.xMaximum == juce::MathConstants<float>::sqrt2);
}

TEST_CASE("Envelope restored narrow ranges use the full original wave extent without changing horizontal view",
          "[cycle][envelope][presentation][initial-view]") {
    alignas(64) float wave[] { 0.45f, 0.475f, 0.5f, 0.525f, 0.5f };
    auto zoom = Presentation::viewport().initialZoom;
    zoom.x = 0.2f;
    zoom.w = 0.4f;
    REQUIRE(ViewportGeometry::contractToRange(zoom, { wave, 5 }));
    REQUIRE(zoom.x == 0.2f);
    REQUIRE(zoom.w == 0.4f);
    REQUIRE(zoom.y == Approx(0.46f));
    REQUIRE(zoom.h == Approx(0.105f));
    // The first guard sample is part of the fit, even if it is not in the selected drawing section.
    REQUIRE(zoom.h > 0.07f);
    const ViewportGeometry::Bounds bounds { 640, 160, 3, 3, 2 };
    REQUIRE(ViewportGeometry::scaleY(0.5f, bounds, zoom) == Approx(61.42857f));
    const auto tint = Presentation::background(bounds, zoom);
    REQUIRE_FALSE(tint);
}

TEST_CASE("Envelope duration scale retains tempo arithmetic, precision thresholds and the original top placement",
          "[cycle][envelope][presentation][duration]") {
    REQUIRE(Presentation::durationSeconds(8.f, false, 1.f, 0.25f) == 8.f);
    REQUIRE(Presentation::durationSeconds(8.f, false, 2.f, 0.25f) == 2.f);
    REQUIRE(Presentation::durationSeconds(8.f, true, 1.f, 0.25f, 3) == 12.f);
    REQUIRE(Presentation::durationText(0.f) == "0");
    REQUIRE(Presentation::durationText(0.001f) == "0.00100");
    REQUIRE(Presentation::durationText(0.25f) == "0.25");
    REQUIRE(Presentation::durationText(1.f) == "1.0");
    REQUIRE(Presentation::durationText(2.49f) == "2.5");
    REQUIRE(Presentation::durationText(2.6f) == "3");
    const auto small = Presentation::durationStyle(ScaleSizes::ScaleSmall);
    REQUIRE(small.height == 7.4f);
    REQUIRE(small.topOffset == 1.5f);
    REQUIRE(small.brightness == 0.45f);
    const auto large = Presentation::durationStyle(ScaleSizes::ScaleLarge);
    REQUIRE(large.height == 16.f);
    REQUIRE(large.topOffset == -3.f);
    REQUIRE(large.brightness == 0.78f);
    REQUIRE(Presentation::durationPosition(0.25f, { 640, 160, 3, 3, 2 }, {}, ScaleSizes::ScaleMed)
            == juce::Point<float>(162.5f, 0.f));
}
