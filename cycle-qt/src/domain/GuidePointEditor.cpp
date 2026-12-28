#include <optional>
#include <utility>

#include <App/AuthoringToolState.h>
#include <App/AppConstants.h>
#include <App/CycleLayerGroups.h>
#include <App/GuideCurveGraphicSource.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Inter/MeshSelectionGeometry.h>
#include <Inter/PointListInteraction.h>
#include <UI/Presentation/CurvePresentation.h>
#include <Util/CycleEnums.h>

#include "GuidePointEditor.h"
#include "PointListPencil.h"
#include "CurveReshapeGesture.h"
#include "PointListMembership.h"
#include "GuidePointDrag.h"
#include "GuidePointSelection.h"
#include "SelectionGesture.h"
#include "VertexCoordinateEdits.h"

namespace CycleQt {
namespace {

constexpr int group = LayerGroups::GroupGuideCurve;
const Dimensions dimensions(Vertex::Phase, Vertex::Amp);

PointListInteraction::Modifiers modifiers(const PanelPointerEvent& event) {
    return { event.modifiers.isCommandDown(), event.modifiers.isShiftDown(), event.modifiers.isAltDown() };
}

MeshSelectionGeometry::Viewport viewport(const GuidePointEditor::Context& context) {
    return { context.bounds, context.zoom, context.bounds.width, context.bounds.height };
}

bool sameTarget(const MeshLibrary::LayerTarget& a, const MeshLibrary::LayerTarget& b) {
    return a.generation == b.generation && a.slot == b.slot && a.group == b.group && a.layer == b.layer;
}

}

class GuidePointEditor::Impl final {
public:
    struct Completion {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        bool accepted {};
        bool prepareLocal {};
        bool releaseIntent {};
        bool loweredDetail {};
        bool recorded {};
        bool selectionChanged {};
    };

    Impl(SingletonRepo& repo, SessionHistory& history, GuideCurveGraphicSource& graphics,
         std::function<void(const Change&)> publish) :
            library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings   (repo.get<Settings>("Settings"))
        ,   tools      (repo)
        ,   history    (history)
        ,   graphics   (graphics)
        ,   publish    (std::move(publish))
        ,   points     (library, repo.getMorphPosition(), repo.get<AppConstants>("AppConstants")
                .getRealAppConstant(Constants::GuideCurvePadding))
        ,   edits      (history)
        ,   pointDrag  (history, edits, settings)
        ,   membership (repo, history, group)
        ,   reshape    (history)
        ,   selection  (library, history, edits, { group, dimensions, false })
        ,   pencil     (history, edits, membership) {
    }

    ~Impl() { scalar.retireQuiet(); }

    bool bound() const {
        return target.group == group && library.isCurrentEditableMesh(target, mesh);
    }

    bool admitted() const { return current.valid && bound(); }

    bool canEraseSelected() const {
        return admitted() && !library.getSelectedByType(group).empty();
    }

    Vertex2 worldPointer(const Context& context) { return points.pointerWorld(context); }

    void viewChanged(const Context& context, bool notifying) {
        if (bound()) {
            lastSelectionContext = points.viewChanged(selection, context, notifying);
            refreshMetadata();
        }
    }

    void refreshMetadata() {
        current.tool = tools.selected();
        current.pencilPath = pencil.publication();
        current.editing = editing();
        current.gestureToken = inputToken();
        current.visible = PointOverlayPresentation::visible(
                settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) != 0, mouseOver);
        current.pointSizeScale = settings.getGlobalSettingValue(AppSettings::PointSizeScale);
        current.nearCurve = points.nearCurve();
        current.outlineWidth = CurvePresentation::outlineWidth(current.nearCurve);
        counts.coordinateWrites = edits.operationCounts().writes + reshape.writeCount();
        counts.indexVisits = selection.indexVisits();
        const SelectionCursorPresentation::Facts cursor {
            current.valid ? highlightedCorner : -1, selection.boxing(), cursorKeys.shift,
            cursorKeys.command, current.valid && points.nearCurve(),
            current.tool == Tools::Pencil, cursorRight, false, current.tool == Tools::Axe
        };
        current.cursorKind = SelectionCursorPresentation::resolve(cursor);
        auto overlay = selection.overlay(points.selectedWorld(), highlightedCorner, mouseOver);
        if (!current.selectionOverlay || !(*current.selectionOverlay == overlay)) {
            current.selectionOverlay = std::make_shared<const SelectionOverlayPresentation::State>(std::move(overlay));
        }
    }

