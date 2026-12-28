#include <cmath>
#include <cstdint>
#include <iterator>
#include <optional>
#include <utility>
#include <unordered_set>
#include "Interactor.h"

#include <App/AppConstants.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/MeshCubeInsertion.h>
#include <Curve/Mesh/MeshSurfaceCut.h>
#include <UI/Presentation/CurvePresentation.h>
#include <UI/Presentation/ViewportNavigation.h>

#include "AxeToolInteraction.h"
#include "CubeMembershipActions.h"
#include "CurveReshapeStrategy.h"
#include "SelectionTransform.h"
#include "Interactor3D.h"
#include "MeshSelectionGeometry.h"
#include "MeshSurfaceSelection.h"
#include "Mesh2DSelection.h"
#include "MeshClickSelection.h"
#include "MeshInteractionRefresh.h"
#include "MeshPointCreation.h"
#include "MeshSelectionRelease.h"
#include "MeshRemovalOperation.h"
#include "MeshVertexMovement.h"
#include "MeshSelectionTransform.h"
#include "PointListInteraction.h"
#include "PointHoverLink.h"
#include "PencilInteraction.h"
#include "PointListMutationAction.h"
#include "UndoableActions.h"
#include "UndoableMeshProcess.h"
#include "../Algo/AutoModeller.h"
#include "../App/DocumentLibrary.h"
#include "../App/EditWatcher.h"
#include "../App/MeshLibrary.h"
#include "../App/Settings.h"
#include "../App/SingletonRepo.h"
#include "../Curve/Rasterization/Rasterizer/Rasterizer.h"
#include "../Curve/Rasterization/Rasterizer/RasterizerData.h"
#include "../Curve/Mesh/Vertex.h"
#include "../Design/Updating/Updater.h"
#include "../Obj/CurveLine.h"
#include "../UI/Panels/Panel.h"
#include "../UI/Presentation/SelectionOverlayPresentation.h"
#include "../UI/Panels/PanelHostContext.h"
#include "../UI/Panels/PanelInputHostComponent.h"
#include "../UI/Panels/Texture.h"
#include "../UI/Panels/ZoomRect.h"
#include "../Util/CommonEnums.h"
#include "../Util/NumberUtils.h"
#include "../Util/Util.h"
#include "../Definitions.h"

namespace {
    MeshSelectionGeometry::Viewport selectionViewport(Panel& panel, const Component& display) {
        return { panel.getViewportBounds(), panel.getZoomPanel()->rect, display.getWidth(), display.getHeight() };
    }

    int mouseEventCounter = 0;

    const char* actionName(PanelState::ActionState action) {
        switch (action) {
            case PanelState::Idle:              return "Idle";
            case PanelState::ClickSelecting:    return "ClickSelecting";
            case PanelState::DraggingVertex:    return "DraggingVertex";
            case PanelState::CreatingVertex:    return "CreatingVertex";
            case PanelState::ReshapingCurve:    return "ReshapingCurve";
            case PanelState::BoxSelecting:      return "BoxSelecting";
            case PanelState::DraggingCorner:    return "DraggingCorner";
            case PanelState::SelectingConnected:return "SelectingConnected";
            case PanelState::Rotating:          return "Rotating";
            case PanelState::Extruding:         return "Extruding";
            case PanelState::Copying:           return "Copying";
            case PanelState::Cutting:           return "Cutting";
            case PanelState::Stretching:        return "Stretching";
            case PanelState::PaintingCreate:    return "PaintingCreate";
            case PanelState::PaintingEdit:      return "PaintingEdit";
            case PanelState::Nudging:           return "Nudging";
            case PanelState::MiddleZooming:     return "MiddleZooming";
            default:                            return "Unknown";
        }
    }

    String describeMouseButtons(const MouseEvent& e) {
        StringArray parts;

        if (e.mods.isLeftButtonDown()) {
            parts.add("L");
        }

        if (e.mods.isRightButtonDown()) {
            parts.add("R");
        }

        if (e.mods.isMiddleButtonDown()) {
            parts.add("M");
        }

        if (e.mods.isShiftDown()) {
            parts.add("Shift");
        }

        if (e.mods.isCommandDown()) {
            parts.add("Cmd");
        }

        return parts.isEmpty() ? "none" : parts.joinIntoString("+");
    }

}

struct Interactor::MeshMembershipLifetime {
    Interactor* owner {};
    std::uint64_t epoch {};

    bool matches(std::uint64_t captured) const { return owner != nullptr && epoch == captured; }
};

Interactor::Interactor(SingletonRepo* repo, const String& name, const Dimensions& d) :
        SingletonAccessor       (repo, name)
    ,   dims                    (d)
    ,   vertsAreWaveApplicable  (false)
    ,   suspendUndo             (false)
    ,   ignoresTime             (false)
    ,   scratchesTime           (false)
    ,   wasPollingMouseOver     (false)
    ,   lastPolledMouse         (-1, -1)
    ,   vertexTransformUndoer   (this)
    ,   updateSource            (CommonEnums::Null)
    ,   layerType               (CommonEnums::Null)
    ,   collisionDetector       (repo, CollisionDetector::Time) {
    meshMembershipLifetime = std::make_shared<MeshMembershipLifetime>();
    meshMembershipLifetime->owner = this;
    for(int i = 0; i < numElementsInArray(vertexLimits); ++i) {
        vertexLimits[i] = Range(0.f, 1.f);
    }
}

Interactor::~Interactor() {
    meshMembershipLifetime->owner = nullptr;
    ++meshMembershipLifetime->epoch;
}

void Interactor::invalidateMeshMembershipTarget() {
    ++meshMembershipLifetime->epoch;
}

MeshMembershipTarget Interactor::captureCurrentMeshMembershipTarget() {
    const std::weak_ptr<MeshMembershipLifetime> weak = meshMembershipLifetime;
    const auto epoch = meshMembershipLifetime->epoch;
    auto* expected = getMesh();
    const auto resolve = [weak, epoch, expected]() -> Mesh* {
        const auto lifetime = weak.lock();
        if (!lifetime || !lifetime->matches(epoch) || expected == nullptr) {
            return nullptr;
        }
        return lifetime->owner->getMesh() == expected ? expected : nullptr;
    };
    const auto current = [resolve] { return resolve() != nullptr; };
    return { resolve, current, current };
}

MeshMembershipTarget Interactor::captureMeshMembershipTarget() {
    return captureMeshMembershipTarget(layerType);
}

MeshMembershipTarget Interactor::captureMeshMembershipTarget(int storageGroup) {
    const std::weak_ptr<MeshMembershipLifetime> weak = meshMembershipLifetime;
    const auto epoch = meshMembershipLifetime->epoch;
    auto* expected = getMesh();
    auto* library = &getObj(MeshLibrary);
    const auto captured = library->currentLayerTarget(storageGroup);
    const auto resolve = [weak, epoch, expected, library, captured]() -> Mesh* {
        const auto lifetime = weak.lock();
        if (!lifetime || !lifetime->matches(epoch) || expected == nullptr) {
            return nullptr;
        }
        return library->isLayerTarget(captured) && library->getMesh(captured.group, captured.layer) == expected
                ? expected : nullptr;
    };
    const auto current = [resolve, weak, epoch, captured, expected, library] {
        const auto lifetime = weak.lock();
        return lifetime && lifetime->matches(epoch) && resolve() != nullptr
                && library->isCurrentLayerTarget(captured) && lifetime->owner->getMesh() == expected;
    };
    const auto effective = [resolve, weak, epoch, captured, expected, library] {
        const auto lifetime = weak.lock();
        return lifetime && lifetime->matches(epoch) && resolve() != nullptr
                && library->isCurrentLayerTarget(captured) && library->getEffectiveMesh(captured.group) == expected;
    };
    return { resolve, current, effective };
}

