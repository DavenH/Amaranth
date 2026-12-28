#include <algorithm>
#include <iterator>
#include <memory>
#include <utility>
#include "Interactor3D.h"
#include "Mesh2DSelection.h"
#include "MeshConnectedSelection.h"
#include "MeshSurfaceSelection.h"
#include "CubeMembershipActions.h"
#include "../Curve/Mesh/MeshSurfaceCut.h"
#include "../Curve/Mesh/MeshSurfaceConnection.h"
#include "SurfaceAxeOperation.h"
#include "SurfaceExtrusion.h"
#include "../Curve/Mesh/MeshVertexCoalescing.h"
#include "../App/EditWatcher.h"
#include "../App/Settings.h"
#include "../Curve/Mesh/EnvelopeMesh.h"
#include "../Curve/Mesh/CollisionDetector.h"
#include "../Curve/Mesh/SimpleIcpt.h"
#include "../Curve/Rasterization/Interpolation/TrilinearMeshSlicer.h"
#include "../Inter/UndoableMeshProcess.h"
#include "../Obj/Ref.h"
#include "../Thread/LockTracer.h"
#include "../UI/Panels/Panel.h"
#include "../UI/Panels/Panel3D.h"
#include "../Util/NumberUtils.h"
#include "../Util/CommonEnums.h"
#include "../Curve/Mesh/SurfaceLine.h"
#include "../Design/Updating/Updater.h"
#include "../Definitions.h"

Interactor3D::Interactor3D(
        SingletonRepo* repo,
        const String& name,
        const Dimensions& d
    ) : Interactor(repo, name, d)
    , canDoMiddleScroll(false), SingletonAccessor(repo, name) {
}

bool Interactor3D::locateClosestElement() {
    ScopedLock sl(vertexLock);
    const auto admission = meshElementAdmission();
    MeshSelectionGeometry::Viewport viewport {};
    if (!interceptPairs.empty() || !depthVerts.empty()) {
        viewport = { panel->getViewportBounds(), panel->getZoomPanel()->rect,
                     display->getWidth(), display->getHeight() };
    }
    const auto result = MeshSurfaceSelection::locate(
            { interceptPairs, depthVerts, dims, viewport, admission }, state.currentMouse,
            { state.currentVertex, state.currentCube, state.currentIcpt, state.currentFreeVert },
            [this] { return getModPosition(); });
    state.currentVertex = result.current.vertex;
    state.currentCube = result.current.cube;
    state.currentIcpt = result.current.interceptIndex;
    state.currentFreeVert = result.current.freeIndex;
    flag(SimpleRepaint) |= result.repaint;
    return result.changed;
}

void Interactor3D::doExtraMouseDown(const MouseEvent& e) {
    vector<Vertex*>& selected = getSelected();

    if (getSetting(Tool) == Tools::Axe) {
        doAxe(e);
    } else if (actionIs(SelectingConnected)) {
        ScopedLock sl(vertexLock);

        MeshConnectedSelection::selectPrimary(selected, state.currentVertex, dims.x);
        updateSelectionFrames();
    }
}


void Interactor3D::doDragPaintTool(const MouseEvent& e) {
    if (actionIs(PaintingCreate)) {
        /*
        float radiusSqr = pow(realValue(PencilSmooth), 2.f);
        float x, y, dist;

        MorphPosition pos = positioner->getOffsetPosition(true);

        float mx = state.currentMouse.x;
        float my = state.currentMouse.y;

        vector<Vertex*>& verts = getMesh()->verts;
        for(vector<Vertex*>::iterator it = verts.begin(); it != verts.end(); ++it)
        {
            if((dims.x == Vertex::Time &&
                    NumberUtils::within((**it)[Vertex::Red],  pos.red,  pos.redEnd()) &&
                    NumberUtils::within((**it)[Vertex::Blue], pos.blue, pos.blueEnd())) ||
                (dims.x == Vertex::Red &&
                    NumberUtils::within((**it)[Vertex::Time], pos.time, pos.timeEnd()) &&
                    NumberUtils::within((**it)[Vertex::Blue], pos.blue, pos.blueEnd())) ||
                (dims.x == Vertex::Blue &&
                    NumberUtils::within((**it)[Vertex::Time], pos.time, pos.timeEnd()) &&
                    NumberUtils::within((**it)[Vertex::Red],  pos.red,  pos.redEnd())))
            {
                x = (**it)[dims.x];
                y = (**it)[dims.y];

                dist = (x - mx) * (x - mx) + (y - my) * (y - my);

                if(dist < radiusSqr)
                {
                    float weight = dist / radiusSqr;
                    (**it)[dims.x] += weight * weight * (mx - state.lastMouse.y);
                    (**it)[dims.y] += weight * weight * (my - state.lastMouse.y);

                    NumberUtils::constrain((**it)[dims.x], vertexLimits[dims.x]);
                    NumberUtils::constrain((**it)[dims.y], vertexLimits[dims.y]);
                }
            }
        }
        */

        // wtf is this??
    }
}

