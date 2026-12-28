#pragma once

#include <App/IrModellerMeshCommands.h>

#include "MeshSelectionClient.h"

class IrModellerUI;
class SingletonRepo;

// C1 tokens, toolkit gates and notifications only. The shared IR owners retain
// mesh lifetime, source preparation, durable clipboard/Save and padded Double.
class IrModellerMeshSelectionClient final : public MeshSelectionClient<Mesh> {
public:
    IrModellerMeshSelectionClient(IrModellerUI& panel, SingletonRepo& repo);
    ~IrModellerMeshSelectionClient() override;

    void setCurrentMesh(Mesh* mesh) override;
    void selectMesh(Mesh* mesh) override;
    void prepareForPopup() override;
    void previewMesh(Mesh* mesh) override;
    void previewMeshEnded(Mesh* original) override;
    void retirePreview() override;
    Mesh* getCurrentMesh() override;
    int getLayerType() override;
    bool retiresReplacedMesh() const override { return true; }

    void doubleMesh() override;
    void doubleMeshAndEndPreview(Mesh* original) override;
    bool canPasteMesh(const MeshLibrary& library) const override;
    bool copyMesh(MeshLibrary& library) override;
    bool pasteMesh(MeshLibrary& library) override;
    SaveAction captureSaveAction() override;

    // Shared commands own audio exclusion and invoke the bounded toolkit gate.
    void enterClientLock() override {}
    void exitClientLock() override {}

private:
    IrModellerMeshCommands::Result changeMesh(bool doubling);
    void complete(IrModellerMeshChooserSession::Token captured);

    SingletonRepo& repo;
    MeshLibrary& library;
    juce::WeakReference<IrModellerUI> panel;
    IrModellerMeshChooserSession chooser;
    IrModellerMeshCommands commands;
    IrModellerMeshChooserSession::Token token {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(IrModellerMeshSelectionClient)
};