struct Interactor::RetiredMeshElements {
    Mesh* mesh {};
    Rasterization::SnapshotView raw;
    std::unordered_set<VertCube*> cubes;
    std::unordered_set<Vertex*> vertices;
    bool auxiliaryPrepared {};

    bool requiresMask(Mesh* current, const Rasterization::SnapshotView& snapshot) const {
        // Empty raw arrays hold no topology borrows; their separate auxiliary
        // views must still finish preparation before the mask can be released.
        return mesh == current && (!auxiliaryPrepared
                || (&snapshot.intercepts() == &raw.intercepts()
                    && (!snapshot.intercepts().empty() || !snapshot.curves().empty()
                        || !snapshot.colorPoints().empty())));
    }
};

void Interactor::retireMeshElements(Mesh& mesh, const vector<VertCube*>& cubes, const vector<Vertex*>& vertices) {
    retireLocalMeshElements(mesh, cubes, vertices);
    auto* opposite = getOppositeInteractor();
    if (opposite != nullptr && opposite != this) {
        opposite->retireLocalMeshElements(mesh, cubes, vertices);
    }
}

void Interactor::retireLocalMeshElements(Mesh& mesh, const vector<VertCube*>& cubes, const vector<Vertex*>& vertices) {
    const ScopedLock lock(vertexLock);
    vertexTransformUndoer.retire(mesh, vertices);
    for (auto* cube : cubes) {
        collisionDetector.retireCube(cube);
    }
    if (getMesh() != &mesh) {
        return;
    }
    const auto raw = rasterizerSnapshot();
    if (!retiredMeshElements || !retiredMeshElements->requiresMask(&mesh, raw)) {
        retiredMeshElements = std::make_shared<RetiredMeshElements>();
        retiredMeshElements->mesh = &mesh;
    }
    auto& retired = *retiredMeshElements;
    retired.raw = raw;
    retired.auxiliaryPrepared = false;
    retired.cubes.insert(cubes.begin(), cubes.end());
    retired.vertices.insert(vertices.begin(), vertices.end());
    if (retired.cubes.count(state.currentCube) != 0) {
        state.currentCube = nullptr;
    }
    if (retired.vertices.count(state.currentVertex) != 0) {
        state.currentVertex = nullptr;
    }
    Mesh2DSelection::retireSelected(getSelected(), retired.vertices);
    for (auto* frames : { &state.singleXY, &state.singleHorz, &state.singleAll, &state.selectedFrame }) {
        Mesh2DSelection::retireFrames(*frames, retired.vertices);
    }
    depthVerts.erase(std::remove_if(depthVerts.begin(), depthVerts.end(), [&](const DepthVert& vertex) {
        return retired.vertices.count(vertex.vert) != 0;
    }), depthVerts.end());
    // 3D has a separate borrowed intercept-pair view even when no free points exist.
    retired.auxiliaryPrepared = depthVerts.empty() && !is3DInteractor();
}

void Interactor::meshAuxiliaryPrepared(Mesh* mesh) {
    const ScopedLock lock(vertexLock);
    if (retiredMeshElements && retiredMeshElements->mesh == mesh) {
        retiredMeshElements->auxiliaryPrepared = true;
    }
}

Mesh2DSelection::Admission Interactor::meshElementAdmission() {
    return meshElementAdmission(rasterizerSnapshot());
}

Mesh2DSelection::Admission Interactor::meshElementAdmission(const Rasterization::SnapshotView& raw) {
    const ScopedLock lock(vertexLock);
    if (!retiredMeshElements) {
        return {};
    }
    if (!retiredMeshElements->requiresMask(getMesh(), raw)) {
        // An older borrowed snapshot may still need this record. The next
        // structural write replaces it only after excluding both renderers.
        return {};
    }
    const auto retired = retiredMeshElements;
    return { [retired](VertCube* cube) { return retired->cubes.count(cube) == 0; },
             [retired](Vertex* vertex) { return retired->vertices.count(vertex) == 0; } };
}

bool Interactor::isDuplicateVertex(Vertex* v) {
    vector<Vertex*>& selected = getSelected();
    return std::any_of(selected.begin(), selected.end(),
                      [v](const Vertex* vertex) { return vertex == v; });
}

void Interactor::addSelectedVertexOrToggle(Vertex* vertex) {
    MeshClickSelection::Hooks hooks;
    hooks.repaint = [this] { flag(SimpleRepaint) = true; };
    hooks.refreshBounds = [this] { resizeFinalBoxSelection(); };
    hooks.prepareSelectedFrames = [this] { setMovingVertsFromSelected(); };
    MeshClickSelection::toggle({ getSelected(), state.currentVertex, dims.numHidden() > 0 }, vertex, hooks);
}

void Interactor::clearSelectedAndRepaint() {
    std::optional<ScopedLock> lock(std::in_place, vertexLock);
    clearSelectedAndCurrent([&lock] { lock.reset(); });
}

void Interactor::updateCurrentMouseFromLocalPosition(Point<int> localPos) {
    state.currentMouse = Vertex2(panel->invertScaleX(localPos.x), panel->invertScaleY(localPos.y));
    NumberUtils::constrain<float>(state.currentMouse.x, vertexLimits[dims.x]);
}

void Interactor::updateCurrentMouseFromPointerEvent(const PanelPointerEvent& event) {
    updateCurrentMouseFromLocalPosition(event.localPosition.roundToInt());
}

void Interactor::requestPanelRepaint(PanelDirtyState::Flag flag) {
    if (panel != nullptr) {
        panel->requestRepaint(flag);
        return;
    }

    if (display != nullptr) {
        display->repaint();
    }
}

void Interactor::mouseMove(const MouseEvent& e) {
    auto localEvent = display != nullptr ? e.getEventRelativeTo(display.get()) : e;
    Point<int> localPos = localEvent.getPosition();
    int eventId = ++mouseEventCounter;

    mouseFlag(MouseOver) = true;
    flag(DidMeshChange) = false;
    flag(DidIncrementalMeshChange) = false;
    wasPollingMouseOver = true;
    lastPolledMouse = localPos;

    state.lastMouse = state.currentMouse;
    updateCurrentMouseFromLocalPosition(localPos);

    bool changedVertex = locateClosestElement();

    const bool hoverOnly = getSetting(ViewVertsOnlyOnHover) != 0;
    if (PointHoverLink::shouldLink(changedVertex, hoverOnly)) {
        if (Interactor* itr = getOppositeInteractor()) {
            const bool surface = is3DInteractor();
            const float primary = surface ? 0.f : positioner->getValue(positioner->getPrimaryDimension());
            const auto linked = PointHoverLink::oppositePointer(surface
                    ? PointHoverLink::Direction::SurfaceToCurve : PointHoverLink::Direction::CurveToSurface,
                    changedVertex, hoverOnly, state.currentMouse, itr->state.currentMouse, primary);
            itr->state.currentMouse = *linked;
            itr->locateClosestElement();
            itr->requestPanelRepaint();
        }
    }

    bool wroteMessage = false;

    setHighlitCorner(e, wroteMessage);
    doExtraMouseMoveAt(localPos);

    if(! wroteMessage) {
        showCoordinates();
    }

    panel->setCursor();
    flag(SimpleRepaint) |= getSetting(Tool) == Tools::Axe || actionIs(Cutting);

    refresh();
}

