#pragma once

#include <memory>
#include <optional>
#include <vector>

#include "PointOverlayPresentation.h"
#include "SelectionOverlayPresentation.h"

namespace PencilPathPresentation {

struct State {
    std::shared_ptr<const PointOverlayPresentation::Points> path;
    Vertex2 current;

    bool operator==(const State& other) const;
};

struct Style {
    Color tail { 0.5f, 0.6f, 1.f };
    Color body { 1.f, 0.71f, 0.1f };
};

struct Frame {
    std::shared_ptr<const PointOverlayPresentation::Points> path;
    std::optional<ViewportPresentation::Line> tail;
    float lineWidth { 1.f };
};

ViewportPresentation::Line tail(const Vertex2& last, const Vertex2& current);
float inheritedLineWidth(const std::optional<SelectionOverlayPresentation::FinalSelection>& selection,
                         float fallback = 1.f);
std::shared_ptr<const PointOverlayPresentation::Points> capturePath(const std::vector<Vertex2>& path);
std::shared_ptr<const PointOverlayPresentation::Points> projectPath(
        const PointOverlayPresentation::Points& path, const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom);
Frame frame(const State& state, std::shared_ptr<const PointOverlayPresentation::Points> projectedPath,
            const ViewportGeometry::Bounds& bounds, const ZoomRect& zoom, float inheritedWidth);

}
