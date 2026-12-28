#include <utility>

#include <App/SingletonRepo.h>
#include <Curve/Mesh/EnvelopeMesh.h>

#include "CycleLayerGroups.h"
#include "Directories.h"
#include "EnvelopeMeshCommands.h"

EnvelopeMeshCommands::EnvelopeMeshCommands(SingletonRepo& repo, EnvelopeMeshChooserSession& chooser) :
        repo    (repo)
    ,   chooser (chooser) {
}

juce::String EnvelopeMeshCommands::defaultFolder(int group) {
    switch (group) {
        case LayerGroups::GroupVolume:  return "volume";
        case LayerGroups::GroupPitch:   return "pitch";
        case LayerGroups::GroupScratch: return "scratch";
        default:                       return {};
    }
}

bool EnvelopeMeshCommands::canPaste(Token token) const {
    return chooser.valid(token) && canPaste(chooser.target(token));
}

bool EnvelopeMeshCommands::canPaste(const Target& target) const {
    return EnvelopeMeshChooserSession::canOpen(repo, target)
            && repo.get<MeshLibrary>("MeshLibrary").clipboardState(target.group).status
            == MeshLibrary::ClipboardState::Status::Ready;
}

bool EnvelopeMeshCommands::copy(Token token) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto target = session.target(token);
    {
        const juce::ScopedLock model(library.getLock());
        if (!session.valid(token)) {
            return false;
        }
        auto* mesh = library.getCurrentEnvMesh(target.group);
        if (mesh == nullptr) {
            return false;
        }
        library.copyToClipboard(mesh, target.group);
    }
    session.cancel(token);
    return true;
}

EnvelopeMeshCommands::SaveFacts EnvelopeMeshCommands::saveFacts(Token token,
        const juce::String& folder, const juce::String& name) const {
    if (!chooser.valid(token)) {
        return {};
    }
    const auto base = repo.get<Directories>("Directories").getUserMeshDir()
            + "envelope" + juce::File::getSeparatorString();
    const auto location = MeshPresetSaveFile::locate(base, folder, name, "env");
    return { true, location, !location.directory.exists(), location.file.existsAsFile() };
}

EnvelopeMeshCommands::SaveResult EnvelopeMeshCommands::save(Token token,
        const juce::String& folder, const juce::String& name) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto facts = saveFacts(token, folder, name);
    const auto target = session.target(token);
    auto* mesh = facts.valid ? library.getCurrentEnvMesh(target.group) : nullptr;
    if (mesh == nullptr) {
        return { false, "The selected mesh is no longer available.", {} };
    }
    const auto outcome = MeshPresetSaveFile::save(facts.location, *mesh);
    SaveResult result { outcome == MeshPresetSaveFile::Result::Saved,
                        MeshPresetSaveFile::errorMessage(outcome), facts.location.file };
    if (result) {
        session.cancel(token);
    }
    return result;
}

EnvelopeMeshCommands::Result EnvelopeMeshCommands::paste(Token token, const Before& before,
        const Prepared& prepared, const Finished& finished) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto target = session.target(token);
    EnvelopeMeshChooserSession::OwnedMesh incoming;
    {
        const juce::ScopedLock model(library.getLock());
        if (!session.valid(token) || library.clipboardState(target.group).status
                != MeshLibrary::ClipboardState::Status::Ready) {
            return {};
        }
        incoming.reset(new EnvelopeMesh(library.getCurrentEnvMesh(target.group)->getName()));
        library.pasteFromClipboardTo(incoming.get(), target.group);
    }
    return session.replace(token, std::move(incoming), before, prepared, finished);
}
