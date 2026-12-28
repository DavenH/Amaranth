#pragma once

#include <App/GuideMeshCommands.h>

#include "MeshSelectionClient.h"

class EditWatcher;
class GuideCurvePanel;
class SingletonRepo;

// C1 chooser transport and toolkit gates. Mesh lifetime and preparation remain
// in the shared Guide owners; the panel retains authored controls and rendering.
class GuideMeshSelectionClient final : public MeshSelectionClient<Mesh> {
public:
    GuideMeshSelectionClient(GuideCurvePanel& panel, SingletonRepo& repo);
    ~GuideMeshSelectionClient() override;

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

    // The shared mutation owns audio exclusion and invokes the bounded toolkit
    // callbacks. The generic widget must not hold an outer client gate.
    void enterClientLock() override {}
    void exitClientLock() override {}

private:
    GuideMeshCommands::Result changeMesh(bool doubling);
    void complete(GuideMeshChooserSession::Token token, const GuideMeshCommands::Result& result);

    SingletonRepo& repo;
    MeshLibrary& library;
    EditWatcher& watcher;
    juce::WeakReference<GuideCurvePanel> panel;
    GuideMeshChooserSession chooser;
    GuideMeshCommands commands;
    GuideMeshChooserSession::Token token {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(GuideMeshSelectionClient)
};
