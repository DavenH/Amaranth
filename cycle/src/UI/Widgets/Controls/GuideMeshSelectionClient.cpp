#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>

#include "GuideMeshSelectionClient.h"
#include "../../VertexPanels/GuideCurvePanel.h"

namespace {

constexpr int group = LayerGroups::GroupGuideCurve;

class ToolkitCallbacks {
public:
    ToolkitCallbacks(juce::WeakReference<GuideCurvePanel> panel, SingletonRepo& repo,
                     EditWatcher& watcher, bool clearSelection) :
            panel          (panel)
        ,   repo           (repo)
        ,   watcher        (watcher)
        ,   clearSelection (clearSelection) {
    }

    ~ToolkitCallbacks() { release(); }

    GuideMeshChooserSession::Before before() {
        return [this](const auto& target, const Mesh&) {
            if (panel == nullptr) {
                return false;
            }
            if (clearSelection) {
                panel->enterClientLock();
                gated = true;
                panel->clearSelectedAndCurrent([this] { release(); });
            }
            if (panel == nullptr || !GuideMeshChooserSession::canOpen(repo, target)) {
                return false;
            }
            panel->enterClientLock();
            gated = true;
            return true;
        };
    }

    GuideMeshChooserSession::Prepared prepared() {
        return [this](const auto& result, const Mesh&) {
            if (panel != nullptr && result.currentTarget.generation
                    == repo.get<MeshLibrary>("MeshLibrary").getLoadGeneration()) {
                watcher.setHaveEditedWithoutUndo(true);
            }
        };
    }

    GuideMeshChooserSession::Finished finished() {
        return [this] { release(); };
    }

private:
    void release() {
        if (std::exchange(gated, false) && panel != nullptr) {
            panel->exitClientLock();
        }
    }

    juce::WeakReference<GuideCurvePanel> panel;
    SingletonRepo& repo;
    EditWatcher& watcher;
    bool clearSelection;
    bool gated {};
};

}

GuideMeshSelectionClient::GuideMeshSelectionClient(GuideCurvePanel& panel, SingletonRepo& repo) :
        repo     (repo)
    ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   watcher  (repo.get<EditWatcher>("EditWatcher"))
    ,   panel    (&panel)
    ,   chooser  (repo)
    ,   commands (repo, chooser) {
}

GuideMeshSelectionClient::~GuideMeshSelectionClient() {
    const auto captured = std::exchange(token, 0);
    masterReference.clear();
    chooser.cancel(captured);
}

void GuideMeshSelectionClient::setCurrentMesh(Mesh* mesh) {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(panel, repo, watcher, true);
    const auto result = chooser.replace(captured, GuideMeshChooserSession::OwnedMesh(mesh),
            callbacks.before(), callbacks.prepared(), callbacks.finished());
    if (alive != nullptr) {
        alive->complete(captured, result);
    }
}

void GuideMeshSelectionClient::selectMesh(Mesh* mesh) {
    setCurrentMesh(mesh);
}

void GuideMeshSelectionClient::prepareForPopup() {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto opened = chooser.open(library.currentLayerTarget(group));
    if (alive != nullptr) {
        token = opened;
    }
}

void GuideMeshSelectionClient::previewMesh(Mesh* mesh) {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const bool prepared = chooser.preview(token, mesh);
    if (alive != nullptr && prepared && alive->panel != nullptr) {
        alive->panel->repaint();
    }
}

void GuideMeshSelectionClient::previewMeshEnded(Mesh* original) {
    juce::ignoreUnused(original);
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto ticket = chooser.leave(token);
    if (alive != nullptr && alive->chooser.revert(ticket) && alive != nullptr && alive->panel != nullptr) {
        alive->panel->repaint();
    }
}

void GuideMeshSelectionClient::retirePreview() {
    const auto captured = std::exchange(token, 0);
    if (captured == 0) {
        return;
    }
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const bool retired = chooser.cancel(captured);
    if (alive != nullptr && retired && alive->panel != nullptr) {
        alive->panel->repaint();
    }
}

Mesh* GuideMeshSelectionClient::getCurrentMesh() {
    return library.getEffectiveMesh(group);
}

int GuideMeshSelectionClient::getLayerType() {
    return group;
}

void GuideMeshSelectionClient::doubleMesh() {
    changeMesh(true);
}

void GuideMeshSelectionClient::doubleMeshAndEndPreview(Mesh* original) {
    juce::ignoreUnused(original);
    doubleMesh();
}

bool GuideMeshSelectionClient::canPasteMesh(const MeshLibrary&) const {
    return commands.canPaste(library.currentLayerTarget(group));
}

bool GuideMeshSelectionClient::copyMesh(MeshLibrary&) {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto captured = token;
    const bool copied = commands.copy(captured);
    if (alive != nullptr && alive->token == captured) {
        alive->token = 0;
    }
    return copied;
}

bool GuideMeshSelectionClient::pasteMesh(MeshLibrary&) {
    return static_cast<bool>(changeMesh(false));
}

MeshSelectionClient<Mesh>::SaveAction GuideMeshSelectionClient::captureSaveAction() {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto captured = token;
    return [alive, captured](const juce::String& folder, const juce::String& name) {
        if (alive == nullptr) {
            return MeshPresetSaveFile::Outcome { false, "The selected mesh is no longer available.", {} };
        }
        const auto result = alive->commands.save(captured, folder, name);
        if (alive != nullptr && result && alive->token == captured) {
            alive->token = 0;
        }
        return result;
    };
}

GuideMeshCommands::Result GuideMeshSelectionClient::changeMesh(bool doubling) {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(panel, repo, watcher, !doubling);
    const auto result = doubling ? commands.doubleMesh(captured, callbacks.before(), callbacks.prepared(), callbacks.finished())
            : commands.paste(captured, callbacks.before(), callbacks.prepared(), callbacks.finished());
    if (alive != nullptr) {
        alive->complete(captured, result);
    }
    return result;
}

void GuideMeshSelectionClient::complete(GuideMeshChooserSession::Token captured, const GuideMeshCommands::Result& result) {
    juce::WeakReference<GuideMeshSelectionClient> alive(this);
    const auto view = panel;
    auto& storage = library;
    if (token == captured) {
        token = 0;
    }
    if (view == nullptr || !result || result.currentTarget.generation != storage.getLoadGeneration()) {
        return;
    }
    if (storage.isCurrentLayerTarget(result.currentTarget)) {
        view->repaint();
    }
    if (alive != nullptr && view != nullptr && result.currentTarget.generation == storage.getLoadGeneration()
            && result.canonicalRefresh) {
        view->triggerRefreshUpdate();
    }
}
