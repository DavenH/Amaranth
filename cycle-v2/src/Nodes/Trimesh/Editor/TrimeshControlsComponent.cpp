#include "Nodes/Trimesh/Editor/TrimeshControlsComponent.h"
#include "Graph/NodeParameterMap.h"
#include "Graph/MeshDimensionality.h"

#include <algorithm>
#include <array>
#include <iterator>
#include <utility>

#include "UI/Editors/MorphKeyboardShortcutHelp.h"
#include "UI/Editors/MorphKeyboardShortcuts.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/Editors/PropertyHoverTracker.h"
#include "UI/Editors/PropertyControls.h"

namespace CycleV2 {

TrimeshControlsComponent::TrimeshControlsComponent(TrimeshWidget& targetWidget) :
        widget(targetWidget) {
    setOpaque(false);
    setInterceptsMouseClicks(false, true);
    keyboardShortcutHelp = std::make_unique<MorphKeyboardShortcutHelp>(
            *this,
            "trimesh.morph.shortcuts",
            true);
    propertyHover = std::make_unique<PropertyHoverTracker>(*this, [this](Point<float> position) {
        if (dragTarget != DragTarget::None) {
            return;
        }
        String feedback;
        for (const auto& region : controlHitRegions) {
            if (region.bounds.contains(position) && isControlEnabled(region)
                    && (region.kind == TrimeshExpandedHitRegionKind::VertexParameter
                            || region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain)) {
                feedback = region.parameterId;
                break;
            }
        }
        showPropertyFeedback(feedback);
    });
}

TrimeshControlsComponent::~TrimeshControlsComponent() = default;

void TrimeshControlsComponent::showPropertyFeedback(const String& id) {
    if (widget.propertyFeedbackId() != id) {
        widget.setPropertyFeedback(id);
        if (auto* parent = getParentComponent()) {
            parent->repaint();
        }
    }
}

String TrimeshControlsComponent::tooltipFor(const TrimeshExpandedHitRegion& region) {
    if (region.kind == TrimeshExpandedHitRegionKind::Playhead) {
        return "Drag to move the slice along the " + widget.primaryAxisId() + " axis.";
    }
    if (region.kind == TrimeshExpandedHitRegionKind::OutputScale) {
        return "Drag vertically to change the layer output. Double-click to reset.";
    }
    if (region.kind == TrimeshExpandedHitRegionKind::VertexStep) {
        return "Select the " + region.parameterId + " point on this slice.";
    }
    if (region.kind == TrimeshExpandedHitRegionKind::LinkToggle) {
        return morphAxisLinkTooltip(region.axisValue.substring(0, 1).toUpperCase() + region.axisValue.substring(1),
                NodeParameterMap(node).boolValue("link." + region.axisValue, true));
    }
    const bool vertex = region.kind == TrimeshExpandedHitRegionKind::VertexParameter
            || region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain
            || region.kind == TrimeshExpandedHitRegionKind::VertexGuideAttachment;
    if (vertex && widget.selectedVertexIndexForPanel() < 0) {
        return "Select a curve point to edit its properties.";
    }
    if (vertex && !TrimeshWidget::vertexPropertyActive(region.parameterId,
            NodeParameterMap(node).intValue("dimensionCount", 0))) {
        return "Unavailable in the current Curve morphing mode.";
    }
    if (region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain
            && !widget.hasGuideAttachmentForParameter(region.parameterId)) {
        return "Attach a Guide curve to adjust its gain.";
    }
    if (region.kind == TrimeshExpandedHitRegionKind::VertexGuideAttachment) {
        return "Choose a Guide curve for this component.";
    }
    return TrimeshSidePanelRenderer::propertyTooltip(widget.selectedVertexParameters(), region.parameterId);
}

String TrimeshControlsComponent::getTooltip() {
    const auto position = getMouseXYRelative().toFloat();
    for (const auto& region : controlHitRegions) {
        if (region.bounds.contains(position)) {
            return tooltipFor(region);
        }
    }
    return {};
}

void TrimeshControlsComponent::setDelegate(TrimeshControlsDelegate* nextDelegate) {
    delegate = nextDelegate;
}

void TrimeshControlsComponent::setNode(const Node& nextNode) {
    if (NodeParameterMap(node).intValue("dimensionCount", 0)
            != NodeParameterMap(nextNode).intValue("dimensionCount", 0)) {
        lastHitRegionContentBounds = {};
    }
    if (!keyboardMorphAxis.isEmpty()
            && !MeshDimensionality::inputActive(nextNode, keyboardMorphAxis)) {
        keyboardMorphAxis.clear();
    }
    if (node.id != nextNode.id) {
        keyboardMorphAxis.clear();
    }
    node = nextNode;
    updateHitRegions();
    updateControlEnabledStates();
}

void TrimeshControlsComponent::setContentBounds(Rectangle<float> nextContentBounds) {
    contentBounds = nextContentBounds;
    updateHitRegions();
}

void TrimeshControlsComponent::refreshHitRegions() {
    lastHitRegionContentBounds = {};
    updateHitRegions();
}

void TrimeshControlsComponent::refreshSelectionState() {
    updateControlEnabledStates();
}

int TrimeshControlsComponent::getPrimaryAxisButtonCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::PrimaryAxis);
}