void Interactor3D::mergeVertices(
        Vertex* firstSelected,
        Vertex* secondSelected,
        MergeActionType mergeAction) {
    ScopedLock sl(vertexLock);

    Mesh* mesh = getMesh();
    vector<Vertex*>& verts = mesh->getVerts();

    if(! firstSelected || ! secondSelected) return;
    if(firstSelected == secondSelected)     return;

    int numOwnersA = firstSelected->getNumOwners();
    int numOwnersB = secondSelected->getNumOwners();

    if(numOwnersA == 0 && numOwnersB == 0) {
        Vertex* toRemove = mergeAction == MergeAtFirst ? secondSelected : firstSelected;

        removeFromVector(verts, toRemove);
    }

    // one of the verts is connected to a linecube
    else if((numOwnersA == 1 && numOwnersB == 0) || (numOwnersA == 0 && numOwnersB == 1)) {
        mergeVerticesOneOwner(firstSelected, secondSelected, mergeAction);
    } else if (numOwnersA == 1 && numOwnersB == 1) {
        mergeVerticesBothOneOwner(firstSelected, secondSelected, mergeAction);
    } else if ((numOwnersA > 1 && numOwnersB == 1) || (numOwnersA == 1 && numOwnersB > 1)) {
        mergeVerticesOneAndManyOwners(firstSelected, secondSelected, mergeAction);
    } else if (numOwnersA > 1 && numOwnersB > 1) {
        mergeVerticesManyOwners(firstSelected, secondSelected, mergeAction);
    }

    flag(DidMeshChange) = true;
}

void Interactor3D::mergeVerticesManyOwners(Vertex* firstSelected, Vertex* secondSelected, MergeActionType mergeAction) {
    VertCube* containsBoth = getLineContaining(firstSelected, secondSelected);
    Mesh* mesh = getMesh();

    Array<VertCube*> ownersA = firstSelected->owners;
    Array<VertCube*> ownersB = secondSelected->owners;

    ownersA.removeFirstMatchingValue(containsBoth);
    ownersB.removeFirstMatchingValue(containsBoth);

    for (auto& it : ownersA) {
        VertCube::Face face = it->getFace(dims.x, firstSelected);

        // TODO: remove verts from face
    }
/*
    if(mergeAction == MergeAtFirst || mergeAction == MergeAtSecond)
    {
        Array<Vertex*>& secondVector = mergeAction == MergeAtFirst ? connectedB : connectedA;

        foreach(Vertex**, it, secondVector)
            mesh->removeVert(*it);
    }
*/
    mesh->removeCube(containsBoth);
}

void Interactor3D::mergeVerticesOneAndManyOwners(Vertex* firstSelected, Vertex* secondSelected,
                                                 MergeActionType mergeAction) {
    Vertex* ownedByMany  = firstSelected->getNumOwners() > 1 ? firstSelected : secondSelected;
    Vertex* ownedByOne   = ownedByMany == firstSelected ? secondSelected : firstSelected;

    VertCube* commonCube = getLineContaining(ownedByMany, ownedByOne);
    VertCube* otherLine  = (commonCube == ownedByMany->owners[0]) ? ownedByMany->owners[1] : ownedByMany->owners[0];

    Mesh* mesh = getMesh();

    Array<Vertex*> notContained;
    for (int i = 0; i < VertCube::numVerts; ++i) {
        Vertex* vert = commonCube->getVertex(i);
        bool otherLineContains = otherLine->indexOf(vert) != CommonEnums::Null;

        if (! otherLineContains) {
            notContained.add(vert);
        }
    }

    for (auto& it : notContained) {
        mesh->removeVert(it);
    }

    mesh->removeCube(commonCube);
}

