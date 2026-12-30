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

struct SourcePattern {
    var clip;
    String track;
};

SourcePattern pattern(const var& document, const String& id) {
    for (int i = 0; i < document["children"].size(); ++i) {
        const auto& track = document["children"][i];
        for (int j = 0; j < track["children"].size(); ++j) {
            const auto& clip = track["children"][j];
            if (clip["id"].toString() == id && clip["kind"].toString() == "clip"
                    && !clip.hasProperty("controller") && clip["notes"].isArray()) {
                return { clip, track["id"] };
            }
        }
    }
    throw String("MIDI clip missing at the selected history point");
}

var createCopy(const SourcePattern& source, Tree root, const var& request, const var& notes) {
    const String trackId = request.getProperty("targetTrackId", source.track);
    const auto track = find(root, trackId);
    if (!track.hasType("track") || (bool) track["audio"]) {
        throw String("Choose an existing MIDI track for the copy");
    }
    const auto& clip = source.clip;
    auto copy = object({ { "type", "createClip" }, { "clipId", Uuid().toString() }, { "trackId", trackId },
            { "name", clip["name"] }, { "notes", notes }, { "keepSelection", true },
            { "lengthBeats", clip["lengthBeats"] }, { "startBeat", request.getProperty("startBeat", clip["startBeat"]) } });
    for (const auto key : { "offset", "swing", "humanize", "timingSeed" }) {
        if (clip.hasProperty(key)) {
            copy.getDynamicObject()->setProperty(key, clip[key]);
        }
    }
    return copy;
}

Tree stage(Tree root, Catalog& catalog, const var& command) {
    Tree staged = root.createCopy();
    ProjectChanges scope(staged);
    UndoManager undo;
    EditResult changes;
    requireOk(edit(staged, command, undo, catalog, changes));
    requireOk(scope.validate());
    return staged;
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

String transferMode(const var& command, Tree clip) {
    const String mode = command.getProperty("mode", "merge");
    const bool restore = mode == "restore";
    const bool copy = mode == "copy";
    if (mode != "merge" && !restore && !copy) {
        throw String("Unknown MIDI transfer mode");
    }
    if ((copy || restore) && command.hasProperty("from")) {
        throw String("Only a MIDI merge takes a starting point");
    }
    if (restore && !command.hasProperty("eventIds") && !command.hasProperty("beats")
            && !(command["wholePattern"].isBool() && (bool) command["wholePattern"])) {
        throw String("Choose events, a beat range or the whole pattern");
    }
    if (!copy && (command.hasProperty("targetTrackId") || command.hasProperty("startBeat"))) {
        throw String("Only a new copy can change placement");
    }
    if (!copy && (!clip.hasType("clip") || laneOf(clip) >= 0 || !clip["notes"].isArray())) {
        throw String("Choose an existing MIDI pattern or copy into a new clip");
    }
    return mode;
}

struct TransferRange {
    var from, to;
    MidiLineage lineage;

    TransferRange(const var& command, const String& mode, const ProjectHistory& library, const String& active, Tree clip)
            : to(endpoint(command["to"])) {
        if (mode != "merge") {
            return;
        }
        if (command.hasProperty("from") || !to.hasProperty("revisionId")) {
            from = endpoint(command["from"]);
            return;
        }
        lineage = MidiLineage::trace(library.inspect(active)["revisions"], library.head(active)["id"],
                to["revisionId"], clip);
        from = object({ { "revisionId", lineage.ancestor } });
    }
};

var provenance(const TransferRange& range, const String& mode, const String& active, Tree clip,
        const var& editCommand, const MidiMerge& merge, const String& clipId) {
    const bool copy = mode == "copy";
    auto receipt = object({ { "mode", mode }, { "from", range.from }, { "to", range.to }, { "variation", active },
            { "trackId", copy ? editCommand["trackId"] : clip.getParent()["id"] }, { "clipId", editCommand["clipId"] },
            { "placements", copy ? StringArray { editCommand["clipId"].toString() } : destinations(clip) },
            { "accepted", merge.accepted } });
    if (copy) {
        receipt.getDynamicObject()->setProperty("sourceClipId", clipId);
        receipt.getDynamicObject()->setProperty("startBeat", editCommand["startBeat"]);
    }
    return receipt;
}

var review(const var& receipt, const MidiMerge& merge) {
    auto response = receipt.clone();
    auto* data = response.getDynamicObject();
    data->setProperty("notes", var(merge.notes).clone());
    data->setProperty("conflicts", var(merge.conflicts).clone());
    data->setProperty("unresolved", merge.unresolved);
    return response;
}

}

var Session::previewMidiTransfer(const var& command) {
    stopMidiAudition();
    proposal.reset();
    const String clipId = command["clipId"];
    const auto clip = locate(root, clipId);
    const auto mode = transferMode(command, clip);
    const bool copy = mode == "copy";
    const String active = root.getProperty("variation", "Main");
    ProjectHistory library(historyDirectory(), root["projectId"]);
    requireOk(library.refresh());
    const TransferRange range(command, mode, library, active, clip);
    const auto read = [&](const var& point) {
        var document;
        if (point.hasProperty("editId")) {
            document = editScore(point["editId"]);
        } else {
            requireOk(library.score(point["revisionId"], document));
        }
        auto owner = pattern(document, clipId);
        if (!copy && owner.track != clip.getParent()["id"].toString()) {
            throw String("Choose the same MIDI clip and track at both points");
        }
        return owner;
    };
    const auto source = read(range.to);
    const var current = copy ? var(Array<var>()) : clip["notes"];
    const auto base = range.from.isVoid() ? current : read(range.from).clip["notes"];
    const auto merge = MidiMerge::prepare(base, current, source.clip["notes"], command, range.lineage.accepted);
    const auto editCommand = copy ? createCopy(source, root, command, merge.notes)
            : object({ { "type", "setNotes" }, { "clipId", clipId }, { "notes", merge.notes }, { "keepSelection", true } });
    if (copy) {
        stage(root, catalog, editCommand);
    }
    const auto receipt = provenance(range, mode, active, clip, editCommand, merge, clipId);
    if (command.hasProperty("beats")) {
        receipt.getDynamicObject()->setProperty("beats", command["beats"].clone());
    }
    auto response = review(receipt, merge);
    // Keep all conflict alternatives visible without authorising an unresolved proposal.
    if (merge.unresolved && (bool) command["includeAlternatives"]) {
        auto selection = command.clone();
        Array<var> choices;
        for (const auto& conflict : merge.conflicts) {
            choices.add(object({ { "eventId", conflict["eventId"] }, { "field", conflict["field"] },
                    { "take", "incoming" } }));
        }
        selection.getDynamicObject()->setProperty("resolutions", choices);
        const auto alternatives = MidiMerge::prepare(base, current, source.clip["notes"], selection, range.lineage.accepted);
        response.getDynamicObject()->setProperty("alternatives", var(alternatives.notes).clone());
    }
    if (!merge.unresolved && !merge.accepted.isEmpty()) {
        proposal = MidiProposal { Uuid().toString(), library.head(active)["id"], editCommand, receipt };
        response.getDynamicObject()->setProperty("proposalId", proposal->id);
    }
    return response;
}

Tree Session::proposedMidiProject(const String& id) {
    if (!proposal || proposal->id != id) {
        throw String("Preview this MIDI transfer again");
    }
    return stage(root, catalog, proposal->command);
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
