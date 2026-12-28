#include <utility>

#include <App/AppConstants.h>
#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>
#include <Util/CycleEnums.h>

#include "IrModellerAuthoring.h"
#include "IrModellerEditSource.h"
#include "PresetSessionPublication.h"
#include "VertexInspector.h"

namespace CycleQt {

IrModellerAuthoring::IrModellerAuthoring(SingletonRepo& repo, SessionHistory& history,
        VertexInspector& inspector, PresetSessionPublication& publication) :
        library     (repo.get<MeshLibrary>("MeshLibrary"))
    ,   publication (publication)
    ,   frame       (library, history, inspector)
    ,   editor      (repo, history,
                    { LayerGroups::GroupIrModeller, { 0.f, 1.f }, { 0.f, 1.f },
                      repo.get<AppConstants>("AppConstants").getRealAppConstant(Constants::IrModellerPadding) },
                    irModellerEditSource(repo, frame.guardChanges([&publication](const auto& change) {
            const PresetSessionPublication::Scope scope(publication);
            PresetSession::SourceLayerRefresh refresh { change.target, false };
            refresh.bindingPrepared = change.prepared;
            refresh.irSourceRequested = change.globalRefresh;
            refresh.graphics = change.globalRefresh ? PresetSession::SourceLayerRefresh::Graphics::Target
                                                   : PresetSession::SourceLayerRefresh::Graphics::None;
            publication.queueSourceRefresh(refresh);
            publication.changed(PresetSession::EditStateChanged | PresetSession::StateChanged);
        }), [alive = frame.captureLifetime(), &publication](const auto& target, bool reduced) {
            if (!alive()) {
                return;
            }
            const PresetSessionPublication::Scope scope(publication);
            PresetSession::SourceLayerRefresh refresh { target, false };
            refresh.irDetailReduced = reduced;
            refresh.graphics = PresetSession::SourceLayerRefresh::Graphics::None;
            publication.queueSourceRefresh(refresh);
        }))
    ,   meshChooser (repo)
    ,   meshCommands(repo, meshChooser) {
    frame.bindEditor(editor);
    editor.setScalarObserver(inspector.observer());
    subscription = library.subscribe(*this);
}

IrModellerAuthoring::~IrModellerAuthoring() {
    frame.shutdown();
    subscription.reset();
    meshChooser.cancel(issuedToken);
}

IrModellerAuthoring::Token IrModellerAuthoring::open(const Target& target) {
    const auto command = frame.begin();
    if (!command || !command->current(target) || !meshChooser.canOpen(target)) {
        return 0;
    }
    const auto token = meshChooser.open(target);
    if (command->valid() && token != 0 && meshChooser.valid(token)) {
        issuedToken = token;
        return token;
    }
    if (token != 0 && command->alive()) {
        meshChooser.cancel(token);
    }
    return 0;
}

IrModellerAuthoring::Callbacks IrModellerAuthoring::callbacks(
        const std::shared_ptr<FlatPointCommandFrame::Receipt>& command) {
    Callbacks result;
    result.before = [command](const auto& target, const Mesh& mesh, bool retainVertices) {
        return command->before(target, mesh, retainVertices);
    };
    result.written = [command](const auto& result, const Mesh& mesh) {
        command->written(result.currentTarget, mesh);
    };
    result.selection = [command](const auto& result, const Mesh&) {
        command->selection(result.currentTarget);
    };
    result.prepared = [this, command](const auto& result, const Mesh&) {
        const bool current = result.sourceIrRequested ? command->bound(result.currentTarget)
                                                      : command->prepared(result.currentTarget);
        if (!current) {
            return;
        }
        PresetSession::SourceLayerRefresh refresh { result.currentTarget, true };
        refresh.bindingPrepared = result.bindingPrepared;
        refresh.irSourceRequested = result.sourceIrRequested;
        refresh.graphics = result.sourceIrRequested ? PresetSession::SourceLayerRefresh::Graphics::Target
                                                  : PresetSession::SourceLayerRefresh::Graphics::None;
        publication.queueSourceRefresh(refresh);
        publication.changed(PresetSession::EditStateChanged | PresetSession::StateChanged);
    };
    return result;
}

IrModellerAuthoring::Result IrModellerAuthoring::edit(const std::function<Result(const Callbacks&)>& apply) {
    const auto applying = apply;
    const auto command = frame.begin();
    if (!command) {
        return {};
    }
    auto result = applying(callbacks(command));
    command->abort();
    return result;
}

IrModellerAuthoring::Result IrModellerAuthoring::replace(Token token, OwnedMesh mesh) {
    return edit([this, token, &mesh](const auto& callbacks) {
        return meshChooser.replace(token, std::move(mesh), callbacks);
    });
}

IrModellerAuthoring::Result IrModellerAuthoring::paste(Token token) {
    return edit([this, token](const auto& callbacks) { return meshCommands.paste(token, callbacks); });
}

IrModellerAuthoring::Result IrModellerAuthoring::doubleMesh(Token token) {
    return edit([this, token](const auto& callbacks) { return meshCommands.doubleMesh(token, callbacks); });
}

void IrModellerAuthoring::effectiveMeshChanged(int group, Mesh*, MeshLibrary::ChangeCause cause) {
    // Prepared storage is framed by Written/Selection and the checked source
    // cohort. Pulling it here would adopt raw before that original boundary.
    if (group == editor.group() && cause != MeshLibrary::ChangeCause::PreparedContent) {
        editor.refresh();
    }
}

void IrModellerAuthoring::retire() {
    const auto alive = frame.captureLifetime();
    const auto token = std::exchange(issuedToken, 0);
    meshChooser.cancel(token);
    if (alive()) {
        editor.retire();
    }
}

}
