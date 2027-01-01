#include <set>
#include <unordered_set>

#include "Project/AudioAsset.h"
#include "Midi/VoiceModulation.h"

#include "Project/Project.h"
#include "Project/Connection.h"
#include "Project/Kit.h"

namespace Daw {

using namespace juce;

var object(std::initializer_list<std::pair<Identifier, var>> fields) {
    var result = new DynamicObject();
    for (auto& field : fields) {
        result.getDynamicObject()->setProperty(field.first, field.second);
    }
    return result;
}

Tree newProject() {
    Tree root("project", { { "projectId", Uuid().toString() },
            { "name", "Untitled" }, { "tempo", 120.0 }, { "pitchOffset", 0 }, { "version", 1 },
            { "loop", false }, { "loopStart", 0.0 }, { "loopEnd", 16.0 } });
    root.appendChild(Tree("master", { { "id", "master" }, { "name", "Master" } }), nullptr);
    return root;
}

Tree find(Tree parent, const String& id) {
    return id.isEmpty() ? Tree() : parent.getChildWithProperty("id", id);
}

Tree instrumentSlot(Tree track) {
    if (!track.hasType("track")) {
        return {};
    }
    if (track.hasProperty("instrumentId")) {
        return find(track.getParent().getChildWithName("instruments"), track["instrumentId"]);
    }
    return track.getChildWithName("instrument");
}

Tree pluginSlot(Tree track, const String& id) {
    if (track.hasProperty("instrumentId") && track["instrumentId"] == id) {
        return instrumentSlot(track);
    }
    return find(track, id);
}

Tree pluginTrack(Tree slot, Tree preferred) {
    auto parent = slot.getParent();
    if (!parent.hasType("instruments")) {
        return parent;
    }
    if (instrumentSlot(preferred) == slot) {
        return preferred;
    }
    return parent.getParent().getChildWithProperty("instrumentId", slot["id"]);
}

double endBeat(Tree project) {
    double end = 0;
    for (auto track : project) {
        for (auto clip : track) {
            if (clip.hasType("clip")) {
                end = jmax(end, (double) clip["startBeat"] + (double) clip["lengthBeats"]);
            }
        }
    }
    return end;
}

int laneOf(Tree clip) {
    return clip.getProperty("controller", -1);
}

int parameterLane(Tree track, const String& slot, const String& parameter) {
    int next = trackPan + 1;
    for (auto clip : track) {
        const int lane = laneOf(clip);
        if (isParameterLane(lane)) {
            if (clip["slotId"] == slot && clip["parameterId"] == parameter) {
                return lane;
            }
            next = jmax(next, lane + 1);
        }
    }
    return next;
}

int controllerDefault(int controller) {
    switch (controller) {
        case 7:     return 100;
        case trackPan:
        case 10:    return 64;
        case trackVolume:
        case 11:    return 127;
        default:    return 0;
    }
}

String controllerName(int controller) {
    if (isMixLane(controller)) {
        return controller == trackVolume ? "Track Volume" : "Track Pan";
    }
    return controller == 1 ? "Modulation" : "CC " + String(controller);
}

Tree automationClip(int controller, double start, double length) {
    return Tree("clip", { { "id", Uuid().toString() }, { "controller", controller },
            { "name", controllerName(controller) }, { "startBeat", start },
            { "lengthBeats", length }, { "cc", Array<var>() } });
}

// Reuse JUCE's interned keys across the entire event array.
namespace EventKey {
    const Identifier id("eventId");
    const Identifier beat("beat");
    const Identifier pitch("pitch");
    const Identifier duration("duration");
    const Identifier velocity("velocity");
    const Identifier controller("controller");
    const Identifier value("value");
    const Identifier bend("bend");
}

var identifyEvents(const var& events) {
    auto* source = events.getArray();
    if (!source) {
        return events;
    }
    Array<var> identified;
    for (int i = 0; i < source->size(); ++i) {
        const auto& event = source->getReference(i);
        if (event.isObject() && !event.hasProperty(EventKey::id)) {
            if (identified.isEmpty()) {
                identified = *source;
            }
            auto copy = event.clone();
            copy.getDynamicObject()->setProperty(EventKey::id, Uuid().toString());
            identified.set(i, std::move(copy));
        }
    }
    return identified.isEmpty() ? events : var(std::move(identified));
}

void separateControllers(Tree clip, UndoManager* undo) {
    if (clip.hasProperty("controller") || !clip.hasProperty("cc")) {
        return;
    }
    std::map<int, Array<var>> lanes;
    if (auto* points = clip["cc"].getArray()) {
        for (const auto& point : *points) {
            lanes[(int) point[EventKey::controller]].add(point);
        }
    }
    clip.removeProperty("cc", undo);
    for (auto& [controller, points] : lanes) {
        auto automation = automationClip(controller, clip["startBeat"], clip["lengthBeats"]);
        automation.setProperty("offset", clip.getProperty("offset", 0.), nullptr);
        automation.setProperty("cc", points, nullptr);
        clip.getParent().appendChild(automation, undo);
    }
}

// Earlier projects combined a smoothstep slide and a returning bend.
// Convert each polynomial interval once to editable automation segments.
static void importLegacyPitch(Amaranth::NoteExpression& result, const var& data) {
    const float slide = data["slide"];
    const float start = data["slideStart"];
    const float stop = start + (1.f - start) * .83f;
    std::vector<Point<float>> bends { { 0.f, 0.f } };
    std::set<float> times { 0.f, 1.f };
    if (slide != 0.f) {
        times.insert(start);
        times.insert(stop);
    }
    if (const auto* points = data["bends"].getArray()) {
        for (const auto& point : *points) {
            bends.emplace_back((float) point["time"], (float) point["pitch"]);
            times.insert(bends.back().x);
        }
    }
    bends.emplace_back(1.f, 0.f);
    const auto smooth = [](float t) {
        t = jlimit(0.f, 1.f, t);
        return t * t * (3.f - 2.f * t);
    };
    size_t index = 1;
    const auto pitch = [&](float t) {
        const auto a = bends[index - 1];
        const auto b = bends[index];
        const float value = a.y + (b.y - a.y) * smooth((t - a.x) / (b.x - a.x));
        return jlimit(-(float) result.range, (float) result.range, value + slide * smooth((t - start) / (stop - start)));
    };
    result.points.push_back({ 0.f, pitch(0.f) });
    const auto append = [&](auto&& self, float t, int depth) -> void {
        auto& from = result.points.back();
        const float mid = (from.time + t) * .5f;
        const float to = pitch(t);
        const float delta = to - from.pitch;
        Amaranth::ControlBend bend;
        if (delta != 0.f) {
            bend.elbow.y = jlimit(0., 1., 2. * (pitch(mid) - from.pitch) / delta - .5);
        }
        for (float u : { .25f, .5f, .75f }) {
            const double error = from.pitch + delta * bend.value(u) - pitch(from.time + (t - from.time) * u);
            if (std::abs(error) > .002 && depth < 12 && mid > from.time && mid < t) {
                self(self, mid, depth + 1);
                self(self, t, depth + 1);
                return;
            }
        }
        from.bend = bend;
        result.points.push_back({ t, to });
    };
    for (float t : times) {
        if (t > 0.f) {
            while (index + 1 < bends.size() && t > bends[index].x) {
                ++index;
            }
            append(append, t, 0);
        }
    }
}

Amaranth::NoteExpression readExpression(const var& data) {
    Amaranth::NoteExpression result;
    if (data.isObject()) {
        if (const auto* lanes = data["modulation"].getArray()) {
            for (const auto& lane : *lanes) {
                auto& curve = result.modulation[(int) lane["target"]];
                if (const auto* values = lane["points"].getArray()) {
                    for (const auto& value : *values) {
                        curve.points.push_back({ value["time"], value["value"], readBend(value["bend"]) });
                    }
                }
            }
        }
        result.range = data["range"];
        result.start = data.getProperty("start", 0.);
        result.end = data.getProperty("end", 1.);
        if (const auto* points = data["points"].getArray()) {
            for (const auto& point : *points) {
                result.points.push_back({ point["time"], point["pitch"], readBend(point["bend"]) });
            }
        } else {
            importLegacyPitch(result, data);
        }
    }
    return result;
}

static var writeExpression(const Amaranth::NoteExpression& shape) {
    Array<var> points;
    for (const auto& point : shape.points) {
        auto value = object({ { "time", point.time }, { "pitch", point.pitch } });
        if (!(point.bend == Amaranth::ControlBend())) {
            value.getDynamicObject()->setProperty("bend", writeBend(point.bend));
        }
        points.add(value);
    }
    auto result = object({ { "range", shape.range }, { "start", shape.start }, { "end", shape.end }, { "points", points } });
    if (!shape.modulation.empty()) {
        Array<var> lanes;
        for (const auto& [target, curve] : shape.modulation) {
            Array<var> values;
            for (const auto& knot : curve.points) {
                auto value = object({ { "time", knot.time }, { "value", knot.pitch } });
                if (!(knot.bend == Amaranth::ControlBend())) {
                    value.getDynamicObject()->setProperty("bend", writeBend(knot.bend));
                }
                values.add(value);
            }
            lanes.add(object({ { "target", target }, { "points", values } }));
        }
        result.getDynamicObject()->setProperty("modulation", lanes);
    }
    return result;
}

Phrase phrase(Tree clip, double tempo) {
    Phrase result;
    const double scale = 60.0 / tempo;
    const double offset = clip["offset"];
    const double length = clip["lengthBeats"];
    result.tempoBpm = tempo;
    result.durationSeconds = length * scale;
    if (auto* notes = clip["notes"].getArray()) {
        result.notes.reserve((size_t) notes->size());
        for (const auto& note : *notes) {
            const double from = (double) note[EventKey::beat] - offset;
            const double to = jmin(length, from + (double) note[EventKey::duration]);
            if (to > jmax(0.0, from)) {
                result.notes.push_back({ note[EventKey::pitch], note.getProperty(EventKey::velocity, 100),
                        jmax(0.0, from) * scale, (to - jmax(0.0, from)) * scale, note[EventKey::id].toString() });
                if (note.hasProperty("expression")) {
                    auto& shape = result.notes.back().expression;
                    shape = readExpression(note["expression"]);
                    const double duration = note[EventKey::duration];
                    const float start = shape.source((float) (jmax(0., -from) / duration));
                    shape.end = shape.source((float) ((to - from) / duration));
                    shape.start = start;
                }
            }
        }
    }
    if (auto* controls = clip["cc"].getArray()) {
        result.controls.reserve((size_t) controls->size());
        for (const auto& point : *controls) {
            const double beat = (double) point[EventKey::beat] - offset;
            // Keep the neighbours outside a trim so the scheduler can interpolate at both edges.
            result.controls.push_back({ point[EventKey::controller], point[EventKey::value],
                    beat * scale, readBend(point[EventKey::bend]), point[EventKey::id].toString() });
        }
    }
    return result;
}

Amaranth::ControlBend readBend(const var& value) {
    if (value.isVoid()) {
        return {};
    }
    Amaranth::ControlBend result({ value["x"], value["y"] }, value["sharpness"]);
    if (value.hasProperty("weight")) {
        result.weight = value["weight"];
    }
    return result;
}

var writeBend(const Amaranth::ControlBend& bend) {
    auto result = object({ { "x", bend.elbow.x }, { "y", bend.elbow.y }, { "sharpness", bend.sharpness } });
    // A punch can leave an exact subcurve with a different middle weight.
    if (bend.weight != Amaranth::ControlBend(bend.elbow, bend.sharpness).weight) {
        result.getDynamicObject()->setProperty("weight", bend.weight);
    }
    return result;
}

var controlEvent(const Amaranth::PresetMidiControl& point, double beat) {
    auto event = object({ { "controller", point.controller }, { "value", point.value }, { "beat", beat } });
    if (point.eventId.isNotEmpty()) {
        event.getDynamicObject()->setProperty(EventKey::id, point.eventId);
    }
    if (!(point.bend == Amaranth::ControlBend())) {
        event.getDynamicObject()->setProperty(EventKey::bend, writeBend(point.bend));
    }
    return event;
}

var events(const Phrase& sequence) {
    Array<var> notes, cc;
    const double scale = sequence.tempoBpm / 60;
    for (auto& note : sequence.notes) {
        auto event = object({ { "pitch", note.pitch }, { "velocity", note.velocity },
                { "beat", note.startSeconds * scale }, { "duration", note.durationSeconds * scale } });
        if (note.eventId.isNotEmpty()) {
            event.getDynamicObject()->setProperty(EventKey::id, note.eventId);
        }
        if (note.expression.hasExpression()) {
            event.getDynamicObject()->setProperty("expression", writeExpression(note.expression));
        }
        notes.add(std::move(event));
    }
    for (auto& point : sequence.controls) {
        cc.add(controlEvent(point, point.timeSeconds * scale));
    }
    return object({ { "notes", notes }, { "cc", cc } });
}

static bool number(const var& value, double low, double high, bool integer = false) {
    if (!(value.isInt() || value.isInt64() || value.isDouble())) {
        return false;
    }
    const double v = value;
    return v >= low && v <= high && (!integer || v == (int) v);
}

static bool validBend(const var& value) {
    return value.isVoid() || (value.isObject() && number(value["x"], 0., 1.) && number(value["y"], 0., 1.)
            && number(value["sharpness"], 0., 1.)
            && number(value.getProperty("weight", 1.), 1., Amaranth::ControlBend::maximumWeight));
}

static bool validExpression(const var& data) {
    if (data.isVoid()) {
        return true;
    }
    const bool legacy = !data.hasProperty("points");
    const auto* points = data[legacy ? "bends" : "points"].getArray();
    const auto start = data.getProperty("start", 0.);
    const auto end = data.getProperty("end", 1.);
    if (!points || !number(data["range"], 1, 48, true)
            || !number(start, 0., 1.) || !number(end, 0., 1.) || (float) start >= (float) end) {
        return false;
    }
    if (data.hasProperty("modulation")) {
        const auto* lanes = data["modulation"].getArray();
        if (!lanes || lanes->isEmpty() || legacy) {
            return false;
        }
        std::set<int> targets;
        for (const auto& lane : *lanes) {
            const int id = lane["target"];
            const auto* values = lane["points"].getArray();
            if (!lane["target"].isInt() || !Amaranth::VoiceModulation::validTarget(id)
                    || !targets.insert(id).second || !values || values->size() < 2
                    || (double) values->getFirst()["time"] != 0. || (double) values->getLast()["time"] != 1.) {
                return false;
            }
            float last = -1.f;
            for (const auto& point : *values) {
                if (!number(point["time"], 0., 1.) || (float) point["time"] <= last
                        || !number(point["value"], -1., 1.) || !validBend(point["bend"])) {
                    return false;
                }
                last = point["time"];
            }
        }
        if (points->isEmpty()) {
            return true;
        }
    }
    const double limit = legacy ? 48. : (double) data["range"];
    if (legacy && (!number(data["slide"], -(double) data["range"], data["range"], true)
            || !number(data["slideStart"], 0., .999))) {
        return false;
    }
    float previous = legacy ? 0.f : -1.f;
    for (const auto& point : *points) {
        if (!number(point["time"], 0., 1.) || !number(point["pitch"], -limit, limit)
                || (float) point["time"] <= previous || !validBend(point["bend"])) {
            return false;
        }
        previous = point["time"];
    }
    return legacy ? previous < 1.f : points->size() >= 2 && (float) points->getFirst()["time"] == 0.f && previous == 1.f;
}

static bool validEvents(Tree clip, bool notes) {
    const auto& lane = clip[notes ? "notes" : "cc"];
    if (!lane.isArray()) {
        return lane.isVoid();
    }
    const int controller = laneOf(clip);
    std::unordered_set<String> ids;
    for (const auto& event : *lane.getArray()) {
        if (event.hasProperty(EventKey::id)) {
            const auto& id = event[EventKey::id];
            if (!id.isString() || id.toString().isEmpty() || !ids.insert(id.toString()).second) {
                return false;
            }
        }
        if (!number(event[EventKey::beat], 0, 1000000)) {
            return false;
        }
        if (notes) {
            if (!validExpression(event["expression"])
                    || !number(event[EventKey::duration], 0.0001, 1000000)
                    || !number(event[EventKey::pitch], 0, 127, true)
                    || !number(event.getProperty(EventKey::velocity, 100), 1, 127, true)) {
                return false;
            }
        } else if (!number(event[EventKey::controller], 0, controller < 0 ? 127 : controller, true) || !number(event[EventKey::value], 0, 127, true)
                || !validBend(event[EventKey::bend])
                || (controller >= 0 && (int) event[EventKey::controller] != controller)) {
            return false;
        }
    }
    return true;
}

static Result validateHeader(Tree project) {
    if (project.hasProperty("projectId") && (!project["projectId"].isString() || project["projectId"].toString().isEmpty())) {
        return Result::fail("Invalid project ID");
    }
    if (!number(project.getProperty("pitchOffset", 0), -pitchOffsetLimit, pitchOffsetLimit, true)) {
        return Result::fail("Invalid semitone offset");
    }
    if (!project.hasType("project") || (int) project["version"] != 1
            || !number(project["tempo"], 20, 300) || !find(project, "master").hasType("master")
            || !number(project["loopStart"], 0, 1000000) || !number(project["loopEnd"], 0, 1000000)
            || (double) project["loopEnd"] - (double) project["loopStart"] < 0.0625) {
        return Result::fail("Invalid project, tempo or loop range");
    }
    return Result::ok();
}

// Child order is signal order. Older sessions have densely packed inserts.
// Never allocate a sparse array based solely on an imported property.
std::vector<Tree> effectSlots(Tree track) {
    std::vector<Tree> result;
    for (auto child : track) {
        if (child.hasType("effect")) {
            const int index = child.getProperty("insertIndex", -1);
            if (index > (int) result.size() && index < track.getNumChildren() + effectSlotCount) {
                result.resize((size_t) index);
            }
            result.push_back(child);
        }
    }
    return result;
}

void reorderEffects(Span<Tree> slots, int source, int target) {
    if (!slots[target].isValid()) {
        std::swap(slots[source], slots[target]);
    } else if (source < target) {
        std::rotate(slots.begin() + source, slots.begin() + source + 1, slots.begin() + target + 1);
    } else if (source > target) {
        std::rotate(slots.begin() + target, slots.begin() + source, slots.begin() + source + 1);
    }
}

bool isDefaultMixValue(const Identifier& key, const var& value) {
    if (key == Identifier("gain") || key == Identifier("pan")) {
        return number(value, 0., 0.);
    }
    return (key == Identifier("mute") || key == Identifier("solo")) && value.isBool() && !(bool) value;
}

static bool validTrack(Tree track) {
    return (track.hasType("track") || track.hasType("master"))
            && track.hasType("master") == (track["id"].toString() == "master")
            && track.getProperty("steps", false).isBool() && track.getProperty("studioKit", false).isBool()
            && number(track.getProperty("kitMute", 0), 0, 255, true)
            && number(track.getProperty("kitSolo", 0), 0, 255, true)
            && number(track.getProperty("channel", 1), 1, 16, true)
            && number(track.getProperty("gain", 0), -96, 12)
            && number(track.getProperty("pan", 0), -1, 1);
}

static bool validContent(Tree clip) {
    return number(clip.getProperty("swing", 50), 50, 75, true)
            && number(clip.getProperty("humanize", 0), 0, 30, true)
            && number(clip.getProperty("timingSeed", 0), 0, 2147483647, true)
            && (!clip.hasProperty("controller") || (number(clip["controller"], 0, std::numeric_limits<int>::max() - 1, true)
            && clip["notes"].size() == 0)) && validEvents(clip, true) && validEvents(clip, false);
}

static bool validRecording(Tree clip) {
    return clip["audioPath"].isString() && File::isAbsolutePath(clip["audioPath"].toString())
            && number(clip["sourceRate"], 8000, 192000)
            && number(clip["sourceChannels"], 1, 2, true)
            && number(clip["sourceFrames"], 1, 32000000, true)
            && number(clip["offsetFrames"], 0, clip["sourceFrames"], true)
            && number(clip["durationFrames"], 1, (int) clip["sourceFrames"] - (int) clip["offsetFrames"], true)
            && clip.getNumChildren() == 0;
}

static bool validAudio(Tree clip, double tempo) {
    const double scale = framesPerBeat(clip, tempo);
    return validRecording(clip) && number(clip["gain"], -96, 12) && number(clip["rootNote"], 0, 127, true)
            && !clip.hasProperty("notes") && !clip.hasProperty("cc") && !clip.hasProperty("patternId")
            && !clip.hasProperty("controller") && number(clip["offset"], 0, 1000000)
            && std::abs((double) clip["offset"] * scale - (int) clip["offsetFrames"]) < 0.0001
            && std::abs((double) clip["lengthBeats"] * scale - (int) clip["durationFrames"]) < 0.0001;
}

Result validate(Tree project) {
    if (auto result = validateHeader(project); result.failed()) {
        return result;
    }
    std::set<String> ids;
    const auto unique = [&](Tree node) {
        const auto id = node["id"].toString();
        return id.isNotEmpty() && ids.insert(id).second;
    };
    const auto rack = project.getChildWithName("instruments");
    std::set<std::pair<String, int>> returns;
    for (auto track : project) {
        if (track.hasType("instruments")) {
            if (track != rack || rack.getNumProperties() != 0 || !rack.getNumChildren()) {
                return Result::fail("Invalid instrument collection");
            }
            for (auto slot : rack) {
                if (!slot.hasType("instrument") || !unique(slot) || !slot["id"].isString()
                        || slot["plugin"].toString().isEmpty() || slot.getNumChildren()
                        || !project.getChildWithProperty("instrumentId", slot["id"]).hasType("track")) {
                    return Result::fail("Invalid or unused shared instrument");
                }
            }
            continue;
        }
        if (track.hasProperty("instrumentId") || track.hasProperty("outputPair")) {
            if (!track.hasType("track") || (bool) track["audio"] || !track["instrumentId"].isString()
                    || !instrumentSlot(track).hasType("instrument") || track.getChildWithName("instrument").isValid()
                    || !number(track["outputPair"], 1, std::numeric_limits<int>::max() / 2, true)
                    || !returns.emplace(track["instrumentId"].toString(), (int) track["outputPair"]).second) {
                return Result::fail("Invalid instrument reference or duplicate stereo return");
            }
        }
        if (!validTrack(track) || (track.hasProperty("audio") && (!track["audio"].isBool() || !track.hasType("track")))) {
            return Result::fail("Invalid track or mixer value");
        }
        if (!unique(track)) {
            return Result::fail("Missing or duplicate ID");
        }
        std::map<int, std::vector<Range<double>>> lanes;
        using Target = std::pair<String, String>;
        std::map<int, Target> targets;
        std::map<Target, int> parameterLanes;
        std::set<int> kitLanes;
        int instruments = 0;
        for (auto child : track) {
            if (!unique(child)) {
                return Result::fail("Missing or duplicate ID");
            }
            if (Connection::native(child)) {
                continue;
            }
            if (child.hasType("kitSample")) {
                if (!track.hasType("track") || !(bool) track["studioKit"] || (bool) track["audio"]
                        || !validRecording(child) || !number(child["kitLane"], 0, Kit::size - 1, true)
                        || !kitLanes.insert((int) child["kitLane"]).second) {
                    return Result::fail("Invalid kit sample or frame range");
                }
                continue;
            }
            if (child.hasType("instrument") || child.hasType("effect")) {
                if (child["plugin"].toString().isEmpty() || child.getNumChildren() > 0
                        || (child.hasType("instrument") && (++instruments > 1 || (bool) track["audio"] || track.hasType("master")))) {
                    return Result::fail("Invalid plugin slot");
                }
                continue;
            }
            const int lane = laneOf(child);
            if (isParameterLane(lane)) {
                const Target target { child["slotId"].toString(), child["parameterId"].toString() };
                if (!child["slotId"].isString() || !child["parameterId"].isString()
                        || target.first.isEmpty() || target.second.isEmpty()
                        || targets.emplace(lane, target).first->second != target
                        || parameterLanes.emplace(target, lane).first->second != lane) {
                    return Result::fail("Invalid plugin automation target");
                }
            }
            if (!child.hasType("clip") || ((bool) track["room"] && lane < trackVolume) || (track.hasType("master") && !isParameterLane(lane)) || child.getNumChildren() > 0
                    || !number(child["startBeat"], 0, 1000000) || !number(child["lengthBeats"], isAudioClip(child) ? 0. : 0.001, 1000000)
                    || (lane < trackVolume && isAudioClip(child) != (bool) track["audio"])
                    || !number(child.getProperty("offset", 0), 0, 1000000)
                    || !validContent(child)) {
                return Result::fail("Invalid clip, note or CC point");
            }
            if (isAudioClip(child)) {
                if (!validAudio(child, project["tempo"])) {
                    return Result::fail("Invalid audio clip or source range");
                }
                continue;
            }
            lanes[laneOf(child)].push_back(Range<double>::withStartAndLength(child["startBeat"], child["lengthBeats"]));
        }
        for (auto& [lane, spans] : lanes) {
            std::sort(spans.begin(), spans.end(), [](auto a, auto b) { return a.getStart() < b.getStart(); });
            for (size_t i = 1; i < spans.size(); ++i) {
                // A translated endpoint can differ from its neighbour by a rounding error.
                if (spans[i - 1].getIntersectionWith(spans[i]).getLength() > 1.e-9) {
                    return Result::fail("Clips in the same lane cannot overlap");
                }
            }
        }
    }
    return Connection::validate(project);
}

ProjectChanges::ProjectChanges(Tree root) : project(root) {
    project.addListener(this);
}

ProjectChanges::~ProjectChanges() {
    project.removeListener(this);
}

void ProjectChanges::changedClip(Tree track, Tree clip) {
    auto& update = tracks[track["id"]];
    update.node = track;
    if (isParameterLane(laneOf(clip))) {
        update.parameters.insert(laneOf(clip));
        return;
    }
    if (isMixLane(laneOf(clip))) {
        update.mixAutomation = true;
        return;
    }
    update.sequence = true;
    update.controllersOnly &= laneOf(clip) >= 0;
}

void ProjectChanges::childChanged(Tree parent, Tree child) {
    structural = true;
    if (child.hasType("clip")) {
        changedClip(parent, child);
    } else if (child.hasType("kitSample")) {
        auto& update = tracks[parent["id"]];
        update.node = parent;
        update.samples = true;
    }
    solo |= (bool) child["solo"];
}

void ProjectChanges::valueTreeChildAdded(Tree& parent, Tree& child) {
    childChanged(parent, child);
}

void ProjectChanges::valueTreeChildRemoved(Tree& parent, Tree& child, int) {
    if (parent == project && child.hasType("track")) {
        removedTracks.push_back(child);
    } else if (child.hasProperty("plugin")) {
        removedSlots.push_back(child);
    }
    childChanged(parent, child);
}

void ProjectChanges::valueTreePropertyChanged(Tree& node, const Identifier& key) {
    if (key == Identifier("instrumentId") || key == Identifier("outputPair") || key == Identifier("channel")) {
        structural = true;
    }
    if (node == project) {
        tempo |= key == Identifier("tempo");
        pitch |= key == Identifier("pitchOffset");
    } else if (node.hasType("clip")) {
        if (key == Identifier("patternId")) {
            return;
        }
        changedClip(node.getParent(), node);
        if (key == Identifier("notes") || key == Identifier("cc") || key == Identifier("swing")
                || key == Identifier("humanize") || key == Identifier("timingSeed")) {
            events.push_back(node);
        } else {
            structural = true;
        }
    } else {
        auto track = node.hasType("effect") || node.hasType("instrument") ? node.getParent() : node;
        auto& update = tracks[track["id"]];
        update.node = track;
        if (key == Identifier("kitMute") || key == Identifier("kitSolo")) {
            update.sequence = true;
            update.controllersOnly = false;
        }
        if (Connection::native(node)) {
            structural |= key == Identifier("peerId") || key == Identifier("sourceLane") || key == Identifier("post");
            update.mix = true;
        }
        update.mix |= key == Identifier("gain") || key == Identifier("pan") || key == Identifier("bypass");
        solo |= key == Identifier("solo");
    }
}

Result ProjectChanges::validate() const {
    if (structural) {
        return Daw::validate(project);
    }
    for (const auto& entry : tracks) {
        if (!validTrack(entry.second.node)) {
            return Result::fail("Invalid track or mixer value");
        }
    }
    for (auto clip : events) {
        if (!validContent(clip)) {
            return Result::fail("Invalid clip, note or CC point");
        }
    }
    return validateHeader(project);
}

}
