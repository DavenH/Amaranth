#include <unordered_map>
#include <unordered_set>

#include "Project/MidiLineage.h"

namespace Daw {

using namespace juce;

namespace {

using Index = std::unordered_map<String, var>;
using Path = std::vector<var>;

Path lineage(const Index& index, String id) {
    Path path;
    std::unordered_set<String> seen;
    while (id.isNotEmpty()) {
        const auto it = index.find(id);
        if (it == index.end() || !seen.insert(id).second) {
            throw String("Incomplete MIDI ancestry. Choose an explicit starting point.");
        }
        const auto& record = it->second;
        path.push_back(record);
        // A branch created from an edit records the displaced checkpoint as parent.
        // That checkpoint is not necessarily the musical basis of the fork.
        if (record.hasProperty("sourceEdit")) {
            break;
        }
        id = record["parent"].toString();
    }
    return path;
}

bool applies(const var& receipt, Tree clip) {
    if (receipt["mode"].toString() != "merge" || receipt["trackId"] != clip.getParent()["id"]) {
        return false;
    }
    const auto* linked = receipt["placements"].getArray();
    return linked && linked->contains(clip["id"]);
}

}

MidiLineage MidiLineage::trace(const var& revisions, const String& destination, const String& source, Tree clip) {
    Index index;
    for (int i = 0; i < revisions.size(); ++i) {
        const auto& revision = revisions[i];
        if (!index.emplace(revision["id"].toString(), revision).second) {
            throw String("Ambiguous MIDI ancestry");
        }
    }
    const auto local = lineage(index, destination);
    const auto incoming = lineage(index, source);
    if (local.empty() || incoming.empty() || local.front()["variation"] == incoming.front()["variation"]) {
        throw String("Choose a starting point for this MIDI change");
    }

    std::unordered_set<String> ancestors, sources;
    for (const auto& revision : local) {
        ancestors.insert(revision["id"]);
    }
    MidiLineage result;
    for (const auto& revision : incoming) {
        const String id = revision["id"];
        if (ancestors.count(id)) {
            result.ancestor = id;
            break;
        }
        sources.insert(id);
    }
    if (result.ancestor.isEmpty()) {
        throw String("No common version. Choose an explicit starting point.");
    }

    // Advance only fields consumed from this source path, in destination commit order.
    for (auto it = local.rbegin(); it != local.rend(); ++it) {
        const auto& receipt = (*it)["midiTransfer"];
        if (sources.count(receipt["to"]["revisionId"].toString()) && applies(receipt, clip)) {
            if (const auto* fields = receipt["accepted"].getArray()) {
                result.accepted.addArray(*fields);
            }
        }
    }
    return result;
}

}
