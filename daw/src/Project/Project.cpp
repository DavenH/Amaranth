#include "Project/Project.h"
#include "Midi/ControlCurve.h"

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
    Tree root("project", { { "name", "Untitled" }, { "tempo", 120.0 }, { "version", 1 },
            { "loop", false }, { "loopStart", 0.0 }, { "loopEnd", 16.0 } });
    root.appendChild(Tree("master", { { "id", "master" }, { "name", "Master" } }), nullptr);
    return root;
}

Tree find(Tree parent, const String& id) {
    return id.isEmpty() ? Tree() : parent.getChildWithProperty("id", id);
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

int controllerDefault(int controller) {
    switch (controller) {
        case 7:     return 100;
        case 10:    return 64;
        case 11:    return 127;
        default:    return 0;
    }
}

String controllerName(int controller) {
    return controller == 1 ? "Modulation" : "CC " + String(controller);
}

Tree automationClip(int controller, double start, double length) {
    return Tree("clip", { { "id", Uuid().toString() }, { "controller", controller },
            { "name", controllerName(controller) }, { "startBeat", start },
            { "lengthBeats", length }, { "cc", Array<var>() } });
}

void separateControllers(Tree clip, UndoManager* undo) {
    if (clip.hasProperty("controller") || !clip.hasProperty("cc")) {
        return;
    }
    std::map<int, Array<var>> lanes;
    if (auto* points = clip["cc"].getArray()) {
        for (const auto& point : *points) {
            lanes[(int) point["controller"]].add(point);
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

Phrase phrase(Tree clip, double tempo) {
    Phrase result;
    const double scale = 60.0 / tempo;
    const double offset = clip["offset"];
    const double length = clip["lengthBeats"];
    result.tempoBpm = tempo;
    result.durationSeconds = length * scale;
    if (auto* notes = clip["notes"].getArray()) {
        for (auto& note : *notes) {
            const double from = (double) note["beat"] - offset;
            const double to = jmin(length, from + (double) note["duration"]);
            if (to > jmax(0.0, from)) {
                result.notes.push_back({ note["pitch"], note.getProperty("velocity", 100),
                        jmax(0.0, from) * scale, (to - jmax(0.0, from)) * scale });
            }
        }
    }
    if (auto* controls = clip["cc"].getArray()) {
        for (auto& point : *controls) {
            const double beat = (double) point["beat"] - offset;
            // Keep the neighbours outside a trim so the scheduler can interpolate at both edges.
            result.controls.push_back({ point["controller"], point["value"], beat * scale, point["curve"] });
        }
    }
    return result;
}

var events(const Phrase& sequence) {
    Array<var> notes, cc;
    const double scale = sequence.tempoBpm / 60;
    for (auto& note : sequence.notes) {
        notes.add(object({ { "pitch", note.pitch }, { "velocity", note.velocity },
                { "beat", note.startSeconds * scale }, { "duration", note.durationSeconds * scale } }));
    }
    for (auto& point : sequence.controls) {
        auto event = object({ { "controller", point.controller }, { "value", point.value },
                { "beat", point.timeSeconds * scale } });
        if (point.curve != 0.) {
            event.getDynamicObject()->setProperty("curve", point.curve);
        }
        cc.add(event);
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

static bool validEvents(Tree clip, bool notes) {
    const auto& lane = clip[notes ? "notes" : "cc"];
    if (!lane.isArray()) {
        return lane.isVoid();
    }
    for (const auto& event : *lane.getArray()) {
        if (!number(event["beat"], 0, 1000000)) {
            return false;
        }
        if (notes) {
            if (!number(event["duration"], 0.0001, 1000000)
                    || !number(event["pitch"], 0, 127, true)
                    || !number(event.getProperty("velocity", 100), 1, 127, true)) {
                return false;
            }
        } else if (!number(event["controller"], 0, 127, true) || !number(event["value"], 0, 127, true)
                || !number(event.getProperty("curve", 0.), -Amaranth::ControlCurve::limit, Amaranth::ControlCurve::limit)
                || (clip.hasProperty("controller") && (int) event["controller"] != laneOf(clip))) {
            return false;
        }
    }
    return true;
}

Result validate(Tree project) {
    if (!project.hasType("project") || (int) project["version"] != 1
            || !number(project["tempo"], 20, 300) || !find(project, "master").hasType("master")
            || !number(project["loopStart"], 0, 1000000) || !number(project["loopEnd"], 0, 1000000)
            || (double) project["loopEnd"] - (double) project["loopStart"] < 0.0625) {
        return Result::fail("Invalid project, tempo or loop range");
    }
    StringArray ids;
    for (auto track : project) {
        if ((!track.hasType("track") && !track.hasType("master"))
                || track.hasType("master") != (track["id"].toString() == "master")
                || !number(track.getProperty("channel", 1), 1, 16, true)
                || !number(track.getProperty("gain", 0), -96, 12)
                || !number(track.getProperty("pan", 0), -1, 1)) {
            return Result::fail("Invalid track or mixer value");
        }
        ids.add(track["id"]);
        std::map<int, Array<Range<double>>> lanes;
        int instruments = 0;
        for (auto child : track) {
            ids.add(child["id"]);
            if (child.hasType("instrument") || child.hasType("effect")) {
                if (child["plugin"].toString().isEmpty() || child.getNumChildren() > 0
                        || (child.hasType("instrument") && (++instruments > 1 || track.hasType("master")))) {
                    return Result::fail("Invalid plugin slot");
                }
                continue;
            }
            if (!child.hasType("clip") || track.hasType("master") || child.getNumChildren() > 0
                    || !number(child["startBeat"], 0, 1000000) || !number(child["lengthBeats"], 0.001, 1000000)
                    || !number(child.getProperty("offset", 0), 0, 1000000)
                    || (child.hasProperty("controller") && (!number(child["controller"], 0, 127, true)
                            || child["notes"].size() > 0))
                    || !validEvents(child, true) || !validEvents(child, false)) {
                return Result::fail("Invalid clip, note or CC point");
            }
            auto range = Range<double>::withStartAndLength(child["startBeat"], child["lengthBeats"]);
            auto& spans = lanes[laneOf(child)];
            for (auto span : spans) {
                // A translated endpoint can differ from its neighbour by a rounding error.
                if (range.getIntersectionWith(span).getLength() > 1.e-9) {
                    return Result::fail("Clips in the same lane cannot overlap");
                }
            }
            spans.add(range);
        }
    }
    const int count = ids.size();
    ids.removeDuplicates(false);
    return ids.contains("") || ids.size() != count ? Result::fail("Missing or duplicate ID") : Result::ok();
}

}
