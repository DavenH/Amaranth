#include "Project/History.h"

namespace Daw {

using namespace juce;

static String digestOf(const String& text) {
    return SHA256(text.toRawUTF8(), text.getNumBytesAsUTF8()).toHexString();
}

ProjectHistory::ProjectHistory(const File& library, const String& projectId) :
        lineage(projectId)
    ,   index(library.getChildFile(digestOf(projectId)).getChildFile("history"))
    ,   store(index.getParentDirectory())
    ,   recovery(index.getParentDirectory(), true) {}

static constexpr int maximumIndexBytes = 64000000;

static Result readIndex(const File& index, var& saved, String& generation) {
    if (!index.existsAsFile() || index.getSize() > maximumIndexBytes) {
        return Result::fail("Cannot read project history");
    }
    const auto text = index.loadFileAsString();
    generation = digestOf(text);
    const auto json = text.substring(65);
    if (text.substring(64, 65) != "\n" || digestOf(json) != text.substring(0, 64)) {
        return Result::fail("Damaged project history");
    }
    saved = JSON::parse(json);
    if ((int) saved["format"] != 1 || !saved["revisions"].isArray()
            || digestOf(saved["projectId"].toString()) != index.getParentDirectory().getFileName()) {
        return Result::fail("Invalid project history");
    }
    return Result::ok();
}

var ProjectHistory::list(const File& library) {
    Array<var> projects;
    int unavailable = 0;
    for (const auto& folder : library.findChildFiles(File::findDirectories, false)) {
        const auto file = folder.getChildFile("history");
        if (!file.existsAsFile()) {
            continue;
        }
        var saved;
        String generation;
        if (readIndex(file, saved, generation).failed() || saved["revisions"].size() == 0) {
            ++unavailable;
            continue;
        }
        const auto active = saved.getProperty("active", saved["revisions"].getArray()->getLast());
        projects.add(object({ { "projectId", saved["projectId"] }, { "name", saved["projectName"] },
                { "created", saved.getProperty("updated", active["created"]) },
                { "automatic", (bool) active["automatic"] }, { "retainedSlots", active["retainedSlots"] },
                { "missingSlots", active["missingSlots"] },
                { "variation", active["variation"] }, { "revisionId", active["id"] } }));
    }
    std::sort(projects.begin(), projects.end(), [](const var& a, const var& b) {
        return a["created"].toString() > b["created"].toString();
    });
    return object({ { "projects", projects }, { "unavailable", unavailable } });
}

Result ProjectHistory::refresh() {
    records.clear();
    heads.clear();
    generation.clear();
    activeId.clear();
    if (!index.exists()) {
        return Result::ok();
    }
    var saved;
    if (auto result = readIndex(index, saved, generation); result.failed()) {
        return result;
    }
    activeId = saved["active"]["id"].toString();
    records = *saved["revisions"].getArray();
    for (const auto& revision : records) {
        if (!(bool) revision["automatic"]) {
            heads[revision["variation"].toString()] = revision;
        }
    }
    return Result::ok();
}

Result ProjectHistory::publish(const var& active, const String& projectName) {
    auto document = object({ { "format", 1 }, { "projectId", lineage },
            { "projectName", projectName }, { "active", active },
            { "updated", Time::getCurrentTime().toISO8601(true) }, { "revisions", records } });
    const auto json = JSON::toString(document, true);
    const auto text = digestOf(json) + "\n" + json;
    if (text.getNumBytesAsUTF8() > maximumIndexBytes) {
        return Result::fail("History index exceeds size limit");
    }
    // File locks may be process-scoped. Serialize the local recovery and command writers too.
    static CriticalSection publishing;
    const ScopedLock local(publishing);
    InterProcessLock lock("Strata-" + digestOf(lineage));
    if (!lock.enter(0)) {
        return Result::fail("Project history is busy");
    }
    const ScopeGuard release { [&] { lock.exit(); } };
    if (index.exists() != generation.isNotEmpty()
            || (index.exists() && (index.getSize() > maximumIndexBytes || digestOf(index.loadFileAsString()) != generation))) {
        return Result::fail("Project history changed in another session");
    }
    TemporaryFile temp(index);
    if (!temp.getFile().appendData(text.toRawUTF8(), text.getNumBytesAsUTF8())
            || temp.getFile().loadFileAsString() != text || !temp.overwriteTargetFileWithTemporary()) {
        return Result::fail("Cannot publish project history");
    }
    generation = digestOf(text);
    activeId = active["id"].toString();
    return Result::ok();
}

var ProjectHistory::inspect(const String& active) const {
    Array<var> variations;
    for (const auto& [name, revision] : heads) {
        variations.add(object({ { "name", name }, { "head", revision["id"] } }));
    }
    return object({ { "active", active }, { "variations", variations }, { "revisions", records } });
}

var ProjectHistory::head(const String& variation) const {
    const auto it = heads.find(variation);
    return it == heads.end() ? var() : it->second;
}

var ProjectHistory::findRevision(const String& id) const {
    for (const auto& revision : records) {
        if (revision["id"] == id) {
            return revision;
        }
    }
    return {};
}

String ProjectHistory::nextName() const {
    for (int i = 1;; ++i) {
        const auto candidate = "Variation " + String(i);
        if (head(candidate).isVoid()) {
            return candidate;
        }
    }
}

var ProjectHistory::append(const String& variation, const String& snapshot, const String& name, const String& source) {
    auto parent = head(variation)["id"].toString();
    if (parent.isEmpty()) {
        parent = source;
    }
    auto revision = object({ { "id", Uuid().toString() }, { "parent", parent }, { "source", source },
            { "variation", variation }, { "name", name }, { "snapshot", snapshot },
            { "created", Time::getCurrentTime().toISO8601(true) } });
    records.add(revision);
    heads[variation] = revision;
    return revision;
}

Result ProjectHistory::checkpoint(Tree project, const String& selection, const String& variation,
        const String& name, var& revision) {
    if (project["projectId"] != lineage) {
        return Result::fail("Cannot checkpoint a different project");
    }
    String snapshot;
    if (auto result = store.capture(project, selection, snapshot); result.failed()) {
        return result;
    }
    revision = head(variation);
    if (name.isNotEmpty() || snapshot != revision["snapshot"].toString()) {
        revision = append(variation, snapshot, name, {});
    }
    return Result::ok();
}

const RevisionStore& ProjectHistory::storage(const var& revision) const {
    return revision.hasProperty("recoveryObjects") ? recovery : store;
}

void ProjectHistory::trimAutomatic(int64 budget) {
    std::set<String> sources, counted;
    int recent = 0;
    for (int i = records.size(); --i >= 0;) {
        const auto& revision = records.getReference(i);
        if (!(bool) revision["automatic"]) {
            sources.insert(revision["source"].toString());
            continue;
        }
        if (sources.count(revision["id"].toString())) {
            continue;
        }
        if (const auto* objects = revision["recoveryObjects"].getArray()) {
            for (const auto& digest : *objects) {
                if (counted.insert(digest.toString()).second) {
                    budget -= recovery.objectBytes(digest);
                }
            }
        }
        // Always keep the newest complete recovery, even for a single oversized patch.
        ++recent;
        if (recent > automaticLimit || (recent > 1 && budget < 0)) {
            records.remove(i);
        }
    }
}

static var recoveryPoint(const RevisionStore::Capture& capture, const StringArray& unavailable,
        const String& snapshot, const StringArray& objects, const String& parent) {
    StringArray retained, missing;
    for (const auto& id : unavailable) {
        (capture.score.pluginStates().count(id) ? retained : missing).add(id);
    }
    return object({ { "id", Uuid().toString() }, { "parent", parent },
            { "variation", capture.variation }, { "name", "" }, { "snapshot", snapshot }, { "automatic", true },
            { "recoveryObjects", objects }, { "retainedSlots", retained }, { "missingSlots", missing },
            { "created", Time::getCurrentTime().toISO8601(true) } });
}

Result ProjectHistory::writeRecovery(const RevisionStore::Capture& capture, const StringArray& unavailable, int64 budget) {
    if (capture.projectId != lineage) {
        return Result::fail("Cannot protect another project");
    }
    // Serialize automatic writers through collection, publication and cleanup.
    // Manual history can still advance and invalidate this generation.
    InterProcessLock lock("Strata-auto-" + digestOf(lineage));
    if (!lock.enter(0)) {
        return Result::fail("Automatic recovery is busy");
    }
    const ScopeGuard release { [&] { lock.exit(); } };
    String snapshot;
    StringArray objects;
    if (auto result = recovery.write(capture, snapshot, objects); result.failed()) {
        return result;
    }
    const auto point = recoveryPoint(capture, unavailable, snapshot, objects, head(capture.variation)["id"]);
    if (!records.isEmpty()) {
        const auto& last = records.getLast();
        if (last["id"] == activeId && (bool) last["automatic"] && last["snapshot"] == snapshot
                && last["variation"] == capture.variation && last["retainedSlots"] == point["retainedSlots"]
                && last["missingSlots"] == point["missingSlots"]) {
            return Result::ok();
        }
    }
    records.add(point);
    trimAutomatic(budget);
    if (auto result = publish(point, capture.name); result.failed()) {
        return result;
    }
    pruneRecoveryObjects();
    return Result::ok();
}

void ProjectHistory::pruneRecoveryObjects() const {
    std::set<String> retained;
    for (const auto& revision : records) {
        if (const auto* files = revision["recoveryObjects"].getArray()) {
            for (const auto& file : *files) {
                retained.insert(file.toString());
            }
        }
    }
    recovery.pruneAutomatic(retained);
}

Result ProjectHistory::score(const String& revisionId, var& document) const {
    const auto revision = findRevision(revisionId);
    if (revision.isVoid()) {
        return Result::fail("Unknown project version");
    }
    if (auto result = storage(revision).manifest(revision["snapshot"], document); result.failed()) {
        return result;
    }
    return document["projectId"] == lineage ? Result::ok() : Result::fail("Unrelated project version");
}

Result ProjectHistory::recall(const var& revision, Tree& project) const {
    Tree candidate;
    if (auto result = storage(revision).read(revision["snapshot"], candidate); result.failed()) {
        return result;
    }
    if (candidate["projectId"] != lineage) {
        return Result::fail("Version belongs to a different project");
    }
    project = candidate;
    return Result::ok();
}

var ProjectHistory::advance(const String& variation, const var& revision) {
    auto next = append(variation, revision["snapshot"], {}, revision["id"]);
    if (revision.hasProperty("recoveryObjects")) {
        for (auto key : { "recoveryObjects", "retainedSlots", "missingSlots" }) {
            next.getDynamicObject()->setProperty(key, revision[key]);
        }
    }
    return next;
}

}
