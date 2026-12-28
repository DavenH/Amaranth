#pragma once

#include "Nodes/Trimesh/Editor/TrimeshMeshEditEvent.h"

#include <Inter/Interactor3D.h>

#include <functional>

class Mesh;

namespace CycleV2 {

class TrimeshInteractor3D : public Interactor3D {
public:
    TrimeshInteractor3D(SingletonRepo* repo, const String& name);

    void setMesh(Mesh* meshToEdit);
    MeshMembershipTarget captureMeshMembershipTarget() override;
    Mesh* getMesh() override { return mesh; }
    bool doesMeshChangeWarrantGlobalUpdate() override { return false; }
    bool usesShiftLeftBoxSelection() const override { return true; }
    void reduceDetail() override {}
    void restoreDetail() override {}
    void doGlobalUIUpdate(bool) override { performUpdate(Update); }
    bool locateClosestElement() override;
    void mouseDown(const MouseEvent& event) override;
    void mouseDrag(const MouseEvent& event) override;
    void mouseUp(const MouseEvent& event) override;
    void deleteSelected();

    void setPrimaryViewAxis(int axis);
    void setMeshEditedCallback(std::function<void(TrimeshMeshEditEvent)> callback);

private:
    std::function<void(TrimeshMeshEditEvent)> meshEditedCallback;
    Mesh* mesh {};
    bool meshEditGestureActive {};
};

}
