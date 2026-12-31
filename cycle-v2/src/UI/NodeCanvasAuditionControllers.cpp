#include "UI/NodeCanvas.h"

#include <algorithm>
#include <limits>

namespace CycleV2 {

const GraphPresentationSnapshot* NodeCanvas::performanceWaveformSource() const {
    if (commands.hasActiveEdit()
            || ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown()) {
        return nullptr;
    }
    return &presentation.snapshot();
}

Point<int> NodeCanvas::controllerPosition(Rectangle<int> area, Point<int> size) const {
    // Prefer the lower left, keeping the legend and existing nodes accessible on small canvases.
    const auto target = area.withSize(size.x, size.y).withBottomY(area.getBottom());
    const auto legend = utilityDockLayout().legend;
    const auto available = [&](Rectangle<int> candidate) {
        const auto padded = candidate.toFloat().expanded(8.f);
        if (legend.intersects(padded)) {
            return false;
        }
        const auto world = viewport.toWorld(padded);
        return std::none_of(graph.getNodes().begin(), graph.getNodes().end(),
                [&](const auto& node) { return node.bounds.intersects(world); });
    };
    auto best = target.getPosition();
    int distance = std::numeric_limits<int>::max();
    for (int x = target.getX(); x + size.x <= area.getRight(); x += jmax(1, size.x / 2)) {
        for (int y = target.getY(); y >= area.getY(); y -= jmax(1, size.y / 2)) {
            const int offset = x - target.getX() + target.getY() - y;
            if (offset >= distance) {
                break;
            }
            if (available(target.withPosition(x, y))) {
                best = { x, y };
                distance = offset;
                break;
            }
        }
    }
    return best;
}

bool NodeCanvas::setAuditionControllerValue(int controller, int value) {
    if (!isPositiveAndBelow(controller, 128) || !isPositiveAndBelow(value, 128)) {
        return false;
    }
    if (presentation.previewControllerValue(controller) == value) {
        return true;
    }
    if (!presentation.refreshPreviewControllerValue(
                commands.editingGraph(), document.revision(), controller, value)) {
        return false;
    }
    editorCoordinator.previewResources().refreshControllerPreview(controller);
    refreshProbeDetail();
    requestCanvasRepaint();
    if (comparisonRefreshCallback) {
        comparisonRefreshCallback();
    }
    return true;
}

var NodeCanvas::inspectPreviewControllersForAutomation() const {
    auto* result = new DynamicObject();
    Array<var> values;
    for (const int value : presentation.previewControllerValues()) {
        values.add(value);
    }
    result->setProperty("channel", 1);
    result->setProperty("controllers", values);
    result->setProperty("ephemeral", true);
    result->setProperty("documentRevision", (int64) document.revision());
    result->setProperty("audioPlanRevision", (int64) presentation.audioPlanRevision());
    result->setProperty("compilationCount", (int64) presentation.compilationCount());
    return var(result);
}

}