int TrimeshControlsComponent::getMorphSliderCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::MorphControl);
}

int TrimeshControlsComponent::getOutputScaleSliderCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::OutputScale);
}

int TrimeshControlsComponent::getLinkToggleButtonCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::LinkToggle);
}

int TrimeshControlsComponent::getVertexParameterSliderCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::VertexParameter);
}

int TrimeshControlsComponent::getVertexGuideGainKnobCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::VertexGuideGain);
}

int TrimeshControlsComponent::getVertexGuideAttachmentButtonCount() const {
    return countControlRegions(TrimeshExpandedHitRegionKind::VertexGuideAttachment);
}

String TrimeshControlsComponent::focusedMorphAxis() const {
    return keyboardMorphAxis;
}

void TrimeshControlsComponent::paint(Graphics& graphics) {
    const String axis = focusedMorphAxis();
    if (axis.isEmpty()) {
        return;
    }

    const int axisIndex = axis == "yellow" ? 0 : axis == "red" ? 1 : 2;
    const TrimeshLayout layout(contentBounds, MeshDimensionality::dimensions(node).axisCount());
    graphics.setColour(Colour(0xff8793a1).withAlpha(0.42f));
    graphics.drawRoundedRectangle(layout.row(axisIndex).reduced(1.f), 5.f, 1.f);
    paintKeyboardFocusIndicator(graphics, layout.shortcutAnchor());
}

void TrimeshControlsComponent::resized() {
    updateHitRegions();
}

bool TrimeshControlsComponent::keyPressed(const KeyPress& key) {
    const String axis = morphAxisForKeyboardShortcut(key);
    if (axis.isNotEmpty()) {
        return selectMorphControl(axis);
    }
    if (const auto direction = morphAxisNavigationForKeyboardShortcut(key)) {
        return selectAdjacentMorphControl(*direction);
    }
    if (const auto pole = morphPoleForKeyboardShortcut(key)) {
        return setFocusedMorphTo(*pole);
    }
    if (const auto amount = morphStepForKeyboardShortcut(key)) {
        return adjustFocusedMorphBy(*amount);
    }
    if (isMorphLinkKeyboardShortcut(key)) {
        return toggleFocusedMorphLink();
    }
    return false;
}

MorphSpaceLayout TrimeshControlsComponent::morphSpace() const {
    return MorphSpaceLayout(widget.morphDiagramBounds(contentBounds),
            MeshDimensionality::dimensions(node));
}

bool TrimeshControlsComponent::isMorphSpaceAt(Point<float> position) const {
    const auto space = morphSpace();
    return MeshDimensionality::dimensions(node).axisCount() == 3
            ? space.cubeFaceAt(position) >= 0 : space.inputBounds().contains(position);
}

