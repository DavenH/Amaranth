#include "Commands/Session.h"
#include "Project/Connection.h"
#include "Project/History.h"
#include "UserSettings.h"

namespace Daw {

using namespace juce;

static void requireSuccess(const Result& status) {
    if (status.failed()) {
        throw status.getErrorMessage();
    }
}

static String requestedName(ProjectHistory& versions, const String& active, const var& command) {
    const auto op = action(command);
    String name = command["name"].toString().trim();
    if (op == "createVariation" && name.isEmpty()) {
        name = versions.nextName();
    }
    if (op == "createVariation" && (active == name || !versions.head(name).isVoid())) {
        throw String("Variation already exists");
    }
    if (op == "createVersion" && name.isEmpty()) {
        throw String("Name the version");
    }
    return name;
}

static var recordChange(ProjectHistory& versions, const String& op, const String& name,
        const String& active, const var& recovery, const var& target) {
    if (op == "createVariation") {
        return versions.advance(name, target.isVoid() ? recovery : target);
    }
    if (op == "restoreVersion") {
        return versions.advance(active, target);
    }
    return op == "switchVariation" ? target : recovery;
}

void Session::captureForTransfer() {
    if (const auto error = live->failedHelper(); error.isNotEmpty()) {
        throw error;
    }
    live->capture(root);
    if (const auto error = live->failedHelper(); error.isNotEmpty()) {
        throw error;
    }
}

static Result restoreEdit(const var& score, Tree current, Tree& next, bool reuseState, Engine* auditionSource = nullptr) {
    return ProjectSnapshot::restore(score, next, [&](Tree slot, const String&) {
        if (Connection::native(slot)) {
            return Result::ok();
        }
        if (!reuseState) {
            return Result::fail("Edits exclude plug-in state. Set useCurrentPluginState to reuse matching slots.");
        }
        const auto match = locate(current, slot["id"]);
        if (match.hasType(slot.getType()) && match["plugin"] == slot["plugin"]) {
            if (auditionSource) {
                // Read just the matching processor into the detached slot.
                auditionSource->captureSlot(slot);
            } else {
                slot.setProperty("state", match["state"], nullptr);
            }
            if (slot["state"].isBinaryData()) {
                return Result::ok();
            }
        }
        return Result::fail("No matching plug-in state for " + slot["id"].toString());
    });
}

Tree Session::historyProject(const var& point) {
    Tree project;
    if (point.hasProperty("proposalId")) {
        project = proposedMidiProject(point["proposalId"]);
        live->capture(project);
        if (auto error = live->failedHelper(); error.isNotEmpty()) {
            throw error;
        }
    } else if (point.hasProperty("revisionId")) {
        ProjectHistory library(historyDirectory(), root["projectId"]);
        requireSuccess(library.refresh());
        const auto target = library.findRevision(point["revisionId"]);
        if (target.isVoid()) {
            throw String("Unknown project version");
        }
        requireSuccess(library.recall(target, project));
        for (auto track : project) {
            for (auto slot : track) {
                if (slot.hasProperty("plugin") && !slot["state"].isBinaryData()) {
                    throw String("This checkpoint is missing plug-in state");
                }
            }
        }
    } else {
        const auto score = editScore(point["editId"]);
        requireSuccess(restoreEdit(score, root, project, true, live.get()));
        if (auto error = live->failedHelper(); error.isNotEmpty()) {
            throw error;
        }
    }
    for (auto key : { "loop", "loopStart", "loopEnd" }) {
        project.setProperty(key, root[key], nullptr);
    }
    return project;
}

var Session::openVersion(const var& command) {
    auto library = std::make_unique<ProjectHistory>(historyDirectory(), command["projectId"]);
    requireSuccess(library->refresh());
    const auto target = library->findRevision(command["revisionId"]);
    if (target.isVoid()) {
        throw String("Unknown project version");
    }
    Tree next;
    requireSuccess(library->recall(target, next));
    Prepared buffers;
    if (!prepareAudio(next, live->sampleRate(), buffers)) {
        throw String(AudioAsset::memoryError);
    }
    next.setProperty("variation", target["variation"], nullptr);
    versions = std::move(library);
    if (fileChanged) {
        fileChanged({});
    }
    installProject(next, std::move(buffers), nullptr);
    return object({ { "loading", busy() }, { "variation", target["variation"] } });
}

const File& Session::historyDirectory() {
    if (historyLibrary == File()) {
        historyLibrary = settingsDirectory().getChildFile("History");
    }
    return historyLibrary;
}

var Session::versionCommand(const var& command) {
    const auto op = action(command);
    if (op == "listHistories") {
        return ProjectHistory::list(historyDirectory());
    }
    if (op == "openVersion") {
        return openVersion(command);
    }
    if (!versions) {
        versions = std::make_unique<ProjectHistory>(historyDirectory(), root["projectId"]);
    }
    requireSuccess(versions->refresh());
    if (op == "inspectScore") {
        var score;
        requireSuccess(versions->score(command["revisionId"], score));
        return score;
    }
    const String active = root.getProperty("variation", "Main");
    if (op == "inspectHistory") {
        return versions->inspect(active);
    }

    if (op == "exportHistory") {
        const String path = command["path"];
        if (!File::isAbsolutePath(path)) {
            throw String("Expected an absolute path for the history folder");
        }
        if (const auto error = journalError(); error.isNotEmpty()) {
            throw error;
        }
        captureForTransfer();
        requireSuccess(versions->exportTo(File(path), root, selected, journal));
        return path;
    }

    const auto name = requestedName(*versions, active, command);
    Tree next;
    Prepared buffers;
    var target;
    const bool switching = op == "switchVariation";
    const bool branching = op == "createVariation";
    const bool fromEdit = (branching || op == "restoreVersion") && command.hasProperty("editId");
    if (fromEdit) {
        if (command.hasProperty("revisionId")) {
            throw String("Choose either an edit or a version");
        }
        const auto score = editScore(command["editId"]);
        captureForTransfer();
        requireSuccess(restoreEdit(score, root, next, command["useCurrentPluginState"]));
    } else if (switching || op == "restoreVersion" || (branching && command.hasProperty("revisionId"))) {
        target = switching ? versions->head(name) : versions->findRevision(command["revisionId"]);
        if (target.isVoid() || (switching && name == active)) {
            throw String("Choose another variation or an existing version");
        }
        requireSuccess(versions->recall(target, next));
    }
    if (next.isValid() && !prepareAudio(next, live->sampleRate(), buffers)) {
        throw String(AudioAsset::memoryError);
    }

    if (!fromEdit) {
        live->capture(root);
    }
    var checkpoint;
    requireSuccess(versions->checkpoint(root, selected, active, op == "createVersion" ? name : String(), checkpoint));
    var result;
    if (fromEdit && branching) {
        requireSuccess(versions->branchFromEdit(next, name, checkpoint, command["editId"], result));
    } else if (fromEdit) {
        requireSuccess(versions->checkpoint(next, {}, active, {}, result));
    } else {
        result = recordChange(*versions, op, name, active, checkpoint, target);
    }
    // A queued writer must not take this publication as its starting generation.
    recovery.cancelPending();
    requireSuccess(versions->publish(result, next.isValid() ? next["name"] : root["name"]));
    ++versionListGeneration;

    if (next.isValid()) {
        next.setProperty("variation", result["variation"], nullptr);
        installProject(next, std::move(buffers), nullptr);
    } else if (op == "createVariation") {
        saveJournal();
        root.setProperty("variation", name, nullptr);
        history.clearUndoHistory();
        beginJournal();
        publish();
    } else {
        saveJournal();
        if (changed) {
            changed();
        }
    }
    recovery.protectedThrough(version);
    return object({ { "revisionId", result["id"] }, { "variation", result["variation"] },
            { "checkpoint", checkpoint["id"] }, { "loading", busy() } });
}

}
