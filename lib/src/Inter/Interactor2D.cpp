#include <memory>
#include <optional>
#include <unordered_set>
#include <utility>

#include "Interactor2D.h"
#include "CurveReshapeStrategy.h"
#include "MeshSelectionGeometry.h"
#include "Mesh2DSelection.h"
#include "PointListInteraction.h"
#include "PencilInteraction.h"
#include "HiddenPencilEdit.h"
#include "HiddenPencilCreate.h"
#include "CubeMembershipActions.h"
#include "../Algo/AutoModeller.h"
#include "../App/Settings.h"
#include "../App/SingletonRepo.h"
#include "../Array/BufferXY.h"
#include "../Curve/Mesh/VertCube.h"
#include "../Curve/Mesh/MeshCubeRemovalPlan.h"
#include "PointListMutationAction.h"
#include "../Thread/LockTracer.h"
#include "../UI/Panels/Panel.h"
#include "../Definitions.h"


Interactor2D::Interactor2D(SingletonRepo* repo, const String& name, const Dimensions& d) :
        Interactor(repo, name, d)
    ,   SingletonAccessor(repo, name) {
}

Interactor2D::~Interactor2D() = default;

bool Interactor2D::locateClosestElement() {
    if (!hasRasterizer()) {
        return Interactor::locateClosestElement();
    }
    const auto snapshot = rasterizerSnapshot();
    if (snapshot.intercepts().empty() && depthVerts.empty()) {
        return Interactor::locateClosestElement();
    }
    const auto morph = selectionMorphPosition();
    const Mesh2DSelection::Current previous {
        state.currentVertex, state.currentCube, state.currentIcpt, state.currentFreeVert, getStateValue(CurrentCurve)
    };
    const ScopedLock lock(vertexLock);
    const auto result = Mesh2DSelection::locate({ getMesh()->getVerts(), snapshot.intercepts(), depthVerts, dims, morph,
            { panel->getViewportBounds(), panel->getZoomPanel()->rect, display->getWidth(), display->getHeight() },
            getRasterizerPaddingSize(), meshElementAdmission(snapshot) }, state.currentMouse, previous);
    state.currentVertex = result.current.vertex;
    state.currentCube = result.current.cube;
    state.currentIcpt = result.current.interceptIndex;
    state.currentFreeVert = result.current.freeIndex;
    getStateValue(CurrentCurve) = result.current.curveIndex;
    if (result.changed) {
        flag(SimpleRepaint) = true;
    }
    return result.changed;
}

void Interactor2D::doExtraMouseMove(const MouseEvent& e) {
    auto localEvent = display != nullptr ? e.getEventRelativeTo(display.get()) : e;
    doExtraMouseMoveAt(localEvent.getPosition());
}

void Interactor2D::doExtraMouseMoveAt(Point<int> localPos) {
    ScopedLock lock(vertexLock);
    const auto snapshot = rasterizerSnapshot();
    const auto hit = MeshSelectionGeometry::curveProximity(
            snapshot.waveX(), snapshot.waveY(), state.currentMouse,
            { panel->getViewportBounds(), panel->getZoomPanel()->rect, panel->getWidth(), panel->getHeight() },
            finalSelection.contains(localPos), getCurveProximityThreshold());
    mouseFlag(WithinReshapeThresh) = hit.within();
    if (!hit.inspected) {
        return;
    }
    if (hit.within()) {
        if (state.currentCube != nullptr || state.currentIcpt >= 0) {
            getStateValue(CurrentCurve) = curveIndexForWaveIndex(snapshot.curves(), hit.waveSegment);
        } else if (state.currentVertex != nullptr) {
            getStateValue(CurrentCurve) = curveIndexForClosestIntercept(
                    snapshot.intercepts(), state.currentVertex->values[dims.x], snapshot.paddingSize());
        }
    }
    flag(SimpleRepaint) = true;
}

int Interactor2D::curveIndexForClosestIntercept(
        const vector<Intercept>& intercepts, float x, int paddingSize) const {
    return MeshSelectionGeometry::closestInterceptIndex(intercepts, x, paddingSize);
}

int Interactor2D::curveIndexForWaveIndex(const vector<Curve>& curves, int waveIndex) const {
    int curveIndex = 0;

    for (int index = 1; index < (int) curves.size(); ++index) {
        const Curve& curve = curves[(size_t) index];
        if (curve.waveIdx <= curves[(size_t) (index - 1)].waveIdx
                || curve.waveIdx > waveIndex) {
            break;
        }
        curveIndex = index;
    }

    return curveIndex;
}

void Interactor2D::doExtraMouseDrag(const MouseEvent& e) {
    if(actionIs(PaintingEdit)) {
        commitPath(e);
    }
}

