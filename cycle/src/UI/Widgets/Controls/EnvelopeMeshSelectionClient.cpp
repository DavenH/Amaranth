#include <optional>
#include <utility>

#include <App/EditWatcher.h>
#include <App/EnvelopeGraphicSource.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/EnvelopeMesh.h>

#include "EnvelopeMeshSelectionClient.h"
#include "../../VertexPanels/Envelope2D.h"
#include "../../../Inter/EnvelopeInter2D.h"

class EnvelopeMeshSelectionClient::ToolkitCallbacks final {
public:
    ToolkitCallbacks(EnvelopeMeshSelectionClient& client, EnvelopeMeshChooserSession::Token captured) :
            client   (&client)
        ,   captured (captured) {
    }

    EnvelopeMeshChooserSession::Before before() {
        return [this](const auto& target, const Mesh&) {
            if (!current(target)) {
                return false;
            }
            render.emplace(client->panel->getRenderLock());
            const auto editor = client->input;
            editor->resetState();
            editor->clearSelectedAndCurrent([this] { render.reset(); });
            if (!current(target)) {
                return false;
            }
            render.emplace(client->panel->getRenderLock());
            return true;
        };
    }

    EnvelopeMeshChooserSession::Prepared prepared() {
        return [this](const auto& result, const Mesh&) {
            const auto alive = client;
            if (alive == nullptr || alive->panel == nullptr || alive->input == nullptr
                    || !EnvelopeMeshChooserSession::canOpen(alive->repo, result.currentTarget)) {
                return;
            }
            alive->watcher.setHaveEditedWithoutUndo(true);
            const auto editor = alive->input;
            const juce::ScopedLock gate(alive->panel->getRenderLock());
            editor->updateHighlights();
            if (result.bindingPrepared) {
                editor->performUpdate(Update);
            }
        };
    }

    EnvelopeMeshChooserSession::Finished finished() {
        return [this] { render.reset(); };
    }

private:
    bool current(const MeshLibrary::LayerTarget& target) const {
        return client != nullptr && client->panel != nullptr && client->input != nullptr
                && client->token == captured && client->chooser.valid(captured)
                && client->library.isCurrentLayerTarget(target);
    }

    juce::WeakReference<EnvelopeMeshSelectionClient> client;
    EnvelopeMeshChooserSession::Token captured;
    std::optional<juce::ScopedLock> render;
};

EnvelopeMeshSelectionClient::EnvelopeMeshSelectionClient(
        Envelope2D& panel, EnvelopeInter2D& input, SingletonRepo& repo) :
        repo     (repo)
    ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
    ,   watcher  (repo.get<EditWatcher>("EditWatcher"))
    ,   panel    (&panel)
    ,   input    (&input)
    ,   chooser  (repo, &panel.getRenderLock())
    ,   commands (repo, chooser) {
}

EnvelopeMeshSelectionClient::~EnvelopeMeshSelectionClient() {
    const auto captured = std::exchange(token, 0);
    masterReference.clear();
    chooser.cancel(captured);
}

void EnvelopeMeshSelectionClient::setCurrentMesh(EnvelopeMesh* mesh) {
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(*this, captured);
    const auto result = chooser.replace(captured, EnvelopeMeshChooserSession::OwnedMesh(mesh),
            callbacks.before(), callbacks.prepared(), callbacks.finished());
    if (alive != nullptr) {
        alive->complete(captured, result);
    }
}

void EnvelopeMeshSelectionClient::selectMesh(EnvelopeMesh* mesh) {
    setCurrentMesh(mesh);
}

void EnvelopeMeshSelectionClient::prepareForPopup() {
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto opened = chooser.open(library.currentLayerTarget(currentGroup()));
    if (alive != nullptr) {
        alive->token = opened;
    }
}

void EnvelopeMeshSelectionClient::previewMesh(EnvelopeMesh* mesh) {
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto target = chooser.target(token);
    const bool prepared = chooser.preview(token, mesh);
    if (alive != nullptr && prepared) {
        alive->refresh(target);
    }
}