void Interactor::timerCallback() {
    if (display == nullptr || panel == nullptr || !display->isShowing()) {
        return;
    }

    const auto* inputHost = dynamic_cast<const PanelInputHostComponent*>(display.get());
    if (inputHost != nullptr && inputHost->isPointerGestureActive()) {
        return;
    }

    ModifierKeys mods = ModifierKeys::getCurrentModifiersRealtime();
    if (mods.isAnyMouseButtonDown()) {
        return;
    }

    Point<int> localPos = display->getLocalPoint(nullptr, Desktop::getMousePosition());
    bool isOver = display->getLocalBounds().contains(localPos);

    if (!isOver) {
        if (wasPollingMouseOver || mouseFlag(MouseOver)) {
            state.resetMouseFlags();
            requestPanelRepaint();
        }

        wasPollingMouseOver = false;
        lastPolledMouse = Point<int>(-1, -1);
        return;
    }

    if (wasPollingMouseOver && localPos == lastPolledMouse) {
        return;
    }

    wasPollingMouseOver = true;
    lastPolledMouse = localPos;

    int eventId = ++mouseEventCounter;

    mouseFlag(MouseOver) = true;
    flag(DidMeshChange) = false;
    flag(DidIncrementalMeshChange) = false;

    state.lastMouse = state.currentMouse;
    updateCurrentMouseFromLocalPosition(localPos);

    bool changedVertex = locateClosestElement();

    doExtraMouseMoveAt(localPos);

    showCoordinates();

    panel->setCursor();
    flag(SimpleRepaint) |= getSetting(Tool) == Tools::Axe || actionIs(Cutting);

    refresh();
}

void Interactor::mouseDown(const MouseEvent& e) {
    state.resetActionState();
    flag(DidMeshChange) = false;
    flag(DidIncrementalMeshChange) = false;
    PanelState::ActionState& action = state.actionState;

    updateCurrentMouseFromLocalPosition(e.getPosition());
    state.start = state.currentMouse;

    bool selectWithRight = getSetting(SelectWithRight) == 1;

    updateSelectionFrames();

    if(getSetting(Tool) == Tools::Selector) {
        setMouseDownStateSelectorTool(e);
    } else if (getSetting(Tool) == Tools::Pencil) {
        const auto pencil = PencilInteraction::action(e.mods.isLeftButtonDown(), e.mods.isRightButtonDown(), selectWithRight);
        action = pencil == PencilInteraction::Action::Create ? PanelState::PaintingCreate
                : pencil == PencilInteraction::Action::Edit ? PanelState::PaintingEdit : PanelState::Idle;

        if (actionIs(PaintingEdit)) {
            vertexTransformUndoer.start();
        }
    }

    else if(getSetting(Tool) == Tools::Nudge) {
        action = PanelState::Nudging;
    }

    bool createSucceeded = false;

    if(actionIs(CreatingVertex)) {
        createSucceeded = doCreateVertex();
    }

    if (actionIs(ClickSelecting)) {
        doClickSelect(e);
    }

    DBG(getName() + "::mouseDown action=" + actionName(action)
        + " buttons=" + describeMouseButtons(e)
        + " raw=(" + String(e.x) + "," + String(e.y) + ")"
        + " scaled=(" + String(state.currentMouse.x, 4) + "," + String(state.currentMouse.y, 4) + ")"
        + " left=" + String((int) e.mods.isLeftButtonDown())
        + " right=" + String((int) e.mods.isRightButtonDown())
        + " layerType=" + String(layerType)
        + " currentVertex=" + String::toHexString((int64) state.currentVertex)
        + " currentCube=" + String::toHexString((int64) state.currentCube));

    panel->setCursor();
    doExtraMouseDown(e);

    listeners.call(&InteractorListener::focusGained, this);

    refresh();

    // rasterizer should have added new point if applicable
    locateClosestElement();

    flag(DidIncrementalMeshChange) = createSucceeded || flag(DidMeshChange);
    flag(DidMeshChange) = flag(DidIncrementalMeshChange);
}


void Interactor::mouseUp(const MouseEvent& e) {
    if (actionIs(BoxSelecting) || actionIs(ClickSelecting) || actionIs(DraggingCorner)) {
        MeshSelectionRelease::prepare(!getSelected().empty(), {
            [this] {
                setMovingVertsFromSelected();
                return true;
            }, [this] {
                listeners.call(&InteractorListener::focusGained, this);
                return true;
            }, [this] {
                resizeFinalBoxSelection();
                return true;
            }
        });

        flag(SimpleRepaint) = true;
    }

    if(getSetting(Tool) == Tools::Pencil) {
        doMouseUpPencil(e);
    }

    vertexTransformUndoer.commitIfPending();
    selection.setBounds(0, 0, 0, 0);

    doExtraMouseUp();

    mouseFlag(FirstMove) = true;

    const auto release = PointListInteraction::effects(PointListInteraction::Phase::Release,
            { flag(DidMeshChange), false, flag(LoweredRes), getSetting(UpdateGfxRealtime) != 0,
              doesMeshChangeWarrantGlobalUpdate(), true, false });
    if (release.restoreDetail) {
        triggerRestoreUpdate();
    }

    DBG(getName() << "::mouseUp action=" << actionName(state.actionState)
                   << " buttons=" << describeMouseButtons(e)
                   << " didMeshChange=" << (int)flag(DidMeshChange)
                   << " selected=" << (int) getSelected().size()
                   << " moving=" << (int) state.selectedFrame.size());

    refresh();

    flag(LoweredRes) = false;
    flag(SimpleRepaint) = false;
}

void Interactor::mouseDrag(const MouseEvent& e) {
    const bool previousGestureChange = flag(DidMeshChange);
    flag(DidMeshChange) = false;
    flag(DidIncrementalMeshChange) = false;
    state.lastMouse = state.currentMouse;
    updateCurrentMouseFromLocalPosition(e.getPosition());

    bool selectWithRight = getSetting(SelectWithRight) == 1;

    const bool selectionButtonDown = PointListInteraction::selectionButton(
            e.mods.isLeftButtonDown(), e.mods.isRightButtonDown(), selectWithRight);
    const bool selectorEligible = !actionIs(BoxSelecting)
            && !actionIs(DraggingCorner)
            && !actionIs(ReshapingCurve)
            && getSetting(Tool) == Tools::Selector;

    if (PointListInteraction::selectsDraggedCurrent(
            actionIs(CreatingVertex), selectorEligible, selectionButtonDown)) {
        state.actionState = PanelState::DraggingVertex;

        if (!isDuplicateVertex(state.currentVertex) && state.currentVertex != nullptr) {
            getSelected().push_back(state.currentVertex);
            updateSelectionFrames();
        }
    }

    switch (state.actionState) {
//        case PanelState::Nudging:      doNudge(e);          break;
        case PanelState::MiddleZooming:  doDragMiddleZoom(e); break;
        case PanelState::BoxSelecting:   doBoxSelect(e);      break;
        case PanelState::DraggingCorner: doDragCorner(e);     break;
        case PanelState::PaintingCreate:
        case PanelState::PaintingEdit:   doDragPaintTool(e);  break;
        case PanelState::DraggingVertex: doDragVertex(e);     break;
        case PanelState::ReshapingCurve: doReshapeCurve(e);   break;
        default: break;
    }

    doExtraMouseDrag(e);

    const auto movement = PointListInteraction::effects(PointListInteraction::Phase::Movement,
            { flag(DidMeshChange), mouseFlag(FirstMove), flag(LoweredRes), getSetting(UpdateGfxRealtime) != 0,
              doesMeshChangeWarrantGlobalUpdate(), true, false });
    if (movement.reduceDetail) {
        triggerReduceUpdate();
    }

    showCoordinates();
    refresh();

    flag(DidIncrementalMeshChange) = flag(DidMeshChange);
    flag(DidMeshChange) = previousGestureChange || flag(DidIncrementalMeshChange);
    mouseFlag(FirstMove) = false;
}

