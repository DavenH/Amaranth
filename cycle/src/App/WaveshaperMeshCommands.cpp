#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>

#include "WaveshaperMeshCommands.h"
#include "CycleLayerGroups.h"
#include "Directories.h"
#include "../Util/CycleEnums.h"

namespace {
    constexpr int group = LayerGroups::GroupWaveshaper;
}

WaveshaperMeshCommands::WaveshaperMeshCommands(SingletonRepo& repo, WaveshaperMeshChooserSession& chooser) :
        repo    (repo)
    ,   chooser (chooser) {
}

bool WaveshaperMeshCommands::canPaste(Token token) const {
    return chooser.valid(token) && canPaste(chooser.target(token));
}

bool WaveshaperMeshCommands::canPaste(const Target& target) const {
    return WaveshaperMeshChooserSession::canOpen(repo, target)
            && repo.get<MeshLibrary>("MeshLibrary").clipboardState(group).status
            == MeshLibrary::ClipboardState::Status::Ready;
}

bool WaveshaperMeshCommands::copy(Token token) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const juce::ScopedLock model(library.getLock());
    if (!session.valid(token)) {
        return false;
    }
    auto* mesh = library.getCurrentMesh(group);
    if (mesh == nullptr) {
        return false;
    }
    library.copyToClipboard(mesh, group);
    return true;
}

WaveshaperMeshCommands::SaveFacts WaveshaperMeshCommands::saveFacts(Token token,
        const juce::String& folder, const juce::String& name) const {
    if (!chooser.valid(token)) {
        return {};
    }
    const auto base = repo.get<Directories>("Directories").getUserMeshDir()
            + "waveshaper" + juce::File::getSeparatorString();
    const auto location = MeshPresetSaveFile::locate(base, folder, name, "mesh");
    return { true, location, !location.directory.exists(), location.file.existsAsFile() };
}

WaveshaperMeshCommands::SaveResult WaveshaperMeshCommands::save(Token token,
        const juce::String& folder, const juce::String& name) {
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto facts = saveFacts(token, folder, name);
    auto* mesh = facts.valid ? library.getCurrentMesh(group) : nullptr;
    if (mesh == nullptr) {
        return { false, "The selected mesh is no longer available.", {} };
    }
    const auto outcome = MeshPresetSaveFile::save(facts.location, *mesh);
    return { outcome == MeshPresetSaveFile::Result::Saved,
             MeshPresetSaveFile::errorMessage(outcome), facts.location.file };
}

WaveshaperMeshCommands::Result WaveshaperMeshCommands::paste(Token token, const Callbacks& callbacks) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    if (!canPaste(token)) {
        return {};
    }
    const auto clipboard = library.clipboardState(group);
    // Callouts may destroy the caller; retain these per-command callbacks.
    const Callbacks captured = callbacks; // NOLINT(performance-unnecessary-copy-initialization)
    return session.mutatePrepared(token, [&library, clipboard](Mesh& mesh) {
        const auto current = library.clipboardState(group);
        if (current.status != MeshLibrary::ClipboardState::Status::Ready || current.revision != clipboard.revision) {
            return false;
        }
        library.getSelectedByType(group).clear();
        library.pasteFromClipboardTo(&mesh, group);
        return true;
    }, { false, true }, captured);
}

WaveshaperMeshCommands::Result WaveshaperMeshCommands::doubleMesh(Token token, const Callbacks& callbacks) {
    auto& session = chooser;
    // Callouts may destroy the caller; retain these per-command callbacks.
    const Callbacks captured = callbacks; // NOLINT(performance-unnecessary-copy-initialization)
    const auto padding = float(repo.get<AppConstants>("AppConstants").getRealAppConstant(Constants::WaveshaperPadding));
    return session.mutatePrepared(token, [padding](Mesh& mesh) {
        mesh.twin(padding, padding);
        return true;
    }, { true, false }, captured);
}