    bool editing() const {
        return pointDrag.active() || reshape.active() || selection.active() || pencil.active();
    }

    std::uint64_t inputToken() const {
        if (pencil.active()) {
            return pencilToken;
        }
        if (reshape.active()) {
            return reshapeToken;
        }
        if (selection.active()) {
            return selectionToken;
        }
        return pointDrag.active() ? pointToken : 0;
    }

    void publishSelection(bool copyCoordinates, bool prepareScalar = true) {
        current.selection = points.publication(library.getSelectedByType(group), copyCoordinates, current.geometry != nullptr);
        if (copyCoordinates && prepareScalar) {
            scalar.prepare(admitted() ? points.scalarContext(target, mesh, graphics,
                    scalar.acceptedFeedback(target, [this] {
                if (admitted()) {
                    if (lastSelectionContext) {
                        selection.refreshBox(*lastSelectionContext);
                    }
                    publishSelection(true, false);
                }
            })) : nullptr);
        }
        ++current.selectionRevision;
        refreshMetadata();
    }

    void clear() {
        scalar.retire();
        selection.retire(target);
        points.retireKnown(target);
        mesh = nullptr;
        points.clear();
        target = {};
        current.valid = false;
        current.geometry.reset();
        ++current.geometryRevision;
        publishSelection(false);
    }

    void refresh() {
        const auto prepared = graphics.preparedCurrent();
        const auto nextTarget = prepared.target;
        auto* nextMesh = library.isCurrentLayerTarget(nextTarget) ? library.getCurrentMesh(group) : nullptr;
        const bool changedTarget = !sameTarget(nextTarget, target) || nextMesh != mesh;
        if (editing() && (changedTarget || library.getEffectiveMesh(group) != nextMesh)) {
            finish(false);
            refresh();
            return;
        }
        adoptPrepared(prepared, nextMesh, changedTarget);
    }

    void adoptPrepared(const GuideCurveGraphicSource::Publication& prepared, Mesh* nextMesh, bool changedTarget) {
        const bool displayReady = prepared.status == GuideCurveGraphicSource::Status::Ready
                || prepared.status == GuideCurveGraphicSource::Status::Empty;
        if (!displayReady) {
            clear();
            return;
        }
        const bool changedGeometry = changedTarget || &prepared.snapshot.intercepts() != &points.snapshot().intercepts();
        const bool inputValid = nextMesh != nullptr && library.getEffectiveMesh(group) == nextMesh;
        const bool changedAdmission = current.valid != inputValid;
        if (changedTarget) {
            points.pointerFeedback().begin();
            selection.retire(target);
            points.retireKnown(target);
        }
        target = prepared.target;
        mesh = nextMesh;
        current.valid = inputValid;
        if (changedTarget || !inputValid) {
            points.clearCurrent();
            highlightedCorner = -1;
        }
        if (changedGeometry) {
            current.geometry = points.copyGeometry(prepared.snapshot);
            ++current.geometryRevision;
            publishSelection(true);
        } else if (changedAdmission) {
            publishSelection(true);
        } else {
            refreshMetadata();
        }
        if (changedTarget) {
            scalar.notify();
        }
    }

    void updateSelectionHandle(const Context& context) {
        const auto input = selectionContext(context);
        const auto handle = selection.handle(input);
        highlightedCorner = handle.edge >= 0 ? handle.edge : handle.inside ? 4 : -1;
        inSelection = selection.contains(input);
    }

    SelectionGesture::Context selectionContext(const Context& context) {
        cursorKeys = modifiers(context.pointer);
        cursorRight = context.pointer.rightButtonDown;
        SelectionGesture::Context result;
        result.pointer = context.pointer.localPosition;
        result.world = worldPointer(context);
        result.viewport = viewport(context);
        result.command = cursorKeys.command;
        result.alt = cursorKeys.alt;
        lastSelectionContext = result;
        return result;
    }

    GuidePointSelection::Pointer pointPointer(const Context& context) {
        return { context.pointer, worldPointer(context), viewport(context), { context.minorX, context.minorY } };
    }