void Interactor::mouseEnter(const MouseEvent& e) {
    auto localEvent = display != nullptr ? e.getEventRelativeTo(display.get()) : e;
    Point<int> localPos = localEvent.getPosition();
    int eventId = ++mouseEventCounter;
    mouseFlag(MouseOver) = true;

    const auto keys = CurvePresentation::authoringKeys(is3DInteractor());
    repo->getConsole().setMouseUsage(getMouseUsage());
    repo->getConsole().setKeys(keys);

    DBG(getName() + "::mouseEnter"
        + " event=" + String(eventId)
        + " raw=(" + String(localPos.x) + "," + String(localPos.y) + ")"
        + " buttons=" + describeMouseButtons(e)
        + " component=" + (display != nullptr ? display->getName() : String("<none>")));


    focusGained();
    requestPanelRepaint();
}

void Interactor::mouseExit(const MouseEvent& e) {
    auto localEvent = display != nullptr ? e.getEventRelativeTo(display.get()) : e;
    Point<int> localPos = localEvent.getPosition();
    int eventId = ++mouseEventCounter;
    state.resetMouseFlags();
    wasPollingMouseOver = false;
    lastPolledMouse = Point<int>(-1, -1);

    DBG(getName() + "::mouseExit"
        + " event=" + String(eventId)
        + " raw=(" + String(localPos.x) + "," + String(localPos.y) + ")"
        + " buttons=" + describeMouseButtons(e)
        + " component=" + (display != nullptr ? display->getName() : String("<none>")));

    requestPanelRepaint();
}

void Interactor::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) {
    float yInc = wheel.deltaY;
    int tool = getSetting(Tool);
    const auto action = ViewportNavigation::wheelAction(
            yInc, wheel.isSmooth, e.mods.isShiftDown(), e.mods.isCommandDown(),
            std::pow(ZoomPanel::zoomRatio, wheelZoomSensitivity));

    if (action.kind == ViewportNavigation::WheelKind::Pan) {
        ZoomRect& rect = panel->zoomPanel->rect;

        rect.x = ViewportNavigation::panStart(rect, action);
        panel->constrainZoom();

        return;
    }

    if (tool == Tools::Axe) {
        if (const auto radius = AxeToolInteraction::wheelRadius(realValue(PencilRadius), yInc,
                wheel.isSmooth, e.mods.isShiftDown(), e.mods.isCommandDown())) {
            realValue(PencilRadius) = *radius;
            showConsoleMsg(AxeToolInteraction::radiusFeedback(*radius));
        }
    } else {
        state.currentMouse = Vertex2(-1, 0);
        if (action.kind == ViewportNavigation::WheelKind::ZoomIn) {
            panel->zoomPanel->zoomIn(action.vertical, e.x, e.y, action.ratio);
        }

        if (action.kind == ViewportNavigation::WheelKind::ZoomOut) {
            panel->zoomPanel->zoomOut(action.vertical, e.x, e.y, action.ratio);
        }
    }
}

void Interactor::addToArray(const Array<Vertex*>& src, vector<VertexFrame>& dst) {
    Mesh2DSelection::appendFrames(src, dst, dims);
}

void Interactor::updateSelectionFrames(MovingFrames moving) {
    if (moving == MovingFrames::Rebuild) {
        const auto morph = getModPosition();
        const auto slidingLines = getLinesToSlideOnSingleSelect();
        Mesh2DSelection::prepareMovingFrames({ state.singleXY, state.singleHorz, state.singleAll },
                state.currentCube, state.currentVertex, slidingLines, dims, morph,
                [this](VertCube* cube, Vertex* vertex) { return getVerticesToMove(cube, vertex); });
    }

    setMovingVertsFromSelected();

    state.cornersStart.clear();

    for (auto& selectionCorner : selectionCorners) {
        state.cornersStart.push_back(selectionCorner);
    }

    const auto pivots = Mesh2DSelection::selectionPivots(getSelected(), dims, positioner->getMorphPosition(),
            rasterizerWrapsVertices(), vertexProps.isEnvelope, reduceData);
    std::copy(pivots.begin(), pivots.end(), state.pivots.begin());

    listeners.call(&InteractorListener::selectionChanged, getMesh(), state.selectedFrame);
}

void Interactor::deselectAll(bool forceDeselect) {
    vector<Vertex*>& selected = getSelected();
    selected.clear();

    resetFinalSelection();
    updateSelectionFrames();

    requestPanelRepaint();
}

void Interactor::eraseSelected() {
    vector<Vertex*>& selected = getSelected();

    if(selected.empty()) {
        return;
    }

    Mesh* mesh = getMesh();

    if(mesh == nullptr) {
        return;
    }

    const auto target = captureMeshMembershipTarget();
    const bool pendingTransform = vertexTransformUndoer.isPending();
    const bool loweredDetail = flag(LoweredRes);
    vertexTransformUndoer.commitIfPending();
    if (!target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return;
    }
    if (pendingTransform) {
        const auto release = PointListInteraction::effects(PointListInteraction::Phase::Release,
                { flag(DidMeshChange) || loweredDetail, false, loweredDetail, getSetting(UpdateGfxRealtime) != 0,
                  doesMeshChangeWarrantGlobalUpdate(), true, false });
        if (release.restoreDetail) {
            triggerRestoreUpdate();
        }
    }
    if (dims.numHidden() == 0) {
        auto mutation = PointListMutation::prepareErase(*mesh, selected);
        if (mutation) {
            PointListMutationAction::apply(*this, std::move(*mutation));
        }
        return;
    }

    auto plan = MeshCubeRemovalPlan::selected(*mesh, selected);
    if (!plan) {
        return;
    }
    auto removal = MeshRemovalOperation::prepare(*mesh, std::move(*plan), is3DInteractor());
    if (!removal || !CubeMembershipActions::apply(*this, std::move(*removal))
            || !target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return;
    }
    mesh->validate();
    updateSelectionFrames();
    if (!target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return;
    }
    resetFinalSelection();
    flag(DidMeshChange) = !pendingTransform;
    if (pendingTransform) {
        state.resetActionState();
        flag(LoweredRes) = false;
        flag(DidIncrementalMeshChange) = false;
    }
}

void Interactor::associateTo(Panel* panel, bool registerMouseListener) {
    if (display != nullptr) {
        display->removeMouseListener(this);
    }

    this->panel = panel;
    this->display = panel->comp;

    if (display != nullptr) {
        if (registerMouseListener) {
            display->addMouseListener(this, false);
        }
        startTimerHz(30);
    } else {
        stopTimer();
    }
}

void Interactor::init() {
    positioner = &repo->getMorphPosition();
}

Vertex* Interactor::findClosestVertex() {
    return findClosestVertex(state.currentMouse);
}

Vertex* Interactor::findClosestVertex(const Vertex2& pointer) {
    return MeshSelectionGeometry::closestVertex(getMesh()->getVerts(), dims, getModPosition(), pointer).vertex;
}

