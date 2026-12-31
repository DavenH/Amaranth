#include "UI/NodeCanvas.h"

#include <algorithm>

#include "UI/PerformanceKeyboard.h"

namespace CycleV2 {

const GraphPresentationSnapshot* NodeCanvas::performanceWaveformSource() const {
    if (commands.hasActiveEdit()
            || ModifierKeys::getCurrentModifiersRealtime().isAnyMouseButtonDown()) {
        return nullptr;
    }
    return &presentation.snapshot();
}

void NodeCanvas::attachMidiControllers(PerformanceKeyboardPanel& panel) {
    midiControllers = &panel;
    controllerClip.setInterceptsMouseClicks(false, true);
    addAndMakeVisible(controllerClip);
    controllerClip.addAndMakeVisible(panel.controllerNode());
    refreshMidiControllers();
}

void NodeCanvas::refreshMidiControllers() {
    if (midiControllers == nullptr) {
        return;
    }
    if (midiControllers->previewNote() != presentation.previewMidiNote()) {
        midiControllers->setPreviewNote(presentation.previewMidiNote());
    }
    auto mapped = mappedMidiControllers();
    if (!controllerWorldBounds.isEmpty() && midiControllers->mappedControllerNumbers() == mapped) {
        return;
    }
    midiControllers->setMappedControllers(std::move(mapped));
    const auto size = midiControllers->controllerNodeSize();
    if (controllerWorldBounds.isEmpty()) {
        // Place once per patch. Prefer a gap at the lower left, then extend the graph.
        Rectangle<float> area;
        for (const auto& node : graph.getNodes()) {
            area = area.getUnion(node.bounds);
        }
        constexpr float gap = 20.f;
        controllerWorldBounds = { area.getX(), area.getBottom() + gap, size.x, size.y };
        for (float y = area.getBottom() - size.y; y >= area.getY(); y -= size.y * 0.5f) {
            const auto candidate = controllerWorldBounds.withY(y);
            if (std::none_of(graph.getNodes().begin(), graph.getNodes().end(), [&](const Node& node) {
                    return node.bounds.intersects(candidate.expanded(gap));
                })) {
                controllerWorldBounds = candidate;
                break;
            }
        }
    } else {
        controllerWorldBounds.setSize(size.x, size.y);
    }
    layoutMidiControllers();
}

void NodeCanvas::layoutMidiControllers() {
    if (midiControllers == nullptr) {
        return;
    }
    const auto area = WorkspaceDock::editorAvailableBounds(workspaceDockLayout())
            .withBottom(utilityDockLayout().footer.getY()).toNearestInt();
    const auto bounds = viewport.toScreen(controllerWorldBounds).toNearestInt();
    controllerClip.setBounds(area);
    midiControllers->layoutControllers(bounds - area.getPosition(), viewport.getZoom());
    midiControllers->controllerNode().setVisible(bounds.intersects(area)
            && expandedEditorBoundsForOverlay().isEmpty());
}

bool NodeCanvas::controllerNodeAt(Point<float> position) const {
    return controllerClip.getBounds().toFloat().contains(position)
            && viewport.toScreen(controllerWorldBounds).contains(position)
            && expandedEditorBoundsForOverlay().isEmpty();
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