    bool hover(const Context& context) {
        mouseOver = true;
        if (!admitted() || editing()) {
            refreshMetadata();
            return false;
        }
        updateSelectionHandle(context);
        points.hover(*mesh, pointPointer(context), inSelection);
        points.pointerFeedback().accept(highlightedCorner == 4);
        publishSelection(false);
        return true;
    }

    GuidePointDrag::Context pointContext(const Context& context) {
        return points.dragContext(pointPointer(context), library.getSelectedByType(group), pointDrag.current());
    }

    std::uint64_t beginGesture(const Context& context, const MeshLibrary::LayerTarget& captured, Vertex* vertex, int index) {
        GuidePointDrag::Binding binding {
            captured, mesh,
            [this, captured](int pointIndex, Vertex* point) { return points.coordinateTarget(captured, pointIndex, point); },
            [this](Vertex* point, bool adjacent, float maximum) { return points.phaseLimits(point, adjacent, maximum); }
        };
        if (!pointDrag.begin(std::move(binding), { vertex, index }, pointContext(context))) {
            return 0;
        }
        pointToken = ++nextGestureToken;
        return pointToken;
    }

    void selectPressedPoint(const Context& context, Vertex* vertex) {
        auto& selectedVertices = library.getSelectedByType(group);
        const auto moving = pointDrag.moving();
        const auto chosen = points.selectPressed(selectedVertices, vertex, context.pointer.modifiers.isShiftDown());
        if (chosen.disposition == PointListInteraction::SelectionDisposition::Replace) {
            points.replaceKnown(vertex, moving.index);
        } else if (chosen.disposition == PointListInteraction::SelectionDisposition::Remove) {
            points.forget(chosen.vertex);
        } else {
            points.remember(vertex, moving.index);
        }
        if (context.pointer.modifiers.isShiftDown()) {
            selection.refreshBox(selectionContext(context));
        }
        // Selection uses the cached hover or its closest fallback; the trailing locate updates
        // the current point only after that selection and its moving frame exist.
        points.locateAfterPress(*mesh, worldPointer(context), moving);
        pointDrag.setCurrent({ points.current().vertex, points.current().vertexIndex });
        publishSelection(true);
    }

    std::uint64_t press(const Context& context, const std::function<void(std::uint64_t)>& onAccepted) {
        const auto operation = history.operation();
        selectionContext(context);
        if (!admitted() || editing()) {
            return 0;
        }
        if (tools.selected() == Tools::Pencil) {
            const auto captured = target;
            return deliverPress(operation, captured, beginPencil(context), onAccepted);
        }
        if (tools.selected() != Tools::Selector) {
            return 0;
        }
        return pressSelector(context, operation, onAccepted);
    }

    PointListInteraction::SelectorAction action(const Context& context) {
        return PointListInteraction::selectorAction(points.selectorFacts(
                pointPointer(context), settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1,
                highlightedCorner >= 0, inSelection));
    }

    std::uint64_t pressSelector(const Context& context, const SessionHistory::Operation& operation,
                               const std::function<void(std::uint64_t)>& onAccepted) {
        const auto intent = action(context);
        if (!context.pointer.leftButtonDown && context.pointer.rightButtonDown) {
            points.suppressReshape();
        }
        if (intent == PointListInteraction::SelectorAction::BoxSelect
                || intent == PointListInteraction::SelectorAction::DragCorner) {
            const auto captured = target;
            const auto token = beginSelection(context, intent == PointListInteraction::SelectorAction::BoxSelect);
            return deliverPress(operation, captured, token, onAccepted);
        }
        if (intent == PointListInteraction::SelectorAction::ClearSelection) {
            deselect();
            return 0;
        }
        if (intent == PointListInteraction::SelectorAction::Reshape) {
            const auto captured = target;
            const auto token = beginReshape(context);
            return deliverPress(operation, captured, token, onAccepted);
        }
        return pressPoint(context, intent, operation, onAccepted);
    }

    std::uint64_t pressPoint(const Context& context, PointListInteraction::SelectorAction action,
                            const SessionHistory::Operation& operation,
                            const std::function<void(std::uint64_t)>& onAccepted) {
        if (action != PointListInteraction::SelectorAction::Select && action != PointListInteraction::SelectorAction::Create) {
            return 0;
        }
        const auto pressed = action == PointListInteraction::SelectorAction::Create
                ? createPressedPoint(context) : points.pressedPoint(*mesh, worldPointer(context));
        if (pressed.vertex == nullptr || pressed.index < 0) {
            return 0;
        }
        const auto captured = target;
        const auto inputToken = beginGesture(context, captured, pressed.vertex, pressed.index);
        if (inputToken == 0) {
            return 0;
        }
        pointPressSelect = action == PointListInteraction::SelectorAction::Select;
        selectPressedPoint(context, pressed.vertex);
        return deliverPress(operation, captured, inputToken, onAccepted);
    }

