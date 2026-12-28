#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>

#include "IrModellerMeshChooserSession.h"
#include "IrModellerGraphicSource.h"
#include "CycleLayerGroups.h"
#include "GraphicSourceBinding.h"

namespace {
    constexpr int group = LayerGroups::GroupIrModeller;
}

struct IrModellerMeshChooserSession::State {
    explicit State(SingletonRepo& repo) :
            repo    (repo)
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   audio   (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   graphic (repo)
        ,   lease   (library,
                     [this](const auto& target) { return canOpen(this->repo, target); },
                     [this](const auto&) { graphic.bindMesh(library.getCurrentMesh(group)); },
                     [this](const auto&, Mesh* previous, MeshPreviewLease::Retirement) {
                         auto* effective = library.getEffectiveMesh(group);
                         if (effective != previous && graphic.isBoundToBoth(previous)) {
                             graphic.bindAndUpdate(effective);
                         }
                     }) {
    }

    bool current(const Result& result, const Mesh* expected) const {
        return result.accepted && canOpen(repo, result.currentTarget)
                && GraphicSourceBinding::isCurrentDurable(library, result.currentTarget, expected);
    }

    bool observe(const Observer& observer, const Result& result, Mesh* expected) const {
        if (!current(result, expected)) {
            return false;
        }
        if (observer) {
            observer(result, *expected);
        }
        return current(result, expected);
    }

    [[nodiscard]] MeshPreviewLease::Before before(const Callbacks& callbacks, bool retainVertices) const {
        if (!callbacks.before) {
            return {};
        }
        return [accepting = callbacks.before, storage = &library, repository = &repo,
                retainVertices](const auto& target, const Mesh&) {
            if (!canOpen(*repository, target)) {
                return false;
            }
            auto* durable = storage->getCurrentMesh(group);
            return durable != nullptr && accepting(target, *durable, retainVertices);
        };
    }

    void prepareReplacement(Result& result, const Target& target, Mesh& incoming,
                            const Callbacks& callbacks, const Finished& finish) {
        auto* expected = &incoming;
        result = { true, target, false, false, false, true };
        {
            const juce::ScopedLock model(library.getLock());
            library.getSelectedByType(group).clear();
        }
        // Written may destroy the catalog. Its borrowed mesh/vertex pointers
        // must leave both IR rasterizers before that foreign observer runs.
        graphic.bindMesh(expected);
        if (!observe(callbacks.written, result, expected)) {
            finish();
            return;
        }
        graphic.bindAndUpdate(expected);
        result.bindingPrepared = graphic.isCurrentBinding(target, expected);
        finish();
    }

    void completeMutation(Result& result, Mesh* expected, const Callbacks& callbacks,
                          const Finished& finish) {
        if ((!result.retainVertices && !observe(callbacks.selection, result, expected))
                || !current(result, expected)) {
            finish();
            return;
        }
        if (result.retainVertices) {
            const auto refresh = graphic.postUpdate(result.currentTarget, expected);
            result.bindingPrepared = refresh.bindingPrepared;
            result.sourceIrRequested = refresh.sourceIrRequested;
        } else {
            // Original same-pointer Paste queued raw/UI but omitted the owner
            // request. Keep Selection earlier and repair both clients here.
            result.bindingPrepared = graphic.prepareBoundEdit(result.currentTarget, expected);
            result.sourceIrRequested = result.bindingPrepared;
        }
        finish();
        if (result.bindingPrepared) {
            observe(callbacks.prepared, result, expected);
        }
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    SynthAudioSource& audio;
    IrModellerGraphicSource graphic;
    MeshPreviewLease lease;
};

IrModellerMeshChooserSession::IrModellerMeshChooserSession(SingletonRepo& repo) :
        state(std::make_shared<State>(repo)) {
}

IrModellerMeshChooserSession::~IrModellerMeshChooserSession() {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        owner->lease.retire();
        return;
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    owner->lease.retire();
}

bool IrModellerMeshChooserSession::canOpen(SingletonRepo& repo, const Target& target) {
    return target.group == group
            && MeshPreviewLease::canOpenCurrent(repo.get<MeshLibrary>("MeshLibrary"), target);
}

bool IrModellerMeshChooserSession::canOpen(const Target& target) const {
    return state->lease.canOpen(target);
}

IrModellerMeshChooserSession::Token IrModellerMeshChooserSession::open(const Target& target) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.open(target);
}

bool IrModellerMeshChooserSession::valid(Token token) const { return state->lease.valid(token); }

IrModellerMeshChooserSession::Target IrModellerMeshChooserSession::target(Token token) const {
    return state->lease.target(token);
}

bool IrModellerMeshChooserSession::preview(Token token, Mesh* borrowedMesh) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    if (!owner->lease.preview(token, borrowedMesh) || !owner->lease.valid(token)) {
        return false;
    }
    return owner->graphic.isCurrentDisplayBinding(owner->lease.target(token), borrowedMesh);
}

IrModellerMeshChooserSession::RevertTicket IrModellerMeshChooserSession::leave(Token token) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.leave(token);
}

bool IrModellerMeshChooserSession::revert(RevertTicket ticket) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.revert(ticket);
}

bool IrModellerMeshChooserSession::cancel(Token token) {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        return owner->lease.cancel(token);
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.cancel(token);
}

IrModellerMeshChooserSession::Result IrModellerMeshChooserSession::replace(
        Token token, OwnedMesh mesh, const Callbacks& callbacks) {
    const auto owner = state;
    const Callbacks captured = callbacks; // NOLINT(performance-unnecessary-copy-initialization)
    const juce::ScopedLock audio(owner->audio.getLock());
    Result result;
    auto* expected = mesh.get();
    owner->lease.replacePrepared(token, std::move(mesh), owner->before(captured, false),
            [owner, captured, &result](const Target& target, Mesh& incoming, const Finished& finish) {
        owner->prepareReplacement(result, target, incoming, captured, finish);
    }, captured.finished);
    // PreparedContent carries the completed initial owner binding first.
    // Original selection notification precedes the queued SourceIr traversal.
    if (owner->current(result, expected) && result.bindingPrepared
            && owner->observe(captured.selection, result, expected)) {
        result.sourceIrRequested = true;
        owner->observe(captured.prepared, result, expected);
    }
    return result;
}

IrModellerMeshChooserSession::Result IrModellerMeshChooserSession::mutatePrepared(
        Token token, const Mutation& mutation, MutationFacts facts, const Callbacks& callbacks) {
    const auto owner = state;
    const Callbacks captured = callbacks; // NOLINT(performance-unnecessary-copy-initialization)
    const Mutation mutating = mutation;
    const juce::ScopedLock audio(owner->audio.getLock());
    Result result;
    owner->lease.mutatePrepared(token, mutating, owner->before(captured, facts.retainVertices),
            [owner, captured, facts, &result](const Target& target, Mesh& mesh, const Finished& finish) {
        auto* expected = &mesh;
        result = { true, target, facts.retainVertices, false, false, facts.originalMarkEdited };
        if (!owner->observe(captured.written, result, expected)) {
            finish();
            return;
        }
        owner->completeMutation(result, expected, captured, finish);
    }, captured.finished);
    return result;
}
