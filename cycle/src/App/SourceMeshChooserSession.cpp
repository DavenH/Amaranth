#include <utility>

#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Rasterization/Rasterizer/GraphicRasterizer.h>
#include <Util/ScopedFunction.h>

#include "SourceMeshChooserSession.h"
#include "CycleLayerGroups.h"
#include "SourceLayerMembership.h"
#include "SpectrumGraphicSource.h"
#include "TimeGraphicSource.h"
#include "../Util/CycleEnums.h"

struct SourceMeshChooserSession::State {
    explicit State(SingletonRepo& repo) :
            repo     (repo)
        ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
        ,   settings (repo.get<Settings>("Settings"))
        ,   audio    (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   lease    (library,
                      [this](const auto& target) { return SourceMeshChooserSession::canOpen(this->repo, target); },
                      [this](const auto& target) {
                          settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = hoverOnly;
                          bindMesh(target, library.getCurrentMesh(target.group));
                      },
                      [this](const auto& target, Mesh* previous, MeshPreviewLease::Retirement retirement) {
                          restoreBinding(target, previous, retirement.ended);
                      }) {
    }

    void bindEffective(const Target& target) const {
        if (target.group == LayerGroups::GroupTime) {
            TimeGraphicSource(repo).bindCurrent();
        } else {
            SpectrumGraphicSource(repo).bindEffective(target.group);
        }
    }

    void bindMesh(const Target& target, Mesh* mesh) const {
        if (target.group == LayerGroups::GroupTime) {
            TimeGraphicSource(repo).bindMesh(mesh);
        } else {
            SpectrumGraphicSource(repo).bindMesh(target.group, mesh);
        }
    }

    void restoreBinding(const Target& target, Mesh* previous, bool ended) {
        if (!ended) {
            bool sourcePreview {};
            const juce::ScopedLock model(library.getLock());
            for (int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
                sourcePreview |= library.getLayerGroup(group).previewMesh != nullptr;
            }
            if (!sourcePreview) {
                settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = hoverOnly;
            }
        }
        const char* role = target.group == LayerGroups::GroupTime ? "TimeRasterizer"
                : target.group == LayerGroups::GroupSpect ? "SpectRasterizer" : "PhaseRasterizer";
        if (repo.get<GraphicRasterizer>(role).createRenderState().mesh == previous) {
            bindEffective(target);
        }
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    Settings& settings;
    SynthAudioSource& audio;
    bool hoverOnly {};
    MeshPreviewLease lease;
};

SourceMeshChooserSession::SourceMeshChooserSession(SingletonRepo& repo) : state(std::make_shared<State>(repo)) {
}

SourceMeshChooserSession::~SourceMeshChooserSession() {
    const auto owner = state;
    owner->lease.retire();
}

bool SourceMeshChooserSession::canOpen(const Target& target) const {
    return state->lease.canOpen(target);
}

bool SourceMeshChooserSession::canOpen(SingletonRepo& repo, const Target& target) {
    const bool domain = target.group == LayerGroups::GroupTime
            || target.group == SpectrumGraphicSource(repo).currentGroup();
    return domain && SourceLayerMembership(repo).canMutate(target);
}

SourceMeshChooserSession::Token SourceMeshChooserSession::open(const Target& target) {
    const auto owner = state;
    const auto token = owner->lease.open(target);
    if (token == 0) {
        return 0;
    }
    owner->hoverOnly = owner->settings.getGlobalSettingValue(AppSettings::ViewVertsOnlyOnHover) == 1;
    const auto binding = owner->lease.target(token);
    const juce::ScopedLock model(owner->library.getLock());
    owner->library.getSelectedByType(binding.group).clear();
    return token;
}

bool SourceMeshChooserSession::valid(Token token) const {
    return state->lease.valid(token);
}

SourceMeshChooserSession::Target SourceMeshChooserSession::target(Token token) const {
    return state->lease.target(token);
}

bool SourceMeshChooserSession::preview(Token token, Mesh* borrowedMesh) {
    const auto owner = state;
    if (owner->lease.valid(token) && borrowedMesh != nullptr) {
        owner->settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = false;
    }
    return owner->lease.preview(token, borrowedMesh);
}

SourceMeshChooserSession::RevertTicket SourceMeshChooserSession::leave(Token token) {
    const auto owner = state;
    return owner->lease.leave(token);
}

bool SourceMeshChooserSession::revert(RevertTicket ticket) {
    const auto owner = state;
    return owner->lease.revert(ticket);
}

bool SourceMeshChooserSession::cancel(Token token) {
    const auto owner = state;
    return owner->lease.cancel(token);
}

SourceMeshChooserSession::Result SourceMeshChooserSession::replace(Token token, OwnedMesh mesh,
        const Accepted& onAccepted, const std::function<void()>& onFinished) {
    const auto owner = state;
    const juce::ScopedLock audio(owner->audio.getLock());
    if (!owner->lease.valid(token) || mesh == nullptr) {
        return {};
    }
    const auto binding = owner->lease.target(token);
    OwnedMesh retired;
    MeshLibrary::MeshReplacement replacement;
    {
        bool entered {};
        const ScopedLambda completion([] {}, [&] {
            if (entered && onFinished) {
                onFinished();
            }
        });
        if (onAccepted) {
            entered = true;
            onAccepted(binding, *mesh);
        }
        if (!owner->lease.valid(token)) {
            return {};
        }
        owner->lease.releaseForReplacement(token);
        owner->settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = owner->hoverOnly;
        // Replacement callbacks may immediately release the catalog. Establish
        // the incoming binding before ownership/publication can retire preview.
        owner->bindMesh(binding, mesh.get());
        auto* incoming = mesh.release();
        replacement = owner->library.replaceCurrentMesh(binding, incoming);
        if (!replacement) {
            mesh.reset(incoming);
            owner->bindEffective(binding);
            return {};
        }
        retired.reset(replacement.retired);
        owner->bindEffective(binding);
    }
    owner->audio.enablementChanged();
    if (binding.group == LayerGroups::GroupTime) {
        owner->audio.prepareVoiceRasterizersAtSafeBoundary();
    }
    return { true, replacement.currentTarget };
}