void Interactor3D::mergeVerticesBothOneOwner(
        Vertex* firstSelected,
        Vertex* secondSelected,
        MergeActionType mergeAction) {
    VertCube* ownsFirst = firstSelected->owners.getFirst();
    VertCube* ownsSecnd = secondSelected->owners.getFirst();

    Mesh* mesh = getMesh();

    // these two share a linecube
    if(ownsFirst == ownsSecnd) {
        for(auto& lineVert : ownsFirst->lineVerts) {
            mesh->removeVert(lineVert);
        }

        getObj(EditWatcher).addAction(new VertexOwnershipAction(ownsFirst, false, ownsFirst->toArray()), false);
        ownsFirst->orphanVerts();
        mesh->removeCube(ownsFirst);

        state.currentCube   = nullptr;
        state.currentVertex = nullptr;
    } else {
        // these get the verts in their dimension order
        VertCube::Face faceA = ownsFirst->getFace(dims.x, firstSelected);
        VertCube::Face faceB = ownsSecnd->getFace(dims.x, secondSelected);

        bool pole = ownsFirst->poleOf(dims.x, firstSelected);
        ownsFirst->setFace(faceB, dims.x, pole);

        for(int i = 0; i < faceA.size(); ++i) {
            mesh->removeVert(faceA[i]);
        }
    }
}

void Interactor3D::moveVertsAndTest(const Array<Vertex*>& arr, float diff) {
    for (auto it : arr) {
        it->values[dims.x] += diff;
    }

    if (shouldValidateCollisions()) {
        collisionDetector.setCurrentSelection(getMesh(), arr);
        if(! collisionDetector.validate()) {
            for (auto it : arr) {
                it->values[dims.x] -= diff;
            }

            showConsoleMsg("Cannot merge due to line collision");
        }
    }
}

void Interactor3D::mergeVerticesOneOwner(
        Vertex* firstSelected,
        Vertex* secondSelected,
        MergeActionType mergeAction) {
    Vertex* hasOneOwner     = firstSelected->getNumOwners() == 1 ? firstSelected : secondSelected;
    Vertex* hasZeroOwners   = hasOneOwner == firstSelected ? secondSelected : firstSelected;

    float diffBA    = secondSelected->values[dims.x] - firstSelected->values[dims.x];
    VertCube* cube  = hasOneOwner->owners.getFirst();

    if(mergeAction == MergeAtFirst) {
        // move b over to a's position
        if (hasOneOwner == secondSelected) {
            VertCube::Face face = cube->getFace(dims.x, hasOneOwner);
            moveVertsAndTest(face.toArray(), diffBA);
        }
    } else if (mergeAction == MergeAtSecond || mergeAction == MergeAtCentre) {
        float diff = diffBA;

        if (mergeAction == MergeAtCentre) {
            diff = diffBA * 0.5f;
        } else if(hasOneOwner != firstSelected) {
            diff = -diffBA;
        }

        moveVertsAndTest(cube->toArray(), diff);
    }

    getMesh()->removeVert(hasZeroOwners);
}


bool Interactor3D::connectVertices(Vertex* a, Vertex* b) {
    const ScopedLock lock(vertexLock);
    auto* mesh = getMesh();
    if (mesh == nullptr || suspendUndo) {
        clearSelectedAndCurrent();
        return false;
    }
    const auto target = captureMeshMembershipTarget();
    if (!target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return false;
    }
    const MeshBeforeDetaching detaching = [this, mesh](const auto& cubes, const auto& vertices) {
        retireMeshElements(*mesh, cubes, vertices);
    };
    MeshSurfaceConnection::Outcome outcome { MeshSurfaceConnection::Outcome::Rejected };
    auto connection = MeshSurfaceConnection::apply(*mesh, a, b,
            { dims, getSetting(CurrentMorphAxis), positioner->getOffsetPosition(true), getMorphPosition(),
              shouldValidateCollisions() }, collisionDetector, detaching, nullptr, &outcome);
    if (!connection) {
        if (outcome == MeshSurfaceConnection::Outcome::Collision) {
            showImportant("Could not add line due to collision");
        }
        clearSelectedAndCurrent();
        return false;
    }
    auto delta = std::make_shared<MeshSurfaceConnection>(std::move(*connection));
    const bool accepted = CubeMembershipActions::adopt(*this, delta);
    if (!target.resolve || target.resolve() != mesh) {
        return false;
    }
    if (!accepted && delta->isApplied(*mesh)) {
        const bool restored = delta->undo(*mesh, detaching);
        jassert(restored);
    }
    if (!target.current || !target.current()) {
        return false;
    }
    if (accepted) {
        flag(DidMeshChange) = true;
    }
    clearSelectedAndCurrent();
    return accepted;
}

