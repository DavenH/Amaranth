#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/PencilPathPresentation.h>
#include <UI/Presentation/SelectionCursorPresentation.h>

TEST_CASE("Pencil path presentation retains raw tail smoothed body inherited width and original cursor facts",
          "[pencil-path][presentation][original]") {
    namespace Presentation = PencilPathPresentation;
    auto path = std::make_shared<PointOverlayPresentation::Points>();
    path->x = { 0.25f, 0.5f, 0.75f };
    path->y = { 0.25f, 0.75f, 0.5f };
    Presentation::State state { path, { 0.875f, 0.125f } };
    const ViewportGeometry::Bounds bounds { 200, 100 };
    const ZoomRect zoom;
    const auto projected = Presentation::projectPath(*path, bounds, zoom);
    const auto frame = Presentation::frame(state, projected, bounds, zoom, 2.f);
    REQUIRE(projected->x == std::vector<float> { 50.f, 100.f, 150.f });
    REQUIRE(projected->y == std::vector<float> { 75.f, 25.f, 50.f });
    REQUIRE(path->x == std::vector<float> { 0.25f, 0.5f, 0.75f });
    REQUIRE(frame.path == projected);
    REQUIRE(frame.tail);
    REQUIRE(frame.tail->x1 == 150.f);
    REQUIRE(frame.tail->y1 == 50.f);
    REQUIRE(frame.tail->x2 == 175.f);
    REQUIRE(frame.tail->y2 == 87.5f);
    REQUIRE(frame.tail->colour == Color(0.5f, 0.6f, 1.f));
    REQUIRE(Presentation::Style().body == Color(1.f, 0.71f, 0.1f));
    REQUIRE(frame.lineWidth == 2.f);
    state.current = { 0.5f, 0.5f };
    const auto movedTail = Presentation::frame(state, projected, bounds, zoom, 1.f);
    REQUIRE(movedTail.path == frame.path);
    REQUIRE(movedTail.tail->x1 == frame.tail->x1);
    REQUIRE(movedTail.tail->x2 == 100.f);
    REQUIRE(movedTail.tail->y2 == 50.f);
    REQUIRE_FALSE(Presentation::frame(state, {}, bounds, zoom, 1.f).tail);

    const Vertex2 corners[] { { 10.f, 10.f }, { 10.f, 80.f }, { 170.f, 80.f }, { 170.f, 10.f } };
    const auto plain = SelectionOverlayPresentation::finalSelection(corners, 4, -1, {});
    const auto highlighted = SelectionOverlayPresentation::finalSelection(corners, 4, 2, {});
    REQUIRE(Presentation::inheritedLineWidth(plain) == 2.f);
    REQUIRE(Presentation::inheritedLineWidth(highlighted) == 1.f);
    REQUIRE(Presentation::inheritedLineWidth({}) == 1.f);

    using Kind = SelectionCursorPresentation::Kind;
    SelectionCursorPresentation::Facts cursor;
    cursor.pencil = true;
    REQUIRE(SelectionCursorPresentation::resolve(cursor) == Kind::Pencil);
    cursor.rightButtonDown = true;
    REQUIRE(SelectionCursorPresentation::resolve(cursor) == Kind::PencilEdit);
    cursor.highlightedEdge = 0;
    REQUIRE(SelectionCursorPresentation::resolve(cursor) == Kind::HResize);
    REQUIRE(SelectionCursorPresentation::sprite(Kind::Pencil)->atlas == juce::Rectangle<int>(24, 48, 24, 24));
    REQUIRE(SelectionCursorPresentation::sprite(Kind::PencilEdit)->atlas == juce::Rectangle<int>(48, 48, 24, 24));
    REQUIRE(SelectionCursorPresentation::sprite(Kind::PencilEdit)->hotspot == juce::Point<int>());
}
