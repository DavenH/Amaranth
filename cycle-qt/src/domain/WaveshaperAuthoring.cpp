#include <utility>

#include <App/CycleLayerGroups.h>
#include <App/SingletonRepo.h>

#include "WaveshaperAuthoring.h"
#include "PresetSessionPublication.h"
#include "VertexInspector.h"

namespace CycleQt {

WaveshaperAuthoring::WaveshaperAuthoring(SingletonRepo& repo, SessionHistory& history,
        VertexInspector& inspector, PresetSessionPublication& publication) :
        library     (repo.get<MeshLibrary>("MeshLibrary"))
    ,   publication (publication)
    ,   frame       (library, history, inspector)
    ,   editor      (repo, history, frame.guardChanges([&publication](const auto& change) {
            const PresetSessionPublication::Scope scope(publication);
            publication.vertexChanged(change.target, change.prepared, change.globalRefresh,
                    PresetSession::SourceLayerRefresh::Graphics::Target);
        }))
    ,   meshChooser (repo)
    ,   meshCommands(repo, meshChooser) {
    frame.bindEditor(editor);
    editor.setScalarObserver(inspector.observer());
    subscription = library.subscribe(*this);
}

WaveshaperAuthoring::~WaveshaperAuthoring() {
    frame.shutdown();
    subscription.reset();
    meshChooser.cancel(issuedToken);
}

WaveshaperAuthoring::Token WaveshaperAuthoring::open(const Target& target) {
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

WaveshaperAuthoring::Callbacks WaveshaperAuthoring::callbacks(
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
    result.prepared = [this, command](const auto& result, const Mesh& mesh) {
        if (!command->prepared(result.currentTarget)) {
            return;
        }
        PresetSession::SourceLayerRefresh refresh { result.currentTarget, true };
        refresh.bindingPrepared = result.bindingPrepared
                && library.getEffectiveMesh(result.currentTarget.group) == &mesh;
        refresh.graphics = result.canonicalRefresh ? PresetSession::SourceLayerRefresh::Graphics::Target
                                                  : PresetSession::SourceLayerRefresh::Graphics::None;
        publication.queueSourceRefresh(refresh);
        publication.changed(PresetSession::EditStateChanged | PresetSession::StateChanged);
    };
    return result;
}

WaveshaperAuthoring::Result WaveshaperAuthoring::edit(const std::function<Result(const Callbacks&)>& apply) {
    const auto applying = apply;
    const auto command = frame.begin();
    if (!command) {
        return {};
    }
    auto result = applying(callbacks(command));
    command->abort();
    return result;
}

WaveshaperAuthoring::Result WaveshaperAuthoring::replace(Token token, OwnedMesh mesh) {
    return edit([this, token, &mesh](const auto& callbacks) {
        return meshChooser.replace(token, std::move(mesh), callbacks);
    });
}

WaveshaperAuthoring::Result WaveshaperAuthoring::paste(Token token) {
    return edit([this, token](const auto& callbacks) { return meshCommands.paste(token, callbacks); });
}

WaveshaperAuthoring::Result WaveshaperAuthoring::doubleMesh(Token token) {
    return edit([this, token](const auto& callbacks) { return meshCommands.doubleMesh(token, callbacks); });
}

void WaveshaperAuthoring::effectiveMeshChanged(int group, Mesh*) {
    if (group == LayerGroups::GroupWaveshaper) {
        editor.refresh();
    }
}

void WaveshaperAuthoring::retire() {
    const auto alive = frame.captureLifetime();
    const auto token = std::exchange(issuedToken, 0);
    meshChooser.cancel(token);
    if (alive()) {
        editor.retire();
    }
}

}
