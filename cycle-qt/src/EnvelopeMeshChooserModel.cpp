#include <memory>
#include <utility>

#include <App/CycleEngineBootstrap.h>
#include <App/EnvelopeGraphicSource.h>
#include <App/EnvelopeMeshChooserSession.h>
#include <App/EnvelopeMeshCommands.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/EnvelopeMesh.h>

#include "EnvelopeMeshChooserModel.h"

namespace CycleQt {
namespace {

struct EnvelopeOwner {
    explicit EnvelopeOwner(SingletonRepo& repo) :
            chooser  (repo)
        ,   commands (repo, chooser) {
    }

    EnvelopeMeshChooserSession chooser;
    EnvelopeMeshCommands commands;
};

MeshChooserModel::OwnerFacet envelopeOwner(CycleEngineBootstrap& engine, PresetSession& session) {
    const auto state = std::make_shared<EnvelopeOwner>(engine.repository());
    auto& library = engine.repository().get<MeshLibrary>("MeshLibrary");
    const auto completed = session.envelopePreviewCompletion();
    MeshChooserModel::OwnerFacet owner;
    owner.context = [&library, &engine] {
        MeshChooserModel::Context context;
        const int group = EnvelopeGraphicSource(engine.repository()).currentGroup();
        context.target = library.currentLayerTarget(group);
        context.folder = "envelope";
        context.extension = "env";
        context.meshFactory = [](const auto& name) {
            return MeshChooserModel::OwnedMesh(new EnvelopeMesh(name));
        };
        context.defaultSaveFolder = EnvelopeMeshCommands::defaultFolder(group);
        context.saveAtTop = false;
        context.doubleApplicable = false;
        return context;
    };
    owner.canOpen = [state](const auto& target) { return state->chooser.canOpen(target); };
    owner.open = [state, &session](const auto& target) { return session.openEnvelopeMeshChooser(state->chooser, target); };
    owner.valid = [state](auto token) { return state->chooser.valid(token); };
    owner.preview = [state, completed](auto token, Mesh* mesh) {
        const auto target = state->chooser.target(token);
        const bool accepted = state->chooser.preview(token, mesh);
        if (accepted) {
            completed(target);
        }
        return accepted;
    };
    owner.leave = [state](auto token) { return state->chooser.leave(token); };
    owner.revert = [state, completed](auto ticket) {
        const auto target = state->chooser.target(ticket.session);
        const bool reverted = state->chooser.revert(ticket);
        if (reverted) {
            completed(target);
        }
        return reverted;
    };
    owner.cancel = [state, completed](auto token) {
        const auto target = state->chooser.target(token);
        const bool cancelled = state->chooser.cancel(token);
        if (cancelled) {
            completed(target);
        }
        return cancelled;
    };
    owner.replace = [state, &session](auto token, MeshChooserModel::OwnedMesh mesh) {
        return session.replaceEnvelopeMesh(state->chooser, token, std::move(mesh)).accepted;
    };
    owner.canPaste = [state](auto token) { return state->commands.canPaste(token); };
    owner.copy = [state, completed](auto token) {
        const auto target = state->chooser.target(token);
        const bool copied = state->commands.copy(token);
        if (copied) {
            completed(target);
        }
        return copied;
    };
    owner.paste = [state, &session](auto token) { return session.pasteEnvelopeMesh(state->commands, token).accepted; };
    owner.doubleMesh = [](auto) { return false; };
    owner.saveFacts = [state](auto token, const auto& folder, const auto& name) {
        return state->commands.saveFacts(token, folder, name);
    };
    owner.save = [state, completed](auto token, const auto& folder, const auto& name) {
        const auto target = state->chooser.target(token);
        const auto result = state->commands.save(token, folder, name);
        if (result) {
            completed(target);
        }
        return result;
    };
    owner.sessionInvalidations |= PresetSession::EnvelopeChanged;
    return owner;
}

}

EnvelopeMeshChooserModel::EnvelopeMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        MeshChooserModel(engine, session, envelopeOwner(engine, session), parent) {
    setObjectName(QStringLiteral("envelopeMeshChooserModel"));
}

}
