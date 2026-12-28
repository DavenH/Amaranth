#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>

#include "IrModellerMeshSelectionClient.h"
#include "../../Effects/IrModellerUI.h"

namespace {

constexpr int group = LayerGroups::GroupIrModeller;
using Result = IrModellerMeshChooserSession::Result;
using Target = IrModellerMeshChooserSession::Target;

class ToolkitCallbacks {
public:
    ToolkitCallbacks(juce::WeakReference<IrModellerUI> panel, SingletonRepo& repo) :
            panel (std::move(panel))
        ,   repo  (repo) {
    }

    ~ToolkitCallbacks() { release(); }

    IrModellerMeshChooserSession::Callbacks capture() {
        IrModellerMeshChooserSession::Callbacks callbacks;
        callbacks.before = [this](const auto& target, const Mesh& mesh, bool retainVertices) {
            return begin(target, mesh, retainVertices);
        };
        callbacks.written = [this](const auto& result, const Mesh&) { written(result); };
        callbacks.selection = [this](const auto& result, const Mesh&) { selection(result); };
        callbacks.prepared = [this](const auto& result, const Mesh&) { prepared(result); };
        callbacks.finished = [this] { release(); };
        return callbacks;
    }

private:
    [[nodiscard]] bool current(const Target& target) const {
        return panel != nullptr && IrModellerMeshChooserSession::canOpen(repo, target);
    }

    bool begin(const Target& target, const Mesh& mesh, bool retainVertices) {
        if (!current(target)) {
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
        return current(target);
    }

    void written(const Result& result) {
        if (!current(result.currentTarget) || !result.originalMarkEdited) {
            return;
        }
        if (auto* controls = panel->getPanelControls()) {
            controls->enableCurrent.setHighlit(panel->isEffectEnabled());
        }
        repo.get<EditWatcher>("EditWatcher").setHaveEditedWithoutUndo(true);
    }

    void selection(const Result& result) {
        if (current(result.currentTarget)) {
            panel->clearSelectedAndCurrent([this] { release(); });
        }
    }

    void prepared(const Result& result) {
        const auto view = panel;
        if (!current(result.currentTarget)) {
            return;
        }
        if (result.retainVertices) {
            view->performUpdate(Update);
        }
        if (view != nullptr && current(result.currentTarget) && result.sourceIrRequested) {
            view->triggerRefreshUpdate();
        }
    }

    void release() {
        if (std::exchange(gated, false) && panel != nullptr) {
            panel->exitClientLock();
        }
    }

    juce::WeakReference<IrModellerUI> panel;
    SingletonRepo& repo;
    bool gated {};
};

}

IrModellerMeshSelectionClient::IrModellerMeshSelectionClient(IrModellerUI& panel, SingletonRepo& repo) :
        repo     (repo)
    ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   panel    (&panel)
    ,   chooser  (repo)
    ,   commands (repo, chooser) {
}

IrModellerMeshSelectionClient::~IrModellerMeshSelectionClient() {
    const auto captured = std::exchange(token, 0);
    masterReference.clear();
    chooser.cancel(captured);
}

void IrModellerMeshSelectionClient::setCurrentMesh(Mesh* mesh) {
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(panel, repo);
    chooser.replace(captured, IrModellerMeshChooserSession::OwnedMesh(mesh), callbacks.capture());
    if (alive != nullptr) {
        alive->complete(captured);
    }
}

void IrModellerMeshSelectionClient::selectMesh(Mesh* mesh) { setCurrentMesh(mesh); }

void IrModellerMeshSelectionClient::prepareForPopup() {
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    const auto opened = chooser.open(library.currentLayerTarget(group));
    if (alive != nullptr) {
        alive->token = opened;
    }
}

void IrModellerMeshSelectionClient::previewMesh(Mesh* mesh) {
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    if (token == 0) {
        prepareForPopup();
    }
    if (alive == nullptr) {
        return;
    }
    const bool bound = chooser.preview(token, mesh);
    if (alive != nullptr && bound && alive->panel != nullptr) {
        alive->panel->repaint();
    }
}

void IrModellerMeshSelectionClient::previewMeshEnded(Mesh* original) {
    juce::ignoreUnused(original);
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    const auto ticket = chooser.leave(token);
    if (alive != nullptr && chooser.revert(ticket) && alive != nullptr && alive->panel != nullptr) {
        alive->panel->repaint();
    }
}

void IrModellerMeshSelectionClient::retirePreview() {
    const auto captured = std::exchange(token, 0);
    if (captured == 0) {
        return;
    }
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    const bool retired = chooser.cancel(captured);
    if (alive != nullptr && retired && alive->panel != nullptr) {
        alive->panel->repaint();
    }
}

Mesh* IrModellerMeshSelectionClient::getCurrentMesh() { return library.getCurrentMesh(group); }
int IrModellerMeshSelectionClient::getLayerType() { return group; }
void IrModellerMeshSelectionClient::doubleMesh() { changeMesh(true); }

void IrModellerMeshSelectionClient::doubleMeshAndEndPreview(Mesh* original) {
    juce::ignoreUnused(original);
    doubleMesh();
}

bool IrModellerMeshSelectionClient::canPasteMesh(const MeshLibrary&) const {
    return commands.canPaste(library.currentLayerTarget(group));
}

bool IrModellerMeshSelectionClient::copyMesh(MeshLibrary&) { return commands.copy(token); }
bool IrModellerMeshSelectionClient::pasteMesh(MeshLibrary&) { return bool(changeMesh(false)); }

MeshSelectionClient<Mesh>::SaveAction IrModellerMeshSelectionClient::captureSaveAction() {
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    const auto captured = token;
    return [alive, captured](const juce::String& folder, const juce::String& name) {
        if (alive == nullptr || alive->token != captured) {
            return MeshPresetSaveFile::Outcome { false, "The selected mesh is no longer available.", {} };
        }
        return alive->commands.save(captured, folder, name);
    };
}

IrModellerMeshCommands::Result IrModellerMeshSelectionClient::changeMesh(bool doubling) {
    juce::WeakReference<IrModellerMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks toolkit(panel, repo);
    const auto callbacks = toolkit.capture();
    const auto result = doubling ? commands.doubleMesh(captured, callbacks)
                                 : commands.paste(captured, callbacks);
    if (alive != nullptr) {
        alive->complete(captured);
    }
    return result;
}

void IrModellerMeshSelectionClient::complete(IrModellerMeshChooserSession::Token captured) {
    if (token == captured) {
        token = 0;
    }
}
