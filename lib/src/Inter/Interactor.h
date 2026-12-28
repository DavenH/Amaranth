#pragma once
#include <functional>
#include <memory>
#include <vector>
#include <set>
#include "Dimensions.h"
#include "MorphPositioner.h"
#include "PanelState.h"
#include "VertexTransformUndo.h"
#include "VertexPropertySpec.h"
#include "InteractorListener.h"
#include "MeshMembershipTarget.h"
#include "../App/MeshLibrary.h"
#include "../App/SingletonAccessor.h"
#include "../Curve/Mesh/CollisionDetector.h"
#include "../Curve/Mesh/DepthVert.h"
#include "../Curve/Rasterization/Rasterizer/RasterizerViews.h"
#include "../Curve/Mesh/VertCube.h"
#include "../Curve/Mesh/Vertex2.h"
#include "../Design/Updating/Updateable.h"
#include "../Obj/MorphPosition.h"
#include "../Obj/Ref.h"
#include "../UI/AsyncUIUpdater.h"
#include "../UI/IConsole.h"
#include "../UI/Panels/PanelDirtyState.h"
#include "JuceHeader.h"

using std::vector;
using std::set;

class Panel;
class PanelPointerEvent;
class GuideCurveProvider;
class Mesh;
class MeshCubeInsertion;
struct RasterizerData;
class Vertex;

namespace Mesh2DSelection {
    struct Admission;
}

namespace MeshInteractionRefresh {
    struct Hooks;
}

namespace Rasterization {
    class Rasterizer;
}

typedef vector<Vertex2>::iterator CoordIter;
typedef vector<DepthVert>::iterator DepthIter;