    std::uint64_t beginPencil(const Context& context) {
        const auto captured = target;
        const auto action = PencilInteraction::action(context.pointer.leftButtonDown, context.pointer.rightButtonDown,
                settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1);
        if (!pencil.begin({ captured, mesh, [this, captured](int index, Vertex* vertex) {
                return points.coordinateTarget(captured, index, vertex);
            } }, action, worldPointer(context))) {
            return 0;
        }
        pencilToken = ++nextGestureToken;
        points.locateHover(*mesh, worldPointer(context));
        publishSelection(false);
        return pencilToken;
    }

    std::uint64_t beginSelection(const Context& context, bool marquee) {
        const auto captured = target;
        auto binding = points.selectionBinding(captured, mesh);
        const auto input = selectionContext(context);
        if (!(marquee ? selection.beginMarquee(std::move(binding), input)
                      : selection.beginHandle(std::move(binding), input, highlightedCorner))) {
            return 0;
        }
        selectionToken = ++nextGestureToken;
        points.locateHover(*mesh, input.world);
        publishSelection(false);
        return selectionToken;
    }

    std::uint64_t deliverPress(const SessionHistory::Operation& operation,
            const MeshLibrary::LayerTarget& captured, std::uint64_t token,
            const std::function<void(std::uint64_t)>& onAccepted) {
        if (token == 0) {
            return 0;
        }
        if (onAccepted) {
            onAccepted(token);
        }
        if (!operation.valid()) {
            return 0;
        }
        if (inputToken() != token || !sameTarget(target, captured) || !admitted()) {
            return 0;
        }
        if (publish) {
            publish({ captured });
        }
        return operation.valid() ? token : 0;
    }

    std::uint64_t beginReshape(const Context& context) {
        const auto position = worldPointer(context);
        const auto next = points.reshapeCandidate(*mesh, position);
        if (next.vertex == nullptr || next.vertexIndex < 0) {
            return 0;
        }
        const auto captured = target;
        auto* vertex = next.vertex;
        const int index = next.vertexIndex;
        if (!reshape.begin({ captured, mesh, next.interceptIndex,
                points.coordinateTarget(captured, index, vertex).resolve }, position.y)) {
            return 0;
        }
        points.setCurrent(next);
        reshapeToken = ++nextGestureToken;
        publishSelection(false);
        return reshapeToken;
    }

    MeshSelectionGeometry::VertexMatch createPressedPoint(const Context& context) {
        const auto position = worldPointer(context);
        const auto created = membership.append({ target, mesh }, position.x, position.y);
        if (!created) {
            return {};
        }
        points.created(created->vertex, created->index);
        points.replaceKnown(created->vertex, created->index);
        prepareCapturedTable({ target, mesh });
        return { created->vertex, created->index };
    }

    bool prepareCapturedTable(const PointListMembership::Binding& binding) {
        const bool prepared = graphics.prepareEditedTable(binding.target, binding.mesh);
        const bool selectedBinding = prepared && library.isCurrentLayerTarget(binding.target)
                && library.getEffectiveMesh(group) == binding.mesh;
        if (selectedBinding) {
            refresh();
        }
        scalar.notify();
        if (publish) {
            publish({ binding.target, selectedBinding, true });
        }
        return prepared;
    }

    bool selectTool(int tool) {
        if (!AuthoringToolState::selectable(tool) || tool == tools.selected()) {
            return false;
        }
        const auto operation = history.operation();
        if (editing() && (!finish(false) || !operation.valid())) {
            return false;
        }
        if (!tools.select(tool)) {
            return false;
        }
        refreshMetadata();
        if (publish) {
            publish({ target });
        }
        return operation.valid();
    }

    bool escape() {
        const auto operation = history.operation();
        if (!admitted()) {
            return false;
        }
        if (editing() && !pencil.active()) {
            return finish(true);
        }
        deselect();
        return operation.valid();
    }