bool Interactor3D::connectSelected() {
    bool succeeded = false;
    vector<Vertex*>& selected = getSelected();

    if (MeshSurfaceConnection::acceptsSelection(selected.size())) {
        succeeded = connectVertices(selected[0], selected[1]);

        if (succeeded) {
            resetFinalSelection();
        }
    } else {
        showConsoleMsg("Select exactly two vertices to connect");
    }

    {
        ScopedLock sl(vertexLock);
        selected.clear();
        updateSelectionFrames();
    }

    flag(DidMeshChange) = succeeded;

    Interactor* opposite = getOppositeInteractor();
    if(opposite) {
        opposite->performUpdate(Update);
    }

    return succeeded;
}

void Interactor3D::copyVertices() {
    // TODO
    /*vector<Vertex*> copiedVerts;
    set<int> copiedIndices;
    int hash;

    for(vector<Vertex*>::iterator it = selected.begin(); it != selected.end(); ++it) {
        Vertex* copy = new Vertex();
        *copy = **it;

        copiedVerts.push_back(copy);
        getVerts()->push_back(copy);
    }

//  vector<VertCube*>& lines = getLines();
    for(int i = 0; i < (int) selected.size(); ++i) {
        VertCube* lines[] = { selected[i]->ownerA, selected[i]->ownerB };

        for(int k = 0; k < 2; k++) {
            for(int j = 0; j < selected.size(); ++j) {
                hash = 1000000 * jmax(i, j) + jmin(i, j);

                if(i != j && line->owns(selected[j]) && copiedIndices.find(hash) == copiedIndices.end()) {
                    copiedIndices.insert(hash);
                    (new VertCube(copiedVerts[i], copiedVerts[j], getMesh()));
                }

            }
        }
    }

    // put copied verts into selected vector
    selected.clear();
    copy(copiedVerts.begin(), copiedVerts.end(), inserter(selected, selected.end()));*/
}

void Interactor3D::extrudeVertices() {
    const ScopedLock lock(vertexLock);
    auto* mesh = getMesh();
    if (mesh == nullptr || suspendUndo) {
        return;
    }
    const auto target = captureMeshMembershipTarget();
    if (!target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return;
    }
    if (!SurfaceExtrusion::acceptsSelection(getSelected().size())) {
        return;
    }
    const MeshBeforeDetaching detaching = [this, mesh](const auto& cubes, const auto& vertices) {
        retireMeshElements(*mesh, cubes, vertices);
    };
    SurfaceExtrusion::Counts work;
    auto extrusion = SurfaceExtrusion::apply(*mesh, getSelected(), {
            { dims, getSetting(CurrentMorphAxis), positioner->getOffsetPosition(true), getMorphPosition(),
              shouldValidateCollisions() },
            state.currentMouse, getModPosition(),
            { panel->getViewportBounds(), panel->getZoomPanel()->rect, display->getWidth(), display->getHeight() }
        }, collisionDetector, detaching, &work);
    if (work.collisions != 0) {
        showImportant("Could not add line due to collision");
    }
    bool accepted {};
    if (extrusion) {
        auto delta = std::make_shared<SurfaceExtrusion>(std::move(*extrusion));
        clearSelectedAndCurrent({}, false);
        getSelected() = delta->selected();
        accepted = CubeMembershipActions::adopt(*this, delta);
        if (!target.resolve || target.resolve() != mesh) {
            return;
        }
        if (!accepted && delta->isApplied(*mesh)) {
            const bool restored = delta->undo(*mesh, detaching);
            jassert(restored);
        }
    }
    if (!target.current || !target.current()) {
        return;
    }
    if (!accepted) {
        clearSelectedAndCurrent();
    }
    updateSelectionFrames();
    resizeFinalBoxSelection(true);
    flag(DidMeshChange) = accepted;
}

