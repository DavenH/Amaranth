#include <iterator>
#include <algorithm>
#include <utility>

#include <UI/Presentation/UndoHistoryPresentation.h>

#include "UndoableActions.h"
#include "Interactor.h"
#include "../App/MeshLibrary.h"
#include "../App/SingletonRepo.h"
#include "../Definitions.h"
#include "../../../cycle/src/Util/CycleEnums.h"
#include "../Design/Updating/Updater.h"
#include "../UI/Widgets/IconButton.h"
#include "../Util/CommonEnums.h"

bool NamedUndoableAction::undo() {
    haveUndone = true;
    undoDelegate();
    undoExtra();

    return true;
}

bool NamedUndoableAction::perform() {
    if (!haveUndone) {
        performExtra();
        return true;
    }

    performDelegate();
    performExtra();

    return true;
}

ResponsiveUndoableAction::ResponsiveUndoableAction(
        SingletonRepo* repo
    ,   int updateCode) :
            SingletonAccessor(repo, "ResponsiveUndoableAction" + String(updateCode))
        ,   updateCode(updateCode) {
}

void ResponsiveUndoableAction::undoExtra() {
    if (description.isNotEmpty()) {
        showConsoleMsg(String("Undoing ") + description);
    }

    triggerAsyncUpdate();
}

void ResponsiveUndoableAction::performExtra() {
    if (description.isNotEmpty()) {
        showConsoleMsg(description);
    }

    triggerAsyncUpdate();
}

void ResponsiveUndoableAction::handleAsyncUpdate() {
    doPreUpdateCheck();
    getObj(Updater).update(updateCode, Update);
    doPostUpdateCheck();
}

TransformVerticesAction::TransformVerticesAction(
        SingletonRepo* repo
    ,   int updateCode
    ,   Mesh* mesh
    ,   MeshMembershipTarget target
    ,   std::vector<Point> points
    ,   VertexCoordinateChange change
    ,   VertexTransformReplay replay) :
            ResponsiveUndoableAction (repo, updateCode)
        ,   mesh                     (mesh)
        ,   target                   (std::move(target))
        ,   points                   (std::move(points))
        ,   change                   (std::move(change))
        ,   replay                   (std::move(replay)) {
    description = UndoHistoryPresentation::transformVertices;
}

bool TransformVerticesAction::admitted() const {
    if (!target.resolve || target.resolve() != mesh || !replay.admitted()
            || points.size() != change.pointCount()) {
        return false;
    }
    const auto& vertices = mesh->getVerts();
    for (std::size_t index = 0; index < points.size(); ++index) {
        const auto& point = points[index];
        if (point.ordinal >= vertices.size() || vertices[point.ordinal] != point.expected
                || point.expected != change.entries()[index].vertex) {
            return false;
        }
    }
    return true;
}

bool TransformVerticesAction::write(VertexValueBatch::Direction direction) {
    return admitted() && change.apply(direction);
}

bool TransformVerticesAction::perform() {
    if (haveUndone) {
        return replayChange(VertexValueBatch::Direction::Forward);
    }
    VertexValueBatch packet;
    if (!admitted() || !change.preparePacket(VertexValueBatch::Direction::Inverse, packet)) {
        return false;
    }
    performExtra();
    return true;
}

bool TransformVerticesAction::undo() {
    haveUndone = true;
    return replayChange(VertexValueBatch::Direction::Inverse);
}

bool TransformVerticesAction::replayChange(VertexValueBatch::Direction direction) {
    if (!admitted()) {
        if (direction == VertexValueBatch::Direction::Inverse) {
            undoExtra();
        } else {
            performExtra();
        }
        return true;
    }
    if (!change.apply(direction)) {
        return false;
    }
    const auto prepare = replay.prepare;
    juce::WeakReference<TransformVerticesAction> alive(this);
    if (prepare) {
        prepare();
    }
    if (alive != nullptr) {
        if (direction == VertexValueBatch::Direction::Inverse) {
            alive->undoExtra();
        } else {
            alive->performExtra();
        }
    }
    return true;
}

void TransformVerticesAction::performDelegate() {
    write(VertexValueBatch::Direction::Forward);
}

void TransformVerticesAction::undoDelegate() {
    write(VertexValueBatch::Direction::Inverse);
}

UpdateVertexVectorAction::UpdateVertexVectorAction(
        Interactor* itr
    ,   vector<Vertex*>*        _elements
    ,   const vector<Vertex*>& _before
    ,   const vector<Vertex*>& _after
    ,   bool doUpdate) :
            ResponsiveUndoableAction(itr->getSingletonRepo(), itr->getUpdateSource())
        ,   itr(itr)
        ,   vertices(_elements)
        ,   before(_before)
        ,   after(_after) {
    updateCode = doUpdate ? itr->getUpdateSource() : CommonEnums::Null;

    int beforeSize   = _before.size();
    int afterSize    = _after.size();
    int difference   = afterSize - beforeSize;

    action = afterSize < beforeSize ? Deletion : Addition;

    description = UndoHistoryPresentation::vertexChange(difference, itr->getSelected().size());
}

void UpdateVertexVectorAction::doPreUpdateCheck() {
    if (action == Deletion) {
        itr->clearSelectedAndRepaint();
    }

    itr->updateDspSync();
}

void UpdateVertexVectorAction::performDelegate() {
    ScopedLock sl(itr->getLock());

    *vertices = after;
}

