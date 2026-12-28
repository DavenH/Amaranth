#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <App/TimeGraphicSource.h>
#include <Inter/MorphPositioner.h>
#include <Inter/PanelState.h>
#include <UI/Presentation/CurvePresentation.h>
#include <Util/CycleEnums.h>

#include "TimeAuthoredView.h"

namespace CycleQt {
namespace {

const Dimensions dimensions(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);

MeshSelectionGeometry::Viewport viewport(const PointInteractionContext& context) {
    return { context.bounds, context.zoom, context.bounds.width, context.bounds.height };
}

}

TimeAuthoredView::TimeAuthoredView(SingletonRepo& repo, SelectionGesture& selection) :
        library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   positioner (repo.getMorphPosition())
    ,   settings   (repo.get<Settings>("Settings"))
    ,   selection  (selection)
    ,   points     (library, dimensions, false, true) {
}

void TimeAuthoredView::bind(const MeshLibrary::LayerTarget& target, Mesh* mesh) {
    pointer.begin();
    points.bind(target, mesh);
}

void TimeAuthoredView::retire() {
    pointer.begin();
    points.clear();
    discardDisplay();
    nearCurve = false;
    highlightedCorner = -1;
    if (current.geometry || current.valid) {
        current.geometry.reset();
        current.geometryRevision = ++geometrySerial;
    }
    current.valid = false;
}

bool TimeAuthoredView::geometryChanged(const Rasterization::SnapshotView& snapshot, bool bindingChanged) const {
    return bindingChanged || !current.geometry || &points.snapshot().intercepts() != &snapshot.intercepts();
}

std::vector<Mesh2DSelection::DepthRange> TimeAuthoredView::ranges() const {
    return Mesh2DSelection::captureDepthRanges(dimensions, positioner);
}

bool TimeAuthoredView::rangesChanged() const { return points.rangesChanged(ranges()); }

TimeAuthoredView::Product TimeAuthoredView::prepareDisplay(const MeshLibrary::LayerTarget& target, Mesh* mesh,
                                                        const Rasterization::SnapshotView& snapshot) {
    auto paint = current;
    const bool sameBinding = points.mesh() == mesh && library.isCurrentLayerTarget(points.target())
            && points.target().generation == target.generation && points.target().slot == target.slot
            && points.target().group == target.group && points.target().layer == target.layer;
    const bool changed = !sameBinding || geometryChanged(snapshot, false) || rangesChanged();
    if (!changed) {
        discardDisplay();
        return paint;
    }
    const auto depthRanges = ranges();
    if (!displayGeometry || !displayGeometry->matches(target, mesh, snapshot, depthRanges)) {
        displayGeometry = points.prepareGeometry(target, mesh, snapshot, depthRanges);
        ++geometrySerial;
    }
    if (!displayGeometry->geometry) {
        paint.visible = false;
        return paint;
    }
    paint.geometry = displayGeometry->geometry;
    paint.geometryRevision = geometrySerial;
    paint.selection = points.displaySelection(*displayGeometry);
    paint.selectionRevision = ++selectionSerial;
    paint.visible = presentationVisible();
    displayPaint = paint;
    return paint;
}

void TimeAuthoredView::discardDisplay() {
    displayGeometry.reset();
    displayPaint.reset();
}

TimeAuthoredView::Product TimeAuthoredView::retainedDisplay(
        const MeshLibrary::LayerTarget& target, Mesh* mesh) const {
    if (displayGeometry && displayPaint
            && displayGeometry->matches(target, mesh, displayGeometry->snapshot, ranges())) {
        return *displayPaint;
    }
    return points.storageCurrent() && points.mesh() == mesh ? current : Product {};
}

std::optional<PreparedMeshSelection::PreparedGeometry> TimeAuthoredView::takeGeometry(
        const MeshLibrary::LayerTarget& target, Mesh* mesh, const Rasterization::SnapshotView& snapshot) {
    if (!displayGeometry || !displayGeometry->matches(target, mesh, snapshot, ranges())) {
        displayGeometry.reset();
        return {};
    }
    auto prepared = std::move(displayGeometry);
    displayGeometry.reset();
    return prepared;
}

void TimeAuthoredView::copyGeometry(const Rasterization::SnapshotView& snapshot,
                                  std::optional<PreparedMeshSelection::PreparedGeometry> prepared) {
    if (!prepared) {
        prepared = takeGeometry(points.target(), points.mesh(), snapshot);
    }
    if (prepared && points.installGeometry(std::move(*prepared))) {
        current.geometry = points.geometry();
    } else {
        current.geometry = points.copyGeometry(snapshot, ranges());
        ++geometrySerial;
    }
    current.geometryRevision = geometrySerial;
    displayPaint.reset();
}

bool TimeAuthoredView::presentationVisible() const {
    return PointOverlayPresentation::visible(
            settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0, mouseOver);
}

void TimeAuthoredView::publishSelection(bool admitted) {
    current.selection = points.publication(admitted);
    current.selectionRevision = ++selectionSerial;
}

void TimeAuthoredView::publish(Publication facts) {
    current.valid = facts.ready;
    current.tool = facts.tool;
    current.leftEditingAvailable = facts.ready && (facts.tool == Tools::Selector || facts.tool == Tools::Pencil);
    current.rightEditingAvailable = current.leftEditingAvailable;
    current.pencilPath = std::move(facts.pencilPath);
    current.editing = facts.editing;
    current.gestureToken = facts.editing ? facts.token : 0;
    current.visible = current.geometry && facts.bound && presentationVisible();
    current.pointSizeScale = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
    current.nearCurve = facts.ready && nearCurve;
    current.outlineWidth = CurvePresentation::outlineWidth(current.nearCurve);
    current.cursorKind = SelectionCursorPresentation::resolve(
            { facts.ready ? highlightedCorner : -1, selection.boxing(), cursorKeys.shift,
              cursorKeys.command, current.nearCurve, facts.tool == Tools::Pencil, cursorRight });
    auto overlay = selection.overlay(points.logicalWorld(), highlightedCorner, mouseOver);
    if (!current.selectionOverlay || !(*current.selectionOverlay == overlay)) {
        current.selectionOverlay = std::make_shared<const SelectionOverlayPresentation::State>(std::move(overlay));
    }
}

Vertex2 TimeAuthoredView::worldPointer(const Context& context) {
    input = context;
    pointer.world = pointWorldPosition(context, { 0.f, TimeGraphicSource::authoringPhaseMaximum });
    currentPointer = pointer.world;
    return pointer.world;
}

bool TimeAuthoredView::locate(const Context& context, const MorphPosition& morph) {
    return locateLinked(worldPointer(context), viewport(context), morph);
}

bool TimeAuthoredView::locateLinked(const Vertex2& world, const MeshSelectionGeometry::Viewport& viewport,
                                  const MorphPosition& morph) {
    currentPointer = world;
    return points.locate(world, viewport, morph);
}

void TimeAuthoredView::enter(const Context& context) {
    mouseOver = true;
    cursorRight = context.pointer.rightButtonDown;
}

bool TimeAuthoredView::hover(const Context& context, const MorphPosition& morph) {
    const bool changed = locate(context, morph);
    ensureView(context);
    const auto handle = selection.handle(selectionContext(context));
    highlightedCorner = handle.edge >= 0 ? handle.edge : handle.inside ? PanelState::MoveHandle : -1;
    nearCurve = MeshSelectionGeometry::curveProximity(points.snapshot().waveX(), points.snapshot().waveY(),
            worldPointer(context), viewport(context), selection.contains(selectionContext(context))).within();
    pointer.accept(handle.edge < 0 && handle.inside);
    return changed;
}

void TimeAuthoredView::leave() {
    mouseOver = false;
    nearCurve = false;
}

PointListInteraction::SelectorAction TimeAuthoredView::action(const Context& context, bool selectWithRight) {
    const auto& event = context.pointer;
    const auto pixel = event.localPosition.roundToInt();
    const bool vertexHit = points.current().vertex != nullptr && MeshSelectionGeometry::vertexHit(
            { points.current().vertex->values[dimensions.x], points.current().vertex->values[dimensions.y] },
            { float(pixel.x), float(pixel.y) }, viewport(context));
    PointListInteraction::SelectorFacts facts;
    facts.left = event.leftButtonDown;
    facts.right = event.rightButtonDown;
    facts.middle = event.middleButtonDown;
    facts.modifiers = { event.modifiers.isCommandDown(), event.modifiers.isShiftDown(), event.modifiers.isAltDown() };
    facts.selectWithRight = selectWithRight;
    facts.highlightedCorner = highlightedCorner >= 0;
    facts.inSelection = selection.contains(selectionContext(context));
    facts.withinReshape = nearCurve;
    facts.vertexHit = vertexHit;
    return PointListInteraction::selectorAction(facts);
}

void TimeAuthoredView::retainContext(const Context& context) {
    lastContext = context;
    cursorRight = context.pointer.rightButtonDown;
}

void TimeAuthoredView::ensureView(const Context& context) {
    lastContext = context;
    selection.ensureView(selectionContext(context));
}

void TimeAuthoredView::viewChanged(const Context& view, bool notifying) {
    auto context = input.value_or(view);
    context.bounds = view.bounds;
    context.zoom = view.zoom;
    input = context;
    if (notifying && selection.viewExtentChanged(viewport(context))) {
        refreshBox(context);
    } else {
        selection.retagView(viewport(context));
    }
    lastContext = context;
}

void TimeAuthoredView::refreshBox(const Context& context) const {
    const auto retained = input.value_or(context);
    selection.refreshBox({ retained.pointer.localPosition, pointer.world, viewport(retained),
            retained.pointer.modifiers.isCommandDown(), retained.pointer.modifiers.isAltDown() });
}

SelectionGesture::Context TimeAuthoredView::selectionContext(const Context& context) {
    cursorKeys = { context.pointer.modifiers.isCommandDown(), context.pointer.modifiers.isShiftDown(),
                   context.pointer.modifiers.isAltDown() };
    return { context.pointer.localPosition, worldPointer(context), viewport(context), cursorKeys.command, cursorKeys.alt };
}

bool TimeAuthoredView::viewPointer(const Context& context, bool admitted) {
    pointer.begin();
    if (!admitted) {
        return false;
    }
    worldPointer(context);
    pointer.accept();
    return true;
}

}