    bool deselectAll() {
        const auto operation = history.operation();
        if (!admitted()) {
            return false;
        }
        selection.deselectAll();
        inSelection = false;
        publishSelection(true);
        scalar.notify();
        if (operation.valid() && publish) {
            publish({ target });
        }
        return operation.valid();
    }

    void deselect() {
        library.getSelectedByType(group).clear();
        selection.retire(target);
        points.retireKnown(target);
        points.clearKnown();
        highlightedCorner = -1;
        publishSelection(true);
        scalar.notify();
        if (publish) {
            publish({ target });
        }
    }

    bool eraseSelected() {
        const auto operation = history.operation();
        if (!canEraseSelected()) {
            return false;
        }
        const PointListMembership::Binding captured { target, mesh };
        if (editing() && (!finish(false) || !operation.valid() || !admitted()
                || !sameTarget(target, captured.target) || mesh != captured.mesh)) {
            return false;
        }
        if (!membership.eraseSelected(captured)) {
            return false;
        }
        points.clearCurrent();
        selection.retire(captured.target);
        points.retireKnown(captured.target);
        prepareCapturedTable(captured);
        return operation.valid();
    }

    PointListInteraction::Effects movementEffects(bool prepare, bool first, bool lowered) const {
        return PointListInteraction::effects(PointListInteraction::Phase::Movement,
                { prepare, first, lowered, settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0,
                  true, true, false });
    }

    void performMovementEffects(const PointListInteraction::Effects& effects,
                                MeshLibrary::LayerTarget captured) {
        if (effects.reduceDetail) {
            graphics.setParameterDetail(true);
        }
        if (effects.prepareLocal) {
            graphics.prepareSelectedTable();
            refresh();
        } else {
            publishSelection(true);
        }
        if (publish) {
            publish({ captured, effects.prepareLocal, effects.globalRefresh });
        }
    }

    bool drag(const Context& context, const SessionHistory::Operation& operation) {
        selectionContext(context);
        if (pencil.active()) {
            return dragPencil(context, operation);
        }
        if (selection.active()) {
            return dragSelection(context, operation);
        }
        if (reshape.active()) {
            return dragReshape(context, operation);
        }
        if (!pointDrag.active() || !admitted()) {
            return false;
        }
        const auto captured = pointDrag.target()->target;
        const auto movement = pointDrag.update(pointContext(context), [this](GuidePointDrag::Point point) {
            PointListInteraction::applySelection(library.getSelectedByType(group),
                    { PointListInteraction::SelectionDisposition::Add, point.vertex });
            points.remember(point.vertex, point.index);
            if (lastSelectionContext) {
                selection.refreshBox(*lastSelectionContext);
            }
            scalar.prepare(points.scalarContext(target, mesh, graphics));
            scalar.notify();
        });
        if (!movement.valid) {
            return false;
        }
        performMovementEffects(movementEffects(movement.prepareLocal, movement.firstMove, movement.loweredDetail), captured);
        return operation.valid();
    }

    bool dragPencil(const Context& context, const SessionHistory::Operation& operation) {
        if (!admitted()) {
            return false;
        }
        const auto captured = pencil.target()->target;
        const auto movement = pencil.update(worldPointer(context));
        if (!movement.valid) {
            return false;
        }
        if (movement.prepareLocal) {
            performMovementEffects(movementEffects(true, movement.firstMove, false), captured);
        } else {
            publishSelection(false);
            if (publish) {
                publish({ captured });
            }
        }
        return operation.valid();
    }

    bool dragSelection(const Context& context, const SessionHistory::Operation& operation) {
        if (!admitted()) {
            return false;
        }
        const auto captured = selection.target()->target;
        const auto movement = selection.update(selectionContext(context));
        if (!movement.valid) {
            return false;
        }
        points.rememberHits(movement.selectionHits, movement.removing);
        if (!movement.prepareLocal) {
            publishSelection(movement.selectionChanged);
            scalar.notify();
            if (publish) {
                publish({ captured });
            }
        } else {
            performMovementEffects(movementEffects(true, movement.firstMove, movement.loweredDetail), captured);
        }
        return operation.valid();
    }

