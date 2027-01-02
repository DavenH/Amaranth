#include "Project/AudioAsset.h"
#include "Project/Connection.h"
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

static Result placeEffect(Tree track, Tree slot, int target, UndoManager& undo) {
    auto slots = effectSlots(track);
    const auto source = std::find(slots.begin(), slots.end(), slot) - slots.begin();
    if (target < 0 || target >= jmax(effectSlotCount, (int) slots.size()) || source == (int) slots.size()) {
        return Result::fail("Invalid insert position");
    }
    slots.resize(jmax(size_t(effectSlotCount), slots.size()));
    reorderEffects(slots, (int) source, target);
    int before = track.getNumChildren();
    for (int i = (int) slots.size() - 1; i >= 0; --i) {
        if (slots[i].isValid()) {
            slots[i].setProperty("insertIndex", i, &undo);
            if (i > target) {
                before = track.indexOf(slots[i]);
            }
        }
    }
    const int from = track.indexOf(slot);
    track.moveChild(from, before - (from < before ? 1 : 0), &undo);
    return Result::ok();
}

static void detachInstrument(Tree track, UndoManager& undo) {
    auto slot = instrumentSlot(track);
    if (!track.hasProperty("instrumentId")) {
        if (slot.isValid()) {
            track.removeChild(slot, &undo);
        }
        return;
    }
    auto project = track.getParent();
    auto rack = slot.getParent();
    track.removeProperty("instrumentId", &undo);
    track.removeProperty("outputPair", &undo);
    if (!project.getChildWithProperty("instrumentId", slot["id"]).isValid()) {
        rack.removeChild(slot, &undo);
        if (!rack.getNumChildren()) {
            project.removeChild(rack, &undo);
        }
    }
}

static Result routeInstrument(Tree track, const var& cmd, UndoManager& undo, EditResult& changes) {
    auto project = track.getParent();
    auto slot = locate(project, cmd["slotId"]);
    if (!slot.hasType("instrument") || !track.hasType("track") || (bool) track["audio"]) {
        return Result::fail("Choose an instrument and a MIDI track");
    }
    auto owner = slot.getParent();
    if (owner.hasType("track")) {
        auto rack = project.getOrCreateChildWithName("instruments", &undo);
        owner.removeChild(slot, &undo);
        rack.appendChild(slot, &undo);
        owner.setProperty("instrumentId", slot["id"], &undo);
        owner.setProperty("outputPair", 1, &undo);
    }
    if (instrumentSlot(track) != slot) {
        detachInstrument(track, undo);
        track.setProperty("instrumentId", slot["id"], &undo);
    }
    track.setProperty("channel", cmd.getProperty("channel", track.getProperty("channel", 1)), &undo);
    track.setProperty("outputPair", cmd.getProperty("outputPair", track.getProperty("outputPair", 1)), &undo);
    changes.id = slot["id"].toString();
    changes.topology = true;
    return Result::ok();
}

static Result insertPlugin(Tree track, const var& cmd, UndoManager& undo, Catalog& catalog, EditResult& changes) {
    const bool synth = action(cmd) == "loadInstrument";
    auto type = catalog.lookup(cmd["plugin"]);
    if (!type || synth != type->isInstrument || (synth && track.hasType("master"))) {
        return Result::fail("Scan a compatible plugin before loading");
    }
    if (synth) {
        detachInstrument(track, undo);
    }
    changes.id = identity(cmd, "slotId");
    Tree slot(synth ? "instrument" : "effect", { { "id", changes.id }, { "name", type->name },
            { "plugin", type->createIdentifierString() }, { "description", type->createXml()->toString() } });
    track.appendChild(slot, &undo);
    changes.topology = true;
    if (!synth && cmd.hasProperty("insertIndex")) {
        return placeEffect(track, slot, cmd["insertIndex"], undo);
    }
    return Result::ok();
}

