#include <App/Settings.h>
#include <Inter/PencilInteraction.h>
#include <UI/Presentation/CurvePresentation.h>
#include <Util/CycleEnums.h>

#include "FlatPointAuthoredView.h"

namespace CycleQt {

FlatPointAuthoredView::FlatPointAuthoredView(Settings& settings, PreparedMeshSelection& cache,
        SelectionGesture& selection, const Dimensions& dimensions, juce::Range<float> phaseLimits) :
        settings  (settings)
    ,   cache     (cache)
    ,   selection (selection)
    ,   view      (cache, selection, dimensions, phaseLimits) {
}

bool FlatPointAuthoredView::adoptGeometry(const Rasterization::SnapshotView& snapshot, bool bindingChanged) {
    const bool previewed = previewGeometry.has_value();
    previewGeometry.reset();
    if (!bindingChanged && !previewed && &snapshot.intercepts() == &cache.snapshot().intercepts()) {
        return false;
    }
    cache.copyGeometry(snapshot, {});
    ++current.geometryRevision;
    return true;
}

bool FlatPointAuthoredView::preparePreviewGeometry(const MeshLibrary::LayerTarget& target, Mesh* mesh,
        const Rasterization::SnapshotView& snapshot, const Publication& facts) {
    if (!previewGeometry || !previewGeometry->matches(target, mesh, snapshot, {})) {
        previewGeometry = cache.prepareGeometry(target, mesh, snapshot, {});
        if (!previewGeometry->geometry) {
            previewGeometry.reset();
            return false;
        }
        ++current.geometryRevision;
    }
    publishPreviewSelection(facts);
    return true;
}

void FlatPointAuthoredView::publishPreviewSelection(const Publication& facts) {
    auto selected = std::make_shared<PointOverlayPresentation::Selection>();
    selected->selected = cache.selectedWorld();
    const auto& hit = cache.current();
    selected->current = PointOverlayPresentation::currentPoint(previewGeometry->snapshot.intercepts(),
            previewGeometry->viewable, hit.interceptIndex, hit.freeIndex, false);
    current.geometry = previewGeometry->geometry;
    current.selection = std::move(selected);
    current.selectionOverlay = std::make_shared<SelectionOverlayPresentation::State>(
            selection.overlay(cache.logicalWorld(), view.highlightedEdge(), view.isMouseOver()));
    ++current.selectionRevision;
    metadata(facts);
}

bool FlatPointAuthoredView::supportsAction(PointListInteraction::SelectorAction action) {
    return action == PointListInteraction::SelectorAction::Select
            || action == PointListInteraction::SelectorAction::Create
            || action == PointListInteraction::SelectorAction::Reshape
            || action == PointListInteraction::SelectorAction::BoxSelect
            || action == PointListInteraction::SelectorAction::DragCorner
            || action == PointListInteraction::SelectorAction::ClearSelection;
}

bool FlatPointAuthoredView::editingAvailable(bool right) const {
    const bool selectWithRight = settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1;
    if (!view.context()) {
        return true;
    }
    auto input = *view.context();
    input.pointer.leftButtonDown = !right;
    input.pointer.rightButtonDown = right;
    input.pointer.middleButtonDown = false;
    if (current.tool == Tools::Pencil) {
        return PencilInteraction::action(input.pointer.leftButtonDown, input.pointer.rightButtonDown,
                selectWithRight) != PencilInteraction::Action::Idle;
    }
    return supportsAction(view.action(input, selectWithRight));
}

void FlatPointAuthoredView::metadata(const Publication& facts) {
    current.valid = facts.admitted;
    current.editing = facts.token != 0;
    current.gestureToken = facts.token;
    current.tool = facts.tool;
    current.pencilPath = facts.pencilPath;
    current.pointSizeScale = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    current.visible = PointOverlayPresentation::visible(
            settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0, view.isMouseOver());
    current.nearCurve = view.isNearCurve();
    current.outlineWidth = CurvePresentation::outlineWidth(current.nearCurve);
    current.cursorKind = view.cursor(current.tool == Tools::Selector || current.tool == Tools::Axe,
            current.tool == Tools::Selector, selection.boxing(), current.tool);
    const bool available = current.valid && (current.tool == Tools::Selector || current.tool == Tools::Pencil);
    current.leftEditingAvailable = available && editingAvailable(false);
    current.rightEditingAvailable = available && editingAvailable(true);
}

void FlatPointAuthoredView::publishSelection(const Publication& facts, bool coordinates) {
    if (previewGeometry && !facts.admitted) {
        publishPreviewSelection(facts);
        return;
    }
    if (coordinates && cache.mesh() != nullptr) {
        cache.copySelectionCoordinates(true);
    }
    current.geometry = cache.geometry();
    current.selection = cache.publication(facts.admitted);
    current.selectionOverlay = std::make_shared<SelectionOverlayPresentation::State>(
            selection.overlay(cache.logicalWorld(), view.highlightedEdge(), view.isMouseOver()));
    ++current.selectionRevision;
    metadata(facts);
}

void FlatPointAuthoredView::beginPointer() { view.beginPointer(); }
void FlatPointAuthoredView::position(const Context& context) { view.position(context); }
bool FlatPointAuthoredView::locate(const Context& context, const MorphPosition& interactionMorph) {
    return view.locate(context, interactionMorph);
}
PointListInteraction::SelectorAction FlatPointAuthoredView::action(const Context& context, bool selectWithRight) const {
    return view.action(context, selectWithRight);
}

SelectionGesture::Context FlatPointAuthoredView::groupContext(const Context& context) const {
    return MeshSelectionView::selectionContext(context, view.pointer().world, context.snapModifiers.isAltDown());
}

bool FlatPointAuthoredView::hover(const Context& context, const MorphPosition& interactionMorph,
                                  const Publication& facts) {
    view.beginPointer();
    if (!facts.admitted || facts.token != 0) {
        return false;
    }
    view.hover(context, interactionMorph);
    publishSelection(facts, false);
    return true;
}

void FlatPointAuthoredView::leave(const Publication& facts) {
    view.leave();
    publishSelection(facts, false);
}

void FlatPointAuthoredView::refreshBox() { view.refreshBox(); }
void FlatPointAuthoredView::resetBox() { view.resetBox(); }
void FlatPointAuthoredView::clearBinding() {
    previewGeometry.reset();
    view.clearBinding();
}

void FlatPointAuthoredView::directViewChanged(const Context& context, const Publication& facts) {
    view.directViewChanged(context);
    publishSelection(facts, false);
}

void FlatPointAuthoredView::notifyingViewChanged(const Context& context, const Publication& facts) {
    view.notifyingViewChanged(context);
    publishSelection(facts, false);
}

}
