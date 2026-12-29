#include "Project/History.h"

namespace Daw {

using namespace juce;

static String digestOf(const String& text) {
    return SHA256(text.toRawUTF8(), text.getNumBytesAsUTF8()).toHexString();
}

ProjectHistory::ProjectHistory(const File& library, const String& projectId) :
        lineage(projectId)
    ,   index(library.getChildFile(digestOf(projectId)).getChildFile("history"))
    ,   store(index.getParentDirectory()) {}

static constexpr int maximumIndexBytes = 64000000;

Result ProjectHistory::refresh() {
    records.clear();
    heads.clear();
    generation.clear();
    if (!index.exists()) {
        return Result::ok();
    }
    if (!index.existsAsFile() || index.getSize() > maximumIndexBytes) {
        return Result::fail("Cannot read project history");
    }
    const auto text = index.loadFileAsString();
    generation = digestOf(text);
    const auto json = text.substring(65);
    if (text.substring(64, 65) != "\n" || digestOf(json) != text.substring(0, 64)) {
        return Result::fail("Damaged project history");
    }
    const auto saved = JSON::parse(json);
    if ((int) saved["format"] != 1 || saved["projectId"] != lineage || !saved["revisions"].isArray()) {
        return Result::fail("Invalid project history");
    }
    records = *saved["revisions"].getArray();
    for (const auto& revision : records) {
        heads[revision["variation"].toString()] = revision;
    }
    return Result::ok();
}

Result ProjectHistory::publish() {
    auto document = object({ { "format", 1 }, { "projectId", lineage }, { "revisions", records } });
    const auto json = JSON::toString(document, true);
    const auto text = digestOf(json) + "\n" + json;
    if (text.getNumBytesAsUTF8() > maximumIndexBytes) {
        return Result::fail("History index exceeds size limit");
    }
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

Result ProjectHistory::recall(const var& revision, Tree& project) const {
    Tree candidate;
    if (auto result = store.read(revision["snapshot"], candidate); result.failed()) {
        return result;
    }
    if (candidate["projectId"] != lineage) {
        return Result::fail("Version belongs to a different project");
    }
    project = candidate;
    return Result::ok();
}

var ProjectHistory::advance(const String& variation, const var& revision) {
    return append(variation, revision["snapshot"], {}, revision["id"]);
}

}
