#include "Commands/Edits.h"

namespace Daw {

using namespace juce;

String action(const var& command) {
    return command.getProperty("type", command["command"]).toString();
}

Tree locate(Tree project, const String& id) {
    for (auto track : project) {
        auto node = find(track, id);
        if (node.isValid()) {
            return node;
        }
    }
    return {};
}

static String identity(const var& command, const Identifier& key) {
    return command.getProperty(key, Uuid().toString()).toString();
}

static Result insertPlugin(Tree track, const var& cmd, UndoManager& undo, Catalog& catalog, Changes& changes) {
    const bool synth = action(cmd) == "loadInstrument";
    auto type = catalog.plugins.getTypeForIdentifierString(cmd["plugin"].toString());
    if (!type) {
        type = catalog.plugins.getTypeForFile(cmd["plugin"].toString());
    }
    if (!type || synth != type->isInstrument || (synth && track.hasType("master"))) {
        return Result::fail("Scan a compatible plugin before loading");
    }
    if (synth) {
        auto old = track.getChildWithName("instrument");
        if (old.isValid()) {
            track.removeChild(old, &undo);
        }
    }
    changes.id = identity(cmd, "slotId");
    Tree slot(synth ? "instrument" : "effect", { { "id", changes.id }, { "name", type->name },
            { "plugin", type->createIdentifierString() }, { "description", type->createXml()->toString() } });
    track.appendChild(slot, &undo);
    changes.topology = true;
    return Result::ok();
}

static var mergeVisible(Tree clip, const Identifier& key, var input) {
    const double start = clip["offset"];
    const double end = start + (double) clip["lengthBeats"];
    // A clipped note has two durations. Keep its full source span when the
    // editor publishes the same visible span after a velocity or lane edit.
    auto span = [](const var& note, double from, double to) {
        return std::make_tuple((int) note["pitch"], std::llround(from * 1.e8), std::llround(to * 1.e8));
    };
    std::multimap<std::tuple<int, long long, long long>, var> crossing;
    Array<var> merged;
    if (auto* existing = clip[key].getArray()) {
        for (const auto& event : *existing) {
            const double beat = event["beat"];
            const bool note = event.hasProperty("duration");
            if (note ? beat + (double) event["duration"] <= start || beat >= end : beat < start || beat > end) {
                merged.add(event);
            } else if (note && (beat < start || beat + (double) event["duration"] > end)) {
                const double visibleEnd = jmin(end, beat + (double) event["duration"]);
                crossing.emplace(span(event, jmax(start, beat), visibleEnd), event);
            }
        }
    }
    for (const auto& event : *input.getArray()) {
        auto shifted = event.clone();
        const double beat = start + (double) event["beat"];
        shifted.getDynamicObject()->setProperty("beat", beat);
        if (!crossing.empty()) {
            auto match = crossing.find(span(event, beat, beat + (double) event["duration"]));
            if (match != crossing.end()) {
                shifted.getDynamicObject()->setProperty("beat", match->second["beat"]);
                shifted.getDynamicObject()->setProperty("duration", match->second["duration"]);
                crossing.erase(match);
            }
        }
        merged.add(shifted);
    }
    return merged;
}

// Published event arrays are immutable, including those held by render snapshots.
static void replaceLane(Tree clip, const Identifier& key, const var& events, UndoManager& undo) {
    const auto pattern = clip["patternId"];
    clip.setProperty(key, events, &undo);
    if (pattern.isVoid()) {
        return;
    }
    for (auto other : clip.getParent()) {
        if (other != clip && other.hasType("clip") && other["patternId"] == pattern) {
            other.setProperty(key, events, &undo);
        }
    }
}

static void detach(Tree clip, UndoManager& undo) {
    const auto pattern = clip["patternId"];
    if (pattern.isVoid()) {
        return;
    }
    clip.removeProperty("patternId", &undo);
    Tree last;
    for (auto other : clip.getParent()) {
        if (other.hasType("clip") && other["patternId"] == pattern) {
            if (last.isValid()) {
                return;
            }
            last = other;
        }
    }
    if (last.isValid()) {
        last.removeProperty("patternId", &undo);
    }
}

static double nextSpace(Tree track, int lane, double start, double length) {
    std::vector<Range<double>> spans;
    for (auto clip : track) {
        if (clip.hasType("clip") && laneOf(clip) == lane) {
            spans.push_back(Range<double>::withStartAndLength(clip["startBeat"], clip["lengthBeats"]));
        }
    }
    std::sort(spans.begin(), spans.end(), [](auto a, auto b) { return a.getStart() < b.getStart(); });
    for (auto span : spans) {
        if (span.getStart() >= start + length) {
            break;
        }
        start = jmax(start, span.getEnd());
    }
    return start;
}

static Result editEvents(Tree clip, const Identifier& key, const var& cmd, UndoManager& undo) {
    const auto* edits = cmd["edits"].getArray();
    if (!edits || edits->isEmpty()) {
        return Result::fail("Expected event edits");
    }
    auto* current = clip[key].getArray();
    Array<var> updated = current ? *current : Array<var>();
    for (const auto& patch : *edits) {
        const auto index = patch["index"];
        if (!index.isInt() || !isPositiveAndBelow((int) index, updated.size())) {
            return Result::fail("Invalid event index");
        }
        auto event = updated[(int) index].clone();
        if (!event.isObject()) {
            return Result::fail("Invalid event");
        }
        for (auto& field : patch.getDynamicObject()->getProperties()) {
            if (field.name != Identifier("index")) {
                const bool optional = key == Identifier("notes") ? field.name == Identifier("velocity")
                        : field.name == Identifier("curve");
                if (!event.hasProperty(field.name) && !optional) {
                    return Result::fail("Invalid event field");
                }
                event.getDynamicObject()->setProperty(field.name, field.value);
            }
        }
        updated.set((int) index, event);
    }
    replaceLane(clip, key, var(updated), undo);
    return Result::ok();
}

static Result editClip(Tree clip, const var& cmd, UndoManager& undo, Changes& changes) {
    const auto op = action(cmd);
    auto track = clip.getParent();
    changes.sequence = changes.sequence || op != "makeClipUnique";
    changes.track = track["id"].toString();
    changes.id = clip["id"].toString();
    const bool automation = laneOf(clip) >= 0;
    changes.controllersOnly &= automation;
    if ((automation && (op == "editNotes" || op == "setNotes" || cmd.hasProperty("notes")))
            || (!automation && (op == "editCCPoints" || op == "setCCLane" || cmd.hasProperty("cc")))) {
        return Result::fail("Target the clip in the corresponding note or automation lane");
    }
    if (op == "makeClipUnique") {
        if (!clip.hasProperty("patternId")) {
            return Result::fail("Clip is already unique");
        }
        detach(clip, undo);
    } else if (op == "deleteClip") {
        detach(clip, undo);
        track.removeChild(clip, &undo);
    } else if (op == "moveClip" || op == "resizeClip") {
        for (auto key : { "startBeat", "lengthBeats", "offset" }) {
            if (cmd.hasProperty(key)) {
                clip.setProperty(key, cmd[key], &undo);
            }
        }
    } else if (op == "duplicateClip" || op == "splitClip") {
        if (op == "duplicateClip" && !clip.hasProperty("patternId")) {
            clip.setProperty("patternId", Uuid().toString(), &undo);
        }
        auto copy = clip.createCopy();
        changes.id = identity(cmd, "newId");
        copy.setProperty("id", changes.id, nullptr);
        const double start = clip["startBeat"];
        const double length = clip["lengthBeats"];
        const double beat = cmd.hasProperty("startBeat") ? (double) cmd["startBeat"]
                : nextSpace(track, laneOf(clip), start + length, length);
        copy.setProperty("startBeat", beat, nullptr);
        if (op == "splitClip") {
            const double left = beat - start;
            clip.setProperty("lengthBeats", left, &undo);
            copy.setProperty("lengthBeats", length - left, nullptr);
            copy.setProperty("offset", (double) clip["offset"] + left, nullptr);
        }
        track.appendChild(copy, &undo);
    } else if ((op == "editNotes" || op == "editCCPoints") && cmd.hasProperty("edits")) {
        return editEvents(clip, op == "editNotes" ? "notes" : "cc", cmd, undo);
    } else if (op == "setNotes" || op == "editNotes" || op == "setCCLane" || op == "editCCPoints") {
        if (!cmd.hasProperty("notes") && !cmd.hasProperty("cc")) {
            return Result::fail("Expected notes or cc");
        }
        if (automation && (bool) cmd["makeUnique"]) {
            detach(clip, undo);
        }
        for (auto key : { "notes", "cc" }) {
            if (cmd.hasProperty(key)) {
                auto value = cmd[key];
                if ((bool) cmd["visibleOnly"] && value.isArray()) {
                    if (!std::all_of(value.getArray()->begin(), value.getArray()->end(),
                            [](const var& e) { return e.isObject(); })) {
                        return Result::fail("Invalid event");
                    }
                    value = mergeVisible(clip, key, value);
                }
                replaceLane(clip, key, value, undo);
            }
        }
    } else {
        return Result::fail("Unknown clip command");
    }
    return Result::ok();
}

Result edit(Tree root, const var& cmd, UndoManager& undo, Catalog& catalog, Changes& changes) {
    const auto op = action(cmd);
    if (op == "batch") {
        auto* commands = cmd["commands"].getArray();
        if (!commands || commands->isEmpty()) {
            return Result::fail("Expected commands");
        }
        for (auto& child : *commands) {
            Changes part;
            auto result = edit(root, child, undo, catalog, part);
            if (result.failed()) {
                return result;
            }
            changes.id = part.id;
            changes.topology |= part.topology;
            if (part.sequence) {
                if (!changes.sequence) {
                    changes.track = part.track;
                } else if (changes.track != part.track) {
                    changes.track.clear();
                }
                changes.sequence = true;
                changes.controllersOnly &= part.controllersOnly;
            }
        }
        return Result::ok();
    }
    if (op == "renameProject") {
        root.setProperty("name", cmd["name"], &undo);
        return Result::ok();
    }
    if (op == "setTempo") {
        changes.controllersOnly = false;
        root.setProperty("tempo", cmd["tempo"], &undo);
        changes.sequence = true;
        return Result::ok();
    }
    if (op == "setLoop") {
        root.setProperty("loop", cmd.getProperty("enabled", true), &undo);
        root.setProperty("loopStart", cmd.getProperty("startBeat", root["loopStart"]), &undo);
        root.setProperty("loopEnd", cmd.getProperty("endBeat", root["loopEnd"]), &undo);
        return Result::ok();
    }
    if (op == "addTrack") {
        changes.id = identity(cmd, "trackId");
        root.appendChild(Tree("track", { { "id", changes.id }, { "name", cmd.getProperty("name", "Track") },
                { "channel", cmd.getProperty("channel", 1) }, { "colour", cmd.getProperty("colour", "") } }), &undo);
        return Result::ok();
    }
    if (op != "createClip" && op != "createAutomationClip" && cmd.hasProperty("clipId")) {
        auto clip = locate(root, cmd["clipId"]);
        return clip.hasType("clip") ? editClip(clip, cmd, undo, changes) : Result::fail("Clip not found");
    }
    auto track = find(root, cmd["trackId"]);
    if (!track.isValid()) {
        return Result::fail("Unknown command or track");
    }
    if (op == "loadInstrument" || op == "addEffect") {
        return insertPlugin(track, cmd, undo, catalog, changes);
    }
    if (op == "createClip" || op == "createAutomationClip") {
        changes.track = track["id"].toString();
        changes.id = identity(cmd, "clipId");
        changes.sequence = true;
        const bool automation = op == "createAutomationClip";
        changes.controllersOnly &= automation;
        const auto controller = cmd.getProperty("controller", 1);
        if ((automation && (!controller.isInt() || !isPositiveAndBelow((int) controller, 128) || cmd.hasProperty("notes")))
                || (cmd.hasProperty("cc") && !cmd["cc"].isArray())) {
            return Result::fail("Invalid automation clip");
        }
        Tree clip = automation ? automationClip(controller, cmd["startBeat"], cmd["lengthBeats"])
                : Tree("clip", { { "startBeat", cmd["startBeat"] }, { "lengthBeats", cmd["lengthBeats"] },
                        { "notes", cmd.getProperty("notes", Array<var>()) }, { "name", "Phrase" } });
        clip.setProperty("id", changes.id, nullptr);
        if (cmd.hasProperty("name")) {
            clip.setProperty("name", cmd["name"], nullptr);
        }
        if (cmd.hasProperty("cc")) {
            clip.setProperty("cc", cmd["cc"], nullptr);
        }
        if (cmd.hasProperty("offset")) {
            clip.setProperty("offset", cmd["offset"], nullptr);
        }
        track.appendChild(clip, &undo);
        separateControllers(clip, &undo);
        return Result::ok();
    }
    if (op == "bypassEffect" || op == "moveEffect" || op == "removeEffect") {
        auto slot = find(track, cmd["slotId"]);
        if (!slot.hasType("effect")) {
            return Result::fail("Unknown insert");
        }
        if (op == "bypassEffect") {
            slot.setProperty("bypass", cmd["bypass"], &undo);
        } else {
            changes.topology = true;
            if (op == "removeEffect") {
                track.removeChild(slot, &undo);
            } else {
                auto before = find(track, cmd["before"]);
                track.moveChild(track.indexOf(slot), track.indexOf(before), &undo);
            }
        }
        return Result::ok();
    }
    static const std::map<String, String> properties {
        { "setTrackGain", "gain" }, { "setPan", "pan" }, { "setMute", "mute" },
        { "setSolo", "solo" }, { "renameTrack", "name" }, { "setTrackColour", "colour" }
    };
    auto key = properties.find(op);
    if (key == properties.end() || !cmd.hasProperty(key->second)) {
        return Result::fail("Unknown edit or missing value");
    }
    track.setProperty(key->second, cmd[Identifier(key->second)], &undo);
    return Result::ok();
}

}
