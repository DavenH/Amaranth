#include <App/AppConstants.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>

#include "IrModellerMeshCommands.h"
#include "CycleLayerGroups.h"
#include "Directories.h"
#include "../Util/CycleEnums.h"

namespace {
    constexpr int group = LayerGroups::GroupIrModeller;
}

IrModellerMeshCommands::IrModellerMeshCommands(SingletonRepo& repo, IrModellerMeshChooserSession& chooser) :
        repo    (repo)
    ,   chooser (chooser) {
}

bool IrModellerMeshCommands::canPaste(Token token) const {
    return chooser.valid(token) && canPaste(chooser.target(token));
}

bool IrModellerMeshCommands::canPaste(const Target& target) const {
    return IrModellerMeshChooserSession::canOpen(repo, target)
            && repo.get<MeshLibrary>("MeshLibrary").clipboardState(group).status
            == MeshLibrary::ClipboardState::Status::Ready;
}

bool IrModellerMeshCommands::copy(Token token) {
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

IrModellerMeshCommands::SaveFacts IrModellerMeshCommands::saveFacts(Token token,
        const juce::String& folder, const juce::String& name) const {
    if (!chooser.valid(token)) {
        return {};
    }
    const auto base = repo.get<Directories>("Directories").getUserMeshDir()
            + "ir-modeller" + juce::File::getSeparatorString();
    const auto location = MeshPresetSaveFile::locate(base, folder, name, "mesh");
    return { true, location, !location.directory.exists(), location.file.existsAsFile() };
}

IrModellerMeshCommands::SaveResult IrModellerMeshCommands::save(Token token,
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

IrModellerMeshCommands::Result IrModellerMeshCommands::paste(Token token, const Callbacks& callbacks) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    if (!canPaste(token)) {
        return {};
    }
    const auto clipboard = library.clipboardState(group);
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

IrModellerMeshCommands::Result IrModellerMeshCommands::doubleMesh(Token token, const Callbacks& callbacks) {
    auto& session = chooser;
    const Callbacks captured = callbacks; // NOLINT(performance-unnecessary-copy-initialization)
    const auto padding = float(repo.get<AppConstants>("AppConstants").getRealAppConstant(Constants::IrModellerPadding));
    return session.mutatePrepared(token, [padding](Mesh& mesh) {
        mesh.twin(padding, 0);
        return true;
    }, { true, false }, captured);
}
