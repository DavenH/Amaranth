#include <utility>

#include "PencilPathPresentation.h"

namespace PencilPathPresentation {

bool State::operator==(const State& other) const {
    return path == other.path && current == other.current;
}

ViewportPresentation::Line tail(const Vertex2& last, const Vertex2& current) {
    return { last.x, last.y, current.x, current.y, Style().tail };
}

float inheritedLineWidth(const std::optional<SelectionOverlayPresentation::FinalSelection>& selection, float fallback) {
    return selection ? (selection->highlightedEdge ? selection->highlightWidth : selection->box.lineWidth) : fallback;
}

std::shared_ptr<const PointOverlayPresentation::Points> capturePath(const std::vector<Vertex2>& path) {
    auto prepared = std::make_shared<PointOverlayPresentation::Points>();
    prepared->x.reserve(path.size());
    prepared->y.reserve(path.size());
    for (const auto& point : path) {
        prepared->x.push_back(point.x);
        prepared->y.push_back(point.y);
    }
    return prepared;
}

std::shared_ptr<const PointOverlayPresentation::Points> projectPath(
        const PointOverlayPresentation::Points& path, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom) {
    auto projected = std::make_shared<PointOverlayPresentation::Points>(path);
    const auto buffers = projected->buffers();
    ViewportGeometry::scaleX(buffers.x, bounds, zoom);
    ViewportGeometry::scaleY(buffers.y, bounds, zoom);
    return projected;
}

Frame frame(const State& state, std::shared_ptr<const PointOverlayPresentation::Points> projectedPath,
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom, float inheritedWidth) {
    Frame result;
    result.path = std::move(projectedPath);
    result.lineWidth = inheritedWidth;
    if (result.path && !result.path->empty() && state.path && !state.path->empty()) {
        result.tail = tail({ ViewportGeometry::scaleX(state.path->x.back(), bounds, zoom),
                            ViewportGeometry::scaleY(state.path->y.back(), bounds, zoom) },
                { ViewportGeometry::scaleX(state.current.x, bounds, zoom),
                  ViewportGeometry::scaleY(state.current.y, bounds, zoom) });
    }
    return result;
}

}