static Result relinkPlugin(Tree track, const var& cmd, UndoManager& undo, Catalog& catalog, EditResult& changes) {
    auto slot = pluginSlot(track, cmd["slotId"]);
    if (!slot.hasType("instrument") && !slot.hasType("effect")) {
        return Result::fail("Unknown plugin slot");
    }
    const auto current = catalog.resolve(slot);
    const auto target = catalog.lookup(cmd["plugin"]);
    if (!current || !target || target->isInstrument != slot.hasType("instrument")
            || !Catalog::canRelink(*current, *target)) {
        return Result::fail("Choose another scanned copy of the same VST3");
    }
    slot.removeProperty("pinnedBuild", &undo);
    slot.removeProperty("savedBuild", &undo);
    Catalog::link(slot, *target, &undo);
    changes.id = slot["id"].toString();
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
            auto [first, last] = crossing.equal_range(span(event, beat, beat + (double) event["duration"]));
            auto match = std::find_if(first, last, [&](const auto& candidate) {
                return !event.hasProperty("eventId") || event["eventId"] == candidate.second["eventId"];
            });
            if (match != last) {
                shifted.getDynamicObject()->setProperty("beat", match->second["beat"]);
                shifted.getDynamicObject()->setProperty("duration", match->second["duration"]);
                if (auto* shape = shifted["expression"].getDynamicObject()) {
                    const auto& original = match->second["expression"];
                    shape->setProperty("start", original.getProperty("start", 0.));
                    shape->setProperty("end", original.getProperty("end", 1.));
                }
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
            if (field.name == Identifier("eventId")) {
                return Result::fail("Cannot change event identity");
            }
            if (field.name != Identifier("index")) {
                const bool optional = key == Identifier("notes") ? field.name == Identifier("velocity")
                        : field.name == Identifier("bend");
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

static Result editClip(Tree clip, const var& cmd, UndoManager& undo, EditResult& changes) {
    const auto op = action(cmd);
    auto track = clip.getParent();
    changes.id = clip["id"].toString();
    const bool audio = isAudioClip(clip);
    if (audio && (op == "moveClip" || op == "resizeClip" || op == "setAudioClip")) {
        return editAudio(clip, cmd, undo);
    }
    if (audio && op != "duplicateClip" && op != "splitClip" && op != "deleteClip") {
        return Result::fail("Expected an audio clip edit");
    }
    const bool automation = laneOf(clip) >= 0;
    if ((automation && (op == "editNotes" || op == "setNotes" || cmd.hasProperty("notes")))
            || (!automation && (op == "editCCPoints" || op == "setCCLane" || cmd.hasProperty("cc")))) {
        return Result::fail("Target the clip in the corresponding note or automation lane");
    }
    if (op == "setSwing" && !automation) {
        replaceLane(clip, "swing", cmd["swing"], undo);
    } else if (op == "setHumanize" && !automation) {
        if (!cmd.hasProperty("humanize") && !cmd.hasProperty("timingSeed")) {
            return Result::fail("Expected humanize or timingSeed");
        }
        for (auto key : { "humanize", "timingSeed" }) {
            if (cmd.hasProperty(key)) {
                replaceLane(clip, key, cmd[key], undo);
            }
        }
    } else if (op == "makeClipUnique") {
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
        if (!audio && op == "duplicateClip" && !clip.hasProperty("patternId")) {
            clip.setProperty("patternId", Uuid().toString(), &undo);
        }
        auto copy = clip.createCopy();
        changes.id = identity(cmd, "newId");
        copy.setProperty("id", changes.id, nullptr);
        const double start = clip["startBeat"];
        const double length = clip["lengthBeats"];
        const double beat = cmd.hasProperty("startBeat") ? (double) cmd["startBeat"]
                : audio ? start + length : nextSpace(track, laneOf(clip), start + length, length);
        copy.setProperty("startBeat", beat, nullptr);
        if (audio && op == "splitClip") {
            const double bpm = track.getParent()["tempo"];
            const int count = clip["durationFrames"];
            if (!(beat > start && beat < start + length)) {
                return Result::fail("Split outside clip");
            }
            const int left = roundToInt((beat - start) * framesPerBeat(clip, bpm));
            if (left <= 0 || left >= count) {
                return Result::fail("Split must leave audio on both sides");
            }
            const int offset = clip["offsetFrames"];
            setAudioWindow(clip, bpm, offset, left, &undo);
            setAudioWindow(copy, bpm, offset + left, count - left, nullptr);
            copy.setProperty("startBeat", start + (double) clip["lengthBeats"], nullptr);
        } else if (op == "splitClip") {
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
                replaceLane(clip, key, identifyEvents(value), undo);
            }
        }
    } else {
        return Result::fail("Unknown clip command");
    }
    return Result::ok();
}

Result edit(Tree root, const var& cmd, UndoManager& undo, Catalog& catalog, EditResult& changes) {
    const auto op = action(cmd);
    if (op == "batch") {
        auto* commands = cmd["commands"].getArray();
        if (!commands || commands->isEmpty()) {
            return Result::fail("Expected commands");
        }
        for (auto& child : *commands) {
            EditResult part;
            auto result = edit(root, child, undo, catalog, part);
            if (result.failed()) {
                return result;
            }
            changes.id = part.id;
            changes.topology |= part.topology;
        }
        return Result::ok();
    }
    if (op == "renameProject") {
        root.setProperty("name", cmd["name"], &undo);
        return Result::ok();
    }
    if (op == "setPitchOffset") {
        root.setProperty("pitchOffset", cmd["pitchOffset"], &undo);
        return Result::ok();
    }
    if (op == "setTempo") {
        root.setProperty("tempo", cmd["tempo"], &undo);
        const double tempo = cmd["tempo"];
        if (tempo >= 20 && tempo <= 300) {
            for (auto track : root) {
                for (auto clip : track) {
                    if (isAudioClip(clip)) {
                        setAudioWindow(clip, tempo, clip["offsetFrames"], clip["durationFrames"], &undo);
                    }
                }
            }
        }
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
    if (op == "createAudioClip") {
        auto track = find(root, cmd["trackId"]);
        if (instrumentSlot(track).isValid() || (bool) track["studioKit"]
                || (!(bool) track["audio"] && track.getChildWithName("clip").isValid())) {
            return Result::fail("Choose an empty or audio track");
        }
        changes.topology = !(bool) track["audio"];
        changes.id = identity(cmd, "clipId");
        Tree clip("clip", { { "id", changes.id }, { "startBeat", cmd.getProperty("startBeat", 0.) } });
        return importAudio(track, clip, cmd, undo);
    }
    if (op != "createClip" && op != "createAutomationClip" && cmd.hasProperty("clipId")) {
        auto clip = locate(root, cmd["clipId"]);
        return clip.hasType("clip") ? editClip(clip, cmd, undo, changes) : Result::fail("Clip not found");
    }
    auto track = find(root, cmd["trackId"]);
    if (!track.isValid()) {
        return Result::fail("Unknown command or track");
    }
    if (op == "routeInstrument") {
        return routeInstrument(track, cmd, undo, changes);
    }
    if (op == "deleteTrack") {
        if (!track.hasType("track")) {
            return Result::fail("Cannot delete the master");
        }
        if (track.hasProperty("instrumentId")) {
            detachInstrument(track, undo);
        }
        root.removeChild(track, &undo);
        changes.topology = true;
        return Result::ok();
    }
    if (op == "setKitSample") {
        return assignSample(track, cmd, undo);
    }
    if (op == "setSteps" || op == "setKitMix") {
        if (!track.hasType("track") || (bool) track["audio"]) {
            return Result::fail("Choose a MIDI track");
        }
        if (op == "setSteps") {
            if (!cmd["steps"].isBool()) {
                return Result::fail("Expected steps flag");
            }
            track.setProperty("steps", cmd["steps"], &undo);
            if ((bool) cmd["steps"] && !(bool) track["studioKit"] && !instrumentSlot(track).isValid()) {
                track.setProperty("studioKit", true, &undo);
                changes.topology = true;
            }
        } else {
            for (auto key : { "kitMute", "kitSolo" }) {
                if (cmd.hasProperty(key)) {
                    track.setProperty(key, cmd[key], &undo);
                }
            }
        }
        return Result::ok();
    }
    if (op == "pinPlugin") {
        auto slot = pluginSlot(track, cmd["slotId"]);
        auto type = catalog.resolve(slot);
        if (!type || type->pluginFormatName != "VST3" || !cmd["pinned"].isBool()) {
            return Result::fail("Choose a VST3 slot and a pin state");
        }
        if ((bool) cmd["pinned"]) {
            const auto build = PluginBuild::read(type->fileOrIdentifier);
            if (!build.isObject() || (bool) build["published"]) {
                return Result::fail("Choose a development build");
            }
            slot.setProperty("pinnedBuild", build["fingerprint"], &undo);
        } else {
            changes.topology = slot["pinnedBuild"] != PluginBuild::read(type->fileOrIdentifier)["fingerprint"];
            slot.removeProperty("pinnedBuild", &undo);
        }
        return Result::ok();
    }
    if (op == "relinkPlugin") {
        return relinkPlugin(track, cmd, undo, catalog, changes);
    }
    if (op == "loadInstrument" || op == "addEffect") {
        return insertPlugin(track, cmd, undo, catalog, changes);
    }
    if (op == "createClip" || op == "createAutomationClip") {
        changes.id = identity(cmd, "clipId");
        const bool automation = op == "createAutomationClip";
        auto controller = cmd.getProperty("controller", 1);
        if (automation && (cmd.hasProperty("parameterId") || cmd.hasProperty("slotId"))) {
            if (!cmd.hasProperty("controller")) {
                controller = parameterLane(track, cmd["slotId"], cmd["parameterId"]);
            } else if (!isParameterLane(controller)) {
                return Result::fail("Plugin parameters require a dedicated lane");
            }
        }
        if ((automation && (!controller.isInt() || (int) controller < 0 || cmd.hasProperty("notes")))
                || (cmd.hasProperty("cc") && !cmd["cc"].isArray())) {
            return Result::fail("Invalid automation clip");
        }
        Tree clip = automation ? automationClip(controller, cmd["startBeat"], cmd["lengthBeats"])
                : Tree("clip", { { "startBeat", cmd["startBeat"] }, { "lengthBeats", cmd["lengthBeats"] },
                        { "notes", identifyEvents(cmd.getProperty("notes", Array<var>())) }, { "name", "Phrase" } });
        if (automation && isParameterLane(controller)) {
            const auto prior = track.getChildWithProperty("controller", controller);
            const String slotId = cmd.getProperty("slotId", prior["slotId"]);
            const String parameter = cmd.getProperty("parameterId", prior["parameterId"]);
            if (!pluginSlot(track, slotId).hasProperty("plugin") || parameter.isEmpty()) {
                return Result::fail("Choose a plugin parameter on this track");
            }
            clip.setProperty("slotId", slotId, nullptr);
            clip.setProperty("parameterId", parameter, nullptr);
            clip.setProperty("name", prior.getProperty("name", parameter), nullptr);
        }
        clip.setProperty("id", changes.id, nullptr);
        if (cmd.hasProperty("name")) {
            clip.setProperty("name", cmd["name"], nullptr);
        }
        if (cmd.hasProperty("cc")) {
            clip.setProperty("cc", identifyEvents(cmd["cc"]), nullptr);
        }
        for (auto key : { "swing", "humanize", "timingSeed" }) {
            if (!automation && cmd.hasProperty(key)) {
                clip.setProperty(key, cmd[key], nullptr);
            }
        }
        if (cmd.hasProperty("offset")) {
            clip.setProperty("offset", cmd["offset"], nullptr);
        }
        track.appendChild(clip, &undo);
        separateControllers(clip, &undo);
        return Result::ok();
    }
    if (op == "addConnection" || op == "setConnection") {
        const bool adding = op == "addConnection";
        auto slot = adding ? Tree() : find(track, cmd["slotId"]);
        if (!adding && !Connection::native(slot)) {
            return Result::fail("Unknown connection");
        }
        changes.id = adding ? identity(cmd, "slotId") : cmd["slotId"].toString();
        changes.topology = adding || (bool) cmd["createRoom"] || cmd.hasProperty("peerId")
                || cmd.hasProperty("post") || cmd.hasProperty("sourceLane");
        auto result = Connection::edit(track, slot, changes.id, cmd, undo);
        if (result.wasOk() && adding && cmd.hasProperty("insertIndex")) {
            return placeEffect(track, find(track, changes.id), cmd["insertIndex"], undo);
        }
        return result;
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
            } else if (cmd.hasProperty("insertIndex")) {
                return placeEffect(track, slot, cmd["insertIndex"], undo);
            } else {
                auto before = find(track, cmd["before"]);
                const int from = track.indexOf(slot);
                const int to = track.indexOf(before);
                track.moveChild(from, to > from ? to - 1 : to, &undo);
                for (auto child : track) {
                    if (child.hasType("effect")) {
                        child.removeProperty("insertIndex", &undo);
                    }
                }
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
    const Identifier property(key->second);
    if (track.hasProperty(property) || !isDefaultMixValue(property, cmd[property])) {
        track.setProperty(property, cmd[property], &undo);
    }
    return Result::ok();
}

}