void Interactor2D::commitPath(const MouseEvent& e) {
    MorphPosition morphPos = getModPosition();

    if (actionIs(PaintingCreate)) {
        if (!pencilModeller) {
            pencilModeller = std::make_unique<AutoModeller>();
        }
        vector<Intercept> reducedPath = pencilModeller->modelToPath(pencilPath, 1.f, false);

        if(reducedPath.size() < 2) {
            return;
        }

        if (dims.numHidden() == 0) {
            auto* mesh = getMesh();
            if (mesh == nullptr) {
                return;
            }
            std::vector<std::unique_ptr<Vertex>> replacements;
            replacements.reserve(reducedPath.size());
            for (const auto& point : reducedPath) {
                auto vertex = std::make_unique<Vertex>(point.x, point.y);
                vertex->values[Vertex::Curve] = point.shp;
                replacements.push_back(std::move(vertex));
            }
            auto mutation = PointListMutation::prepareReplaceRange(*mesh,
                    reducedPath.front().x, reducedPath.back().x, std::move(replacements));
            if (mutation) {
                auto* last = mutation->inserted().empty() ? nullptr : mutation->inserted().back().vertex;
                if (PointListMutationAction::apply(*this, std::move(*mutation))) {
                    state.currentVertex = last;
                    flag(DidMeshChange) = true;
                }
            }
            return;
        }

        if (commitSpecializedPencilCreate(reducedPath, morphPos)) {
            return;
        }
        commitHiddenPencilCreate(reducedPath, morphPos);
    } else if (actionIs(PaintingEdit)) {
        auto snapshot = rasterizerSnapshot();
        const vector<Intercept>& icpts = snapshot.intercepts();

        if(pencilPath.size() < 2) {
            return;
        }

        bool haveChanged = false;
        bool useLines = shouldDoDimensionCheck();

        if (useLines) {
            const auto edit = PencilInteraction::hiddenEdit({ icpts, dims, pencilPath, morphPos,
                    state.currentMouse,
                    { panel->getViewportBounds(), panel->getZoomPanel()->rect,
                            display->getWidth(), display->getHeight() },
                    vertexLimits[dims.y], [this](VertCube* cube, Vertex* vertex) {
                        return getVerticesToMove(cube, vertex);
                    } });
            haveChanged = edit.valid && adoptCoordinateWrites(edit.packet) && edit.touched;
        } else if (Mesh* mesh = getMesh()) {
            const auto edits = PencilInteraction::editProposals(mesh->getVerts(), dims, pencilPath);
            VertexValueBatch packet;
            packet.writes.reserve(edits.size());
            for (const auto& edit : edits) {
                packet.writes.push_back({ edit.vertex, edit.delta });
            }
            if (!packet.apply() || !adoptCoordinateWrites(packet)) {
                return;
            }
            haveChanged = !edits.empty();
        }

        flag(DidMeshChange) |= haveChanged;
    }
}

bool Interactor2D::commitHiddenPencilCreate(const std::vector<Intercept>& fitted, const MorphPosition& morph) {
    auto* mesh = getMesh();
    const auto target = captureMeshMembershipTarget();
    const auto current = [&target, mesh] {
        return mesh != nullptr && target.resolve && target.resolve() == mesh && target.current && target.current();
    };
    if (!current()) {
        return false;
    }
    const auto snapshot = rasterizerSnapshot();
    const HiddenPencilCreate::Context context {
        fitted, snapshot.intercepts(), morph, getCube(), dims, snapshot.wrapsVertices()
    };
    std::optional<HiddenPencilCreate> command;
    {
        const ScopedLock lock(vertexLock);
        command = HiddenPencilCreate::prepare(*mesh, context);
    }
    if (!command) {
        return false;
    }
    std::vector<VertCube*> removed;
    if (command->removed()) {
        for (const auto& entry : command->removed()->cubes()) {
            removed.push_back(entry.cube);
        }
    }
    listeners.call(&InteractorListener::cubesRemoved, removed);
    if (!current()) {
        return false;
    }
    const MeshBeforeDetaching detaching = [this, mesh](const auto& cubes, const auto& vertices) {
        retireMeshElements(*mesh, cubes, vertices);
    };
    std::optional<MeshCubeReplacement> replacement;
    {
        const ScopedLock lock(vertexLock);
        replacement = command->apply(*mesh, context,
                [this](VertCube& cube) { adjustAddedLine(&cube); }, detaching);
    }
    if (!replacement) {
        return false;
    }
    auto delta = std::make_shared<MeshCubeReplacement>(std::move(*replacement));
    const bool accepted = CubeMembershipActions::adopt(*this, delta);
    if (!target.resolve || target.resolve() != mesh) {
        return false;
    }
    if (!accepted || !current()) {
        return false;
    }
    flag(DidMeshChange) = true;
    return true;
}

