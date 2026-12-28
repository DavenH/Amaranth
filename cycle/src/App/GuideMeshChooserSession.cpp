#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>

#include "GuideMeshChooserSession.h"
#include "GuideCurveGraphicSource.h"
#include "GuideLayerMembership.h"
#include "CycleLayerGroups.h"

namespace {
    constexpr int group = LayerGroups::GroupGuideCurve;
}

struct GuideMeshChooserSession::State {
    explicit State(SingletonRepo& repo) :
            repo    (repo)
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   graphic (repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource"))
        ,   audio   (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   lease   (library,
                     [this](const auto& target) { return GuideMeshChooserSession::canOpen(this->repo, target); },
                     [this](const auto&) { graphic.bindMesh(library.getCurrentMesh(group)); },
                     [this](const auto&, Mesh* previous, MeshPreviewLease::Retirement retirement) {
                         restoreBinding(previous, retirement);
                     }) {
    }

    void restoreBinding(Mesh* previous, MeshPreviewLease::Retirement retirement) {
        auto* effective = library.getEffectiveMesh(group);
        if (effective != previous && graphic.isBoundTo(previous)) {
            graphic.bindMesh(effective);
        }
        if (retirement.ended && retirement.unchanged) {
            graphic.prepareCurrent();
        }
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    GuideCurveGraphicSource& graphic;
    SynthAudioSource& audio;
    MeshPreviewLease lease;
};

GuideMeshChooserSession::GuideMeshChooserSession(SingletonRepo& repo) : state(std::make_shared<State>(repo)) {
}

GuideMeshChooserSession::~GuideMeshChooserSession() {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        owner->lease.retire();
        return;
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    owner->lease.retire();
}

bool GuideMeshChooserSession::canOpen(const Target& target) const {
    return state->lease.canOpen(target);
}

bool GuideMeshChooserSession::canOpen(SingletonRepo& repo, const Target& target) {
    return target.group == group && GuideLayerMembership(repo,
            repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource")).canMutate(target);
}

GuideMeshChooserSession::Token GuideMeshChooserSession::open(const Target& target) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.open(target);
}

bool GuideMeshChooserSession::valid(Token token) const {
    return state->lease.valid(token);
}

GuideMeshChooserSession::Target GuideMeshChooserSession::target(Token token) const {
    return state->lease.target(token);
}

bool GuideMeshChooserSession::preview(Token token, Mesh* borrowedMesh) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    if (!owner->lease.preview(token, borrowedMesh) || !owner->lease.valid(token)
            || owner->library.getEffectiveMesh(group) != borrowedMesh) {
        return false;
    }
    // Raw Preview notifications carry metadata. Queued native reads observe
    // this completed authored product after the serialized command returns.
    owner->graphic.prepareCurrent();
    return true;
}

GuideMeshChooserSession::RevertTicket GuideMeshChooserSession::leave(Token token) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.leave(token);
}

bool GuideMeshChooserSession::revert(RevertTicket ticket) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.revert(ticket);
}

bool GuideMeshChooserSession::cancel(Token token) {
    if (token == 0) {
        return false;
    }
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.cancel(token);
}

GuideMeshChooserSession::Result GuideMeshChooserSession::replace(Token token, OwnedMesh mesh,
        const Before& before, const Prepared& prepared, const Finished& finished) {
    const auto owner = state;
    const Prepared preparing = prepared;
    const juce::ScopedLock audio(owner->audio.getLock());
    Result result;
    owner->lease.replacePrepared(token, std::move(mesh), before,
            [owner, preparing, &result](const Target& current, Mesh& incoming, const Finished& finish) {
        {
            const juce::ScopedLock model(owner->library.getLock());
            owner->library.getSelectedByType(group).clear();
        }
        owner->graphic.prepareSelectedTable();
        result = { true, current, true };
        finish();
        if (preparing && owner->library.isLayerTarget(result.currentTarget)) {
            preparing(result, incoming);
        }
    }, finished);
    return result;
}

bool GuideMeshChooserSession::mutatePrepared(Token token, const Mutation& mutation, const Before& before,
        const PreparedMutation& prepared, const Finished& finished) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.mutatePrepared(token, mutation, before, prepared, finished);
}
