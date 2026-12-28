#include <optional>
#include <utility>

#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/EnvelopeMesh.h>

#include "EnvelopeGraphicSource.h"
#include "EnvelopeMeshChooserSession.h"

struct EnvelopeMeshChooserSession::State {
    State(SingletonRepo& repo, const juce::CriticalSection* renderLock) :
            repo       (repo)
        ,   library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   audio      (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   graphic    (repo)
        ,   lease      (library,
                     [this](const auto& target) { return canOpen(this->repo, target); },
                     [this](const auto& target) {
                         bind(target.group, library.getCurrentEnvMesh(target.group));
                     },
                     [this](const auto& target, Mesh* previous, MeshPreviewLease::Retirement retirement) {
                         restoreBinding(target, previous, retirement);
                     })
        ,   renderLock (renderLock) {
    }

    void bind(int group, EnvelopeMesh* mesh) {
        std::optional<juce::ScopedLock> render;
        if (renderLock != nullptr) {
            render.emplace(*renderLock);
        }
        graphic.bindMesh(group, mesh);
    }

    void prepare(const Target& target, EnvelopeMesh* mesh) {
        std::optional<juce::ScopedLock> render;
        if (renderLock != nullptr) {
            render.emplace(*renderLock);
        }
        graphic.bindAndUpdate(target, mesh, duration());
    }

    void restoreBinding(const Target& target, Mesh* previous, MeshPreviewLease::Retirement retirement) {
        auto* effective = juce::isPositiveAndBelow(target.group, library.getNumGroups())
                ? dynamic_cast<EnvelopeMesh*>(library.getEffectiveMesh(target.group)) : nullptr;
        if (effective != previous && graphic.isRoleBoundTo(target.group, previous)) {
            bind(target.group, effective);
        }
        if (retirement.ended && retirement.unchanged && canOpen(repo, target)) {
            prepare(target, effective);
        }
    }

    EnvelopeGraphicSource::Duration duration() const {
        return { audio.getVoiceLengthSeconds(), 4 };
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    SynthAudioSource& audio;
    EnvelopeGraphicSource graphic;
    MeshPreviewLease lease;
    const juce::CriticalSection* renderLock;
};

EnvelopeMeshChooserSession::EnvelopeMeshChooserSession(SingletonRepo& repo, const juce::CriticalSection* renderLock) :
        state (std::make_shared<State>(repo, renderLock)) {
}

EnvelopeMeshChooserSession::~EnvelopeMeshChooserSession() {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        owner->lease.retire();
        return;
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    owner->lease.retire();
}

bool EnvelopeMeshChooserSession::canOpen(SingletonRepo& repo, const Target& target) {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const EnvelopeGraphicSource graphic(repo);
    return target.group == graphic.currentGroup() && graphic.envelopeRasterizer(target.group) != nullptr
            && library.isCurrentLayerTarget(target) && library.canMutateLayers(target.group)
            && library.getCurrentEnvMesh(target.group) != nullptr;
}

bool EnvelopeMeshChooserSession::canOpen(const Target& target) const {
    return state->lease.canOpen(target);
}

EnvelopeMeshChooserSession::Token EnvelopeMeshChooserSession::open(const Target& target) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.open(target);
}

bool EnvelopeMeshChooserSession::valid(Token token) const {
    return state->lease.valid(token);
}

EnvelopeMeshChooserSession::Target EnvelopeMeshChooserSession::target(Token token) const {
    return state->lease.target(token);
}

bool EnvelopeMeshChooserSession::preview(Token token, Mesh* borrowedMesh) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    auto* envelope = dynamic_cast<EnvelopeMesh*>(borrowedMesh);
    if (envelope == nullptr || !owner->lease.preview(token, envelope) || !owner->lease.valid(token)) {
        return false;
    }
    const auto binding = owner->lease.target(token);
    if (owner->library.getEffectiveMesh(binding.group) != envelope) {
        return false;
    }
    owner->prepare(binding, envelope);
    return owner->lease.valid(token) && owner->library.getEffectiveMesh(binding.group) == envelope;
}

EnvelopeMeshChooserSession::RevertTicket EnvelopeMeshChooserSession::leave(Token token) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.leave(token);
}

bool EnvelopeMeshChooserSession::revert(RevertTicket ticket) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.revert(ticket);
}

bool EnvelopeMeshChooserSession::cancel(Token token) {
    const auto owner = state;
    if (!owner->lease.hasPreview()) {
        return owner->lease.cancel(token);
    }
    const juce::ScopedLock audio(owner->audio.getLock());
    return owner->lease.cancel(token);
}

EnvelopeMeshChooserSession::Result EnvelopeMeshChooserSession::replace(Token token, OwnedMesh mesh,
        const Before& before, const Prepared& prepared, const Finished& finished) {
    const auto owner = state;
    const Prepared preparing = prepared;
    const juce::ScopedLock audio(owner->audio.getLock());
    if (dynamic_cast<EnvelopeMesh*>(mesh.get()) == nullptr) {
        return {};
    }
    Result result;
    owner->lease.replacePrepared(token, std::move(mesh), before,
            [owner, preparing, &result](const Target& current, Mesh& incoming, const Finished& finish) {
        owner->bind(current.group, static_cast<EnvelopeMesh*>(&incoming));
        {
            const juce::ScopedLock model(owner->library.getLock());
            owner->library.getSelectedByType(current.group).clear();
        }
        owner->audio.setEnvelopeMeshes(true);
        const bool active = owner->graphic.isCurrentActive();
        if (!active) {
            owner->prepare(current, static_cast<EnvelopeMesh*>(&incoming));
        }
        result = { true, current, active, !active };
        finish();
        if (preparing && owner->library.isCurrentLayerTarget(result.currentTarget)) {
            preparing(result, incoming);
        }
    }, finished);
    return result;
}
