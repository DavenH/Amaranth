#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/SelectionOverlayPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>

TEST_CASE("Selection overlay retains original pass gates edge endpoints grip placement and viewport reprojection",
          "[selection-overlay][presentation][original]") {
    namespace Presentation = SelectionOverlayPresentation;
    auto selected = std::make_shared<PointOverlayPresentation::Points>();
    selected->x = { 0.2f, 0.7f };
    selected->y = { 0.3f, 0.8f };
    Presentation::State state;
    state.selectedWorld = selected;
    state.mouseOver = true;
    state.highlightedEdge = 1;
    state.marquee = juce::Rectangle<float>(15.f, 16.f, 25.f, 30.f);
    const ViewportGeometry::Bounds bounds { 200, 100 };
    const ZoomRect zoom;
    const auto frame = Presentation::project(state, bounds, zoom, { 32.f, 32.f });
    REQUIRE(frame.finalSelection);
    REQUIRE(frame.marquee);
    const auto& final = *frame.finalSelection;
    REQUIRE(final.box.fill.x1 == 30.f);
    REQUIRE(final.box.fill.y1 == 10.f);
    REQUIRE(final.box.fill.x2 == 150.f);
    REQUIRE(final.box.fill.y2 == 80.f);
    REQUIRE(final.box.fill.colour == Color(0.4f, 0.4f, 0.4f, 0.25f));
    REQUIRE(final.box.outline == Color(0.6f));
    REQUIRE(final.box.lineWidth == 2.f);
    REQUIRE(final.highlightedEdge);
    REQUIRE(final.highlightedEdge->y1 == 80.f);
    REQUIRE(final.highlightedEdge->y2 == 80.f);
    REQUIRE(final.highlightedEdge->colour == Color(0.9f));
    REQUIRE(final.grip.colour == Color(0.9f));
    REQUIRE(final.grip.bounds == juce::Rectangle<float>(78.f, 33.f, 32.f, 32.f));
    REQUIRE(frame.marquee->fill.colour == Color(1.f, 0.7f, 0.15f, 0.23f));
    REQUIRE(frame.marquee->outline == Color(1.f, 0.7f, 0.15f, 0.45f));
    REQUIRE(frame.marquee->lineWidth == 1.f);

    Presentation::PixelCorners transformed;
    transformed.bounds = bounds;
    transformed.zoom = zoom;
    const float coordinates[] { 170.f, 10.f, 170.f, 80.f, 30.f, 80.f, 30.f, 10.f };
    for (int index = 0; index < 4; ++index) {
        transformed.points[index].x = coordinates[index * 2];
        transformed.points[index].y = coordinates[index * 2 + 1];
    }
    state.transformedCorners = transformed;
    const auto inverted = Presentation::project(state, bounds, zoom, { 32.f, 32.f });
    REQUIRE(inverted.finalSelection->box.fill.x1 == 170.f);
    REQUIRE(inverted.finalSelection->box.fill.x2 == 30.f);
    const auto resized = Presentation::project(state, { 300, 100 }, zoom, { 32.f, 32.f });
    REQUIRE(resized.finalSelection->box.fill.x1 == 50.f);
    REQUIRE(resized.finalSelection->box.fill.x2 == 220.f);
    REQUIRE(state.selectedWorld == selected);

    state.mouseOver = false;
    const auto outside = Presentation::project(state, bounds, zoom, { 32.f, 32.f });
    REQUIRE_FALSE(outside.finalSelection);
    REQUIRE(outside.marquee);
    state.marquee.reset();
    REQUIRE_FALSE(Presentation::project(state, bounds, zoom, { 32.f, 32.f }).marquee);

    // C1 can retain its cached box until the next explicit resize callback,
    // even after a plain selection/creation leaves one selected point.
    auto single = std::make_shared<PointOverlayPresentation::Points>();
    single->x = { 0.2f };
    single->y = { 0.3f };
    state.selectedWorld = single;
    state.mouseOver = true;
    REQUIRE(Presentation::project(state, bounds, zoom, { 32.f, 32.f }).finalSelection);
    state.transformedCorners.reset();
    REQUIRE_FALSE(Presentation::project(state, bounds, zoom, { 32.f, 32.f }).finalSelection);
    state.transformedCorners = transformed;
    state.selectedWorld = std::make_shared<PointOverlayPresentation::Points>();
    REQUIRE_FALSE(Presentation::project(state, bounds, zoom, { 32.f, 32.f }).finalSelection);
}

TEST_CASE("Selection cursor preserves handle and box precedence with original atlas hotspots",
          "[selection-overlay][cursor][original]") {
    using namespace SelectionCursorPresentation;
    Facts facts { 2, true, true, true, true };
    REQUIRE(resolve(facts) == Kind::HResize);
    facts.highlightedEdge = 4;
    REQUIRE(resolve(facts) == Kind::Move);
    facts.highlightedEdge = 5;
    REQUIRE(resolve(facts) == Kind::DraggingHand);
    facts.highlightedEdge = -1;
    REQUIRE(resolve(facts) == Kind::BoxSubtract);
    facts.command = false;
    REQUIRE(resolve(facts) == Kind::BoxAdd);
    facts.shift = false;
    REQUIRE(resolve(facts) == Kind::Cross);
    facts.boxing = false;
    REQUIRE(resolve(facts) == Kind::VResize);
    REQUIRE(sprite(Kind::Cross)->atlas == juce::Rectangle<int>(0, 48, 24, 24));
    REQUIRE(sprite(Kind::BoxAdd)->atlas == juce::Rectangle<int>(120, 144, 24, 24));
    REQUIRE(sprite(Kind::BoxSubtract)->atlas == juce::Rectangle<int>(96, 144, 24, 24));
    REQUIRE(sprite(Kind::BoxSubtract)->hotspot == juce::Point<int>(11, 11));
    REQUIRE_FALSE(sprite(Kind::Move));
}
