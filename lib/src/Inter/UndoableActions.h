#pragma once

#include <vector>

#include "VertexTransformReplay.h"
#include "VertexGuideEditing.h"
#include "MeshMembershipTarget.h"
#include "../App/SingletonAccessor.h"
#include "../Curve/Mesh/VertexCoordinateChange.h"
#include "../Curve/Mesh/Mesh.h"
#include "JuceHeader.h"
#include "../Curve/Mesh/Vertex.h"
#include "../Curve/Mesh/VertCube.h"

class Interactor;
class Mesh;

using std::vector;

class NamedUndoableAction : public UndoableAction {
public:
    NamedUndoableAction() : haveUndone(false) {}
    ~NamedUndoableAction() override = default;
    bool undo() override;
    bool perform() override;

    virtual void performDelegate()  = 0;
    virtual void undoDelegate()     = 0;

    virtual void undoExtra()    {}
    virtual void performExtra() {}

    const String& getDescription() { return description; }

protected:
    bool haveUndone;
    String description;
};

/* ----------------------------------------------------------------------------- */

class ResponsiveUndoableAction :
        public NamedUndoableAction
    ,   public AsyncUpdater
    ,   public SingletonAccessor {
public:
    ResponsiveUndoableAction(SingletonRepo* repo, int updateCode);

    void handleAsyncUpdate() override;

    virtual void doPreUpdateCheck()  {}
    virtual void doPostUpdateCheck() {}

    void undoExtra() override;
    void performExtra() override;
protected:

    int updateCode;
};

/* ----------------------------------------------------------------------------- */

class TransformVerticesAction : public ResponsiveUndoableAction {
public:
    struct Point {
        std::size_t ordinal {};
        Vertex* expected {};
    };

    TransformVerticesAction(
            SingletonRepo* repo
        ,   int updateCode
        ,   Mesh* mesh
        ,   MeshMembershipTarget target
        ,   std::vector<Point> points
        ,   VertexCoordinateChange change
        ,   VertexTransformReplay replay = {});

    bool perform() override;
    bool undo() override;
    void performDelegate() override;
    void undoDelegate() override;

private:
    bool admitted() const;
    bool write(VertexValueBatch::Direction direction);
    bool replayChange(VertexValueBatch::Direction direction);

    Mesh* mesh;
    MeshMembershipTarget target;
    std::vector<Point> points;
    VertexCoordinateChange change;
    VertexTransformReplay replay;

    JUCE_DECLARE_WEAK_REFERENCEABLE(TransformVerticesAction)
};

/* ----------------------------------------------------------------------------- */

class UpdateVertexVectorAction : public ResponsiveUndoableAction {
public:
    enum VertexAction { Deletion, Addition };

    UpdateVertexVectorAction(
            Interactor* interactor
        ,   vector<Vertex*>* vertices
        ,   const vector<Vertex*>& before
        ,   const vector<Vertex*>& after
        ,   bool doUpdate);

    void doPreUpdateCheck() override;
    void performDelegate() override;
    void undoDelegate() override;

private:
    vector<Vertex*>* vertices;
    vector<Vertex*> before;
    vector<Vertex*> after;
    Interactor* itr;

    VertexAction action;
};

/* ----------------------------------------------------------------------------- */

class UpdateCubeVectorAction : public ResponsiveUndoableAction {
public:
    UpdateCubeVectorAction(
            Interactor* interactor
        ,   vector<VertCube*>* elements
        ,   const vector<VertCube*>& before
        ,   const vector<VertCube*>& after
        ,   bool shouldClearLines = true);

    void doPreUpdateCheck() override;
    void performDelegate() override;
    void undoDelegate() override;

private:
    bool shouldClearLines;

    Interactor* itr;
    vector<VertCube*>* elements;
    vector<VertCube*> before;
    vector<VertCube*> after;
};

/* ----------------------------------------------------------------------------- */

class SliderValueChangedAction : public ResponsiveUndoableAction {
public:
    SliderValueChangedAction(
            SingletonRepo* repo
        ,   int updateCode
        ,   Slider* slider
        ,   double startingValue);

    void performDelegate() override;
    void undoDelegate() override;

private:
    double before, after;
    Slider* slider;
};

/* ----------------------------------------------------------------------------- */

class GuideCurveAssignment : public ResponsiveUndoableAction {
public:
    GuideCurveAssignment(
            SingletonRepo* repo
        ,   int updateSource
        ,   Mesh* mesh
        ,   const vector<VertCube*>& lines
        ,   vector<int> previousMappings
        ,   int thisMapping, int channel);

    void doPostUpdateCheck() override;
    void performDelegate() override;
    void undoDelegate() override;

private:
    int currentMapping, channel;
    Mesh* mesh;
    vector<VertexGuideEditing::Mapping> mappings;
};

/* ----------------------------------------------------------------------------- */

class ComboboxChangeAction :
        public NamedUndoableAction {
public:
    ComboboxChangeAction(ComboBox* box, int previousId);
    void performDelegate() override;
    void undoDelegate() override;

private:
    int previousId, currentId;
    ComboBox* box;
};

/* ----------------------------------------------------------------------------- */

class LayerMoveAction :
        public SingletonAccessor
    ,   public NamedUndoableAction {
public:
    LayerMoveAction(SingletonRepo* repo, int layerType, int fromIndex, int toIndex)
            : SingletonAccessor(repo, "LayerMoveAction"),
            layerType(layerType)
        ,   fromIndex(fromIndex)
        ,   toIndex(toIndex) {
        description = "Layer Move";
    }

    void performDelegate() override;
    void undoDelegate() override;

private:
    int layerType, toIndex, fromIndex;
};

/* ----------------------------------------------------------------------------- */

class VertexOwnershipAction :
        public NamedUndoableAction {
public:

    VertexOwnershipAction(VertCube* cube, bool undoRemoves, const Array<Vertex*>& toChange);
    void performDelegate() override;
    void undoDelegate() override;

    bool undoRemoves;
    VertCube* cube;
    Array<Vertex*> toChange;
};

/* ----------------------------------------------------------------------------- */

class VertexCubePropertyAction :
        public NamedUndoableAction {
public:
    VertexCubePropertyAction(VertCube* cube, const VertCube& oldProps, const VertCube& newProps);
    void performDelegate() override;
    void undoDelegate() override;

private:
    VertCube* cube;
    VertCube oldProps, newProps;
};


class IconButton;

class ButtonToggleAction : public NamedUndoableAction {
    explicit ButtonToggleAction(IconButton* button);

    void performDelegate() override;
    void undoDelegate() override;
    IconButton* button;
};