MouseCursor TrimeshControlsComponent::cursorFor(Point<float> position) {
    const auto* region = findControlRegion(position);

    if (region != nullptr) {
        if (region->kind == TrimeshExpandedHitRegionKind::MorphControl
                || region->kind == TrimeshExpandedHitRegionKind::Playhead
                || region->kind == TrimeshExpandedHitRegionKind::VertexParameter) {
            return MouseCursor::LeftRightResizeCursor;
        }
        if (region->kind == TrimeshExpandedHitRegionKind::OutputScale) {
            return MouseCursor::UpDownResizeCursor;
        }
        if (region->kind == TrimeshExpandedHitRegionKind::VertexGuideGain) {
            return widget.hasGuideAttachmentForParameter(region->parameterId)
                    ? MouseCursor::UpDownResizeCursor
                    : MouseCursor::NormalCursor;
        }

        return MouseCursor::PointingHandCursor;
    }

    int vertexIndex {};

    if (widget.findVertexSelectionAt(node, contentBounds, position, vertexIndex)) {
        return MouseCursor::PointingHandCursor;
    }

    return MouseCursor::NormalCursor;
}

void TrimeshControlsComponent::beginPointerInteraction(
        Point<float> position,
        Rectangle<int> screenArea) {
    const auto* region = findControlRegion(position);

    if (region != nullptr) {
        beginControlDrag(*region, position, screenArea);
        return;
    }

    int vertexIndex {};

    if (widget.findVertexSelectionAt(node, contentBounds, position, vertexIndex)
            && delegate != nullptr) {
        delegate->selectTrimeshVertex(vertexIndex);
    }
}

void TrimeshControlsComponent::beginMorphFaceDrag(Point<float> position) {
    if (delegate == nullptr || NodeParameterMap(node).intValue("dimensionCount", 0) != 3) {
        return;
    }
    cubeFace = morphSpace().cubeFaceAt(position);
    if (cubeFace < 0) {
        return;
    }
    constexpr const char* ids[] { "yellow", "red", "blue" };
    cubeDragOrigin = position;
    for (int axis = 0; axis < 3; ++axis) {
        cubeDragInitial[(size_t) axis] = delegate->trimeshMorphControlValue(ids[axis]);
    }
    const auto axes = MorphSpaceLayout::cubeFaceAxes(cubeFace);
    dragTarget = DragTarget::MorphFace;
    delegate->beginTrimeshMorphPairControlEdit({ ids[axes[0]], ids[axes[1]] },
            { cubeDragInitial[(size_t) axes[0]], cubeDragInitial[(size_t) axes[1]] });
}

void TrimeshControlsComponent::beginMorphSpaceDrag(Point<float> position) {
    const int count = MeshDimensionality::dimensions(node).axisCount();
    if (count == 3) {
        beginMorphFaceDrag(position);
        return;
    }
    if (delegate == nullptr || count == 0) {
        return;
    }
    dragTarget = DragTarget::MorphSpace;
    const auto coordinates = morphSpace().reducedCoordinates(position);
    if (count == 1) {
        delegate->beginTrimeshMorphControlEdit("yellow", coordinates.x);
    } else {
        delegate->beginTrimeshMorphPairControlEdit({ "yellow", "red" },
                { delegate->trimeshMorphControlValue("yellow"), delegate->trimeshMorphControlValue("red") });
        delegate->updateTrimeshMorphPairControlEdit(coordinates);
    }
}

void TrimeshControlsComponent::dragReducedMorphSpace(Point<float> position) {
    if (delegate == nullptr) {
        return;
    }
    const auto coordinates = morphSpace().reducedCoordinates(position);
    if (MeshDimensionality::dimensions(node).axisCount() == 1) {
        delegate->updateTrimeshMorphControlEdit(coordinates.x);
    } else {
        delegate->updateTrimeshMorphPairControlEdit(coordinates);
    }
}

void TrimeshControlsComponent::continuePointerInteraction(Point<float> position) {
    dragControl(position);
}

void TrimeshControlsComponent::endPointerInteraction() {
    endControlDrag();
}

void TrimeshControlsComponent::updateHitRegions() {
    const Rectangle<int> nextContentBounds = contentBounds.toNearestInt();

    if (nextContentBounds == lastHitRegionContentBounds && !controlRegions.empty()) {
        updateKeyboardShortcutHint();
        return;
    }

    for (auto& region : controlRegions) {
        removeChildComponent(region.get());
    }

    controlRegions.clear();
    controlHitRegions.clear();
    lastHitRegionContentBounds = nextContentBounds;

    if (node.kind != NodeKind::TrilinearMesh || contentBounds.isEmpty()) {
        updateKeyboardShortcutHint();
        return;
    }

    controlHitRegions = widget.expandedControlHitRegions(
            contentBounds,
            widget.showsOutputScale(),
            widget.outputScaleParameterId(),
            NodeParameterMap(node).intValue("dimensionCount", 0));

    for (const auto& region : controlHitRegions) {
        auto component = std::make_unique<ControlTarget>(*this, region);
        component->setBounds(region.bounds.toNearestInt());
        addAndMakeVisible(component.get());
        controlRegions.push_back(std::move(component));
    }
    updateControlEnabledStates();
    updateKeyboardShortcutHint();
}