void Interactor::commitPath(const MouseEvent& e) {
    if (pencilPath.empty()) {
        return;
    }

    if (actionIs(PaintingCreate)) {
        MorphPosition morphPos = getModPosition();

        ScopedLock sl(vertexLock);

        if (Mesh* mesh = getMesh()) {
            UndoableMeshProcess commitProcess(this, "Pencil draw");

            for(auto& v : pencilPath) {
                auto* vert = new Vertex();

                vert->values[Vertex::Time] = morphPos.time;
                vert->values[Vertex::Red ] = morphPos.red;
                vert->values[Vertex::Blue] = morphPos.blue;
                vert->values[Vertex::Amp]  = 0.5f;

                vert->values[dims.x]       = v.x;    //will overwrite whichever axis we're on
                vert->values[dims.y]       = v.y;

                mesh->addVertex(vert);
            }
        }

        flag(DidMeshChange) = true;
    }
}

void Interactor::doExtraMouseMove(const MouseEvent& e) {
    auto localEvent = display != nullptr ? e.getEventRelativeTo(display.get()) : e;
    doExtraMouseMoveAt(localEvent.getPosition());
}

void Interactor::doExtraMouseMoveAt(Point<int> localPos) {
    ignoreUnused(localPos);
}

void Interactor::doExtraMouseDown(const MouseEvent& e) {
}

bool Interactor::locateClosestElement() {
    ScopedLock sl(vertexLock);

    Vertex* lastCurrent = state.currentVertex;

    return Util::assignAndWereDifferent(state.currentVertex, findClosestVertex());
}

void Interactor::doZoomExtra(bool commandDown) {
    resizeFinalBoxSelection();
}

void Interactor::resetState() {
    ScopedLock sl(vertexLock);

    state.reset();
    depthVerts.clear();
    getSelected().clear();
    state.selectedFrame.clear();

    resetFinalSelection();
    doFurtherReset();
}

void Interactor::showCoordinates() {
    showConsoleMsg(CurvePresentation::pointerCoordinates(state.currentMouse.x, state.currentMouse.y));
}

void Interactor::resizeFinalBoxSelection(bool recalculateFromVerts) {
    if (display == nullptr) {
        resetFinalSelection();
        return;
    }

    vector<Vertex*>& selected = getSelected();

    if (selected.size() < 2) {
        resetFinalSelection();
        return;
    }

    if (recalculateFromVerts) {
        const auto box = MeshSelectionGeometry::selectionBox(
                selected, dims, rasterizerWrapsVertices(), selectionViewport(*panel, *display));
        if (!box.valid || !box.active) {
            resetFinalSelection();
            if (!box.valid) {
                selected.clear();
            }
            return;
        }
        finalSelection = box.bounds;
        selectionCorners.assign(box.corners.begin(), box.corners.end());
    }
    MeshSelectionGeometry::constrainSelectionCorners(
            selectionCorners.data(), 4, display->getWidth(), display->getHeight());

   #if USE_CORNERS
    Vertex2& a = selectionCorners[0];
    Vertex2& b = selectionCorners[1];
    Vertex2& c = selectionCorners[2];
    Vertex2& d = selectionCorners[3];
    int cornerSize = 10;
    roundedCorners.clear();
    roundedCorners.push_back(getSpacedVertex(cornerSize, a, b));
    roundedCorners.push_back(getSpacedVertex(cornerSize, b, a));
    roundedCorners.push_back(getSpacedVertex(cornerSize, b, c));
    roundedCorners.push_back(getSpacedVertex(cornerSize, c, b));

    roundedCorners.push_back(getSpacedVertex(cornerSize, c, d));
    roundedCorners.push_back(getSpacedVertex(cornerSize, d, c));
    roundedCorners.push_back(getSpacedVertex(cornerSize, d, a));
    roundedCorners.push_back(getSpacedVertex(cornerSize, a, d));
   #endif

    panel->grabTex->rect.setPosition(SelectionOverlayPresentation::gripPosition(
            selectionCorners.data(), selectionCorners.size()));
}

void Interactor::resetFinalSelection() {
    finalSelection.setBounds(-10, -10, 0, 0);
    selectionCorners.clear();
}

void Interactor::doDragMiddleZoom(const MouseEvent& e) {
    flag(SimpleRepaint) = true;
    ViewportNavigation::middleZoom(panel->zoomPanel->rect, panel->getViewportBounds(), e.x,
                                   state.lastMouse.y, state.currentMouse.y);
}

void Interactor::doBoxSelect(const MouseEvent& e) {
    vector<Vertex*>& selected = getSelected();
    bool removing = e.mods.isCommandDown();
    selection = SelectionTransform::marquee(e.mouseDownPosition, e.position);
    flag(SimpleRepaint) = true;
    vector<Vertex*> affectedVerts;

    bool doDimensionCheck = shouldDoDimensionCheck();
    MorphPosition morphPos = getModPosition();

    if (doDimensionCheck) {
        if (auto* itr3D = dynamic_cast<Interactor3D*>(this)) {
            const auto snapshot = rasterizerSnapshot();
            const auto hits = MeshSurfaceSelection::interceptsInBox(itr3D->getInterceptPairs(), dims, morphPos,
                    selectionViewport(*panel, *display), selection, {}, meshElementAdmission(snapshot));
            for (const auto& hit : hits) {
                affectedVerts.push_back(hit.vertex);
            }
        } else {
            auto snapshot = rasterizerSnapshot();
            const auto hits = Mesh2DSelection::interceptsInBox(snapshot.intercepts(), morphPos,
                    selectionViewport(*panel, *display), selection, {}, meshElementAdmission(snapshot));
            for (const auto& hit : hits) {
                affectedVerts.push_back(hit.vertex);
            }
        }
    } else {
        if (Mesh* mesh = getMesh()) {
            const auto hits = MeshSelectionGeometry::pointsInBox(
                    mesh->getVerts(), dims, selectionViewport(*panel, *display), selection);
            for (const auto& hit : hits) {
                affectedVerts.push_back(hit.vertex);
            }
        }
    }
    SelectionTransform::mergeSelection(selected, affectedVerts, removing);
    resizeFinalBoxSelection();
}

void Interactor::doDragCorner(const MouseEvent& e) {
    if (mouseFlag(FirstMove)) {
        vertexTransformUndoer.start();
    }

    const int corner = getStateValue(HighlitCorner);
    const auto viewport = selectionViewport(*panel, *display);
    SelectionTransform::Pivots pivots;
    std::copy_n(state.pivots.begin(), pivots.size(), pivots.begin());
    const auto transform = SelectionTransform::frame(corner, e.mods.isCommandDown(),
            state.start, state.currentMouse, finalSelection, viewport, pivots);
    MeshSelectionTransform::Context context {
        dims, state.selectedFrame, collisionDetector,
        [this](Vertex* vertex, const Vertex2&) { return getVertexPhaseLimits(vertex); },
        vertexLimits[dims.x], vertexLimits[dims.y], shouldValidateCollisions()
    };
    const auto result = MeshSelectionTransform::apply(context, transform);
    if (!result.valid || !adoptCoordinateWrites(result.packet)) {
        return;
    }
    if (corner != PanelState::MoveHandle) {
        SelectionTransform::transformCorners(transform, state.cornersStart.data(),
                selectionCorners.data(), selectionCorners.size(), viewport);
    }

    flag(DidMeshChange) |= result.prepareLocal;
    flag(LoweredRes) = result.loweredDetail;
    resizeFinalBoxSelection(corner == PanelState::MoveHandle);
}

