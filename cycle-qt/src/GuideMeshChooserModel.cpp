#include <memory>
#include <utility>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/GuideMeshChooserSession.h>
#include <App/GuideMeshCommands.h>
#include <App/SingletonRepo.h>

#include "GuideMeshChooserModel.h"

namespace CycleQt {
namespace {

struct GuideOwner {
    explicit GuideOwner(SingletonRepo& repo) :
            chooser  (repo)
        ,   commands (repo, chooser) {}

    GuideMeshChooserSession chooser;
    GuideMeshCommands commands;
};

MeshChooserModel::OwnerFacet guideOwner(CycleEngineBootstrap& engine, PresetSession& session) {
    const auto state = std::make_shared<GuideOwner>(engine.repository());
    auto& library = engine.repository().get<MeshLibrary>("MeshLibrary");
    MeshChooserModel::OwnerFacet owner;
    owner.context = [&library] {
        MeshChooserModel::Context context;
        context.target = library.currentLayerTarget(LayerGroups::GroupGuideCurve);
        context.folder = "guide-curves";
        context.updateVersions = true;
        context.saveAtTop = false;
        return context;
    };
    owner.canOpen = [state](const auto& target) { return state->chooser.canOpen(target); };
    owner.open = [state, &session](const auto& target) { return session.openGuideMeshChooser(state->chooser, target); };
    owner.valid = [state](auto token) { return state->chooser.valid(token); };
    owner.preview = [state](auto token, Mesh* mesh) { return state->chooser.preview(token, mesh); };
    owner.leave = [state](auto token) { return state->chooser.leave(token); };
    owner.revert = [state](auto ticket) { return state->chooser.revert(ticket); };
    owner.cancel = [state](auto token) { return state->chooser.cancel(token); };
    owner.replace = [state, &session](auto token, MeshChooserModel::OwnedMesh mesh) {
        return session.replaceGuideMesh(state->chooser, token, std::move(mesh)).accepted;
    };
    owner.canPaste = [state](auto token) { return state->commands.canPaste(token); };
    owner.copy = [state](auto token) { return state->commands.copy(token); };
    owner.paste = [state, &session](auto token) { return session.pasteGuideMesh(state->commands, token).accepted; };
    owner.doubleMesh = [state, &session](auto token) { return session.doubleGuideMesh(state->commands, token).accepted; };
    owner.saveFacts = [state](auto token, const auto& folder, const auto& name) {
        return state->commands.saveFacts(token, folder, name);
    };
    owner.save = [state](auto token, const auto& folder, const auto& name) {
        return state->commands.save(token, folder, name);
    };
    return owner;
}

}

GuideMeshChooserModel::GuideMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session, QObject* parent) :
        MeshChooserModel(engine, session, guideOwner(engine, session), parent) {
    setObjectName(QStringLiteral("guideMeshChooserModel"));
}

}
