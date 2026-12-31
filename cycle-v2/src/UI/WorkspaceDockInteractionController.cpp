#include "UI/WorkspaceDockInteractionController.h"

#include <utility>

namespace CycleV2 {

WorkspaceDockInteractionController::WorkspaceDockInteractionController(
        GraphCommandDispatcher& commandsToUse,
        const NodeGraph& graphToUse,
        Settings& settingsToUse,
        SignalProbeCanvasState& probeStateToUse,
        GuideCurveShelfState& guideStateToUse,
        String& statusMessageToUse,
        WorkspaceDockInteractionCallbacks callbacksToUse) :
        commands(commandsToUse)
    ,   graph(graphToUse)
    ,   settings(settingsToUse)
    ,   probeState(probeStateToUse)
    ,   guideState(guideStateToUse)
    ,   statusMessage(statusMessageToUse)
    ,   callbacks(std::move(callbacksToUse)) {
}

bool WorkspaceDockInteractionController::mouseDown(
        const MouseEvent& event,
        Rectangle<float> workspace) {
    workspaceBounds = workspace;
    return handleGuideControlsDown(event, workspace) || handleGuideTileDown(event, workspace);
}

bool WorkspaceDockInteractionController::keyPressed(
        const KeyPress& key,
        Rectangle<float> workspace) {
    workspaceBounds = workspace;
    return WorkspaceDockKeyboardNavigation::keyPressed(
            key,
            keyboardModel(),
            keyboardLayout(workspace),
            keyboardFocus,
            guideState.offset,
            *this);
}

void WorkspaceDockInteractionController::clearEphemeralState() {
    guideState.offset = 0.f;
    guideState.selectedGuideId = {};
    guideState.hoveredGuideId = {};
    guideState.hoveredNodeId = {};
    probeState.selectedProbeId = {};
    probeState.hoveredProbeId = {};
    keyboardFocus = {};
}

WorkspaceDockKeyboardModel WorkspaceDockInteractionController::keyboardModel() const {
    WorkspaceDockKeyboardModel model;
    for (const auto& guide : graph.getGuideCurves()) {
        model.guideIds.push_back(guide.id);
    }
    return model;
}

GuideStripLayout WorkspaceDockInteractionController::keyboardLayout(
        Rectangle<float> workspace) const {
    return WorkspaceDock::guideStrip(workspace, (int) graph.getGuideCurves().size());
}

void WorkspaceDockInteractionController::focusGuides(Rectangle<float> workspace) {
    keyboardFocus = {};
    keyPressed(KeyPress(KeyPress::tabKey), workspace);
}

bool WorkspaceDockInteractionController::handleGuideControlsDown(
        const MouseEvent& event,
        Rectangle<float> workspace) {
    if (keyboardLayout(workspace).add.contains(event.position)) {
        keyboardFocus = { WorkspaceDockFocusTarget::GuideAdd, {} };
        const String guideId = createGuideFromKeyboard();
        if (guideId.isNotEmpty()) {
            keyboardFocus = { WorkspaceDockFocusTarget::GuideTile, guideId };
        }
        callbacks.repaint();
        return true;
    }
    return false;
}

bool WorkspaceDockInteractionController::handleGuideTileDown(
        const MouseEvent& event,
        Rectangle<float> workspace) {
    const String guideId = GuideCurveShelf::guideAt(event.position, graph, workspace, guideState);
    if (guideId.isNotEmpty()) {
        keyboardFocus = { WorkspaceDockFocusTarget::GuideTile, guideId };
        guideState.selectedGuideId = guideState.selectedGuideId == guideId ? String() : guideId;
        if (event.getNumberOfClicks() >= 2) {
            guideState.selectedGuideId = guideId;
            callbacks.openGuideEditor(guideId);
        }
        callbacks.repaint();
        return true;
    }
    return false;
}

String WorkspaceDockInteractionController::createGuideFromKeyboard() {
    const GraphEditResult result = commands.createGuideCurve();
    if (!result.succeeded()) {
        return {};
    }

    guideState.selectedGuideId = result.nodeId;
    guideState.offset = keyboardLayout(workspaceBounds).maximumOffset;
    statusMessage = "Guide Curve created";
    return result.nodeId;
}

void WorkspaceDockInteractionController::selectGuideFromKeyboard(
        const String& guideId,
        bool openEditor) {
    guideState.selectedGuideId = guideId;
    if (openEditor) {
        callbacks.openGuideEditor(guideId);
    }
}

void WorkspaceDockInteractionController::removeGuideFromKeyboard(const String& guideId) {
    callbacks.requestGuideDeletion(guideId);
}

void WorkspaceDockInteractionController::setProbeRefreshMode(ProbeRefreshMode mode) {
    probeState.refreshMode = mode;
    settings.getGlobalSetting(AppSettings::ProbeEditRefreshPolicy) =
            probeState.refreshMode == ProbeRefreshMode::LiveLatest ? 1 : 0;
    callbacks.repaint();
}

void WorkspaceDockInteractionController::repaintDockFromKeyboard() {
    callbacks.repaint();
}

}