    bool dragReshape(const Context& context, const SessionHistory::Operation& operation) {
        if (!admitted()) {
            return false;
        }
        const auto captured = reshape.target()->binding;
        const auto movement = reshape.update(worldPointer(context).y, context.zoom.h, points.snapshot(),
                { { points.current().vertex }, 1.f, {} });
        if (!movement.valid) {
            return false;
        }
        if (movement.frameMissing) {
            return operation.valid();
        }
        PointListInteraction::applySelection(library.getSelectedByType(group),
                { PointListInteraction::SelectionDisposition::Replace, movement.vertex });
        selection.retire(captured);
        points.retireKnown(captured);
        points.replaceKnown(movement.vertex, points.current().vertexIndex);
        performMovementEffects(movementEffects(movement.changed, movement.firstMove, true), captured);
        if (operation.valid()) {
            scalar.notify();
        }
        return operation.valid();
    }

    bool complete(const Completion& completed) {
        const auto operation = history.operation();
        const auto release = PointListInteraction::effects(PointListInteraction::Phase::Release,
                { completed.releaseIntent, false, completed.loweredDetail,
                  settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0, true, true, false });
        const auto recorded = PointListInteraction::effects(PointListInteraction::Phase::History,
                { false, false, false, false, false, false, completed.recorded });
        const bool prepared = completed.accepted && completed.prepareLocal
                && graphics.prepareEditedTable(completed.target, completed.mesh);
        const bool currentBinding = completed.accepted && library.isCurrentLayerTarget(completed.target)
                && library.getEffectiveMesh(group) == completed.mesh && graphics.isBoundTo(completed.mesh);
        const bool selectedBinding = prepared && currentBinding;
        if (release.restoreDetail && currentBinding) {
            graphics.setParameterDetail(false);
        }
        if (prepared) {
            refresh();
        } else {
            publishSelection(completed.selectionChanged);
        }
        if (publish) {
            publish({ completed.target, selectedBinding,
                      completed.accepted && (release.globalRefresh || recorded.globalRefresh) });
        }
        return completed.accepted && operation.valid();
    }

    bool finish(bool inverse, const Context* context = nullptr) {
        if (context != nullptr) {
            selectionContext(*context);
        }
        if (pencil.active()) {
            return finishPencil(inverse);
        }
        if (selection.active()) {
            return finishSelection(inverse);
        }
        if (reshape.active()) {
            return finishReshape();
        }
        const auto operation = history.operation();
        const auto completed = pointDrag.finish(inverse);
        if (!completed) {
            return false;
        }
        pointToken = 0;
        const bool summarize = completed->clickOnly && pointPressSelect;
        if (completed->accepted && completed->clickOnly && pointPressSelect && lastSelectionContext) {
            selection.refreshBox(*lastSelectionContext);
        }
        pointPressSelect = false;
        const bool accepted = complete({ completed->binding.target, completed->binding.mesh, completed->accepted,
                                        completed->prepareLocal, completed->releaseIntent, completed->loweredDetail,
                                        completed->recorded }) && operation.valid();
        if (accepted && summarize) {
            scalar.notify();
        }
        return accepted;
    }

    bool finishPencil(bool captureLost) {
        const auto operation = history.operation();
        const auto completed = pencil.finish(captureLost);
        if (!completed) {
            return false;
        }
        pencilToken = 0;
        if (completed->membershipChanged) {
            points.clearCurrent();
            selection.retire(completed->binding.target);
            points.retireKnown(completed->binding.target);
        }
        const bool accepted = complete({ completed->binding.target, completed->binding.mesh, completed->accepted,
                                        completed->prepareLocal, completed->releaseIntent, false, completed->recorded,
                                        completed->membershipChanged }) && operation.valid();
        if (accepted && completed->membershipChanged) {
            scalar.notify();
        }
        return accepted;
    }

    bool finishSelection(bool inverse) {
        const auto operation = history.operation();
        const bool wasBoxing = selection.boxing();
        const auto completed = selection.finish(inverse, lastSelectionContext);
        if (wasBoxing && inverse) {
            points.clearKnown();
        }
        if (!completed) {
            return false;
        }
        selectionToken = 0;
        const bool accepted = complete({ completed->binding.target, completed->binding.mesh, completed->accepted,
                                        completed->prepareLocal, completed->releaseIntent, completed->loweredDetail,
                                        completed->recorded, completed->selectionChanged }) && operation.valid();
        if (accepted) {
            scalar.notify();
        }
        return accepted;
    }

