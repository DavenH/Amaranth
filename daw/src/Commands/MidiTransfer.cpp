#include "Commands/Session.h"
#include "Project/History.h"
#include "Project/MidiMerge.h"
#include "Project/MidiLineage.h"

namespace Daw {

using namespace juce;

namespace {

void requireOk(const Result& status) {
    if (status.failed()) {
        throw status.getErrorMessage();
    }
}

var endpoint(const var& point) {
    if (point.hasProperty("editId") == point.hasProperty("revisionId")) {
        throw String("Choose one retained edit or saved revision");
    }
    const Identifier key(point.hasProperty("editId") ? "editId" : "revisionId");
    if (!point[key].isString() || point[key].toString().isEmpty()) {
        throw String("Missing MIDI history point");
    }
    return object({ { key, point[key] } });
}

var patternNotes(const var& document, Tree destination) {
    for (int i = 0; i < document["children"].size(); ++i) {
        const auto& track = document["children"][i];
        if (track["id"] != destination.getParent()["id"]) {
            continue;
        }
        for (int j = 0; j < track["children"].size(); ++j) {
            const auto& clip = track["children"][j];
            if (clip["id"] == destination["id"] && clip["kind"].toString() == "clip"
                    && !clip.hasProperty("controller") && clip["notes"].isArray()) {
                return clip["notes"];
            }
        }
    }
    throw String("This MIDI clip must exist on the same track at both points");
}

StringArray destinations(Tree clip) {
    StringArray ids;
    for (auto other : clip.getParent()) {
        if (other == clip || (clip.hasProperty("patternId") && other.hasType("clip")
                && other["patternId"] == clip["patternId"])) {
            ids.add(other["id"]);
        }
    }
    return ids;
}

}

var Session::previewMidiTransfer(const var& command) {
    stopMidiAudition();
    proposal.reset();
    const auto clip = locate(root, command["clipId"]);
    if (!clip.hasType("clip") || laneOf(clip) >= 0 || !clip["notes"].isArray()) {
        throw String("Choose an existing MIDI pattern");
    }
    const String mode = command.getProperty("mode", "merge");
    const bool restore = mode == "restore";
    if (restore && (command.hasProperty("from") || (!command.hasProperty("eventIds")
            && !(command["wholePattern"].isBool() && (bool) command["wholePattern"])))) {
        throw String("Restore needs selected events or explicit wholePattern consent and no base");
    }
    if (!restore && mode != "merge") {
        throw String("Unknown MIDI transfer mode");
    }

    ProjectHistory library(historyDirectory(), root["projectId"]);
    requireOk(library.refresh());
    const auto notes = [&](const var& point) {
        var document;
        if (point.hasProperty("editId")) {
            document = editScore(point["editId"]);
        } else {
            requireOk(library.score(point["revisionId"], document));
        }
        return patternNotes(document, clip);
    };
    const auto to = endpoint(command["to"]);
    const String active = root.getProperty("variation", "Main");
    MidiLineage lineage;
    var from;
    if (!restore && !command.hasProperty("from") && to.hasProperty("revisionId")) {
        lineage = MidiLineage::trace(library.inspect(active)["revisions"], library.head(active)["id"],
                to["revisionId"], clip);
        from = object({ { "revisionId", lineage.ancestor } });
    } else if (!restore) {
        from = endpoint(command["from"]);
    }
    const auto base = restore ? clip["notes"] : notes(from);
    const auto merge = MidiMerge::prepare(base, clip["notes"], notes(to), command, lineage.accepted);
    auto receipt = object({ { "mode", mode }, { "from", from }, { "to", to }, { "variation", active },
            { "trackId", clip.getParent()["id"] }, { "clipId", clip["id"] },
            { "placements", destinations(clip) }, { "accepted", merge.accepted } });
    auto response = receipt.clone();
    auto* data = response.getDynamicObject();
    data->setProperty("notes", var(merge.notes).clone());
    data->setProperty("conflicts", var(merge.conflicts).clone());
    data->setProperty("unresolved", merge.unresolved);
    if (!merge.unresolved && !merge.accepted.isEmpty()) {
        auto editCommand = object({ { "type", "setNotes" }, { "clipId", clip["id"] },
                { "notes", merge.notes }, { "keepSelection", true } });
        proposal = MidiProposal { Uuid().toString(), library.head(active)["id"], editCommand, receipt };
        data->setProperty("proposalId", proposal->id);
    }
    return response;
}

Tree Session::proposedMidiProject(const String& id) {
    if (!proposal || proposal->id != id) {
        throw String("Preview this MIDI transfer again");
    }
    // Exercise the same linked-pattern edit and validation as the live transaction.
    Tree staged = root.createCopy();
    ProjectChanges scope(staged);
    UndoManager undo;
    EditResult changes;
    requireOk(edit(staged, proposal->command, undo, catalog, changes));
    requireOk(scope.validate());
    return staged;
}

var Session::midiTransferStatus() const {
    if (!proposal) {
        return {};
    }
    const auto id = "midi:" + proposal->id;
    return object({ { "proposalId", proposal->id }, { "active", preview && preview->id == id },
            { "loading", alternate && alternate->id == id && !alternate->ready }, { "error", proposal->auditionError } });
}

var Session::auditionMidiTransfer(const var& command) {
    const String id = command["proposalId"];
    if (!proposal || proposal->id != id) {
        throw String("Preview this MIDI transfer again");
    }
    proposal->auditionError.clear();
    auditionHistory(object({ { "proposalId", id } }), [this, id](String error) {
        if (proposal && proposal->id == id) {
            proposal->auditionError = error;
        }
    });
    if (proposal->auditionError.isNotEmpty()) {
        throw proposal->auditionError;
    }
    return midiTransferStatus();
}

void Session::stopMidiAudition() {
    if ((preview && preview->id.startsWith("midi:"))
            || (alternate && !alternate->ready && alternate->id.startsWith("midi:"))) {
        endHistoryAudition();
    }
}

var Session::applyMidiTransfer(const var& command) {
    const String id = command["proposalId"];
    if (!proposal || proposal->id != id) {
        throw String("Preview this MIDI transfer again");
    }
    if (proposal->receipt["placements"].size() > 1
            && !(command["includeLinked"].isBool() && (bool) command["includeLinked"])) {
        throw String("Confirm all linked placements before applying");
    }
    const String active = root.getProperty("variation", "Main");
    ProjectHistory library(historyDirectory(), root["projectId"]);
    requireOk(library.refresh());
    if (library.head(active)["id"].toString() != proposal->head) {
        throw String("The variation changed. Preview the transfer again.");
    }

    captureForTransfer();
    const auto staged = proposedMidiProject(id);
    var checkpoint, revision;
    requireOk(library.checkpoint(root, selected, active, {}, checkpoint));
    requireOk(library.checkpoint(staged, selected, active, {}, revision));
    if (revision["id"] == checkpoint["id"]) {
        throw String("No MIDI changes to apply");
    }
    revision.getDynamicObject()->setProperty("midiTransfer", proposal->receipt);
    recovery.cancelPending();
    requireOk(library.publish(revision, root["name"]));
    ++versionListGeneration;

    // The exact validated note replacement has no routing or media changes.
    const auto editCommand = proposal->command;
    apply(editCommand, "applyMidiTransfer");
    saveJournal();
    recovery.protectedThrough(version);
    return object({ { "revisionId", revision["id"] }, { "checkpoint", checkpoint["id"] } });
}

}