class Interactor :
        public Updateable
    ,   public MouseListener
    ,   public Timer
    ,   public virtual AsyncUIUpdater
    ,   public virtual SingletonAccessor {
public:

    using VertexProps = VertexPropertySpec;
    enum class MovingFrames { Rebuild, Retain };

    /* ----------------------------------------------------------------------------- */

    Interactor(SingletonRepo* repo, const String& name, const Dimensions& d);
    ~Interactor() override;
    void init() override;
    virtual MeshMembershipTarget captureMeshMembershipTarget();
    void invalidateMeshMembershipTarget();

    virtual bool addNewCube(float startTime, float phase, float amp, float shape);
    void addToArray(const Array<Vertex*>& src, vector<VertexFrame>& dst);
    void addListener(InteractorListener* listener) { listeners.add(listener); }
    void removeListener(InteractorListener* listener) { listeners.remove(listener); }
    void associateTo(Panel* panel, bool registerMouseListener = true);
    // A gated caller may release its toolkit lock before listeners. Point-list
    // history may defer notification until its quiet mutation is recorded.
    // This hook must not publish events or retire the interactor itself.
    void clearSelectedAndCurrent(const std::function<void()>& beforeNotify = {}, bool notify = true);
    void clearSelectedAndRepaint();
    void deselectAll(bool forceDeselect = false);
    void doGlobalUIUpdate(bool force) override;
    void eraseSelected();
    void postUpdateMessage();
    void reduceDetail() override;
    void restoreDetail() override;
    void refresh();
    void requestPanelRepaint(PanelDirtyState::Flag flag = PanelDirtyState::Flag::Overlay);
    void resetFinalSelection();
    void resetSelection();
    void resetState();
    void resizeFinalBoxSelection(bool recalculateFromVerts = true);
    void setAxeSize(float size);
    void setHighlitCorner(const MouseEvent& e, bool& wroteMessage);
    void setMouseDownStateSelectorTool(const MouseEvent& e);
    virtual bool isCurrentVertexHit(Point<int> mousePosition);
    virtual bool usesShiftLeftBoxSelection() const { return false; }
    void updateCurrentMouseFromLocalPosition(Point<int> localPos);
    void updateCurrentMouseFromPointerEvent(const PanelPointerEvent& event);
    void setRasterizer(Rasterization::Rasterizer* rasterizer);
    void snapToGrid(Vertex2& toSnap);
    void updateSelectionFrames(MovingFrames moving = MovingFrames::Rebuild);
    void validateLinePhases();
    // No pending gesture means an original no-undo write. A rejected active
    // packet is already restored; callers must not inverse it again.
    bool adoptCoordinateWrites(const VertexValueBatch& packet) { return vertexTransformUndoer.adoptApplied(packet); }

    void doMouseUpPencil(const MouseEvent& e);
    void doBoxSelect    (const MouseEvent& e);

    bool addNewCube(float startTime, float phase, float amp, float curveShape, const MorphPosition& cube);
    bool commitCubeAdditionIfValid(std::shared_ptr<MeshCubeInsertion> insertion);

    virtual Array<Vertex*> getVerticesToMove(VertCube* cube, Vertex* startVertex);
    VertCube*           getClosestLine(Vertex* vert);
    vector<Vertex*>&    getSelected();
    Vertex*             findClosestVertex(const Vertex2& posXY);

    const vector<VertexFrame>& getSelectedMovingVerts() const { return state.selectedFrame;     }
    CollisionDetector&  getCollisionDetector()                { return collisionDetector;   }
    CriticalSection&    getLock()                             { return vertexLock;          }
    bool                hasRasterizer() const                 { return rasterizer != nullptr; }
    bool                rasterizerWrapsVertices() const;
    int                 getRasterizerPaddingSize() const;
    GuideCurveProvider* getGuideCurveProvider() const;
    void                performRasterizerUpdate(UpdateType updateType);
    void                setRasterizerUpdatesEnabled(bool enabled) { rasterizerUpdatesEnabled = enabled; }
    bool                isRasterizerSampleableAt(float x) const;
    float               sampleRasterizerAt(double angle) const;
    Rasterization::SnapshotView rasterizerSnapshot() const;
    Mesh2DSelection::Admission meshElementAdmission();
    Mesh2DSelection::Admission meshElementAdmission(const Rasterization::SnapshotView& snapshot);
    void retireMeshElements(Mesh& mesh, const vector<VertCube*>& cubes, const vector<Vertex*>& vertices);
    MorphPosition       getOffsetPosition(bool withDepths)    { return positioner->getOffsetPosition(withDepths); }
    MorphPosition       getMorphPosition()                    { return positioner->getMorphPosition(); }

    float getYellow()   { return positioner->getYellow();   }
    float getRed()      { return positioner->getRed();      }
    float getBlue()     { return positioner->getBlue();     }

    /* ----------------------------------------------------------------------------- */

    virtual void transferLineProperties(VertCube const* from, VertCube* to1,  VertCube* to2);

    void performUpdate(UpdateType updateType) override;
    virtual void updateDepthVerts();
    virtual void updateDspSync();
    virtual VertexTransformReplay captureTransformReplay() { return {}; }
    // Capture before scalar writes; invoke after toolkit work finishes.
    virtual std::function<void()> captureScalarPreparation() { return {}; }
    virtual bool doesMeshChangeWarrantGlobalUpdate();
    virtual bool shouldDoDimensionCheck();
    bool shouldValidateCollisions() const;
    virtual bool doCreateVertex();
    virtual float getDragMovementScale(VertCube* cube);
    virtual MouseUsage getMouseUsage();
    virtual vector<VertCube*> getLinesToSlideOnSingleSelect();

    void mouseDown      (const MouseEvent& e) override;
    void mouseUp        (const MouseEvent& e) override;
    void mouseDrag      (const MouseEvent& e) override;
    void mouseEnter     (const MouseEvent& e) override;
    void mouseExit      (const MouseEvent& e) override;
    void mouseMove      (const MouseEvent& e) override;
    void mouseWheelMove (const MouseEvent& e, const MouseWheelDetails& wheel) override;
    void setWheelZoomSensitivity(float sensitivity) { wheelZoomSensitivity = sensitivity; }
    void timerCallback  () override;
    virtual void commitPath         (const MouseEvent& e);

    virtual void doExtraMouseUp     () {}
    virtual void doZoomExtra        (bool commandDown);
    virtual void doClickSelect      (const MouseEvent& e);
    virtual void doDragCorner       (const MouseEvent& e);
    virtual void doDragMiddleZoom   (const MouseEvent& e);
    virtual void doDragPaintTool    (const MouseEvent& e);
    virtual void doDragVertex       (const MouseEvent& e);
    virtual void doExtraMouseDown   (const MouseEvent& e);
    virtual void doExtraMouseDrag   (const MouseEvent& e) {}
    virtual void doExtraMouseMove   (const MouseEvent& e);
    virtual void doExtraMouseMoveAt (Point<int> localPos);
    virtual void doReshapeCurve     (const MouseEvent& e);

    virtual bool locateClosestElement();
    virtual void moveSelectedVerts(const Vertex2& diff);
    virtual void showCoordinates();
    virtual void validateMesh();

    virtual void setMovingVertsFromSelected();
    virtual float getVertexClickProximityThres();
    virtual Mesh* getMesh();
    virtual Range<float> getVertexPhaseLimits(Vertex* vert);

    virtual void doFurtherReset()               {}
    virtual void focusGained()                  {}
    virtual void adjustAddedLine(VertCube*)     {}
    virtual bool is3DInteractor()               { return false;         }
    virtual bool extraUpdateCondition()         { return true;          }
    virtual bool isCurrentMeshActive()          { return true;          }
    virtual bool isCursorApplicable(int tool)   { return true;          }
    virtual int  getUpdateSource()              { return updateSource;  }
    virtual Interactor* getOppositeInteractor() { return nullptr;       }

    /* ----------------------------------------------------------------------------- */

    bool vertsAreWaveApplicable;
    bool suspendUndo;

    int layerType;

    Dimensions dims;
    PanelState state;
    VertexProps vertexProps;

    Ref<Panel>      panel;
    Ref<Component>  display;

    Rectangle<int>  selection;
    Rectangle<int>  finalSelection;

    vector<Vertex2> pencilPath;
    vector<Vertex2> selectionCorners;
    vector<Vertex2> roundedCorners;
    vector<Vertex2> grips;
    vector<DepthVert> depthVerts;

    Range<float> vertexLimits[Vertex::numElements];

protected:
    MeshInteractionRefresh::Hooks interactionRefreshHooks();
    MeshMembershipTarget captureCurrentMeshMembershipTarget();
    MeshMembershipTarget captureMeshMembershipTarget(int storageGroup);
    struct MeshMembershipLifetime;
    std::shared_ptr<MeshMembershipLifetime> meshMembershipLifetime;
    struct RetiredMeshElements;
    std::shared_ptr<RetiredMeshElements> retiredMeshElements;
    void retireLocalMeshElements(Mesh& mesh, const vector<VertCube*>& cubes, const vector<Vertex*>& vertices);
    void meshAuxiliaryPrepared(Mesh* mesh);

    void addSelectedVertexOrToggle(Vertex* v);

    bool isDuplicateVertex(Vertex* v);
    bool isDimensionLinked(int dimension);

    Vertex* findLinesClosestVertex(VertCube* cube, const Vertex2& mouseXY, Vertex& pos);
    Vertex* findLinesClosestVertex(VertCube* cube, const Vertex2& mouseXY);
    Vertex* findLinesClosestVertex(VertCube* cube, const Vertex2& mouseXY, const MorphPosition& pos);

    MorphPosition getModPosition(bool adjust = true);
    MorphPosition getCube();

    virtual Vertex* findClosestVertex();

    /* ----------------------------------------------------------------------------- */

    bool ignoresTime, scratchesTime;
    bool wasPollingMouseOver;

    int updateSource;
    float wheelZoomSensitivity { 1.f };

    Point<int> lastPolledMouse;

    MorphPositioner*    positioner {};
    Rasterization::Rasterizer* rasterizer {};
    bool rasterizerUpdatesEnabled { true };

    CriticalSection     vertexLock;
    CollisionDetector   collisionDetector;
    VertexTransformUndo vertexTransformUndoer;
    VertCube::ReductionData reduceData;

    ListenerList<InteractorListener> listeners;

    JUCE_LEAK_DETECTOR(Interactor)
};
