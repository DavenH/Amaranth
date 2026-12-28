#include <memory>
#include <utility>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>
#include <App/SourceMeshChooserSession.h>
#include <App/SourceMeshCommands.h>
#include <App/SpectrumGraphicSource.h>

#include "SourceMeshChooserModel.h"

namespace CycleQt {
namespace {

struct SourceOwner {
    explicit SourceOwner(SingletonRepo& repo) :
            chooser  (repo)
        ,   commands (repo, chooser)
        ,   spectrum (repo) {}

    SourceMeshChooserSession chooser;
    SourceMeshCommands commands;
    SpectrumGraphicSource spectrum;
};

MeshChooserModel::OwnerFacet sourceOwner(CycleEngineBootstrap& engine, PresetSession& session,
                                       SourceMeshChooserModel::Domain domain) {
    const auto state = std::make_shared<SourceOwner>(engine.repository());
    auto& library = engine.repository().get<MeshLibrary>("MeshLibrary");
    MeshChooserModel::OwnerFacet owner;
    owner.context = [state, &library, domain] {
        const bool time = domain == SourceMeshChooserModel::Domain::Time;
        MeshChooserModel::Context context;
        context.target = library.currentLayerTarget(time ? LayerGroups::GroupTime : state->spectrum.currentGroup());
        context.folder = time ? "waveform" : "spectrum";
        return context;
    };
    owner.canOpen = [state](const auto& target) { return state->chooser.canOpen(target); };
    owner.open = [state, &session](const auto& target) { return session.openSourceMeshChooser(state->chooser, target); };
    owner.valid = [state](auto token) { return state->chooser.valid(token); };
    owner.preview = [state](auto token, Mesh* mesh) { return state->chooser.preview(token, mesh); };
    owner.leave = [state](auto token) { return state->chooser.leave(token); };
    owner.revert = [state](auto ticket) { return state->chooser.revert(ticket); };
    owner.cancel = [state](auto token) { return state->chooser.cancel(token); };
    owner.replace = [state, &session](auto token, MeshChooserModel::OwnedMesh mesh) {
        return session.replaceSourceMesh(state->chooser, token, std::move(mesh)).accepted;
    };
    owner.canPaste = [state](auto token) { return state->commands.canPaste(token); };
    owner.copy = [state](auto token) { return state->commands.copy(token); };
    owner.paste = [state, &session](auto token) { return session.pasteSourceMesh(state->commands, token).accepted; };
    owner.doubleMesh = [state, &session](auto token) { return session.doubleSourceMesh(state->commands, token).accepted; };
    owner.saveFacts = [state](auto token, const auto& folder, const auto& name) {
        return state->commands.saveFacts(token, folder, name);
    };
    owner.save = [state](auto token, const auto& folder, const auto& name) {
        return state->commands.save(token, folder, name);
    };
    owner.sessionInvalidations = PresetSession::DocumentChanged | PresetSession::SpectrumDomainChanged;
    return owner;
}

}

SourceMeshChooserModel::SourceMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session,
                                             Domain domain, QObject* parent) :
        MeshChooserModel(engine, session, sourceOwner(engine, session, domain), parent) {
}

}
