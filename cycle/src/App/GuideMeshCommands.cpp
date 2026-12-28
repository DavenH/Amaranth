#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/GuideCurveMesh.h>

#include "GuideMeshCommands.h"
#include "GuideCurveGraphicSource.h"
#include "CycleLayerGroups.h"
#include "Directories.h"
#include "../Util/CycleEnums.h"

namespace {

using Commands = GuideMeshCommands;
constexpr int group = LayerGroups::GroupGuideCurve;

void prepareMutation(GuideCurveGraphicSource& graphic, MeshLibrary& library, const Commands::Result& result,
        const Mesh& mesh, const Commands::Prepared& prepared, const Commands::Finished& finish) {
    graphic.prepareSelectedTable();
    finish();
    if (prepared && library.isLayerTarget(result.currentTarget)) {
        prepared(result, mesh);
    }
    library.publishCurrentMeshContent(result.currentTarget, MeshLibrary::ChangeCause::PreparedContent);
}

}

GuideMeshCommands::GuideMeshCommands(SingletonRepo& repo, GuideMeshChooserSession& chooser) :
        repo    (repo)
    ,   chooser (chooser) {
}

bool GuideMeshCommands::canPaste(Token token) const {
    return canPaste(chooser.target(token));
}

bool GuideMeshCommands::canPaste(const Target& target) const {
    return GuideMeshChooserSession::canOpen(repo, target)
            && repo.get<MeshLibrary>("MeshLibrary").clipboardState(target.group).status
            == MeshLibrary::ClipboardState::Status::Ready;
}

bool GuideMeshCommands::copy(Token token) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto target = session.target(token);
    {
        const juce::ScopedLock model(library.getLock());
        if (target.group < 0 || !session.valid(token)) {
            return false;
        }
        auto* mesh = library.getEffectiveMesh(group);
        if (mesh == nullptr) {
            return false;
        }
        library.copyToClipboard(mesh, group);
    }
    session.cancel(token);
    return true;
}

GuideMeshCommands::SaveFacts GuideMeshCommands::saveFacts(Token token,
        const juce::String& folder, const juce::String& name) const {
    if (!chooser.valid(token)) {
        return {};
    }
    const auto base = repo.get<Directories>("Directories").getUserMeshDir()
            + "guide-curves" + juce::File::getSeparatorString();
    const auto location = MeshPresetSaveFile::locate(base, folder, name, "mesh");
    return { true, location, !location.directory.exists(), location.file.existsAsFile() };
}

GuideMeshCommands::SaveResult GuideMeshCommands::save(Token token,
        const juce::String& folder, const juce::String& name) {
    auto& session = chooser;
    auto& library = repo.get<MeshLibrary>("MeshLibrary");
    const auto facts = saveFacts(token, folder, name);
    if (!facts.valid) {
        return { false, "The selected mesh is no longer available.", {} };
    }
    auto* mesh = library.getEffectiveMesh(group);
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

GuideMeshCommands::Result GuideMeshCommands::paste(Token token, const Before& before,
        const Prepared& prepared, const Finished& finished) {
    auto& repository = repo;
    auto& session = chooser;
    auto& library = repository.get<MeshLibrary>("MeshLibrary");
    auto& graphic = repository.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
    const auto clipboard = library.clipboardState(session.target(token).group);
    const Before accepting = clipboard.status == MeshLibrary::ClipboardState::Status::Ready ? before : Before {};
    const Prepared preparing = prepared;
    Result result;
    session.mutatePrepared(token, [&](Mesh& mesh) {
        const auto currentClipboard = library.clipboardState(group);
        if (currentClipboard.status != MeshLibrary::ClipboardState::Status::Ready
                || currentClipboard.revision != clipboard.revision) {
            return false;
        }
        library.getSelectedByType(group).clear();
        library.pasteFromClipboardTo(&mesh, group);
        return true;
    }, accepting, [&](const Target& current, Mesh& mesh, const Finished& finish) {
        result = { true, current, true };
        prepareMutation(graphic, library, result, mesh, preparing, finish);
    }, finished);
    return result;
}

GuideMeshCommands::Result GuideMeshCommands::doubleMesh(Token token, const Before& before,
        const Prepared& prepared, const Finished& finished) {
    auto& repository = repo;
    auto& session = chooser;
    auto& library = repository.get<MeshLibrary>("MeshLibrary");
    auto& graphic = repository.get<GuideCurveGraphicSource>("GuideCurveGraphicSource");
    const Before accepting = before;
    const Prepared preparing = prepared;
    bool realtime {};
    Result result;
    session.mutatePrepared(token, [&](Mesh& mesh) {
        mesh.twin(GuideCurveMesh::padding, GuideCurveMesh::padding);
        realtime = repository.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) != 0;
        return true;
    }, accepting, [&](const Target& current, Mesh& mesh, const Finished& finish) {
        result = { true, current, realtime };
        prepareMutation(graphic, library, result, mesh, preparing, finish);
    }, finished);
    return result;
}
