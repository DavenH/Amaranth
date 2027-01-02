#include "Project/Connection.h"
#include "Project/EditJournal.h"
#include "UI/HistoryChange.h"
#include "UI/HistoryTimeline.h"

namespace Daw {

using namespace juce;

String HistoryTimeline::Point::description() const {
    return named ? "Version " + label : label;
}

String HistoryTimeline::Point::caption() const {
    if (fork) {
        return "Create variation";
    }
    if (revision || dayCheckpoint) {
        return "Checkpoint";
    }
    return action.isNotEmpty() ? action : "Start score";
}

String HistoryTimeline::Point::changeFrom(const Point& start) const {
    if (this != &start && mixedRun) {
        return {};
    }
    if (start.original.isEmpty() || edited.isEmpty()) {
        return start.original + edited;
    }
    const auto unit = plugin.isObject() ? String() : edited.fromLastOccurrenceOf(" ", true, false);
    const auto first = unit.startsWithChar(' ') && start.original.endsWith(unit)
            ? start.original.dropLastCharacters(unit.length()) : start.original;
    return first + String::fromUTF8(" → ") + edited;
}

var HistoryTimeline::Point::request(String operation) const {
    if (operation.isEmpty()) {
        operation = revision ? "inspectScore" : "inspectEditScore";
    }
    return object({ { "type", operation }, { revision ? "revisionId" : "editId", id } });
}

String HistoryTimeline::age(Time created, Time now) {
    if (created == Time()) {
        return {};
    }
    const auto minutes = (now - created).inMilliseconds() / 60000;
    if (minutes < 1) {
        return "Just now";
    }
    if (minutes < 60) {
        return String(minutes) + " min ago";
    }
    if (minutes < 1440) {
        return String(minutes / 60) + " hr ago";
    }
    return created.getMonthName(true) + " " + String(created.getDayOfMonth());
}

static Time created(const var& item) {
    return Time::fromISO8601(item["created"].toString());
}

static Icon editIcon(const var& item) {
    const String op = item["operation"];
    const String key = item["property"];
    if (op == "resume") {
        return Icon::RestorePoint;
    }
    if (op == "moveClip" || (op == "batch" && key == "startBeat")) {
        return Icon::MoveClip;
    }
    if (op == "setMute" || key == "mute") {
        return Icon::Mute;
    }
    if (op == "setSolo" || key == "solo") {
        return Icon::Solo;
    }
    if (op == "bypassEffect" || key == "bypass") {
        return Icon::Power;
    }
    if (op == "setTrackGain" || key == "gain") {
        return Icon::Knob;
    }
    if (op == "setConnection") {
        for (auto control : Connection::controls) {
            if (key == control.key) {
                return Icon::Knob;
            }
        }
    }
    if (op == "setNotes" || op == "editNotes" || key == "notes") {
        return Icon::Keys;
    }
    if (op == "setCCLane" || op == "editCCPoints" || key == "cc") {
        return Icon::Controllers;
    }
    if (op == "setPitchOffset" || op == "setPan" || op == "setSwing" || op == "setHumanize"
            || key == "pitchOffset" || key == "pan" || key == "swing" || key == "humanize") {
        return Icon::Slider;
    }
    return Icon::Edit;
}

static void describeNotes(HistoryTimeline::Point& point, const var& change) {
    const String field = change["field"];
    const int count = change["count"];
    point.kind = "Clip";
    point.event = change["event"];
    if (field == "pitchCurve") {
        point.action = count == 1 ? "Edit pitch curve" : "Edit pitch curves";
    } else if (field == "add" || field == "remove") {
        point.action = String(field == "add" ? "Add note" : "Remove note") + (count == 1 ? "" : "s");
    } else {
        point.action = field == "pitch" ? "Edit note pitch" : field == "velocity" ? "Set velocity" : "Edit notes";
    }
    const auto value = [&](const var& number) -> String {
        if (number.isVoid()) {
            return {};
        }
        return field == "velocity" ? number.toString() : MidiMessage::getMidiNoteName(number, true, true, 3);
    };
    point.original = value(change["before"]);
    point.edited = count > 1 ? String(count) + " notes" : value(change["after"]);
    if (count == 1 && field.isEmpty()) {
        point.edited = "1 note";
    }
}

static HistoryTimeline::Point editPoint(const var& item, const String& branch) {
    HistoryTimeline::Point point;
    point.id = item["id"];
    point.branch = branch;
    point.dayCheckpoint = item["operation"].toString() == "dayCheckpoint";
    if (!point.dayCheckpoint) {
        point.icon = editIcon(item);
    }
    const String op = item["operation"];
    if (op == "undo" || op == "redo") {
        // The original edge predates the retained journal.
        point.icon.reset();
        point.label = "Retained score";
        point.action = "Load score";
        point.created = created(item);
        return point;
    }
    if (!point.dayCheckpoint && op != "resume") {
        point.element = item["elementId"];
        point.property = item["property"];
        point.subject = item["subject"];
        if (item.hasProperty("edited")) {
            point.original = HistoryChange::summary(point.property, item["original"]);
            point.edited = HistoryChange::summary(point.property, item["edited"]);
        }
    }
    point.label = item.getProperty("label", EditJournal::describeOperation(op)).toString();
    point.action = op == "resume" ? "Load score" : op == "batch" ? "Edit score" : EditJournal::describeOperation(op);
    if (op == "setConnection") {
        for (const auto& control : Connection::controls) {
            if (point.property == control.key) {
                point.action = "Set " + String(control.label).toLowerCase();
                break;
            }
        }
    }
    const String kind = item["objectKind"];
    point.kind = kind == "project" ? "Score" : kind.substring(0, 1).toUpperCase() + kind.substring(1);
    if (kind == "kitSample") {
        point.kind = "Sample";
    }
    if (point.property == "notes") {
        describeNotes(point, item["noteChange"]);
    } else if (point.subject.isNotEmpty() && item.hasProperty("edited")) {
        if (point.property == "gain") {
            const bool lower = (double) item["edited"] < (double) item["original"];
            point.action = lower ? "Lower gain" : "Raise gain";
            point.label = (lower ? "Lowered " : "Raised ") + point.subject + " gain";
        } else if (point.property == "solo") {
            point.action = (bool) item["edited"] ? "Solo track" : "Unsolo track";
            point.label = ((bool) item["edited"] ? "Soloed " : "Unsoloed ") + point.subject;
        } else if (point.property == "mute") {
            point.action = (bool) item["edited"] ? "Mute track" : "Unmute track";
            point.label = ((bool) item["edited"] ? "Muted " : "Unmuted ") + point.subject;
        } else if (point.property == "pan") {
            point.action = "Set pan";
            point.label = "Panned " + point.subject;
        }
    }
    point.plugin = item["pluginReview"];
    if (point.plugin.isObject()) {
        point.subject = point.plugin["subject"];
        point.kind = "Plug-in";
        point.action = "Edit settings";
        point.label = point.plugin["setting"];
        const auto& controls = point.plugin["parameters"];
        if (point.plugin["preset"].toString().isNotEmpty()) {
            point.original = point.plugin["previousPreset"];
            point.edited = point.plugin["preset"];
            point.label = "Loaded " + point.edited;
            point.action = "Load preset";
        } else if (controls.size() == 1) {
            point.original = controls[0]["original"];
            point.edited = controls[0]["edited"];
            point.label = controls[0]["name"];
            point.action = "Set " + point.label;
        }
    }
    point.created = created(item);
    return point;
}

static HistoryTimeline::Point revisionPoint(const var& item, const std::map<String, int>& indices) {
    HistoryTimeline::Point point;
    point.id = item["id"];
    point.branch = item["variation"];
    point.revision = true;
    point.named = item["name"].toString().isNotEmpty();
    point.label = point.named ? item["name"].toString() : "Checkpoint";
    if (point.named) {
        point.kind = "Version";
        point.subject = point.label;
    }
    point.created = created(item);
    for (auto key : { "sourceEdit", "parent" }) {
        if (const auto it = indices.find(item[key]); it != indices.end()) {
            point.parent = it->second;
            break;
        }
    }
    return point;
}

HistoryTimeline::HistoryTimeline(const var& journal, const var& versions) {
    const String active = journal["variation"];
    const auto& edits = journal["entries"];
    const auto& saved = versions["revisions"];
    std::map<String, int> indices;
    points.reserve(1 + edits.size() + saved.size());
    const auto append = [&](Point point) {
        indices.emplace(point.id, (int) points.size());
        points.push_back(std::move(point));
    };

    // Recovery writes protect edits already in the journal. Preserve the
    // parent of a hidden point for branches referencing it.
    const String base = journal["baseId"];
    std::map<String, String> snapshots;
    const auto addRevision = [&](const var& item) {
        auto point = revisionPoint(item, indices);
        const auto parent = snapshots.find(item["parent"]);
        point.fork = point.parent >= 0 && points[point.parent].branch != point.branch;
        const bool copy = !point.named && !point.fork && parent != snapshots.end()
                && parent->second == item["snapshot"].toString();
        if ((bool) item["automatic"] || copy) {
            if (point.parent >= 0) {
                indices.emplace(point.id, point.parent);
            }
            return;
        }
        snapshots.emplace(point.id, item["snapshot"]);
        if (point.fork) {
            point.label = "From " + points[point.parent].branch;
            point.kind = "Path";
            point.subject = point.branch;
            // The new variation and its first journal baseline are one location.
            if (point.branch == active && !indices.count(base)) {
                indices.emplace(point.id, (int) points.size());
                point.id = base;
                point.revision = false;
            }
        }
        append(std::move(point));
    };

    // A variation may be created and edited in one millisecond. Its source
    // and fork must appear before the journal, even on a timestamp tie.
    int fork = -1;
    for (int i = 0; i < saved.size(); ++i) {
        if (saved[i]["variation"] == active && !(bool) saved[i]["automatic"]) {
            if (saved[i]["source"].toString().isNotEmpty()) {
                fork = i;
            }
            break;
        }
    }
    int v = 0;
    std::vector<std::pair<int, int>> branches;
    for (int e = 0; e < edits.size(); ++e) {
        const auto time = created(edits[e]);
        while (v < saved.size() && (v <= fork || created(saved[v]) < time)) {
            addRevision(saved[v++]);
        }
        if (e == 0) {
            if (!indices.count(base)) {
                append({ base, active, "Start" });
            }
            current = indices.at(base);
        }
        const auto& item = edits[e];
        // Travel records remain addressable for older version references,
        // but resolve to the authored point instead of adding a row.
        if (const auto target = indices.find(item["targetId"]); target != indices.end()) {
            current = target->second;
            indices.emplace(item["id"], current);
            continue;
        }
        if ((bool) item["unchanged"]) {
            indices.emplace(item["id"], current);
            continue;
        }
        auto point = editPoint(item, active);
        point.before = current;
        if (const auto it = indices.find(item["abandonedId"]); it != indices.end()) {
            auto& tip = points[it->second];
            if (item["operation"] != "resume" && it->second != current) {
                branches.emplace_back(it->second, current);
                tip.retainedLabel = "Undone edit " + String((int) branches.size());
                point.parent = current;
            } else if (item["operation"] == "resume" && tip.id != base) {
                tip.priorScore = true;
                tip.retainedLabel = "Prior score " + String(++priorScores);
            }
        }
        current = (int) points.size();
        append(std::move(point));
    }
    while (v < saved.size()) {
        addRevision(saved[v++]);
    }
    if (!indices.count(base)) {
        append({ base, active, "Start" });
    }
    if (edits.size() == 0) {
        current = indices.at(base);
    }
    assignLanes(active);
    // Keep every edit past the fork on the same retained lane.
    for (const auto& [tip, root] : branches) {
        for (int i = tip; i > root; i = points[i].before) {
            points[i].lane = points[tip].lane;
        }
    }
    // Number optional lanes last so hiding them keeps named variations compact.
    for (auto& point : points) {
        if (point.priorScore) {
            point.lane = lanes++;
        }
    }
    groupEdits();
}

// A run ends at a branch source so its outgoing edge always has a visible
// origin. All indices and requests continue to identify real journal edits.
void HistoryTimeline::groupEdits() {
    std::vector<bool> boundary(points.size());
    for (const auto& point : points) {
        if (point.parent >= 0 && (point.fork || point.retainedLabel.isNotEmpty())) {
            boundary[point.parent] = true;
        }
    }
    const int count = (int) points.size();
    for (int first = 0, end = 0; first < count; first = end) {
        const auto& start = points[first];
        end = first + 1;
        if (start.element.isEmpty() || start.property.isEmpty()) {
            continue;
        }
        while (end < count && !boundary[end - 1] && points[end].parent == end - 1
                && points[end].lane == start.lane && points[end].element == start.element
                && points[end].property == start.property) {
            ++end;
        }
        if (end - first >= 4) {
            for (int i = first; i < end; ++i) {
                points[i].run = { first, end };
                if (start.property == "notes" && (start.event.isEmpty() || points[i].event != start.event
                        || points[i].action != start.action)) {
                    points[end - 1].mixedRun = true;
                }
            }
        }
    }
}

void HistoryTimeline::assignLanes(const String& active) {
    std::map<String, int> heads;
    int baseline = -1;
    std::map<String, int> rows { { active, 0 } };
    for (int i = 0; i < (int) points.size(); ++i) {
        auto& point = points[i];
        // Compare a saved version with its previous version. The nearest
        // journal point often contains exactly the score that was saved.
        if (point.revision || point.fork) {
            point.before = point.parent >= 0 ? point.parent : baseline;
        }
        if (const auto it = heads.find(point.branch); it != heads.end()
                && (point.parent < 0 || point.revision || point.fork)) {
            point.parent = it->second;
        }
        if (!point.revision && baseline < 0) {
            baseline = i;
        }
        if (point.retainedLabel.isNotEmpty()) {
            if (!point.priorScore) {
                point.lane = lanes++;
            }
            point.end = true;
            continue;
        }
        const auto [row, added] = rows.emplace(point.branch, lanes);
        if (added) {
            ++lanes;
        }
        point.lane = row->second;
        heads[point.branch] = i;
    }
    for (const auto& [branch, tip] : heads) {
        points[tip].end = true;
    }
}

}