void UpdateVertexVectorAction::undoDelegate() {
    ScopedLock sl(itr->getLock());

    *vertices = before;
}

UpdateCubeVectorAction::UpdateCubeVectorAction(
        Interactor* itr
    ,   vector<VertCube*>* _elements
    ,   const vector<VertCube*>& _before
    ,   const vector<VertCube*>& _after
    ,   bool _shouldClearLines) :
            ResponsiveUndoableAction(itr->getSingletonRepo(), itr->getUpdateSource())
        ,   shouldClearLines(_shouldClearLines)
        ,   itr             (itr)
        ,   elements        (_elements)
        ,   before          (_before)
        ,   after           (_after) {
    description = UndoHistoryPresentation::cubeChange(before.size(), after.size());
}

void UpdateCubeVectorAction::performDelegate() {
    ScopedLock sl(itr->getLock());

    *elements = after;
}

void UpdateCubeVectorAction::doPreUpdateCheck() {
    if (shouldClearLines) {
        itr->clearSelectedAndRepaint();
    }

    itr->validateMesh();
}

void UpdateCubeVectorAction::undoDelegate() {
    ScopedLock sl(itr->getLock());

    *elements = before;
}

SliderValueChangedAction::SliderValueChangedAction(
        SingletonRepo* repo
    ,   int updateCode
    ,   Slider* slider
    ,   double startingValue) :
            ResponsiveUndoableAction(repo, updateCode)
        ,   slider(slider) {
    before = startingValue;
    after = slider->getValue();

    description = UndoHistoryPresentation::sliderAdjustment;
}

void SliderValueChangedAction::performDelegate() {
    slider->setValue(after);
}

void SliderValueChangedAction::undoDelegate() {
    slider->setValue(before);
}

GuideCurveAssignment::GuideCurveAssignment(
        SingletonRepo* repo
    ,   int updateSource
    ,   Mesh* mesh
    ,   const vector<VertCube*>& selectedLines
    ,   vector<int> previousMappings
    ,   int thisMapping
    ,   int channel) :
            ResponsiveUndoableAction(repo, updateSource)
        ,   currentMapping  (thisMapping)
        ,   channel         (channel)
        ,   mesh            (mesh) {
    jassert(selectedLines.size() == previousMappings.size());
    for (std::size_t index = 0; index < selectedLines.size(); ++index) {
        mappings.push_back({ selectedLines[index], previousMappings[index] });
    }
    description = UndoHistoryPresentation::guideCurveAssignment;
}

void GuideCurveAssignment::performDelegate() {
    VertexGuideEditing::assign(*mesh, mappings, currentMapping, channel);
}

void GuideCurveAssignment::undoDelegate() {
    VertexGuideEditing::restoreMappings(*mesh, mappings, channel);
}

void GuideCurveAssignment::doPostUpdateCheck() {
    int guideCurveGroupId = getObj(MeshLibrary).getGroupBindings().guideCurve;

    if (guideCurveGroupId != CommonEnums::Null) {
        getObj(MeshLibrary).layerChanged(guideCurveGroupId, -1);
    }
}

ComboboxChangeAction::ComboboxChangeAction(ComboBox* box, int previousId) :
        box(box)
    ,   previousId(previousId) {
    currentId = box->getSelectedId();

    description = "Combo box selection";
}

void ComboboxChangeAction::performDelegate() {
    box->setSelectedId(currentId, haveUndone ? sendNotificationSync :
                                               dontSendNotification);
}

void ComboboxChangeAction::undoDelegate() {
    box->setSelectedId(previousId, sendNotificationSync);
    haveUndone = true;
}

void LayerMoveAction::performDelegate() {
    getObj(MeshLibrary).moveLayer(layerType, fromIndex, toIndex);
}

void LayerMoveAction::undoDelegate() {
    getObj(MeshLibrary).moveLayer(layerType, toIndex, fromIndex);
}

VertexOwnershipAction::VertexOwnershipAction(
        VertCube* cube
    ,   bool undoRemoves
    ,   const Array<Vertex*>& toChange) :
            cube(cube)
        ,   undoRemoves(undoRemoves)
        ,   toChange(toChange) {
    description = "Vertex Ownership";
}

void VertexOwnershipAction::undoDelegate() {
    for(auto it : toChange) {
        undoRemoves ? it->removeOwner(cube) : it->addOwner(cube);
    }
}

void VertexOwnershipAction::performDelegate() {
    for(auto it : toChange) {
        undoRemoves ? it->addOwner(cube) : it->removeOwner(cube);
    }
}

VertexCubePropertyAction::VertexCubePropertyAction(
        VertCube* cube
    ,   const VertCube& oldProps
    ,   const VertCube& newProps) :
            cube(cube)
        ,   oldProps(oldProps)
        ,   newProps(newProps) {
    description = "Cube Property Change";
}

void VertexCubePropertyAction::undoDelegate() {
    cube->setPropertiesFrom(&oldProps);
}

void VertexCubePropertyAction::performDelegate() {
    cube->setPropertiesFrom(&newProps);
}

ButtonToggleAction::ButtonToggleAction(IconButton* button) : button(button) {}

void ButtonToggleAction::undoDelegate() {
    // TODO
    button->setHighlit(true);
}

void ButtonToggleAction::performDelegate() {
}