void Interactor2D::doReshapeCurve(const MouseEvent&) {
    auto snapshot = rasterizerSnapshot();

    if (state.currentVertex == nullptr) {
        return;
    }

    const auto frame = CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(),
            state.currentIcpt, snapshot.paddingSize(), state.currentVertex->values[dims.x],
            state.currentVertex->values[dims.y]);
    if (!frame) {
        return;
    }

    flag(LoweredRes) = true;

    {
        ScopedLock sl(vertexLock);

        vector<Vertex*>& selected = getSelected();
        PointListInteraction::applySelection(selected,
                { PointListInteraction::SelectionDisposition::Replace, state.currentVertex });
        updateSelectionFrames();
    }

    resetFinalSelection();

    const Array<Vertex*> movingVerts = getVerticesToMove(state.currentCube, state.currentVertex);
    const float dragScale = getDragMovementScale(state.currentCube);
    const float delta = CurveReshapeStrategy::sharpnessDelta(
            state.start.y,
            state.lastMouse.y,
            state.currentMouse.y,
            frame->controlY,
            panel->getZoomPanel()->rect.h,
            dragScale,
            frame->scaleY);
    const auto edits = CurveReshapeStrategy::applyDelta(movingVerts, delta);

    listeners.call(&InteractorListener::selectionChanged, getMesh(), state.selectedFrame);

    flag(DidMeshChange) |= edits && !edits->writes.empty();
}

void Interactor2D::removeLinesInRange(Range<float> phsRange, const MorphPosition& pos) {
    Mesh* mesh = getMesh();

    // remove interfering lines
    if (dims.numHidden() > 0) {
        const auto plan = MeshCubeRemovalPlan::range(*mesh, phsRange, pos, dims.x, reduceData);
        vector<VertCube*> linesToDelete;
        if (plan) {
            for (const auto& entry : plan->cubes) {
                linesToDelete.push_back(entry.cube);
            }
        }
        listeners.call(&InteractorListener::cubesRemoved, linesToDelete);
        if (plan) {
            std::unordered_set<Vertex*> removedPoints;
            for (const auto& entry : plan->vertices) {
                removedPoints.insert(entry.vertex);
            }
            for (const auto& entry : plan->cubes) {
                if (mesh->removeCube(entry.cube)) {
                    for (auto* point : entry.corners) {
                        if (removedPoints.count(point) != 0) {
                            mesh->removeVert(point);
                        }
                    }
                }
            }
        }
    } else {
        for(auto& vert : mesh->getVerts()) {
            if(phsRange.contains(vert->values[dims.x])) {
                mesh->removeVert(vert);
            }
        }
    }
}

bool Interactor2D::doCreateVertex() {
    progressMark

    ScopedLock sl(vertexLock);

    vector<Vertex*>& selected = getSelected();
    selected.clear();

    float startTime = getYellow();
    // todo what is the curve shape?
    DBG(getName() + "::doCreateVertex begin"
        + " mesh=" + String::toHexString((int64) getMesh())
        + " startTime=" + String(startTime, 4)
        + " mouse=(" + String(state.currentMouse.x, 4) + "," + String(state.currentMouse.y, 4) + ")");
    bool succeeded = addNewCube(startTime, state.currentMouse.x, state.currentMouse.y, 0.f);

    if (state.currentVertex != nullptr) {
        selected.push_back(state.currentVertex);
        flag(SimpleRepaint) = true;
    }

    updateSelectionFrames();

    Mesh* mesh = getMesh();
    DBG(getName() + "::doCreateVertex end"
        + " succeeded=" + String((int) succeeded)
        + " mesh=" + String::toHexString((int64) mesh)
        + " verts=" + String(mesh != nullptr ? mesh->getNumVerts() : -1)
        + " cubes=" + String(mesh != nullptr ? mesh->getNumCubes() : -1)
        + " currentVertex=" + String::toHexString((int64) state.currentVertex)
        + " currentCube=" + String::toHexString((int64) state.currentCube));

    return succeeded;
}

void Interactor2D::mouseDoubleClick(const MouseEvent& e) {
}

float Interactor2D::getVertexClickProximityThres() {
    return 0.15f;
}

Range<float> Interactor2D::getVertexPhaseLimits(Vertex* vert) {
    vector<Vertex*>& selected   = getSelected();
    ModifierKeys keys           = ModifierKeys::getCurrentModifiers();

    if (keys.isAltDown() && selected.size() == 1) {
        return adjacentVertexPhaseLimits(vert);
    }

    return Interactor::getVertexPhaseLimits(vert);
}

Range<float> Interactor2D::adjacentVertexPhaseLimits(Vertex* vertex) {
    const auto snapshot = rasterizerSnapshot();
    return MeshSelectionGeometry::adjacentPhaseLimits(
            vertex, snapshot.intercepts(), dims.x, panel->getZoomPanel()->rect.xMaximum,
            Interactor::getVertexPhaseLimits(vertex));
}
