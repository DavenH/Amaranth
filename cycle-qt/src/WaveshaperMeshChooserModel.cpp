#include <utility>

#include <App/CycleEngineBootstrap.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>
#include <App/WaveshaperMeshChooserSession.h>
#include <App/WaveshaperMeshCommands.h>

#include "WaveshaperMeshChooserModel.h"
#include "domain/WaveshaperAuthoring.h"

namespace CycleQt {
namespace {

MeshChooserModel::OwnerFacet waveshaperOwner(CycleEngineBootstrap& engine, PresetSession& session) {
    auto& library = engine.repository().get<MeshLibrary>("MeshLibrary");
    auto& authoring = session.waveshaperAuthoring();
    auto& chooser = authoring.chooser();
    auto& commands = authoring.commands();
    MeshChooserModel::OwnerFacet owner;
    owner.context = [&library] {
        MeshChooserModel::Context context;
        context.target = library.currentLayerTarget(LayerGroups::GroupWaveshaper);
        context.folder = "waveshaper";
        context.updateVersions = true;
        return context;
    };
    owner.canOpen = [&chooser](const auto& target) { return chooser.canOpen(target); };
    owner.open = [&authoring](const auto& target) { return authoring.open(target); };
    owner.valid = [&chooser](auto token) { return chooser.valid(token); };
    owner.preview = [&chooser](auto token, Mesh* mesh) { return chooser.preview(token, mesh); };
    owner.leave = [&chooser](auto token) { return chooser.leave(token); };
    owner.revert = [&chooser](auto ticket) { return chooser.revert(ticket); };
    owner.cancel = [&chooser](auto token) { return chooser.cancel(token); };
    owner.replace = [&authoring](auto token, MeshChooserModel::OwnedMesh mesh) {
        return authoring.replace(token, std::move(mesh)).accepted;
    };
    owner.canPaste = [&commands](auto token) { return commands.canPaste(token); };
    owner.copy = [&commands](auto token) { return commands.copy(token); };
    owner.paste = [&authoring](auto token) { return authoring.paste(token).accepted; };
    owner.doubleMesh = [&authoring](auto token) { return authoring.doubleMesh(token).accepted; };
    owner.saveFacts = [&commands](auto token, const auto& folder, const auto& name) {
        return commands.saveFacts(token, folder, name);
    };
    owner.save = [&commands](auto token, const auto& folder, const auto& name) {
        return commands.save(token, folder, name);
    };
    return owner;
}

}

WaveshaperMeshChooserModel::WaveshaperMeshChooserModel(CycleEngineBootstrap& engine, PresetSession& session,
        QObject* parent) :
        MeshChooserModel(engine, session, waveshaperOwner(engine, session), parent) {
    setObjectName(QStringLiteral("waveshaperMeshChooserModel"));
}

}