void Interactor::doDragPaintTool(const MouseEvent& e) {
    ScopedLock sl(vertexLock);

    if (PencilInteraction::appendPath(pencilPath, state.lastMouse, state.currentMouse, realValue(PencilSmooth))) {
        flag(SimpleRepaint) = true;
    }
}


void Interactor::setMouseDownStateSelectorTool(const MouseEvent& event) {
    const PointListInteraction::SelectorFacts facts {
        event.mods.isLeftButtonDown(), event.mods.isRightButtonDown(), event.mods.isMiddleButtonDown(),
        { event.mods.isCommandDown(), event.mods.isShiftDown(), event.mods.isAltDown() },
        getSetting(SelectWithRight) == 1, usesShiftLeftBoxSelection(), getStateValue(HighlitCorner) >= 0,
        mouseFlag(WithinReshapeThresh), isCurrentVertexHit(event.getPosition()), finalSelection.contains(event.getPosition())
    };
    if (!facts.left && facts.right) {
        mouseFlag(WithinReshapeThresh) = false;
    }
    using Action = PointListInteraction::SelectorAction;
    switch (PointListInteraction::selectorAction(facts)) {
        case Action::Select:
            state.actionState = PanelState::ClickSelecting;
            break;
        case Action::Create:
            state.actionState = PanelState::CreatingVertex;
            break;
        case Action::Reshape:
            state.actionState = PanelState::ReshapingCurve;
            break;
        case Action::BoxSelect:
            state.actionState = PanelState::BoxSelecting;
            break;
        case Action::DragCorner:
            state.actionState = PanelState::DraggingCorner;
            break;
        case Action::SelectConnected:
            state.actionState = PanelState::SelectingConnected;
            break;
        case Action::MiddleZoom:
            state.actionState = PanelState::MiddleZooming;
            break;
        case Action::ClearSelection:
            getSelected().clear();
            state.selectedFrame.clear();
            resetFinalSelection();
            flag(SimpleRepaint) = true;
            getStateValue(HighlitCorner) = -1;
            state.actionState = PanelState::Idle;
            break;
        case Action::Idle:
            state.actionState = PanelState::Idle;
            break;
    }
    if (facts.left && (actionIs(ClickSelecting) || actionIs(CreatingVertex))) {
        jassert(!finalSelection.contains(event.getPosition()));
    }
}

bool Interactor::isCurrentVertexHit(Point<int> pointer) {
    if (panel == nullptr || state.currentVertex == nullptr) {
        return false;
    }
    return MeshSelectionGeometry::vertexHit(
            { state.currentVertex->values[dims.x], state.currentVertex->values[dims.y] },
            { float(pointer.x), float(pointer.y) },
            { panel->getViewportBounds(), panel->getZoomPanel()->rect, panel->getWidth(), panel->getHeight() });
}


void Interactor::doDragVertex(const MouseEvent& e) {
    if (mouseFlag(FirstMove)) {
        vertexTransformUndoer.start();

        info(getName() << "::dragStart selected=" << (int) getSelected().size()
                       << " movingAll=" << (int) state.singleAll.size()
                       << " movingXY=" << (int) state.singleXY.size()
                       << " movingHorz=" << (int) state.singleHorz.size()
                       << " currentVertex=" << (int64) state.currentVertex
                       << " currentCube=" << (int64) state.currentCube
                       << " buttons=" << describeMouseButtons(e));
    }

    const auto drag = PointListInteraction::drag(state.lastMouse, state.currentMouse,
            { e.mods.isCommandDown(), e.mods.isShiftDown(), e.mods.isAltDown() }, getSelected().size());
    if (drag.diff.isntNull()) {
        flag(LoweredRes) = drag.lowersDetail;
    }

    moveSelectedVerts(drag.diff);

    listeners.call(&InteractorListener::selectionChanged, getMesh(), state.selectedFrame);
}

void Interactor::doReshapeCurve(const MouseEvent& e) {
}

void Interactor::setHighlitCorner(const MouseEvent& event, bool& wroteMessage) {
    const auto hit = MeshSelectionGeometry::selectionHandle(
            selectionCorners.data(), selectionCorners.size(), finalSelection, event.getPosition());
    getStateValue(HighlitCorner) = hit.edge;
    if (hit.edge >= 0) {
        flag(SimpleRepaint) = true;
    } else if (hit.inside) {
        getStateValue(HighlitCorner) = PanelState::MoveHandle;
        const auto feedback = SelectionOverlayPresentation::interiorFeedback();
        repo->getConsole().setMouseUsage(feedback.usage);
        repo->getConsole().setKeys(feedback.keys);
        repo->getConsole().write(feedback.text, feedback.priority);
        wroteMessage = true;
    }
}

void Interactor::doMouseUpPencil(const MouseEvent& e) {
    ScopedLock sl(vertexLock);

    PencilInteraction::appendEndpoint(pencilPath, state.currentMouse);
    commitPath(e);
    pencilPath.clear();

    flag(SimpleRepaint) = true;
}

void Interactor::validateMesh() {
    Mesh* mesh = getMesh();
    mesh->validate();

    locateClosestElement();
}

void Interactor::validateLinePhases() {
    if (auto* mesh = getMesh()) {
        MeshVertexMovement::normalizeLinePhases(*mesh, rasterizerWrapsVertices());
    }
}

void Interactor::transferLineProperties(VertCube const* from, VertCube* to1, VertCube* to2) {
    MeshSurfaceCut::transferProperties(*from, *to1, *to2);
}

void Interactor::performUpdate(UpdateType updateType) {
    if (updateType == Update) {
        updateDepthVerts();
        requestPanelRepaint();
    }

    if (updateType == Repaint) {
        requestPanelRepaint();
    }
}

void Interactor::reduceDetail() {
    getObj(Updater).update(getUpdateSource(), ReduceDetail);
}

void Interactor::restoreDetail() {
    getObj(Updater).update(getUpdateSource(), RestoreDetail);
}

void Interactor::doGlobalUIUpdate(bool force) {
    getObj(Updater).update(getUpdateSource(), Update);
}

void Interactor::updateDspSync() {
    performRasterizerUpdate(Update);
}

MeshInteractionRefresh::Hooks Interactor::interactionRefreshHooks() {
    MeshInteractionRefresh::Hooks hooks;
    hooks.prepareRaw = [this] {
        updateDspSync();
        return true;
    };
    hooks.updateLocal = [this] {
        performUpdate(Update);
        return true;
    };
    hooks.queueUpdate = [this] {
        triggerRefreshUpdate();
        return true;
    };
    hooks.updateOpposite = [this] {
        if (auto* opposite = getOppositeInteractor()) {
            opposite->performUpdate(Update);
        }
        return true;
    };
    hooks.repaint = [this] {
        requestPanelRepaint();
        return true;
    };
    hooks.warrantsGlobalUpdate = [this] { return doesMeshChangeWarrantGlobalUpdate(); };
    hooks.isCurrentActive = [this] { return isCurrentMeshActive(); };
    hooks.realtime = [this] { return getSetting(UpdateGfxRealtime) != 0; };
    hooks.extraUpdateCondition = [this] { return extraUpdateCondition(); };
    return hooks;
}

void Interactor::postUpdateMessage() {
    MeshInteractionRefresh::postUpdate(interactionRefreshHooks());
}

void Interactor::snapToGrid(Vertex2& position) {
    position = PointListInteraction::snap(position,
            { int(panel->vertMinorLines.size()), int(panel->horzMinorLines.size()) });
}