int TrimeshControlsComponent::countControlRegions(TrimeshExpandedHitRegionKind kind) const {
    return static_cast<int>(std::count_if(
            controlHitRegions.begin(),
            controlHitRegions.end(),
            [kind](const TrimeshExpandedHitRegion& region) {
                return region.kind == kind;
            }));
}

const TrimeshExpandedHitRegion* TrimeshControlsComponent::findControlRegion(Point<float> position) const {
    const auto found = std::find_if(
            controlHitRegions.begin(),
            controlHitRegions.end(),
            [this, position](const TrimeshExpandedHitRegion& region) {
                return isControlEnabled(region) && region.bounds.contains(position)
                        && (region.kind != TrimeshExpandedHitRegionKind::MorphSpace
                                || isMorphSpaceAt(position));
            });

    if (found == controlHitRegions.end()) {
        return nullptr;
    }

    return &*found;
}

bool TrimeshControlsComponent::isControlEnabled(
        const TrimeshExpandedHitRegion& region) const {
    const bool isVertexControl = region.kind == TrimeshExpandedHitRegionKind::VertexParameter
            || region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain
            || region.kind == TrimeshExpandedHitRegionKind::VertexGuideAttachment;
    if (isVertexControl && widget.selectedVertexIndexForPanel() < 0) {
        return false;
    }
    if (isVertexControl && !TrimeshWidget::vertexPropertyActive(
                region.parameterId, NodeParameterMap(node).intValue("dimensionCount", 0))) {
        return false;
    }

    return region.kind != TrimeshExpandedHitRegionKind::VertexGuideGain
            || widget.hasGuideAttachmentForParameter(region.parameterId);
}

void TrimeshControlsComponent::updateControlEnabledStates() {
    for (size_t i = 0; i < controlRegions.size(); ++i) {
        controlRegions[i]->setEnabled(isControlEnabled(controlHitRegions[i]));
    }
}

void TrimeshControlsComponent::beginControlDrag(
        const TrimeshExpandedHitRegion& region,
        Point<float> position,
        Rectangle<int> screenArea) {
    rememberMorphFocus(region);
    showPropertyFeedback(region.parameterId);
    float value {};

    switch (region.kind) {
        case TrimeshExpandedHitRegionKind::MorphSpace:
            beginMorphSpaceDrag(position);
            break;

        case TrimeshExpandedHitRegionKind::PrimaryAxis:
            if (delegate != nullptr) {
                delegate->setTrimeshPrimaryAxis(region.axisValue);
            }
            break;

        case TrimeshExpandedHitRegionKind::LinkToggle:
            if (delegate != nullptr) {
                delegate->toggleTrimeshLinkAxis(region.axisValue);
            }
            break;

        case TrimeshExpandedHitRegionKind::MorphControl:
            dragTarget = DragTarget::Morph;
            activeParameterId = region.parameterId;

            if (widget.morphValueForParameterAt(contentBounds, activeParameterId, position, value)
                    && delegate != nullptr) {
                delegate->beginTrimeshMorphControlEdit(activeParameterId, value);
            }
            break;

        case TrimeshExpandedHitRegionKind::Playhead:
            dragTarget = DragTarget::Playhead;
            activeParameterId = widget.primaryAxisId();
            if (delegate != nullptr) {
                delegate->beginTrimeshMorphControlEdit(activeParameterId,
                        widget.playheadValueAt(contentBounds, position.x));
            }
            break;

        case TrimeshExpandedHitRegionKind::VertexStep:
            widget.stepVertex(region.parameterId == "previous" ? -1 : 1);
            refreshSelectionState();
            break;

        case TrimeshExpandedHitRegionKind::OutputScale:
            dragTarget = DragTarget::OutputScale;
            activeParameterId = region.parameterId;
            knobDragStartValue = NodeParameterMap(node).floatValue(activeParameterId, 0.5f);
            knobDragStartY = position.y;
            if (delegate != nullptr) {
                delegate->beginTrimeshOutputScaleControlEdit(activeParameterId, knobDragStartValue);
            }
            break;

        case TrimeshExpandedHitRegionKind::VertexParameter:
            dragTarget = DragTarget::VertexParameter;
            activeParameterId = region.parameterId;

            if (widget.vertexParameterValueForParameterAt(contentBounds, activeParameterId, position, value)
                    && delegate != nullptr) {
                delegate->beginTrimeshVertexControlEdit(activeParameterId, value);
            }
            break;

        case TrimeshExpandedHitRegionKind::VertexGuideGain:
            if (!widget.hasGuideAttachmentForParameter(region.parameterId)
                    || !widget.guideGainValueForParameter(
                            region.parameterId,
                            knobDragStartValue)) {
                break;
            }
            dragTarget = DragTarget::VertexGuideGain;
            activeParameterId = region.parameterId;
            knobDragStartY = position.y;
            if (delegate != nullptr) {
                delegate->beginTrimeshVertexControlEdit(
                        activeParameterId,
                        knobDragStartValue);
            }
            break;

        case TrimeshExpandedHitRegionKind::VertexGuideAttachment:
            if (delegate != nullptr) {
                delegate->showTrimeshVertexGuideMenu(region.parameterId, screenArea);
            }
            break;
    }
}

