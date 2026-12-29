#include "Commands/Session.h"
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
        return versions.advance(name, recovery);
    }
    if (op == "restoreVersion") {
        return versions.advance(active, target);
    }
    return op == "switchVariation" ? target : recovery;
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

    const auto name = requestedName(*versions, active, command);
    Tree next;
    Prepared buffers;
    var target;
    const bool switching = op == "switchVariation";
    if (switching || op == "restoreVersion") {
        target = switching ? versions->head(name) : versions->findRevision(command["revisionId"]);
        if (target.isVoid() || (switching && name == active)) {
            throw String("Choose another variation or an existing version");
        }
        requireSuccess(versions->recall(target, next));
        if (!prepareAudio(next, live->sampleRate(), buffers)) {
            throw String(AudioAsset::memoryError);
        }
    }

    live->capture(root);
    var checkpoint;
    requireSuccess(versions->checkpoint(root, selected, active, op == "createVersion" ? name : String(), checkpoint));
    const auto result = recordChange(*versions, op, name, active, checkpoint, target);
    // A queued writer must not take this publication as its starting generation.
    recovery.cancelPending();
    requireSuccess(versions->publish(result, next.isValid() ? next["name"] : root["name"]));

    if (next.isValid()) {
        next.setProperty("variation", switching ? name : active, nullptr);
        installProject(next, std::move(buffers), nullptr);
    } else if (op == "createVariation") {
        saveJournal();
        root.setProperty("variation", name, nullptr);
        history.clearUndoHistory();
        beginJournal();
        publish();
    } else {
        saveJournal();
    }
    recovery.protectedThrough(version);
    return object({ { "revisionId", result["id"] }, { "variation", result["variation"] },
            { "checkpoint", checkpoint["id"] }, { "loading", busy() } });
}

}
