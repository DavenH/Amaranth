#pragma once

#include <App/EnvelopeMeshCommands.h>

#include "MeshSelectionClient.h"

class EditWatcher;
class Envelope2D;
class EnvelopeInter2D;
class SingletonRepo;

// C1 token and toolkit transport. Shared Envelope owners retain catalog leases,
// typed storage, clipboard/Save and preparation; this client owns no mesh policy.
class EnvelopeMeshSelectionClient final : public MeshSelectionClient<EnvelopeMesh> {
public:
    EnvelopeMeshSelectionClient(Envelope2D& panel, EnvelopeInter2D& input, SingletonRepo& repo);
    ~EnvelopeMeshSelectionClient() override;

    void setCurrentMesh(EnvelopeMesh* mesh) override;
    void selectMesh(EnvelopeMesh* mesh) override;
    void prepareForPopup() override;
    void previewMesh(EnvelopeMesh* mesh) override;
    void previewMeshEnded(EnvelopeMesh* original) override;
    void retirePreview() override;
    EnvelopeMesh* getCurrentMesh() override;
    int getLayerType() override;
    String getDefaultFolder() override;
    bool retiresReplacedMesh() const override { return true; }

    bool canPasteMesh(const MeshLibrary& library) const override;
    bool copyMesh(MeshLibrary& library) override;
    bool pasteMesh(MeshLibrary& library) override;
    SaveAction captureSaveAction() override;

    // Shared commands own audio exclusion and call the bounded render gates.
    void enterClientLock() override {}
    void exitClientLock() override {}

private:
    class ToolkitCallbacks;

    int currentGroup() const;
    void refresh(const MeshLibrary::LayerTarget& target);
    void complete(EnvelopeMeshChooserSession::Token captured, const EnvelopeMeshCommands::Result& result);

    SingletonRepo& repo;
    MeshLibrary& library;
    EditWatcher& watcher;
    juce::WeakReference<Envelope2D> panel;
    juce::WeakReference<EnvelopeInter2D> input;
    EnvelopeMeshChooserSession chooser;
    EnvelopeMeshCommands commands;
    EnvelopeMeshChooserSession::Token token {};

    JUCE_DECLARE_WEAK_REFERENCEABLE(EnvelopeMeshSelectionClient)
};