void TrimeshControlsComponent::dragControl(Point<float> position) {
    float value {};

    switch (dragTarget) {
        case DragTarget::MorphSpace:
            dragReducedMorphSpace(position);
            break;

        case DragTarget::MorphFace:
            if (delegate != nullptr) {
                const auto next = morphSpace().dragCubeFace(
                        cubeFace, position - cubeDragOrigin, cubeDragInitial);
                const auto axes = MorphSpaceLayout::cubeFaceAxes(cubeFace);
                delegate->updateTrimeshMorphPairControlEdit(
                        { next[(size_t) axes[0]], next[(size_t) axes[1]] });
            }
            break;

        case DragTarget::Morph:
            if (widget.morphValueForParameterAt(contentBounds, activeParameterId, position, value)
                    && delegate != nullptr) {
                delegate->updateTrimeshMorphControlEdit(value);
            }
            break;

        case DragTarget::Playhead:
            if (delegate != nullptr) {
                delegate->updateTrimeshMorphControlEdit(widget.playheadValueAt(contentBounds, position.x));
            }
            break;

        case DragTarget::VertexParameter:
            if (widget.vertexParameterValueForParameterAt(contentBounds, activeParameterId, position, value)
                    && delegate != nullptr) {
                delegate->updateTrimeshVertexControlEdit(value);
            }
            break;

        case DragTarget::OutputScale:
        case DragTarget::VertexGuideGain:
            value = jlimit(
                    0.f,
                    1.f,
                    knobDragStartValue
                            + (knobDragStartY - position.y) / 120.f);
            if (delegate != nullptr && dragTarget == DragTarget::OutputScale) {
                delegate->updateTrimeshOutputScaleControlEdit(value);
            } else if (delegate != nullptr) {
                delegate->updateTrimeshVertexControlEdit(value);
            }
            break;

        case DragTarget::None:
            break;
    }
}

void TrimeshControlsComponent::endControlDrag() {
    if ((dragTarget == DragTarget::Morph || dragTarget == DragTarget::MorphFace
            || dragTarget == DragTarget::Playhead || dragTarget == DragTarget::MorphSpace) && delegate != nullptr) {
        delegate->endTrimeshMorphControlEdit();
    } else if (dragTarget == DragTarget::OutputScale && delegate != nullptr) {
        delegate->endTrimeshOutputScaleControlEdit();
    } else if ((dragTarget == DragTarget::VertexParameter
            || dragTarget == DragTarget::VertexGuideGain) && delegate != nullptr) {
        delegate->endTrimeshVertexControlEdit();
    }

    dragTarget = DragTarget::None;
    activeParameterId = {};
}