// todo account for all dimensions
void Interactor3D::sliceLines(const Vertex2& start, const Vertex2& end) {
    ScopedLock sl(vertexLock);
    auto* mesh = getMesh();
    if (mesh == nullptr) {
        return;
    }
    const auto target = captureMeshMembershipTarget();
    if (!target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return;
    }
    const auto detaching = [this, mesh](const auto& cubes, const auto& vertices) {
        retireMeshElements(*mesh, cubes, vertices);
    };
    auto operation = SurfaceAxeOperation::apply(*mesh, dims, getOffsetPosition(true), { start, end }, detaching,
            [this](const VertCube& from, VertCube& low, VertCube& high) {
                transferLineProperties(&from, &low, &high);
            });
    if (!operation) {
        return;
    }
    auto delta = std::make_shared<SurfaceAxeOperation>(std::move(*operation));
    getSelected() = delta->selected();
    if (!CubeMembershipActions::adopt(*this, delta)
            || !target.resolve || target.resolve() != mesh || !target.current || !target.current()) {
        return;
    }
    // A positive cut retains the live outer frames prepared on mouse-down.
    updateSelectionFrames(delta->hasCut() ? MovingFrames::Retain : MovingFrames::Rebuild);
    if (target.resolve && target.resolve() == mesh && target.current && target.current()) {
        flag(DidMeshChange) = true;
    }
}

void Interactor3D::removeDuplicateVerts(
        vector<Vertex*>& affectedVerts,
        vector<VertCube*>& affectedCubes,
        bool deleteDupes) {
    auto& watcher = getObj(EditWatcher);
    MeshVertexCoalescing::removeDuplicates(*getMesh(), affectedVerts, affectedCubes, deleteDupes,
            { [&watcher](VertCube& cube, Vertex& vertex) {
                Vertex* point = &vertex;
                watcher.addAction(new VertexOwnershipAction(&cube, true, Array<Vertex*>(&point, 1)), false);
            }, {} });
}

void Interactor3D::glueCubes() {
    UndoableMeshProcess process(this, "Glue Cubes");

    if (isPositiveAndBelow(state.currentIcpt, (int) interceptPairs.size())) {
        SimpleIcpt& icpt = interceptPairs[state.currentIcpt];

        // we cannot glue an intercept
        if (icpt.pole == false) {
            Mesh* mesh = getMesh();

            VertCube* startingCube = icpt.parent;
            MorphPosition pos = positioner->getOffsetPosition(true);

            Array<VertCube*> currDivision;
            currDivision = startingCube->getAllAdjacentCubes(dims.x, pos);

            for (auto cube : currDivision) {
                VertCube::Face face1 = (cube)->getFace(dims.x, VertCube::LowPole);
                VertCube::Face face2 = (cube)->getFace(dims.x, VertCube::HighPole);

                // dedupe step will remove unneeded verts
                for(int i = 0; i < face1.size(); ++i)
                    *face1[i] = *face2[i];

                if (VertCube* behind = cube->getAdjacentCube(dims.x, VertCube::LowPole)) {
                    VertCube::Face lowFace = behind->getFace(dims.x, VertCube::HighPole);
                }

                mesh->removeCube(cube);
            }

            removeDuplicateVerts(mesh->getVerts(), mesh->getCubes(), false);

            flag(DidMeshChange) = true;
        }
    }
}

void Interactor3D::glueCubes(VertCube* cubeOne, VertCube* cubeTwo) {
    // TODO
}

void Interactor3D::commitPath(const MouseEvent& e) {
    ScopedLock sl(vertexLock);

    Mesh* mesh = getMesh();

    if(actionIs(PaintingEdit)) {
        doCommitPencilEditPath();
    }

    else if(actionIs(PaintingCreate))
    {
        if(pencilPath.empty()) {
            return;
        }

        MorphPosition pos = getModPosition();
        vector<Vertex*> addedVerts;

        {
            ScopedValueSetter setter(suspendUndo, true);
            UndoableMeshProcess commitPathProcess(this, "Pencil Path Created");

            for (auto & it : pencilPath) {
                auto* vert = new Vertex();

                vert->values[Vertex::Time] = pos.time;
                vert->values[Vertex::Red]  = pos.red;
                vert->values[Vertex::Blue] = pos.blue;
                vert->values[Vertex::Amp]  = 0.5f;

                //will overwrite whichever axis we're on
                vert->values[dims.y] = it.y;
                vert->values[dims.x] = it.x;

                addedVerts.push_back(vert);
                mesh->addVertex(vert);
            }

            for(int i = 0; i < (int) addedVerts.size() - 1; ++i) {
                connectVertices(addedVerts[i], addedVerts[i + 1]);
            }
        }

        flag(DidMeshChange) = true;
    }
}

VertCube* Interactor3D::getLineContaining(Vertex* a, Vertex* b) {
    if(a == b) {
        return nullptr;
    }

    VertCube* cube = nullptr;
    Mesh* mesh = getMesh();

    for (auto& it : mesh->getCubes()) {
        bool matchesA = false, matchesB = false;
        for (int i = 0; i < VertCube::numVerts; ++i) {
            Vertex* vert = it->getVertex(i);

            if (a == vert) {
                matchesA = true;
            }

            if (b == vert) {
                matchesB = true;
            }
        }

        if (matchesA && matchesB) {
            cube = it;
            break;
        }
    }

    return cube;
}

