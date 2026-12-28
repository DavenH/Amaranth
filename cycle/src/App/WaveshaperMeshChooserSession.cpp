#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>

#include "WaveshaperMeshChooserSession.h"
#include "WaveshaperGraphicSource.h"
#include "CycleLayerGroups.h"
#include "GraphicSourceBinding.h"

namespace {
    constexpr int group = LayerGroups::GroupWaveshaper;
}

struct WaveshaperMeshChooserSession::State {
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
                         if (effective != previous && graphic.isBoundTo(previous)) {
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

    void complete(Result& result, Mesh* expected, const Callbacks& callbacks,
                  const Finished& finish) {
        if ((!result.retainVertices && !observe(callbacks.selection, result, expected))
                || !current(result, expected)) {
            finish();
            return;
        }
        const auto refresh = graphic.postUpdate(result.currentTarget, expected);
        result.bindingPrepared = refresh.prepared;
        result.canonicalRefresh = refresh.globalRefresh;
        finish();
        if (current(result, expected) && result.bindingPrepared) {
            observe(callbacks.prepared, result, expected);
        }
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    SynthAudioSource& audio;
    WaveshaperGraphicSource graphic;
    MeshPreviewLease lease;
};

WaveshaperMeshChooserSession::WaveshaperMeshChooserSession(SingletonRepo& repo) :
        state (std::make_shared<State>(repo)) {
}

WaveshaperMeshChooserSession::~WaveshaperMeshChooserSession() {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        owner->lease.retire();
        return;
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    owner->lease.retire();
}

bool WaveshaperMeshChooserSession::canOpen(SingletonRepo& repo, const Target& target) {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    return target.group == group && MeshPreviewLease::canOpenCurrent(library, target);
}

bool WaveshaperMeshChooserSession::canOpen(const Target& target) const {
    return state->lease.canOpen(target);
}

WaveshaperMeshChooserSession::Token WaveshaperMeshChooserSession::open(const Target& target) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.open(target);
}

bool WaveshaperMeshChooserSession::valid(Token token) const { return state->lease.valid(token); }
WaveshaperMeshChooserSession::Target WaveshaperMeshChooserSession::target(Token token) const {
    return state->lease.target(token);
}

bool WaveshaperMeshChooserSession::preview(Token token, Mesh* borrowedMesh) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    if (!owner->lease.preview(token, borrowedMesh) || !owner->lease.valid(token)) {
        return false;
    }
    return owner->graphic.isPreparedDisplay(owner->lease.target(token), borrowedMesh);
}

WaveshaperMeshChooserSession::RevertTicket WaveshaperMeshChooserSession::leave(Token token) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.leave(token);
}

bool WaveshaperMeshChooserSession::revert(RevertTicket ticket) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.revert(ticket);
}

bool WaveshaperMeshChooserSession::cancel(Token token) {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        return owner->lease.cancel(token);
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.cancel(token);
}

WaveshaperMeshChooserSession::Result WaveshaperMeshChooserSession::replace(
        Token token, OwnedMesh mesh, const Callbacks& callbacks) {
    const auto owner = state;
    // Callouts may destroy the caller; retain these per-command callbacks.
    const Callbacks captured = callbacks; // NOLINT(performance-unnecessary-copy-initialization)
    const juce::ScopedLock audio(owner->audio.getLock());
    Result result;
    auto* expected = mesh.get();
    owner->lease.replacePrepared(token, std::move(mesh), owner->before(captured, false),
            [owner, captured, &result](const Target& target, Mesh& incoming, const Finished& finish) {
        auto* expected = &incoming;
        result = { true, target, false, false, false, true };
        {
            const juce::ScopedLock model(owner->library.getLock());
            owner->library.getSelectedByType(group).clear();
        }
        // A Written observer may release the catalog. Detach the resource from
        // every borrowed preview before that observer can destroy its owner.
        owner->graphic.bindMesh(expected);
        if (!owner->observe(captured.written, result, expected)) {
            finish();
            return;
        }
        owner->graphic.bindAndUpdate(expected);
        result.bindingPrepared = owner->graphic.isPreparedBinding(target, expected);
        finish();
    }, captured.finished);
    if (owner->current(result, expected) && result.bindingPrepared) {
        // The typed library replacement has published its source change before
        // this original Clear notification and conditional post-update phase.
        owner->complete(result, expected, captured, [] {});
    }
    return result;
}

WaveshaperMeshChooserSession::Result WaveshaperMeshChooserSession::mutatePrepared(
        Token token, const Mutation& mutation, MutationFacts facts, const Callbacks& callbacks) {
    const auto owner = state;
    // Callouts may destroy the caller; retain these per-command callbacks.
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
        owner->complete(result, expected, captured, finish);
    }, captured.finished);
    return result;
}
