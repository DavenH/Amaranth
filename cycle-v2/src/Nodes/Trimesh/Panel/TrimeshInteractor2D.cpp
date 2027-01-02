#include "Nodes/Trimesh/Panel/TrimeshInteractor2D.h"

#include <App/SingletonRepo.h>
#include <App/Settings.h>
#include <Curve/Mesh/VertCube.h>
#include <Definitions.h>
#include <UI/Panels/Panel.h>

namespace CycleV2 {

namespace {

bool hasCompleteLineVertices(const VertCube& cube) {
    for (Vertex* vertex : cube.lineVerts) {
        if (vertex == nullptr) {
            return false;
        }
    }

    return true;
}

}

TrimeshInteractor2D::TrimeshInteractor2D(
        SingletonRepo* repo,
        const String& name,
        const Dimensions& dimensions) :
        SingletonAccessor(repo, name)
    ,   Interactor2D(repo, name, dimensions) {}

Range<float> TrimeshInteractor2D::getVertexPhaseLimits(Vertex* vertex) {
    return getSelected().size() == 1 && vertex == state.currentVertex
            ? adjacentVertexPhaseLimits(vertex)
            : Interactor2D::getVertexPhaseLimits(vertex);
}

void TrimeshInteractor2D::setMeshEditedCallback(
        std::function<void(TrimeshMeshEditEvent)> callback) {
    meshEditedCallback = std::move(callback);
}

void TrimeshInteractor2D::doExtraMouseMoveAt(Point<int> localPosition) {
    Interactor2D::doExtraMouseMoveAt(localPosition);

    if (isCurrentVertexHit(localPosition)) {
        mouseFlag(WithinReshapeThresh) = false;
        flag(SimpleRepaint) = true;
    }
}

void TrimeshInteractor2D::setExtraElements(float) {
    ScopedLock sl(vertexLock);

    if (state.currentCube == nullptr) {
        return;
    }

    if (!hasCompleteLineVertices(*state.currentCube)) {
        return;
    }

    if (Vertex* closest = findLinesClosestVertex(state.currentCube, state.currentMouse)) {
        state.currentVertex = closest;
    }
}

bool TrimeshInteractor2D::isCurrentVertexHit(Point<int> mousePosition) {
    if (panel == nullptr || state.currentCube == nullptr) {
        return false;
    }

    VertCube::ReductionData intercept;
    state.currentCube->getFinalIntercept(intercept, getMorphPosition());
    if (!intercept.pointOverlaps) {
        return false;
    }

    const Vertex2 pixelPosition(
            panel->sx(intercept.v.values[dims.x]),
            panel->sy(intercept.v.values[dims.y]));
    return pixelPosition.dist2(Vertex2(mousePosition.x, mousePosition.y)) <= 64.f;
}

void TrimeshInteractor2D::mouseDown(const MouseEvent& event) {
    Interactor2D::mouseDown(event);
    if (meshEditedCallback != nullptr) {
        meshEditedCallback({ false, false, true });
    }
}

bool TrimeshInteractor2D::doCreateVertex() {
    const bool created = Interactor2D::doCreateVertex();
    if (created && meshEditedCallback != nullptr) {
        meshEditGestureActive = true;
        meshEditedCallback({ false, false });
    }
    return created;
}

void TrimeshInteractor2D::mouseDrag(const MouseEvent& event) {
    const bool establishReshapeSelection = actionIs(ReshapingCurve)
            && !meshEditGestureActive;

    Interactor2D::mouseDrag(event);

    if (flag(DidIncrementalMeshChange) && meshEditedCallback != nullptr) {
        if (establishReshapeSelection) {
            meshEditedCallback({ false, false, true });
        }
        meshEditGestureActive = true;
        meshEditedCallback({ false, false });
    }
}

void TrimeshInteractor2D::mouseUp(const MouseEvent& event) {
    const bool meshChanged = flag(DidMeshChange);
    const bool createdVertex = actionIs(CreatingVertex);

    if (actionIs(BoxSelecting) || actionIs(ClickSelecting) || actionIs(DraggingCorner)) {
        vector<Vertex*>& selected = getSelected();

        if (!selected.empty()) {
            setMovingVertsFromSelected();
            listeners.call(&InteractorListener::focusGained, this);
            resizeFinalBoxSelection();
        }

        flag(SimpleRepaint) = true;
    }

    if (getSetting(Tool) == Tools::Pencil) {
        doMouseUpPencil(event);
    }

    selection.setBounds(0, 0, 0, 0);
    doExtraMouseUp();
    mouseFlag(FirstMove) = true;

    if (flag(DidMeshChange)) {
        performUpdate(Update);
    }

    refresh();
    flag(LoweredRes) = false;
    flag(SimpleRepaint) = false;

    if ((meshChanged || createdVertex || meshEditGestureActive)
            && meshEditedCallback != nullptr) {
        meshEditedCallback({ false, true });
    } else if (meshEditedCallback != nullptr) {
        meshEditedCallback({ false, true, true });
    }
    meshEditGestureActive = false;
}

void TrimeshInteractor2D::selectIntercept(int index) {
    {
        const ScopedLock lock(vertexLock);
        const auto snapshot = rasterizerSnapshot();
        if (!isPositiveAndBelow(index, (int) snapshot.intercepts().size())) {
            return;
        }
        const auto& intercept = snapshot.intercepts()[(size_t) index];
        if (intercept.cube == nullptr || !hasCompleteLineVertices(*intercept.cube)) {
            return;
        }
        auto* vertex = findLinesClosestVertex(intercept.cube, { intercept.x, intercept.y });
        if (vertex == nullptr) {
            return;
        }
        clearSelectedAndCurrent();
        state.currentCube = intercept.cube;
        state.currentIcpt = index;
        state.currentFreeVert = -1;
        addSelectedVertexOrToggle(vertex);
    }
    if (meshEditedCallback != nullptr) {
        meshEditedCallback({ false, true, true });
    }
}

void TrimeshInteractor2D::deleteSelected() {
    if (getSelected().empty()) {
        return;
    }
    eraseSelected();
    performUpdate(Update);
    if (meshEditedCallback != nullptr) {
        meshEditedCallback({ false, true });
    }
}

}
