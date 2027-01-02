#pragma once

#include "Nodes/Trimesh/Editor/TrimeshMeshEditEvent.h"

#include <Inter/Interactor3D.h>
#include "TrimeshRailEditor.h"

#include <functional>

class Mesh;

namespace CycleV2 {

class TrimeshInteractor3D : public Interactor3D {
public:
    TrimeshInteractor3D(SingletonRepo* repo, const String& name);

    void setMesh(Mesh* meshToEdit) { mesh = meshToEdit; }
    Mesh* getMesh() override { return mesh; }
    bool doesMeshChangeWarrantGlobalUpdate() override { return false; }
    bool usesShiftLeftBoxSelection() const override { return true; }
    void reduceDetail() override {}
    void restoreDetail() override {}
    void doGlobalUIUpdate(bool) override { performUpdate(Update); }
    bool locateClosestElement() override;
    void mouseMove(const MouseEvent& event) override;
    void mouseExit(const MouseEvent& event) override;
    void mouseWheelMove(const MouseEvent& event, const MouseWheelDetails& wheel) override;
    bool cancelRail();
    bool editingRail() const { return rails.active(); }
    void clearRails();
    void drawGrip(PanelRenderer& renderer);
    void mouseDown(const MouseEvent& event) override;
    void mouseDrag(const MouseEvent& event) override;
    void mouseUp(const MouseEvent& event) override;
    void deleteSelected();

    void setPrimaryViewAxis(int axis);
    void setMeshEditedCallback(std::function<void(TrimeshMeshEditEvent)> callback);

private:
    void previewRail(bool complete);
    void finishRail(bool cancel);
    TrimeshRailEditor rails;
    std::function<void(TrimeshMeshEditEvent)> meshEditedCallback;
    Mesh* mesh {};
    bool meshEditGestureActive {};
};

}
