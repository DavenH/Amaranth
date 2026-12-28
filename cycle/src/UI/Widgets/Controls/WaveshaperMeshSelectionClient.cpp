#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>

#include "WaveshaperMeshSelectionClient.h"
#include "../../Effects/WaveshaperUI.h"

namespace {

constexpr int group = LayerGroups::GroupWaveshaper;

class ToolkitCallbacks {
public:
    ToolkitCallbacks(juce::WeakReference<WaveshaperUI> panel, SingletonRepo& repo) :
            panel (std::move(panel))
        ,   repo  (repo) {
    }

    ~ToolkitCallbacks() { release(); }

    WaveshaperMeshChooserSession::Callbacks capture() {
        WaveshaperMeshChooserSession::Callbacks callbacks;
        callbacks.before = [this](const auto& target, const Mesh& mesh, bool retainVertices) {
            if (panel == nullptr || !WaveshaperMeshChooserSession::canOpen(repo, target)) {
                return false;
            }
            panel->enterClientLock();
            gated = true;
            if (!retainVertices) {
                auto* durable = panel->getMesh();
                if (durable != &mesh) {
                    return false;
                }
                panel->invalidateMeshMembershipTarget();
                panel->retireMeshElements(*durable, mesh.getCubes(), mesh.getVerts());
            }
            return panel != nullptr && WaveshaperMeshChooserSession::canOpen(repo, target);
        };
        callbacks.written = [this](const auto& result, const Mesh&) {
            if (current(result.currentTarget) && result.originalMarkEdited) {
                repo.get<EditWatcher>("EditWatcher").setHaveEditedWithoutUndo(true);
            }
        };
        callbacks.selection = [this](const auto& result, const Mesh&) {
            if (current(result.currentTarget)) {
                panel->clearSelectedAndCurrent([this] { release(); });
            }
        };
        callbacks.prepared = [this](const auto& result, const Mesh&) {
            const auto view = panel;
            if (!current(result.currentTarget)) {
                return;
            }
            view->performUpdate(Update);
            if (view != nullptr && current(result.currentTarget) && result.canonicalRefresh) {
                view->triggerRefreshUpdate();
            }
        };
        callbacks.finished = [this] { release(); };
        return callbacks;
    }

private:
    [[nodiscard]] bool current(const MeshLibrary::LayerTarget& target) const {
        return panel != nullptr && WaveshaperMeshChooserSession::canOpen(repo, target);
    }

    void release() {
        if (std::exchange(gated, false) && panel != nullptr) {
            panel->exitClientLock();
        }
    }

    juce::WeakReference<WaveshaperUI> panel;
    SingletonRepo& repo;
    bool gated {};
};

}

WaveshaperMeshSelectionClient::WaveshaperMeshSelectionClient(WaveshaperUI& panel, SingletonRepo& repo) :
        repo     (repo)
    ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   panel    (&panel)
    ,   chooser  (repo)
    ,   commands (repo, chooser) {
}

WaveshaperMeshSelectionClient::~WaveshaperMeshSelectionClient() {
    const auto captured = std::exchange(token, 0);
    masterReference.clear();
    chooser.cancel(captured);
}

void WaveshaperMeshSelectionClient::setCurrentMesh(Mesh* mesh) {
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(panel, repo);
    chooser.replace(captured, WaveshaperMeshChooserSession::OwnedMesh(mesh), callbacks.capture());
    if (alive != nullptr) {
        alive->complete(captured);
    }
}

void WaveshaperMeshSelectionClient::selectMesh(Mesh* mesh) { setCurrentMesh(mesh); }

void WaveshaperMeshSelectionClient::prepareForPopup() {
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    const auto opened = chooser.open(library.currentLayerTarget(group));
    if (alive != nullptr) {
        alive->token = opened;
    }
}

void WaveshaperMeshSelectionClient::previewMesh(Mesh* mesh) {
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    if (token == 0) {
        prepareForPopup();
    }
    if (alive == nullptr) {
        return;
    }
    const bool prepared = chooser.preview(token, mesh);
    if (alive != nullptr && prepared && panel != nullptr) {
        panel->repaint();
    }
}

void WaveshaperMeshSelectionClient::previewMeshEnded(Mesh* original) {
    juce::ignoreUnused(original);
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    const auto ticket = chooser.leave(token);
    if (alive != nullptr && chooser.revert(ticket) && alive != nullptr && panel != nullptr) {
        panel->repaint();
    }
}

void WaveshaperMeshSelectionClient::retirePreview() {
    const auto captured = std::exchange(token, 0);
    if (captured == 0) {
        return;
    }
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    const bool retired = chooser.cancel(captured);
    if (alive != nullptr && retired && panel != nullptr) {
        panel->repaint();
    }
}

Mesh* WaveshaperMeshSelectionClient::getCurrentMesh() { return library.getCurrentMesh(group); }
int WaveshaperMeshSelectionClient::getLayerType() { return group; }
void WaveshaperMeshSelectionClient::doubleMesh() { changeMesh(true); }
void WaveshaperMeshSelectionClient::doubleMeshAndEndPreview(Mesh* original) {
    juce::ignoreUnused(original);
    doubleMesh();
}

bool WaveshaperMeshSelectionClient::canPasteMesh(const MeshLibrary&) const {
    return commands.canPaste(library.currentLayerTarget(group));
}

bool WaveshaperMeshSelectionClient::copyMesh(MeshLibrary&) { return commands.copy(token); }
bool WaveshaperMeshSelectionClient::pasteMesh(MeshLibrary&) { return bool(changeMesh(false)); }

MeshSelectionClient<Mesh>::SaveAction WaveshaperMeshSelectionClient::captureSaveAction() {
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    const auto captured = token;
    return [alive, captured](const juce::String& folder, const juce::String& name) {
        if (alive == nullptr || alive->token != captured) {
            return MeshPresetSaveFile::Outcome { false, "The selected mesh is no longer available.", {} };
        }
        return alive->commands.save(captured, folder, name);
    };
}

WaveshaperMeshCommands::Result WaveshaperMeshSelectionClient::changeMesh(bool doubling) {
    juce::WeakReference<WaveshaperMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(panel, repo);
    const auto result = doubling ? commands.doubleMesh(captured, callbacks.capture())
                                 : commands.paste(captured, callbacks.capture());
    if (alive != nullptr) {
        alive->complete(captured);
    }
    return result;
}

void WaveshaperMeshSelectionClient::complete(WaveshaperMeshChooserSession::Token captured) {
    if (token == captured) {
        token = 0;
    }
}