void Interactor::setRasterizer(Rasterization::Rasterizer* rasterizer) {
    this->rasterizer = rasterizer;
}

bool Interactor::rasterizerWrapsVertices() const {
    return rasterizer != nullptr && rasterizer->snapshotView().wrapsVertices();
}

int Interactor::getRasterizerPaddingSize() const {
    return rasterizer != nullptr ? rasterizer->snapshotView().paddingSize() : 0;
}

GuideCurveProvider* Interactor::getGuideCurveProvider() const {
    return repo != nullptr ? repo->getGuideCurveProviderPtr() : nullptr;
}

void Interactor::performRasterizerUpdate(UpdateType updateType) {
    if (rasterizer != nullptr && rasterizerUpdatesEnabled) {
        rasterizer->performUpdate(updateType);
    }
}

bool Interactor::isRasterizerSampleableAt(float x) const {
    if (rasterizer == nullptr) {
        return false;
    }

    return rasterizer->sampler().isSampleableAt(x);
}

float Interactor::sampleRasterizerAt(double angle) const {
    if (rasterizer == nullptr) {
        return 0.f;
    }

    return rasterizer->sampler().sampleAt(angle);
}

Rasterization::SnapshotView Interactor::rasterizerSnapshot() const {
    static RasterizerData emptyData;

    if (rasterizer == nullptr) {
        return Rasterization::SnapshotView(emptyData);
    }

    return rasterizer->snapshotView();
}

float Interactor::getDragMovementScale(VertCube* cube) {
    if (cube == nullptr) {
        return 1.f;
    }
    const auto morph = getModPosition();
    const auto viewport = selectionViewport(*panel, *display);
    return CurveReshapeStrategy::movementScale(cube,
            { dims, state.currentMouse, morph, viewport,
              [this](int dimension) { return positioner->getValue(dimension); },
              [this](int dimension) { return isDimensionLinked(dimension); } });
}

bool Interactor::isDimensionLinked(int dimension) {
    if (repo == nullptr) {
        return false;
    }
    switch (dimension) {
        case Vertex::Time: return getSetting(LinkYellow) == 1;
        case Vertex::Red:  return getSetting(LinkRed) == 1;
        case Vertex::Blue: return getSetting(LinkBlue) == 1;
        default:           return false;
    }
}

void Interactor::updateDepthVerts() {
    const ScopedLock lock(vertexLock);
    if (positioner == nullptr || getMesh() == nullptr) {
        return;
    }
    const auto ranges = Mesh2DSelection::captureDepthRanges(dims, *positioner);
    Mesh2DSelection::prepareViewable(depthVerts, getMesh()->getVerts(), dims, ranges);
    meshAuxiliaryPrepared(getMesh());
}

void Interactor::moveSelectedVerts(const Vertex2& diff) {
    auto& selected = getSelected();
    if (selected.empty() || state.currentVertex == nullptr) {
        return;
    }
    PointListInteraction::MotionFacts facts;
    facts.diff = diff;
    facts.start = state.start;
    facts.pointer = state.currentMouse;
    facts.grid = { int(panel->vertMinorLines.size()), int(panel->horzMinorLines.size()) };
    facts.snap = getSetting(SnapMode) != 0;
    facts.selectedCount = selected.size();
    if (facts.snap && selected.size() == 1) {
        const auto keys = ModifierKeys::getCurrentModifiers();
        facts.modifiers = { keys.isCommandDown(), keys.isShiftDown(), keys.isAltDown() };
        for (const auto& frame : state.singleXY) {
            if (frame.vert == state.currentVertex) {
                facts.origin = &frame.origin;
                break;
            }
        }
    }
    facts.xLimits = getVertexPhaseLimits(state.currentVertex);
    facts.yLimits = vertexLimits[dims.y];
    const auto motion = PointListInteraction::motion(
            { state.currentVertex->values[dims.x], state.currentVertex->values[dims.y] }, facts);
    const auto ownerMorph = positioner->getMorphPosition();
    MeshVertexMovement::Context context {
        *getMesh(), dims, { state.singleXY, state.singleHorz, state.singleAll }, collisionDetector,
        ownerMorph, reduceData, [this](Vertex* vertex) { return getVertexPhaseLimits(vertex); },
        facts.xLimits, facts.yLimits, shouldDoDimensionCheck(), is3DInteractor(), rasterizerWrapsVertices(),
        shouldValidateCollisions(), vertexProps.isEnvelope
    };
    const auto result = MeshVertexMovement::apply(context, motion);
    if (result.valid && adoptCoordinateWrites(result.packet)) {
        flag(DidMeshChange) |= result.prepareLocal;
    }
}

Mesh* Interactor::getMesh() {
    return getObj(MeshLibrary).getCurrentMesh(layerType);
}

void Interactor::doClickSelect(const MouseEvent& e) {
    info(getName() << "::doClickSelect before selected=" << (int) getSelected().size()
                   << " currentVertex=" << (int64) state.currentVertex
                   << " currentCube=" << (int64) state.currentCube
                   << " buttons=" << describeMouseButtons(e));

    MeshClickSelection::Hooks hooks;
    hooks.fallback = [this] { return findClosestVertex(); };
    hooks.repaint = [this] { flag(SimpleRepaint) = true; };
    hooks.refreshBounds = [this] { resizeFinalBoxSelection(); };
    hooks.prepareSelectedFrames = [this] { setMovingVertsFromSelected(); };
    hooks.prepareFramesAndNotify = [this] {
        updateSelectionFrames();
        return true;
    };
    hooks.updateOpposite = [this] {
        if (auto* opposite = getOppositeInteractor()) {
            opposite->performUpdate(Update);
        }
    };
    MeshClickSelection::apply({ getSelected(), state.currentVertex, dims.numHidden() > 0 }, e.mods.isShiftDown(), hooks);
}

bool Interactor::doCreateVertex() {
    auto* vertex = new Vertex();

    vertex->values[Vertex::Phase] = 0.5f;
    vertex->values[Vertex::Amp] = 0.5f;

    for(int i = 0; i < dims.numHidden(); ++i) {
        vertex->values[dims.hidden[i]] = positioner->getValue(dims.hidden[i]);
    }

    vertex->values[dims.x] = state.currentMouse.x;
    vertex->values[dims.y] = state.currentMouse.y;

    Mesh* mesh = getMesh();

    if(mesh == nullptr) {
        return false;
    }

    vector<Vertex*> before = mesh->getVerts();

    {
        ScopedLock sl(vertexLock);

        state.currentVertex = vertex;
        mesh->addVertex(vertex);
        vector<Vertex*> after = mesh->getVerts();

        auto* addVertexAction = new UpdateVertexVectorAction(this, &mesh->getVerts(), before, after, false);
        getObj(EditWatcher).addAction(addVertexAction);

        vector<Vertex*>& selected = getSelected();

        selected.clear();
        selected.push_back(state.currentVertex);

        resetFinalSelection();
        updateSelectionFrames();
    }

    // if we've got more dimensions, this isn't creating a line, so won't require a rerasterize
    if (dims.numHidden() > 0) {
        flag(SimpleRepaint) = true;
        performUpdate(Update);

        if(Interactor* opposite = getOppositeInteractor()) {
            opposite->performUpdate(Update);
        }
    } else {
        // however if we do not, rasterization only needs these two axes (x and y)
        flag(DidMeshChange) = true;
    }

    return true;
}

MouseUsage Interactor::getMouseUsage() {
    return MouseUsage(true, true, true, true);
}

