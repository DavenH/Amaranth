#include "SelectionOverlayPresentation.h"

#include "../../Inter/MeshSelectionGeometry.h"

namespace SelectionOverlayPresentation {

InteriorFeedback interiorFeedback() {
    return { "Dismiss with right click (without shift)", IConsole::CriticalPriority,
             "a", MouseUsage(true, false, false, true) };
}

namespace {

bool sameView(const PixelCorners& corners, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    const auto& previous = corners.bounds;
    return previous.width == bounds.width && previous.height == bounds.height
            && previous.paddingLeft == bounds.paddingLeft && previous.paddingRight == bounds.paddingRight
            && previous.verticalPadding == bounds.verticalPadding && corners.zoom == zoom;
}

}

std::optional<std::array<Vertex2, 4>> projectCorners(
        const State& state, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    if (!state.selectedWorld || state.selectedWorld->empty()) {
        return {};
    }
    if (state.transformedCorners && sameView(*state.transformedCorners, bounds, zoom)) {
        return state.transformedCorners->points;
    }
    const auto& points = *state.selectedWorld;
    const auto box = MeshSelectionGeometry::selectionBox(
            { points.x.data(), points.size() }, { points.y.data(), points.size() },
            { bounds, zoom, bounds.width, bounds.height });
    if (!box.active || !box.valid) {
        return {};
    }
    auto corners = box.corners;
    MeshSelectionGeometry::constrainSelectionCorners(corners.data(), corners.size(), bounds.width, bounds.height);
    return corners;
}

bool State::sameGeometry(const State& other) const {
    if (selectedWorld != other.selectedWorld || transformedCorners.has_value() != other.transformedCorners.has_value()) {
        return false;
    }
    return !transformedCorners || (sameView(*transformedCorners, other.transformedCorners->bounds,
                                          other.transformedCorners->zoom)
            && transformedCorners->points == other.transformedCorners->points);
}

bool State::operator==(const State& other) const {
    return sameGeometry(other) && marquee == other.marquee
            && highlightedEdge == other.highlightedEdge && mouseOver == other.mouseOver;
}

juce::Point<float> gripPosition(const Vertex2* corners, std::size_t count) {
    if (count < 4) {
        return {};
    }
    const Vertex2 centre = (corners[0] + corners[1] + corners[2] + corners[3]) * 0.25f;
    return { centre.x - 12.f, centre.y - 12.f };
}

std::optional<FinalSelection> finalSelection(const Vertex2* corners, std::size_t count,
        int highlightedEdge, const juce::Rectangle<float>& gripBounds) {
    if (count < 4) {
        return {};
    }
    FinalSelection result;
    result.box = { { corners[0].x, corners[0].y, corners[2].x, corners[2].y, { 0.4f, 0.4f, 0.4f, 0.25f } },
                   { 0.6f, 0.6f, 0.6f }, 2.f };
    result.grip = { gripBounds, result.box.outline };
    if (highlightedEdge >= 0 && highlightedEdge < 4) {
        const auto& a = corners[static_cast<std::size_t>(highlightedEdge)];
        const auto& b = corners[(static_cast<std::size_t>(highlightedEdge) + 1) % count];
        result.highlightedEdge = ViewportPresentation::Line { a.x, a.y, b.x, b.y, { 0.9f, 0.9f, 0.9f } };
        result.grip.colour = result.highlightedEdge->colour;
    }
    return result;
}

Box marquee(const juce::Rectangle<float>& bounds) {
    return { { bounds.getX(), bounds.getY(), bounds.getRight(), bounds.getBottom(), { 1.f, 0.7f, 0.15f, 0.23f } },
             { 1.f, 0.7f, 0.15f, 0.45f }, 1.f };
}

Frame frame(const State& state, const std::optional<std::array<Vertex2, 4>>& corners, juce::Point<float> gripSize) {
    Frame result;
    if (state.mouseOver && corners) {
        const auto position = gripPosition(corners->data(), corners->size());
        result.finalSelection = finalSelection(corners->data(), corners->size(), state.highlightedEdge,
                { position.x, position.y, gripSize.x, gripSize.y });
    }
    if (state.marquee) {
        result.marquee = marquee(*state.marquee);
    }
    return result;
}

Frame project(const State& state, const ViewportGeometry::Bounds& bounds,
              const ZoomRect& zoom, juce::Point<float> gripSize) {
    return frame(state, projectCorners(state, bounds, zoom), gripSize);
}

}