void EnvelopeMeshSelectionClient::previewMeshEnded(EnvelopeMesh* original) {
    juce::ignoreUnused(original);
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto target = chooser.target(token);
    const auto ticket = chooser.leave(token);
    if (alive != nullptr && alive->chooser.revert(ticket) && alive != nullptr) {
        alive->refresh(target);
    }
}

void EnvelopeMeshSelectionClient::retirePreview() {
    const auto captured = std::exchange(token, 0);
    if (captured == 0) {
        return;
    }
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto target = chooser.target(captured);
    const bool retired = chooser.cancel(captured);
    if (alive != nullptr && retired) {
        alive->refresh(target);
    }
}

EnvelopeMesh* EnvelopeMeshSelectionClient::getCurrentMesh() {
    return library.getCurrentEnvMesh(currentGroup());
}

int EnvelopeMeshSelectionClient::currentGroup() const {
    return EnvelopeGraphicSource(repo).currentGroup();
}

int EnvelopeMeshSelectionClient::getLayerType() {
    return currentGroup();
}

String EnvelopeMeshSelectionClient::getDefaultFolder() {
    return EnvelopeMeshCommands::defaultFolder(currentGroup());
}

bool EnvelopeMeshSelectionClient::canPasteMesh(const MeshLibrary&) const {
    return commands.canPaste(library.currentLayerTarget(currentGroup()));
}

bool EnvelopeMeshSelectionClient::copyMesh(MeshLibrary&) {
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto captured = token;
    const auto target = chooser.target(captured);
    const bool copied = commands.copy(captured);
    if (alive != nullptr && copied) {
        if (alive->token == captured) {
            alive->token = 0;
        }
        alive->refresh(target);
    }
    return copied;
}

bool EnvelopeMeshSelectionClient::pasteMesh(MeshLibrary&) {
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto captured = token;
    ToolkitCallbacks callbacks(*this, captured);
    const auto result = commands.paste(captured, callbacks.before(), callbacks.prepared(), callbacks.finished());
    if (alive != nullptr) {
        alive->complete(captured, result);
    }
    return static_cast<bool>(result);
}

MeshSelectionClient<EnvelopeMesh>::SaveAction EnvelopeMeshSelectionClient::captureSaveAction() {
    juce::WeakReference<EnvelopeMeshSelectionClient> alive(this);
    const auto captured = token;
    const auto target = chooser.target(captured);
    return [alive, captured, target](const juce::String& folder, const juce::String& name) {
        if (alive == nullptr) {
            return MeshPresetSaveFile::Outcome { false, "The selected mesh is no longer available.", {} };
        }
        const auto result = alive->commands.save(captured, folder, name);
        if (alive != nullptr && result) {
            if (alive->token == captured) {
                alive->token = 0;
            }
            alive->refresh(target);
        }
        return result;
    };
}

void EnvelopeMeshSelectionClient::refresh(const MeshLibrary::LayerTarget& target) {
    const auto view = panel;
    const auto editor = input;
    if (view == nullptr || editor == nullptr || !EnvelopeMeshChooserSession::canOpen(repo, target)) {
        return;
    }
    const juce::ScopedLock audio(repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock render(view->getRenderLock());
    editor->performUpdate(Update);
}

void EnvelopeMeshSelectionClient::complete(
        EnvelopeMeshChooserSession::Token captured, const EnvelopeMeshCommands::Result& result) {
    if (result && token == captured) {
        token = 0;
    }
    const auto view = panel;
    const auto editor = input;
    if (view == nullptr || editor == nullptr || !result
            || !EnvelopeMeshChooserSession::canOpen(repo, result.currentTarget)) {
        return;
    }
    if (result.canonicalRefresh) {
        editor->triggerRefreshUpdate();
    } else {
        view->repaint();
    }
}
