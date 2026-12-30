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

static Result restoreEdit(const var& score, Tree current, Tree& next, bool reuseState,
        const EditJournal& journal, Engine* auditionSource = nullptr, const EditJournal::Step* step = nullptr) {
    return ProjectSnapshot::restore(score, next, [&](Tree slot, const String&) {
        if (Connection::native(slot)) {
            return Result::ok();
        }
        const auto match = locate(current, slot["id"]);
        const bool matching = match.hasType(slot.getType()) && match["plugin"] == slot["plugin"];
        if (step) {
            for (const auto& retained : step->detachedSlots) {
                if (retained["id"] == slot["id"] && retained["plugin"] == slot["plugin"]) {
                    slot.setProperty("state", retained["state"], nullptr);
                    return Result::ok();
                }
            }
        }
        if ((!step || !matching) && journal.restoreSetting(slot)) {
            return Result::ok();
        }
        if (!reuseState) {
            return Result::fail("Missing plug-in state. Set useCurrentPluginState to reuse matching slots.");
        }
        if (matching) {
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

void Session::discardFuture() {
    previous.redo.clear();
    redoAnchor = {};
}

String Session::nextEdit(bool undo) const {
    if (undo ? history.canUndo() : previous.redo.empty() && history.canRedo()) {
        const auto name = undo ? history.getUndoDescription() : history.getRedoDescription();
        return name.fromLastOccurrenceOf("\t", false, false);
    }
    const auto& stack = undo ? previous.undo : previous.redo;
    if (stack.empty()) {
        return {};
    }
    const auto& step = stack.back();
    auto label = step.label;
    if (label == EditJournal::describeOperation(step.operation) && step.owner.size() == 1) {
        const String name = root.getChild(step.owner.front())["name"];
        if (name.isNotEmpty()) {
            label += " - " + name;
        }
    }
    return label;
}

static bool sameRouting(Tree a, Tree b) {
    if (a.getType() != b.getType() || a["id"] != b["id"] || a.getNumChildren() != b.getNumChildren()) {
        return false;
    }
    for (auto field : { "channel", "instrumentId", "outputPair", "plugin", "pinnedBuild", "audio",
            "studioKit", "insertIndex", "peerId", "sourceLane", "post" }) {
        if (a[field] != b[field]) {
            return false;
        }
    }
    for (int i = 0; i < a.getNumChildren(); ++i) {
        if (!sameRouting(a.getChild(i), b.getChild(i))) {
            return false;
        }
    }
    return true;
}

void Session::travelJournal(bool undo) {
    auto& from = undo ? previous.undo : previous.redo;
    auto& to = undo ? previous.redo : previous.undo;
    if (from.empty()) {
        throw String(undo ? "Nothing to undo" : "Nothing to redo");
    }
    auto& step = from.back();
    const auto label = nextEdit(undo);
    const auto score = editScore(undo ? step.before : step.after);
    const bool returning = !undo && redoAnchor.isValid() && from.size() == anchorDepth;
    Tree next;
    requireSuccess(restoreEdit(score, root, next, true, journal, nullptr, &step));
    Prepared buffers;
    if (!prepareAudio(next, live->sampleRate(), buffers)) {
        throw String(AudioAsset::memoryError);
    }
    const auto plugin = step.plugin;
    MemoryOutputStream data;
    if (plugin.isObject()) {
        const auto slot = locate(next, plugin["id"]);
        if (!slot.isValid() || slot["plugin"] != plugin["type"] || !live->plugin(slot["id"])
                || !Base64::convertFromBase64(data, plugin[undo ? "before" : "after"].toString()) || !data.getDataSize()
                || (slot.hasProperty("pluginEditId") && slot["pluginEditId"] != SHA256(data.getData(), data.getDataSize()).toHexString())) {
            throw String("Plug-in history unavailable");
        }
    }
    const bool routing = !sameRouting(root, next);
    if (routing) {
        // Keep only processors that would disappear when crossing this edge.
        step.detachedSlots.clear();
        for (auto track : root) {
            for (auto slot : track) {
                if (slot.hasProperty("plugin") && locate(next, slot["id"])["plugin"] != slot["plugin"]) {
                    live->captureSlot(slot);
                    step.detachedSlots.push_back(slot);
                }
            }
        }
    }
    if (undo && history.canRedo() && !redoAnchor.isValid()) {
        // JUCE redo actions reference the exact nodes from the current session.
        redoAnchor = root;
        anchorDepth = to.size() + 1;
    }
    if (returning) {
        next = redoAnchor;
        redoAnchor = {};
    }
    if (plugin.isObject()) {
        auto slot = locate(next, plugin["id"]);
        slot.setProperty("state", var(data.getMemoryBlock()), nullptr);
        restorePlugin(slot);
    }
    root = next;
    to.push_back(std::move(from.back()));
    from.pop_back();
    if (!locate(root, selected).hasType("clip")) {
        selected.clear();
    }
    journal.travel(root, undo, label);
    if (routing) {
        reload(std::move(buffers));
    } else {
        live->refresh(root);
    }
    publish();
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
        requireSuccess(restoreEdit(score, root, project, true, journal, live.get()));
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
        requireSuccess(restoreEdit(score, root, next, command["useCurrentPluginState"], journal));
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