void Interactor3D::mergeSelectedVerts() {
    vector<Vertex*>& selected = getSelected();

    if (selected.size() == 2) {
        mergeVertices(selected[0], selected[1], MergeAtCentre);
    } else {
        showConsoleMsg("Must select two vertices to merge");
    }
}

bool Interactor3D::doCreateVertex() {
    ScopedLock sl(vertexLock);

    vector<Vertex*>& selected = getSelected();
    selected.clear();

    bool succeeded = addNewCube(state.currentMouse.x, state.currentMouse.y, 0.5f, 0.f);

    resetFinalSelection();
    setMovingVertsFromSelected();

    return succeeded;
}

void Interactor3D::doAxe(const MouseEvent& e) {
    ScopedLock sl(vertexLock);
    if (getMesh() == nullptr) {
        return;
    }
    const auto target = captureMeshMembershipTarget();
    const auto segment = MeshSurfaceCut::verticalSegment(state.currentMouse, realValue(PencilRadius));
    sliceLines(segment.start, segment.end);
    if (!target.current || !target.current()) {
        return;
    }
    state.actionState = PanelState::DraggingVertex;
    flag(DidMeshChange) = true;
}

float Interactor3D::getAverageDistanceFromCentre() {
    vector<Vertex*>& selected = getSelected();

    float sum = 0;
    float diffX, diffY;

    for (auto vert : selected) {
        diffX = vert->values[dims.x] - state.pivots[PanelState::CentrePivot].x;
        diffY = vert->values[dims.y] - state.pivots[PanelState::CentrePivot].y;
        sum += diffX * diffX + diffY * diffY;
    }

    return sqrtf(sum / float(selected.size()));
}

void Interactor3D::primaryDimensionChanged() {
    int newDim = getSetting(CurrentMorphAxis);
    auto it = std::find(dims.hidden.begin(), dims.hidden.end(), newDim);

    // this interactor had the new dim hidden
    // exchange the currnet x-dim with the new one
    if (it != dims.hidden.end()) {
        int xDimCopy = dims.x;
        dims.x = newDim;

        dims.hidden.erase(it);
        dims.hidden.push_back(xDimCopy);
    }

    updateRastDims();
}

void Interactor3D::updateRastDims() {
}

void Interactor3D::updateInterceptsWithMesh(Mesh* mesh) {
    if (!hasRasterizer()) {
        return;
    }

    ScopedLock sl(vertexLock);
    interceptPairs.clear();

    MorphPosition pos = getModPosition();

    bool wrapsVerts = rasterizerWrapsVertices();

    if(mesh == nullptr) {
        return;
    }

    MeshSurfaceSelection::appendPairs(interceptPairs, mesh->getCubes(),
            { dims, pos, wrapsVerts, vertexLimits[dims.y] }, reduceData);
    meshAuxiliaryPrepared(mesh);
}

void Interactor3D::sliceLines() {
    sliceLines(state.start, state.currentMouse);
}

void Interactor3D::doExtraMouseDrag(const MouseEvent& e) {
}

void Interactor3D::updateIntercepts() {
    Mesh* mesh = getMesh();

    updateInterceptsWithMesh(mesh);
}

void Interactor3D::shallowUpdate() {
    updateIntercepts();
    Interactor::performUpdate(Update);
}

int Interactor3D::getTableIndexY(float y, int size) {
    return jlimit(0, size - 1, int(y * (size - 1)));
}

void Interactor3D::doFurtherReset() {
    ScopedLock sl(vertexLock);

    interceptPairs.clear();
}

void Interactor3D::doExtraMouseUp() {
}

void Interactor3D::doCommitPencilEditPath() {
}

void Interactor3D::performUpdate(UpdateType updateType) {
    if (updateType == Update) {
        updateIntercepts();
        if (panel != nullptr) {
            panel->bakeTexturesNextRepaint();
        }
    }

    Interactor::performUpdate(updateType);
}

String Interactor3D::getZString(float val, int xIdx) {
    return {val * 2, 3};
}

String Interactor3D::getYString(
        float yVal,
        int yIndex,
        const Column& col,
        float fundFreq) {
    return {yVal, 3};
}