    bool finishReshape() {
        const auto operation = history.operation();
        const auto completed = reshape.finish();
        if (!completed) {
            return false;
        }
        reshapeToken = 0;
        return complete({ completed->target.binding, completed->target.mesh, true, completed->changed,
                          completed->changed, completed->loweredDetail }) && operation.valid();
    }

    MeshLibrary& library;
    Settings& settings;
    AuthoringToolState tools;
    SessionHistory& history;
    GuideCurveGraphicSource& graphics;
    const std::function<void(const Change&)> publish;
    VertexScalarContextPublisher scalar;
    GuidePointSelection points;
    VertexCoordinateEdits edits;
    GuidePointDrag pointDrag;
    PointListMembership membership;
    CurveReshapeGesture reshape;
    SelectionGesture selection;
    PointListPencil pencil;
    Product current;
    Counts counts;
    MeshLibrary::LayerTarget target;
    Mesh* mesh {};
    bool mouseOver {};
    int highlightedCorner { -1 };
    bool inSelection {};
    bool pointPressSelect {};
    bool cursorRight {};
    std::uint64_t nextGestureToken {};
    std::uint64_t pointToken {};
    std::uint64_t reshapeToken {};
    std::uint64_t selectionToken {};
    std::uint64_t pencilToken {};
    PointListInteraction::Modifiers cursorKeys;
    std::optional<SelectionGesture::Context> lastSelectionContext;
};

GuidePointEditor::GuidePointEditor(SingletonRepo& repo, SessionHistory& history,
                                 GuideCurveGraphicSource& graphics, std::function<void(const Change&)> publish) :
        impl(std::make_unique<Impl>(repo, history, graphics, std::move(publish))) {
    impl->scalar.setEraseCommand({ [this] { return canEraseSelected(); }, [this] { return eraseSelected(); } });
}

GuidePointEditor::~GuidePointEditor() = default;
void GuidePointEditor::refresh() {
    const auto operation = impl->history.operation();
    impl->refresh();
}

void GuidePointEditor::refreshPresentationMetadata() {
    impl->refreshMetadata();
}

GuidePointEditor::Product GuidePointEditor::product() const { return impl->current; }
GuidePointEditor::Counts GuidePointEditor::operationCounts() const {
    auto result = impl->counts;
    const auto points = impl->points.operationCounts();
    result.geometryCopies = points.geometryCopies;
    result.copiedPoints = points.copiedPoints;
    result.selectionCopies = points.selectionCopies;
    result.hitSearches = points.hitSearches;
    result.targetLookups = points.targetLookups;
    const auto pencil = impl->pencil.operationCounts();
    result.pathCopies = pencil.pathCopies;
    result.copiedPathPoints = pencil.copiedPathPoints;
    result.pencilFits = pencil.fits;
    result.pencilPointVisits = pencil.pointVisits;
    return result;
}
bool GuidePointEditor::hover(const Context& context) {
    const auto operation = impl->history.operation();
    impl->points.pointerFeedback().begin();
    return impl->hover(context);
}
std::uint64_t GuidePointEditor::press(const Context& context, const std::function<void(std::uint64_t)>& onAccepted) {
    const auto operation = impl->history.operation();
    impl->points.pointerFeedback().begin();
    const auto token = impl->press(context, onAccepted);
    if (operation.valid() && impl->admitted()) {
        impl->scalar.notify(true);
    }
    return operation.valid() ? token : 0;
}
bool GuidePointEditor::drag(const Context& context) {
    const auto operation = impl->history.operation();
    impl->points.pointerFeedback().begin();
    const bool accepted = impl->drag(context, operation);
    if (accepted && operation.valid()) {
        impl->points.pointerFeedback().accept();
    }
    return accepted;
}
bool GuidePointEditor::release(const Context& context) {
    impl->points.pointerFeedback().begin();
    return impl->finish(false, &context);
}
bool GuidePointEditor::cancel() {
    impl->points.pointerFeedback().begin();
    return impl->finish(true);
}
PointPointerFeedback GuidePointEditor::pointerFeedback() const {
    auto feedback = impl->points.pointerFeedback();
    feedback.admitted = feedback.admitted && impl->bound();
    return feedback;
}
double GuidePointEditor::pointerPadding() const { return impl->points.pointerPadding(); }
std::optional<MeshLibrary::LayerTarget> GuidePointEditor::captureViewTarget(const Context& context) {
    const auto operation = impl->history.operation();
    impl->points.pointerFeedback().begin();
    if (!isViewTargetCurrent(impl->target)
            || impl->action(context) != PointListInteraction::SelectorAction::MiddleZoom) {
        return {};
    }
    const auto captured = impl->target;
    const auto sequence = impl->points.pointerFeedback().sequence;
    if (!impl->scalar.context()) {
        impl->publishSelection(true);
    }
    if (!operation.valid()) {
        return {};
    }
    impl->scalar.notify(true);
    if (!operation.valid() || !isViewTargetCurrent(captured)
            || impl->points.pointerFeedback().sequence != sequence) {
        return {};
    }
    return captured;
}
bool GuidePointEditor::isViewTargetCurrent(const MeshLibrary::LayerTarget& target) const {
    return sameTarget(target, impl->target) && impl->admitted() && !impl->editing()
            && impl->tools.selected() == Tools::Selector;
}
bool GuidePointEditor::viewPointer(const Context& context, const MeshLibrary::LayerTarget& target) {
    return impl->points.viewPointer(context, isViewTargetCurrent(target));
}
void GuidePointEditor::directViewChanged(const Context& context) { impl->viewChanged(context, false); }
void GuidePointEditor::notifyingViewChanged(const Context& context) { impl->viewChanged(context, true); }
bool GuidePointEditor::escape() {
    impl->points.pointerFeedback().begin();
    return impl->escape();
}
bool GuidePointEditor::deselectAll() {
    impl->points.pointerFeedback().begin();
    return impl->deselectAll();
}
bool GuidePointEditor::finish() {
    impl->points.pointerFeedback().begin();
    return impl->finish(false);
}
bool GuidePointEditor::eraseSelected() {
    impl->points.pointerFeedback().begin();
    return impl->eraseSelected();
}