float Interactor::getVertexClickProximityThres() {
    return 0.06f * panel->zoomPanel->rect.w;
}

void Interactor::refresh() {
    MeshInteractionRefresh::refresh({ flag(DidMeshChange), flag(LoweredRes), flag(SimpleRepaint) },
            interactionRefreshHooks());
}

bool Interactor::doesMeshChangeWarrantGlobalUpdate() {
    if (!isCurrentMeshActive()) {
        return false;
    }

    return true;
}

bool Interactor::shouldValidateCollisions() const {
    return getObj(Settings).getGlobalSettingValue(AppSettings::CollisionDetection) == 1;
}

vector<Vertex*>& Interactor::getSelected() {
    return getObj(MeshLibrary).getSelectedByType(layerType);
}

bool Interactor::commitCubeAdditionIfValid(std::shared_ptr<MeshCubeInsertion> insertion) {
    Mesh* mesh = getMesh();
    const auto captured = captureMeshMembershipTarget();
    auto* addedCube = insertion->cube();
    if (shouldValidateCollisions()) {
        collisionDetector.setCurrentSelection(mesh, addedCube);
        if (!collisionDetector.validate()) {
            const bool restored = insertion->undo(*mesh);
            jassert(restored);
            collisionDetector.retireCube(addedCube);
            state.currentVertex = nullptr;
            state.currentCube = nullptr;
            showImportant("Could not add line due to collision");
            return false;
        }
    }
    if (!CubeMembershipActions::adopt(*this, std::move(insertion))) {
        return false;
    }
    if (!captured.resolve || captured.resolve() != mesh || !captured.current || !captured.current()
            || !captured.effective || !captured.effective()) {
        return false;
    }
    flag(DidMeshChange) = false;
    state.currentVertex = findLinesClosestVertex(addedCube, state.currentMouse);
    state.currentCube = addedCube;
    return true;
}

vector<VertCube*> Interactor::getLinesToSlideOnSingleSelect() {
    return {};
}

Array<Vertex*> Interactor::getVerticesToMove(VertCube* cube, Vertex* startVertex) {
    return MeshSelectionGeometry::linkedTargets(cube, startVertex, dims,
            { isDimensionLinked(Vertex::Time), isDimensionLinked(Vertex::Red), isDimensionLinked(Vertex::Blue) });
}

void Interactor::setMovingVertsFromSelected() {
    const MeshSelectionGeometry::Links links {
        isDimensionLinked(Vertex::Time), isDimensionLinked(Vertex::Red), isDimensionLinked(Vertex::Blue)
    };
    const auto morph = positioner != nullptr ? positioner->getMorphPosition() : MorphPosition();
    Mesh2DSelection::prepareSelectedFrames(state.selectedFrame, getSelected(), dims, morph, links,
                                         vertexProps.isEnvelope, reduceData);
}

MorphPosition Interactor::getModPosition(bool adjust) {
    if (!adjust) {
        return positioner->getMorphPosition();
    }
    const auto channel = scratchesTime && panel != nullptr
            ? std::optional<int>(panel->getLayerScratchChannel()) : std::nullopt;
    return Mesh2DSelection::interactionMorph(*positioner, ignoresTime, scratchesTime, channel);
}

Range<float> Interactor::getVertexPhaseLimits(Vertex* vert) {
    return vertexLimits[dims.x];
}

bool Interactor::addNewCube(float startTime, float phase, float amp, float curveShape) {
    return addNewCube(startTime, phase, amp, curveShape, getCube());
}

bool Interactor::addNewCube(float startTime, float phase, float amp, float curveShape, const MorphPosition& box) {
    const ScopedLock lock(vertexLock);
    vector<Intercept> oppositeIntercepts;
    bool is3D = false;
    if (is3DInteractor()) {
        if (auto* opposite = getOppositeInteractor()) {
            auto oppositeSnapshot = opposite->rasterizerSnapshot();
            oppositeIntercepts = oppositeSnapshot.intercepts();
            is3D = true;
        }
    }
    if (!positioner->usesLineDepthFor(dims.x)) {
        startTime = 0;
    }
    auto* mesh = getMesh();
    if (mesh == nullptr) {
        return false;
    }
    DBG(getName() + "::addNewCube startTime=" + String(startTime, 4)
            + " phase=" + String(phase, 4) + " amp=" + String(amp, 4));
    auto snapshot = rasterizerSnapshot();
    const auto& outerIntercepts = is3D ? oppositeIntercepts : snapshot.intercepts();
    // The original 3D dispatcher uses the opposite view's count, but its
    // multiple-intercept helper reads this interactor's own prepared view.
    auto insertion = MeshPointCreation::apply(*mesh, {
            *mesh, snapshot.intercepts(), outerIntercepts.size(), getModPosition(), box,
            phase, amp, curveShape, dims.y, rasterizerWrapsVertices(), is3D }, getMorphPosition(), dims.x,
            suspendUndo ? MeshPointCreation::Order::Append : MeshPointCreation::Order::Sorted,
            [this](VertCube& cube) { adjustAddedLine(&cube); });
    if (!insertion) {
        return false;
    }
    if (suspendUndo) {
        return true;
    }
    return commitCubeAdditionIfValid(std::make_shared<MeshCubeInsertion>(std::move(*insertion)));
}


MorphPosition Interactor::getCube() {
    MorphPosition pos = getOffsetPosition(true);

    const float minLength = getRealConstant(MinLineLength);

    return MeshCubeConstruction::constrainInsertionBox(pos, minLength);
}

Vertex* Interactor::findLinesClosestVertex(VertCube* cube, const Vertex2& mouseXY, Vertex& pos) {
    return MeshSelectionGeometry::closestCorner(*cube, dims, mouseXY, pos, selectionViewport(*panel, *display));
}

Vertex* Interactor::findLinesClosestVertex(VertCube* cube, const Vertex2& mouseXY) {
    return findLinesClosestVertex(cube, mouseXY, getModPosition());
}

Vertex* Interactor::findLinesClosestVertex(
        VertCube* cube,
        const Vertex2& mouseXY,
        const MorphPosition& morph) {
    return MeshSelectionGeometry::closestCorner(*cube, dims, mouseXY, morph, selectionViewport(*panel, *display));
}

void Interactor::clearSelectedAndCurrent(const std::function<void()>& beforeNotify, bool notify) {
    getSelected().clear();
    state.selectedFrame.clear();
    state.singleAll.clear();
    state.singleHorz.clear();
    state.singleXY.clear();

    state.currentCube = nullptr;
    state.currentVertex = nullptr;

    if (beforeNotify) {
        beforeNotify();
    }
    if (notify) {
        listeners.call(&InteractorListener::selectionChanged, getMesh(), state.selectedFrame);
    }
}

void Interactor::resetSelection() {
    getSelected().clear();
    state.selectedFrame.clear();
    state.singleHorz.clear();
    state.singleXY.clear();
    state.singleAll.clear();

    listeners.call(&InteractorListener::selectionChanged, getMesh(), state.selectedFrame);
}

void Interactor::setAxeSize(float size) {
    state.realValues[PanelState::PencilRadius] = size;
}

bool Interactor::shouldDoDimensionCheck() {
    return dims.numHidden() > 0;
}

VertCube* Interactor::getClosestLine(Vertex* vert) {
    if (vert == nullptr || vert->getNumOwners() == 0) {
        return nullptr;
    }

    return MeshSelectionGeometry::closestOwner(*vert, positioner->getMorphPosition(), vertexProps.isEnvelope, reduceData);
}
