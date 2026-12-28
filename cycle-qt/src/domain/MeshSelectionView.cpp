#include <Curve/Mesh/Vertex.h>

#include <Util/CommonEnums.h>

#include "MeshSelectionView.h"

namespace CycleQt {
namespace {

MeshSelectionGeometry::Viewport viewport(const PointInteractionContext& context) {
    return { context.bounds, context.zoom, context.bounds.width, context.bounds.height };
}

}

MeshSelectionView::MeshSelectionView(PreparedMeshSelection& cache, SelectionGesture& selection,
        const Dimensions& dimensions, juce::Range<float> phaseLimits) :
        cache       (cache)
    ,   selection   (selection)
    ,   dimensions  (dimensions)
    ,   phaseLimits (phaseLimits) {
}

void MeshSelectionView::beginPointer() { feedback.begin(); }

void MeshSelectionView::position(const Context& context) {
    input = context;
    feedback.world = pointWorldPosition(context, phaseLimits);
    feedback.accept();
}

void MeshSelectionView::retainInput(const Context& context) { input = context; }

bool MeshSelectionView::locate(const Context& context, const MorphPosition& interactionMorph) {
    return cache.locate(feedback.world, viewport(context), interactionMorph);
}

void MeshSelectionView::relocate(const MorphPosition& interactionMorph) {
    if (input) {
        locate(*input, interactionMorph);
    }
}

void MeshSelectionView::inspectHover(const Context& context, bool alt) {
    const auto input = selectionContext(context, feedback.world, alt);
    const auto handle = selection.handle(input);
    highlightedCorner = handle.edge >= 0 ? handle.edge : handle.inside ? PanelState::MoveHandle : -1;
    feedback.accept(handle.edge < 0 && handle.inside);
    nearCurve = MeshSelectionGeometry::curveProximity(cache.snapshot().waveX(), cache.snapshot().waveY(),
            feedback.world, viewport(context), selection.contains(input)).within();
}

bool MeshSelectionView::hover(const Context& context, const MorphPosition& interactionMorph) {
    return hover(context, interactionMorph, context.pointer.modifiers.isAltDown());
}

bool MeshSelectionView::hover(const Context& context, const MorphPosition& interactionMorph, bool alt) {
    mouseOver = true;
    position(context);
    const bool changed = locate(context, interactionMorph);
    inspectHover(context, alt);
    return changed;
}

SelectionGesture::Context MeshSelectionView::selectionContext(const Context& context) const {
    return selectionContext(context, feedback.world, context.pointer.modifiers.isAltDown());
}

SelectionGesture::Context MeshSelectionView::selectionContext(const Context& context, const Vertex2& world, bool alt) {
    return { context.pointer.localPosition, world, viewport(context), context.pointer.modifiers.isCommandDown(), alt };
}

PointListInteraction::SelectorAction MeshSelectionView::action(const Context& context, bool selectWithRight) const {
    return action(context, selectWithRight, selectionContext(context));
}

PointListInteraction::SelectorAction MeshSelectionView::action(const Context& context, bool selectWithRight,
                                                            const SelectionGesture::Context& selectionInput) const {
    const auto* vertex = cache.current().vertex;
    const bool vertexHit = vertex != nullptr && cache.indexOf(cache.current().vertex) >= 0
            && MeshSelectionGeometry::vertexHit({ vertex->values[dimensions.x], vertex->values[dimensions.y] },
                    { context.pointer.localPosition.x, context.pointer.localPosition.y }, viewport(context));
    return PointListInteraction::selectorAction({ context.pointer.leftButtonDown, context.pointer.rightButtonDown,
            context.pointer.middleButtonDown,
            { context.pointer.modifiers.isCommandDown(), context.pointer.modifiers.isShiftDown(),
              context.pointer.modifiers.isAltDown() },
            selectWithRight, false, highlightedCorner >= 0, nearCurve, vertexHit,
            selection.contains(selectionInput) });
}

SelectionCursorPresentation::Kind MeshSelectionView::cursor(
        bool handlesVisible, bool curveVisible, bool boxing, int tool) const {
    const auto keys = input ? input->pointer.modifiers : juce::ModifierKeys {};
    return SelectionCursorPresentation::resolve({ handlesVisible ? highlightedCorner : -1, boxing,
            keys.isShiftDown(), keys.isCommandDown(), curveVisible && nearCurve, tool == Tools::Pencil,
            input && input->pointer.rightButtonDown, false, tool == Tools::Axe });
}

void MeshSelectionView::refreshBox() {
    if (input) {
        selection.refreshBox(selectionContext(*input));
    }
}

void MeshSelectionView::resetBox(Interior interior) {
    selection.resetBox();
    highlightedCorner = -1;
    if (interior == Interior::Clear) {
        feedback.selectionInterior = false;
    }
}

void MeshSelectionView::directViewChanged(const Context& context) {
    if (input) {
        input->bounds = context.bounds;
        input->zoom = context.zoom;
    }
    selection.retagView(viewport(context));
}

void MeshSelectionView::notifyingViewChanged(const Context& context) {
    directViewChanged(context);
    refreshBox();
}

void MeshSelectionView::leave() {
    beginPointer();
    mouseOver = false;
    nearCurve = false;
}

void MeshSelectionView::clearBinding(Interior interior) {
    resetBox(interior);
    nearCurve = false;
}

}