bool GuidePointEditor::canEraseSelected() const { return impl->canEraseSelected(); }
bool GuidePointEditor::selectTool(int tool) {
    impl->points.pointerFeedback().begin();
    return impl->selectTool(tool);
}
bool GuidePointEditor::editing() const { return impl->current.editing; }
void GuidePointEditor::setScalarObserver(VertexScalarContext::Observer observer) {
    impl->scalar.observe(std::move(observer));
}
std::shared_ptr<const VertexScalarContext> GuidePointEditor::scalarContext() const { return impl->scalar.context(); }

void GuidePointEditor::leave() {
    impl->points.pointerFeedback().begin();
    impl->mouseOver = false;
    impl->points.suppressReshape();
    impl->refreshMetadata();
}

void GuidePointEditor::retire(const MeshLibrary::LayerTarget& target) {
    impl->points.pointerFeedback().begin();
    impl->selection.retire(target);
    impl->points.retireKnown(target);
    if (impl->pencil.target() && sameTarget(impl->pencil.target()->target, target)) {
        impl->pencil.abandon();
        impl->pencilToken = 0;
    }
    if (impl->reshape.target() && sameTarget(impl->reshape.target()->binding, target)) {
        impl->reshape.abandon();
        impl->reshapeToken = 0;
    }
    if (impl->pointDrag.target() && sameTarget(impl->pointDrag.target()->target, target)) {
        impl->pointDrag.abandon(true);
        impl->pointToken = 0;
        impl->pointPressSelect = false;
    }
    if (sameTarget(impl->target, target)) {
        impl->clear();
    }
}

bool GuidePointEditor::prepareReplay() {
    auto binding = impl->membership.takeReplayedTarget();
    const bool membershipReplayed = binding.has_value();
    const auto replayed = impl->edits.takeReplayedTarget();
    if (replayed && replayed->resolve() != nullptr) {
        const auto context = impl->library.currentLayerTarget(group);
        const auto captured = impl->library.layerTarget(context, replayed->layer);
        binding = PointListMembership::Binding { captured, impl->library.getMesh(group, captured.layer) };
    }
    if (!binding) {
        return false;
    }
    const bool selected = impl->library.isCurrentLayerTarget(binding->target);
    if (selected && membershipReplayed) {
        impl->points.clearCurrent();
        impl->selection.retire(binding->target);
        impl->points.retireKnown(binding->target);
    }
    return impl->prepareCapturedTable(*binding);
}

}