void TrimeshControlsComponent::adjustOutput(const String& id, float value) {
    if (delegate != nullptr) {
        delegate->beginTrimeshOutputScaleControlEdit(id, jlimit(0.f, 1.f, value));
        delegate->endTrimeshOutputScaleControlEdit();
    }
}

bool TrimeshControlsComponent::adjustGuideGainFromKeyboard(
        const TrimeshExpandedHitRegion& region,
        float amount) {
    float value {};
    if (delegate == nullptr
            || !widget.hasGuideAttachmentForParameter(region.parameterId)
            || !widget.guideGainValueForParameter(region.parameterId, value)) {
        return false;
    }

    delegate->beginTrimeshVertexControlEdit(region.parameterId, value);
    delegate->updateTrimeshVertexControlEdit(jlimit(0.f, 1.f, value + amount));
    delegate->endTrimeshVertexControlEdit();
    return true;
}

void TrimeshControlsComponent::rememberMorphFocus(
        const TrimeshExpandedHitRegion& region) {
    String axis;
    if (region.kind == TrimeshExpandedHitRegionKind::Playhead) {
        axis = widget.primaryAxisId();
    } else if (region.kind == TrimeshExpandedHitRegionKind::MorphControl) {
        axis = region.parameterId;
    } else if (region.kind == TrimeshExpandedHitRegionKind::PrimaryAxis
            || region.kind == TrimeshExpandedHitRegionKind::LinkToggle) {
        axis = region.axisValue;
    }
    if (axis.isEmpty() || axis == keyboardMorphAxis) {
        return;
    }
    keyboardMorphAxis = axis;
    updateKeyboardShortcutHint();
    repaint();
}

bool TrimeshControlsComponent::selectMorphControl(const String& axis) {
    for (size_t index = 0; index < controlRegions.size(); ++index) {
        const auto& region = controlHitRegions[index];
        if (region.kind != TrimeshExpandedHitRegionKind::MorphControl
                || region.parameterId != axis) {
            continue;
        }
        keyboardMorphAxis = axis;
        updateKeyboardShortcutHint();
        repaint();
        return true;
    }
    return false;
}

bool TrimeshControlsComponent::selectAdjacentMorphControl(int direction) {
    const std::array<String, 3> axes {
            String("yellow"),
            String("red"),
            String("blue")
    };
    const auto current = std::find(axes.begin(), axes.end(), focusedMorphAxis());
    const int currentIndex = current == axes.end()
            ? (direction < 0 ? static_cast<int>(axes.size()) : -1)
            : static_cast<int>(std::distance(axes.begin(), current));
    for (int index = currentIndex + direction; index >= 0 && index < 3; index += direction) {
        if (selectMorphControl(axes[(size_t) index])) {
            return true;
        }
    }
    return current != axes.end();
}

bool TrimeshControlsComponent::setFocusedMorphTo(float value) {
    const String axis = focusedMorphAxis();
    if (axis.isEmpty() || delegate == nullptr) {
        return false;
    }
    delegate->beginTrimeshMorphControlEdit(axis, value);
    delegate->endTrimeshMorphControlEdit();
    return true;
}

bool TrimeshControlsComponent::adjustFocusedMorphBy(float amount) {
    const String axis = focusedMorphAxis();
    if (axis.isEmpty() || delegate == nullptr) {
        return false;
    }
    const float value = delegate->trimeshMorphControlValue(axis);
    return setFocusedMorphTo(jlimit(0.f, 1.f, value + amount));
}

bool TrimeshControlsComponent::toggleFocusedMorphLink() {
    const String axis = focusedMorphAxis();
    if (axis.isEmpty() || delegate == nullptr) {
        return false;
    }
    delegate->toggleTrimeshLinkAxis(axis);
    return true;
}

void TrimeshControlsComponent::updateKeyboardShortcutHint() {
    const String axis = focusedMorphAxis();
    if (axis.isEmpty()
            || node.kind != NodeKind::TrilinearMesh
            || contentBounds.isEmpty()) {
        keyboardShortcutHelp->hide();
        return;
    }

    const TrimeshLayout layout(contentBounds, MeshDimensionality::dimensions(node).axisCount());
    keyboardShortcutHelp->setAnchorBounds(layout.shortcutAnchor());
}

}
