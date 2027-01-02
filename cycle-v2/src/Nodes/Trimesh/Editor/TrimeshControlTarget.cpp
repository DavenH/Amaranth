#include "Nodes/Trimesh/Editor/TrimeshControlsComponent.h"

#include "Graph/NodeParameterMap.h"
#include "UI/Editors/PropertyControlLookAndFeel.h"
#include "UI/Editors/PropertyControls.h"

namespace CycleV2 {

TrimeshControlsComponent::ControlTarget::ControlTarget(
        TrimeshControlsComponent& targetOwner,
        TrimeshExpandedHitRegion targetRegion) :
        owner   (targetOwner)
    ,   region  (std::move(targetRegion)) {
    setOpaque(false);
    using Kind = TrimeshExpandedHitRegionKind;
    const bool knob = region.kind == Kind::OutputScale || region.kind == Kind::VertexGuideGain;
    const bool horizontal = region.kind == Kind::Playhead || region.kind == Kind::MorphControl
            || region.kind == Kind::VertexParameter;
    setMouseCursor(knob ? MouseCursor::UpDownResizeCursor
            : horizontal ? MouseCursor::LeftRightResizeCursor : MouseCursor::PointingHandCursor);
    if (region.kind == Kind::Playhead || region.kind == Kind::VertexStep) {
        setComponentID("trimesh." + region.parameterId);
        setTitle(region.kind == Kind::Playhead ? String("Scrub primary axis")
                : "Select " + region.parameterId + " vertex");
        setWantsKeyboardFocus(true);
    }
    if (region.kind == TrimeshExpandedHitRegionKind::LinkToggle) {
        setComponentID("trimesh.link." + region.axisValue);
        setTitle("Edit both " + region.axisValue + " poles together");
        setWantsKeyboardFocus(true);
    }
    if (region.kind == TrimeshExpandedHitRegionKind::MorphSpace) {
        setComponentID("trimesh.morphSpace");
        setTitle("Drag in morph space to move its active axes");
        setWantsKeyboardFocus(true);
    }
    if (region.kind == TrimeshExpandedHitRegionKind::MorphControl) {
        setComponentID("trimesh.morph." + region.parameterId);
        setTitle(region.parameterId + " morph");
        setWantsKeyboardFocus(true);
    }
    if (region.kind == TrimeshExpandedHitRegionKind::OutputScale) {
        setComponentID("trimeshEditor." + region.parameterId);
        setWantsKeyboardFocus(true);
        setTitle(region.parameterId == "gain" ? "Output gain" : "Spectral range");
    }
    if (region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain) {
        setComponentID("trimesh.guideGain." + region.parameterId.fromLastOccurrenceOf(
                ".", false, false));
        setTitle("Guide curve gain");
        setWantsKeyboardFocus(true);
    }
    if (region.kind == TrimeshExpandedHitRegionKind::VertexParameter) {
        setComponentID("trimesh.vertex." + region.parameterId.fromLastOccurrenceOf(
                ".", false, false));
        setTitle("Vertex " + region.parameterId.fromLastOccurrenceOf(
                ".", false, false));
    }
    if (region.kind == TrimeshExpandedHitRegionKind::VertexGuideAttachment) {
        setComponentID("trimesh.guide." + region.parameterId.fromLastOccurrenceOf(
                ".", false, false));
        setTitle("Vertex guide curve");
    }
    setName(region.kind == TrimeshExpandedHitRegionKind::OutputScale
            ? "TrimeshOutputScaleTarget"
            : "TrimeshControlTarget");
}

bool TrimeshControlsComponent::ControlTarget::hitTest(int x, int y) {
    return region.kind == TrimeshExpandedHitRegionKind::MorphSpace
            ? owner.isMorphSpaceAt(ownerPosition({ (float) x, (float) y }))
            : Component::hitTest(x, y);
}

String TrimeshControlsComponent::ControlTarget::getTooltip() { return owner.tooltipFor(region); }

namespace {

void paintRailLink(Graphics& g, Rectangle<float> bounds, Colour axis, bool linked, bool hover, bool focus) {
    const auto badge = bounds.withSizeKeepingCentre(24.f, 24.f);
    const auto c = bounds.getCentre();
    g.setColour(hover ? Colour(0xff35404e) : linked ? axis.withAlpha(0.1f) : Colour(0xff1a222c));
    g.fillRoundedRectangle(badge, 4.f);
    g.setColour(focus ? propertyControlFocusColour() : linked ? axis.withAlpha(0.8f) : Colour(0xff455363));
    g.drawRoundedRectangle(badge.reduced(0.5f), 4.f, 1.f);
    g.setColour(linked ? axis : Colour(0xff7b899a));
    g.drawLine(c.x - 5.f, c.y + 5.f, c.x + 5.f, c.y + 5.f, 1.5f);
    for (float x : { c.x - 5.f, c.x + 5.f }) {
        const auto dot = Rectangle<float>(4.5f, 4.5f).withCentre({ x, c.y + 5.f });
        if (!linked && x > c.x) {
            g.setColour(Colour(0xff1a222c));
            g.fillEllipse(dot);
            g.setColour(Colour(0xffbdc9d6));
            g.drawEllipse(dot, 1.3f);
            continue;
        }
        g.setColour(axis);
        g.fillEllipse(dot);
        g.drawArrow({ x, c.y + 1.f, x, c.y - 7.f }, 1.5f, 7.f, 4.f);
    }
}

}

void TrimeshControlsComponent::ControlTarget::paint(Graphics& graphics) {
    if (region.kind != TrimeshExpandedHitRegionKind::LinkToggle && (isMouseOverOrDragging() || hasKeyboardFocus(false))) {
        graphics.setColour(Colours::white.withAlpha(0.06f));
        graphics.fillRoundedRectangle(getLocalBounds().toFloat().reduced(1.f), 4.f);
    }
    if (region.kind == TrimeshExpandedHitRegionKind::LinkToggle) {
        const bool linked = NodeParameterMap(owner.node).boolValue("link." + region.axisValue, true);
        const MorphDimension dimension = region.axisValue == "yellow" ? MorphDimension::Yellow
                : region.axisValue == "red" ? MorphDimension::Red : MorphDimension::Blue;
        const Colour colour = colourForMorphDimension(dimension);
        paintRailLink(graphics, getLocalBounds().toFloat(), colour, linked,
                isMouseOverOrDragging(), hasKeyboardFocus(false));
    }
}

void TrimeshControlsComponent::ControlTarget::mouseEnter(const MouseEvent&) {
    owner.showPropertyFeedback(region.parameterId);
    repaint();
}

void TrimeshControlsComponent::ControlTarget::mouseExit(const MouseEvent&) {
    repaint();
    if (owner.dragTarget == DragTarget::None) {
        owner.showPropertyFeedback({});
    }
}

void TrimeshControlsComponent::ControlTarget::mouseDown(const MouseEvent& event) {
    owner.beginControlDrag(region, ownerPosition(event.position), getScreenBounds());
}

void TrimeshControlsComponent::ControlTarget::mouseDrag(const MouseEvent& event) {
    owner.dragControl(ownerPosition(event.position));
}

void TrimeshControlsComponent::ControlTarget::mouseUp(const MouseEvent&) {
    owner.endControlDrag();
}

void TrimeshControlsComponent::ControlTarget::mouseDoubleClick(const MouseEvent&) {
    if (owner.delegate == nullptr) {
        return;
    }
    if (region.kind == TrimeshExpandedHitRegionKind::OutputScale) {
        if (owner.dragTarget == DragTarget::OutputScale) {
            owner.delegate->updateTrimeshOutputScaleControlEdit(0.5f);
        } else {
            owner.adjustOutput(region.parameterId, 0.5f);
        }
    } else if (region.kind == TrimeshExpandedHitRegionKind::Playhead) {
        if (owner.dragTarget == DragTarget::Playhead) {
            owner.delegate->updateTrimeshMorphControlEdit(0.5f);
        } else {
            owner.rememberMorphFocus(region);
            owner.setFocusedMorphTo(0.5f);
        }
    }
}

bool TrimeshControlsComponent::ControlTarget::keyPressed(const KeyPress& key) {
    if (key.getKeyCode() == KeyPress::spaceKey) {
        return false;
    }
    if ((region.kind == TrimeshExpandedHitRegionKind::VertexGuideGain
            || region.kind == TrimeshExpandedHitRegionKind::OutputScale)
            && (key.getKeyCode() == KeyPress::upKey
                    || key.getKeyCode() == KeyPress::rightKey
                    || key.getKeyCode() == KeyPress::downKey
                    || key.getKeyCode() == KeyPress::leftKey)) {
        const bool increases = key.getKeyCode() == KeyPress::upKey
                || key.getKeyCode() == KeyPress::rightKey;
        if (region.kind == TrimeshExpandedHitRegionKind::OutputScale) {
            const auto value = NodeParameterMap(owner.node).floatValue(region.parameterId, 0.5f);
            owner.adjustOutput(region.parameterId, value + (increases ? 0.01f : -0.01f));
            return true;
        }
        return owner.adjustGuideGainFromKeyboard(region, increases ? 0.01f : -0.01f);
    }
    if (owner.keyPressed(key)) {
        return true;
    }
    if ((region.kind == TrimeshExpandedHitRegionKind::LinkToggle
            || region.kind == TrimeshExpandedHitRegionKind::VertexStep)
            && key.getKeyCode() == KeyPress::returnKey) {
        owner.beginControlDrag(region, region.bounds.getCentre(), getScreenBounds());
        return true;
    }
    return Component::keyPressed(key);
}

void TrimeshControlsComponent::ControlTarget::focusGained(FocusChangeType cause) {
    if (cause == focusChangedByTabKey) {
        owner.rememberMorphFocus(region);
    }
    owner.repaint();
}

void TrimeshControlsComponent::ControlTarget::focusLost(FocusChangeType) {
    owner.repaint();
}

Point<float> TrimeshControlsComponent::ControlTarget::ownerPosition(Point<float> position) const {
    return getBounds().toFloat().getTopLeft() + position;
}

}
