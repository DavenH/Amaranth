#include "UI/HistoryTimeline.h"

namespace Daw {

using namespace juce;

var HistoryTimeline::Point::request() const {
    if (revision) {
        return object({ { "type", "inspectScore" }, { "revisionId", id } });
    }
    return object({ { "type", "inspectEditScore" }, { "editId", id } });
}

static String operationLabel(const String& operation) {
    if (operation == "resume") {
        return "Reopened project";
    }
    String label;
    for (auto c : operation) {
        if (CharacterFunctions::isUpperCase(c) && !CharacterFunctions::isUpperCase(label.getLastCharacter())) {
            label += " ";
            c = CharacterFunctions::toLowerCase(c);
        }
        label += label.isEmpty() ? CharacterFunctions::toUpperCase(c) : c;
    }
    return label;
}

static Time created(const var& item) {
    return Time::fromISO8601(item["created"].toString());
}

static HistoryTimeline::Point editPoint(const var& item, const String& branch) {
    HistoryTimeline::Point point;
    point.id = item["id"];
    point.branch = branch;
    point.dayCheckpoint = item["operation"].toString() == "dayCheckpoint";
    point.label = operationLabel(item["operation"]);
    point.time = created(item).formatted("%d %b  %H:%M:%S");
    return point;
}

static HistoryTimeline::Point revisionPoint(const var& item, const std::map<String, int>& indices) {
    HistoryTimeline::Point point;
    point.id = item["id"];
    point.branch = item["variation"];
    point.revision = true;
    point.named = item["name"].toString().isNotEmpty();
    point.label = point.named ? item["name"].toString() : "Checkpoint";
    point.time = created(item).formatted("%d %b  %H:%M:%S");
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
    int origin = -1;
    std::map<String, String> snapshots;
    const auto addRevision = [&](const var& item) {
        auto point = revisionPoint(item, indices);
        const auto parent = snapshots.find(item["parent"]);
        const bool copy = !point.named && parent != snapshots.end() && parent->second == item["snapshot"].toString();
        if (!(bool) item["automatic"]) {
            snapshots.emplace(point.id, item["snapshot"]);
            if (copy && point.branch == active) {
                origin = point.parent;
            }
        }
        if ((bool) item["automatic"] || copy) {
            if (point.parent >= 0) {
                indices.emplace(point.id, point.parent);
            }
            return;
        }
        append(std::move(point));
    };

    // Preserve each stream's transaction order. The baseline has no timestamp.
    int v = 0;
    for (int e = 0; e < edits.size(); ++e) {
        const auto time = created(edits[e]);
        while (v < saved.size() && created(saved[v]) < time) {
            addRevision(saved[v++]);
        }
        if (e == 0) {
            append({ journal["baseId"], active, "Start", {}, origin });
        }
        if ((bool) edits[e]["unchanged"]) {
            if (const auto it = indices.find(edits[e]["beforeId"]); it != indices.end()) {
                indices.emplace(edits[e]["id"], it->second);
            }
            continue;
        }
        const String abandoned = edits[e]["abandonedId"];
        if (const auto it = indices.find(abandoned); it != indices.end() && points[it->second].id == abandoned) {
            points[it->second].abandoned = true;
        }
        append(editPoint(edits[e], active));
    }
    while (v < saved.size()) {
        addRevision(saved[v++]);
    }
    if (edits.size() == 0) {
        append({ journal["baseId"], active, "Start", {}, origin });
    }
    assignLanes(active);
}

void HistoryTimeline::assignLanes(const String& active) {
    std::map<String, int> heads;
    int baseline = -1;
    std::map<String, int> rows { { active, 0 } };
    current = -1;
    for (int i = 0; i < (int) points.size(); ++i) {
        auto& point = points[i];
        // Compare a saved version with its previous version. The nearest
        // journal point often contains exactly the score that was saved.
        if (point.revision) {
            point.before = point.parent >= 0 ? point.parent : baseline;
        } else {
            point.before = current;
            if (baseline < 0) {
                baseline = i;
            }
        }
        if (const auto it = heads.find(point.branch); it != heads.end()) {
            point.parent = it->second;
        }
        if (!point.revision) {
            current = i;
        }
        if (point.abandoned) {
            point.lane = lanes++;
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
