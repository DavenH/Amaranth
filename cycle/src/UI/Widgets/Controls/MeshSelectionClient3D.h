#pragma once

#include <memory>

#include <App/CycleLayerGroups.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/SingletonAccessor.h>
#include <App/SingletonRepo.h>
#include <App/SourceMeshChooserSession.h>
#include <App/SourceMeshCommands.h>
#include <App/SpectrumGraphicSource.h>
#include <App/TimeGraphicSource.h>
#include <Definitions.h>
#include <Inter/Interactor.h>
#include <Obj/Ref.h>

#include "JuceHeader.h"

#include "MeshSelectionClient.h"
#include "../../../Audio/SynthAudioSource.h"

class MeshSelectionClient3D;

class SelectionClientOwner {
public:
    virtual ~SelectionClientOwner() = default;
    virtual void meshSelectionChanged(Mesh* mesh) {}
    virtual void enterChooserRenderLock() = 0;
    virtual void exitChooserRenderLock() = 0;

    [[nodiscard]] Ref<MeshSelectionClient3D> getSelectionClient() const { return selectionClient.get(); }

protected:
    std::unique_ptr<MeshSelectionClient3D> selectionClient;
};

class MeshSelectionClient3D :
        public MeshSelectionClient<Mesh>
    ,   public SingletonAccessor
    ,   public MeshLibrary::Listener {
private:
    Ref<EditWatcher> watcher;
    Ref<MeshLibrary> meshLib;
    Ref<SelectionClientOwner> owner;

    Interactor* interactor {};
    std::unique_ptr<MeshLibrary::ListenerSubscription> meshSubscription;

    SourceMeshChooserSession chooser;
    SourceMeshCommands commands;
    SourceMeshChooserSession::Token chooserToken {};
    int layerType {};

public:
    MeshSelectionClient3D(SelectionClientOwner* owner,
                          SingletonRepo* repo,
                          EditWatcher* watcher,
                          MeshLibrary* meshLib) :
            SingletonAccessor (repo, "MeshSelectionClient3D")
        ,   watcher           (watcher)
        ,   meshLib           (meshLib)
        ,   owner             (owner)
        ,   chooser           (*repo)
        ,   commands          (*repo, chooser) {
        meshSubscription = meshLib->subscribe(*this);
    }

    ~MeshSelectionClient3D() override {
        meshSubscription.reset();
        retirePreview();
    }

    void enterClientLock() override {
    }

    void exitClientLock() override {
    }

    void initialise(
            Interactor* itr,
            int layerType) {
        if (chooserToken != 0 && (this->layerType != layerType || !chooser.valid(chooserToken))) {
            retirePreview();
        }
        interactor = itr;

        this->layerType = layerType;
    }

    void doubleMeshAndEndPreview(Mesh* original) override {
        ignoreUnused(original);
        const auto token = chooserToken;
        const auto before = [this](const auto&, const Mesh&) { owner->enterChooserRenderLock(); };
        const auto prepared = [this](const auto&, const Mesh&) { watcher->setHaveEditedWithoutUndo(true); };
        const auto finished = [this] { owner->exitChooserRenderLock(); };
        completeCommand(token, commands.doubleMesh(token, before, prepared, finished));
    }

    bool canPasteMesh(const MeshLibrary&) const override {
        return commands.canPaste(meshLib->currentLayerTarget(layerType));
    }

    bool copyMesh(MeshLibrary&) override {
        const auto token = chooserToken;
        const bool result = commands.copy(token);
        if (chooserToken == token) {
            chooserToken = 0;
        }
        return result;
    }

    bool pasteMesh(MeshLibrary&) override {
        const auto token = chooserToken;
        const auto before = [this](const auto&, const Mesh&) { prepareReplacement(); };
        const auto prepared = [this](const auto&, const Mesh&) { watcher->setHaveEditedWithoutUndo(true); };
        const auto finished = [this] { owner->exitChooserRenderLock(); };
        const auto result = commands.paste(token, before, prepared, finished);
        completeCommand(token, result);
        return static_cast<bool>(result);
    }

    SaveAction captureSaveAction() override {
        const auto token = chooserToken;
        return [this, token](const String& folder, const String& name) {
            const auto result = commands.save(token, folder, name);
            if (result && chooserToken == token) {
                chooserToken = 0;
            }
            return result;
        };
    }

    void setCurrentMesh(Mesh* mesh) override {
        const auto accepted = [this](const auto&, const Mesh&) {
            prepareReplacement();
            watcher->setHaveEditedWithoutUndo(true);
        };
        const auto finished = [this] { owner->exitChooserRenderLock(); };
        const auto result = chooser.replace(chooserToken, SourceMeshChooserSession::OwnedMesh(mesh), accepted, finished);
        if (result) {
            chooserToken = 0;
            if (meshLib->isCurrentLayerTarget(result.currentTarget)) {
                interactor->triggerRefreshUpdate();
            }
        }
    }

    void selectMesh(Mesh* mesh) override {
        setCurrentMesh(mesh);
    }

    void previewMesh(Mesh* mesh) override {
        owner->enterChooserRenderLock();
        chooser.preview(chooserToken, mesh);
        owner->exitChooserRenderLock();
    }

    void previewMeshEnded(Mesh* originalMesh) override {
        ignoreUnused(originalMesh);
        owner->enterChooserRenderLock();
        chooser.revert(chooser.leave(chooserToken));
        owner->exitChooserRenderLock();
    }

    void retirePreview() override {
        chooser.cancel(chooserToken);
        chooserToken = 0;
    }

    bool retiresReplacedMesh() const override { return true; }

    void effectiveMeshChanged(int groupId, Mesh* mesh) override {
        if (groupId != layerType || mesh != meshLib->getEffectiveMesh(groupId)) {
            return;
        }

        updateEverything(mesh);
    }

    void updateEverything(Mesh* mesh) {
        owner->meshSelectionChanged(mesh);
        if (layerType == LayerGroups::GroupTime) {
            TimeGraphicSource(*repo).updateEffectiveBinding();
        } else {
            SpectrumGraphicSource(*repo).updateEffectiveBinding(layerType);
        }
    }

    Mesh* getCurrentMesh() override {
        return meshLib->getEffectiveMesh(layerType);
    }

    CriticalSection& getClientLock() {
        return getObj(SynthAudioSource).getLock();
    }

    void prepareForPopup() override {
        chooserToken = chooser.open(meshLib->currentLayerTarget(layerType));
    }

    int getLayerType() override {
        return layerType;
    }

private:
    void prepareReplacement() {
        owner->enterChooserRenderLock();
        interactor->resetState();
        if (auto* opposite = interactor->getOppositeInteractor()) {
            opposite->resetState();
        }
        interactor->clearSelectedAndCurrent();
    }

    void completeCommand(SourceMeshChooserSession::Token token, const SourceMeshCommands::Result& result) {
        if (chooserToken == token) {
            chooserToken = 0;
        }
        if (!result || result.currentTarget.generation != meshLib->getLoadGeneration()) {
            return;
        }
        if (meshLib->isCurrentLayerTarget(result.currentTarget)) {
            interactor->performUpdate(Update);
        }
        if (result.canonicalRefresh) {
            interactor->triggerRefreshUpdate();
        }
    }
};
