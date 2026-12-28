#include <utility>

#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>

#include "CycleLayerGroups.h"
#include "Directories.h"
#include "SourceMeshCommands.h"
#include "../Util/CycleEnums.h"

namespace {

using Commands = SourceMeshCommands;

Commands::Target releaseTarget(SourceMeshChooserSession& chooser, Commands::Token token) {
    const auto target = chooser.target(token);
    chooser.cancel(token);
    return target;
}

struct Mutation {
    Mutation(SingletonRepo& repo, SourceMeshChooserSession& chooser, Commands::Token token,
             Commands::Finished finished) :
            repo     (repo)
        ,   library  (repo.get<MeshLibrary>("MeshLibrary"))
        ,   source   (repo.get<SynthAudioSource>("SynthAudioSource"))
        ,   finished (std::move(finished))
        ,   target   (releaseTarget(chooser, token))
        ,   audio    (source.getLock()) {
    }
    ~Mutation() { finish(); }

    bool valid() const {
        const juce::ScopedLock model(library.getLock());
        return SourceMeshChooserSession::canOpen(repo, target)
                && library.getLayerGroup(target.group).previewMesh == nullptr;
    }

    bool begin(const Commands::Before& before) {
        Mesh* mesh = nullptr;
        {
            const juce::ScopedLock model(library.getLock());
            if (!valid()) {
                return false;
            }
            mesh = library.getCurrentMesh(target.group);
        }
        if (mesh == nullptr) {
            return false;
        }
        if (before) {
            entered = true;
            before(target, *mesh);
        }
        return valid();
    }

    void finish() {
        if (std::exchange(entered, false) && finished) {
            finished();
        }
    }

    void publish(const Commands::Result& result, const Mesh& mesh, const Commands::Prepared& prepared) {
        if (prepared) {
            prepared(result, mesh);
        }
        library.publishCurrentMeshContent(result.currentTarget, result.canonicalRefresh
                ? MeshLibrary::ChangeCause::Replacement : MeshLibrary::ChangeCause::LocalContent);
        finish();
    }

    SingletonRepo& repo;
    MeshLibrary& library;
    SynthAudioSource& source;
    Commands::Finished finished;
    Commands::Target target;
    bool entered {};
    juce::ScopedLock audio;
};

juce::String sourceFolder(int group) {
    return group == LayerGroups::GroupTime ? "waveform" : "spectrum";
}

}

SourceMeshCommands::SourceMeshCommands(SingletonRepo& repo, SourceMeshChooserSession& chooser) :
        repo    (repo)
    ,   chooser (chooser) {
}

bool SourceMeshCommands::canPaste(Token token) const {
    return canPaste(chooser.target(token));
}

bool SourceMeshCommands::canPaste(const Target& target) const {
    return SourceMeshChooserSession::canOpen(repo, target)
            && repo.get<MeshLibrary>("MeshLibrary").clipboardState(target.group).status
            == MeshLibrary::ClipboardState::Status::Ready;
}

bool SourceMeshCommands::copy(Token token) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto target = session.target(token);
    {
        const juce::ScopedLock model(library.getLock());
        if (target.group < 0 || !session.valid(token)) {
            return false;
        }
        auto* mesh = library.getEffectiveMesh(target.group);
        if (mesh == nullptr) {
            return false;
        }
        library.copyToClipboard(mesh, target.group);
    }
    session.cancel(token);
    return true;
}

SourceMeshCommands::SaveFacts SourceMeshCommands::saveFacts(Token token,
        const juce::String& folder, const juce::String& name) const {
    const auto target = chooser.target(token);
    if (target.group < 0) {
        return {};
    }
    const auto base = repo.get<Directories>("Directories").getUserMeshDir()
            + sourceFolder(target.group) + juce::File::getSeparatorString();
    const auto location = MeshPresetSaveFile::locate(base, folder, name, "mesh");
    return { true, location, !location.directory.exists(), location.file.existsAsFile() };
}

SourceMeshCommands::SaveResult SourceMeshCommands::save(Token token,
        const juce::String& folder, const juce::String& name) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto facts = saveFacts(token, folder, name);
    const auto target = session.target(token);
    if (!facts.valid || target.group < 0) {
        return { false, "The selected mesh is no longer available.", {} };
    }
    auto* mesh = library.getEffectiveMesh(target.group);
    if (mesh == nullptr) {
        return { false, "The selected mesh is no longer available.", {} };
    }
    // Serialized control reads cannot retire this mesh during the synchronous
    // writer. Keep disk I/O outside audio exclusion, as in the original SaveItem.
    const auto outcome = MeshPresetSaveFile::save(facts.location, *mesh);
    SaveResult result { outcome == MeshPresetSaveFile::Result::Saved,
                        MeshPresetSaveFile::errorMessage(outcome), facts.location.file };
    if (result) {
        session.cancel(token);
    }
    return result;
}

SourceMeshCommands::Result SourceMeshCommands::paste(Token token, const Before& before,
        const Prepared& prepared, const Finished& finished) {
    auto& repository = repo;
    auto& session = chooser;
    auto& library = repository.get<MeshLibrary>("MeshLibrary");
    const auto clipboard = library.clipboardState(session.target(token).group);
    const Before accepting = before;
    const Prepared preparing = prepared;
    Mutation mutation(repository, session, token, finished);
    if (clipboard.status != MeshLibrary::ClipboardState::Status::Ready || !mutation.begin(accepting)) {
        return {};
    }
    Result result;
    Mesh* mesh = nullptr;
    {
        const juce::ScopedLock model(library.getLock());
        const auto currentClipboard = library.clipboardState(mutation.target.group);
        if (!mutation.valid() || currentClipboard.status != MeshLibrary::ClipboardState::Status::Ready
                || currentClipboard.revision != clipboard.revision) {
            return {};
        }
        mesh = library.getCurrentMesh(mutation.target.group);
        library.getSelectedByType(mutation.target.group).clear();
        library.pasteFromClipboardTo(mesh, mutation.target.group);
        // Preview is retired and this pointer is unchanged: replacement retains
        // its cleanup/stamp semantics without notifying under the outer gate.
        const auto replacement = library.replaceCurrentMesh(mutation.target, mesh);
        result = { replacement.accepted, replacement.currentTarget, true };
    }
    if (!result) {
        return {};
    }
    mutation.publish(result, *mesh, preparing);
    if (result.currentTarget.generation == library.getLoadGeneration()) {
        mutation.source.enablementChanged();
        if (result.currentTarget.group == LayerGroups::GroupTime) {
            mutation.source.prepareVoiceRasterizersAtSafeBoundary();
        }
    }
    return result;
}

SourceMeshCommands::Result SourceMeshCommands::doubleMesh(Token token, const Before& before,
        const Prepared& prepared, const Finished& finished) {
    auto& repository = repo;
    auto& session = chooser;
    const Before accepting = before;
    const Prepared preparing = prepared;
    Mutation mutation(repository, session, token, finished);
    if (!mutation.begin(accepting)) {
        return {};
    }
    Result result;
    Mesh* mesh = nullptr;
    {
        const juce::ScopedLock model(mutation.library.getLock());
        if (!mutation.valid()) {
            return {};
        }
        mesh = mutation.library.getCurrentMesh(mutation.target.group);
        mesh->twin(0.f, 0.f);
        const auto target = mutation.library.stampCurrentMesh(mutation.target);
        const bool active = mutation.library.getCurrentProps(mutation.target.group)->active;
        const bool realtime = repository.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) != 0;
        result = { target.group >= 0, target, active && realtime };
    }
    if (result) {
        mutation.publish(result, *mesh, preparing);
    }
    return result;
}
