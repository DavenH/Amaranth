#pragma once

#include <App/WaveshaperMeshCommands.h>

#include "MeshSelectionClient.h"

class WaveshaperUI;
class SingletonRepo;

// C1 token and toolkit gates only. Shared Wave owners retain preview/storage,
// original source phases, clipboard, Save and padded twin behavior.
class WaveshaperMeshSelectionClient final : public MeshSelectionClient<Mesh> {
public:
    WaveshaperMeshSelectionClient(WaveshaperUI& panel, SingletonRepo& repo);
    ~WaveshaperMeshSelectionClient() override;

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

    // Shared commands own audio exclusion; bounded callbacks acquire/release
    // the toolkit gate without an outer generic selector gate.
    void enterClientLock() override {}
    void exitClientLock() override {}

private:
    WaveshaperMeshCommands::Result changeMesh(bool doubling);
    void complete(WaveshaperMeshChooserSession::Token captured);

    SingletonRepo& repo;
    MeshLibrary& library;
    juce::WeakReference<WaveshaperUI> panel;
    WaveshaperMeshChooserSession chooser;
    WaveshaperMeshCommands commands;
    WaveshaperMeshChooserSession::Token token {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(WaveshaperMeshSelectionClient)
};
