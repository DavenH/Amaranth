#include "Project/JournalFile.h"
#include "Project/HistoryFile.h"

namespace Daw {

using namespace juce;

static constexpr int maximumJournalBytes = 2 * ProjectSnapshot::manifestLimit + (int) EditJournal::budget;

File JournalFile::path(const File& library, const String& projectId, const String& variation) {
    return HistoryFile::directory(library, projectId).getChildFile("edits").getChildFile(HistoryFile::digest(variation));
}

JournalFile::JournalFile(const File& library, Tree project, EditJournal& journal) :
        file(path(library, project["projectId"], project.getProperty("variation", "Main"))) {
    savedId = journal.tip();
    if (!file.exists()) {
        return;
    }
    var data;
    const auto read = HistoryFile::read(file, data, generation, maximumJournalBytes);
    if (read.failed() || !decode(data, journal)) {
        damaged = true;
        failure = "Cannot read edit history. The local journal has been left untouched.";
        journal.reset(project);
        return;
    }
    savedId = journal.tip();
    journal.resume(project);
}

Result JournalFile::exportTo(const File& library, const File& destination, const String& variation,
        const EditJournal& current) {
    const String id = current.base["projectId"];
    var document;
    if (variation == current.base.getProperty("variation", "Main").toString()) {
        document = encode(current);
    } else {
        const auto source = path(library, id, variation);
        if (!source.exists()) {
            return Result::ok();
        }
        EditJournal checking(Tree("project", { { "projectId", id }, { "variation", variation } }));
        String generation;
        if (source.isSymbolicLink() || HistoryFile::read(source, document, generation, maximumJournalBytes).failed()
                || !decode(document, checking)) {
            return Result::fail("Cannot export edit history for " + variation);
        }
    }
    String generation;
    return HistoryFile::publish(path(destination, id, variation), document, generation, maximumJournalBytes);
}

String JournalFile::error() const {
    const ScopedLock guard(lock);
    return failure;
}

void JournalFile::save(const EditJournal& journal, ThreadPool* writer) {
    uint64 ticket;
    {
        const ScopedLock guard(lock);
        if (damaged || savedId == journal.tip()) {
            return;
        }
        ticket = ++sequence;
    }
    if (writer) {
        writer->addJob([self = shared_from_this(), snapshot = encode(journal), id = journal.tip(), ticket] {
            self->write(snapshot, id, ticket);
        });
    } else {
        write(encode(journal), journal.tip(), ticket);
    }
}

void JournalFile::write(const var& document, const String& tip, uint64 ticket) {
    const ScopedLock guard(lock);
    // A save, switch or shutdown may have already protected a more recent edit.
    if (ticket != sequence) {
        return;
    }
    const auto result = HistoryFile::publish(file, document, generation, maximumJournalBytes);
    failure = result.getErrorMessage();
    if (result.wasOk()) {
        savedId = tip;
    }
}

var JournalFile::encode(const EditJournal& journal) {
    auto data = journal.inspect();
    auto* out = data.getDynamicObject();
    out->setProperty("format", 1);
    out->setProperty("base", EditJournal::copyNodes(journal.base));
    int i = 0;
    for (const auto& entry : journal.entries) {
        auto* item = data["entries"][i++].getDynamicObject();
        item->removeProperty("targetId");
        if (entry.plugin.isObject()) {
            item->setProperty("pluginEdit", entry.plugin);
        }
        if (entry.frame.isObject()) {
            item->setProperty("frame", entry.frame);
            continue;
        }
        Array<var> changes;
        const Array<var>* last = nullptr;
        for (const auto& change : entry.changes) {
            Array<var> path;
            for (int index : change.path) {
                path.add(index);
            }
            auto delta = object({ { "kind", (int) change.kind }, { "path", path }, { "key", change.key.toString() },
                    { "index", change.index }, { "destination", change.destination } });
            const auto* array = change.value.getArray();
            if (array && array == last) {
                delta.getDynamicObject()->setProperty("linked", true);
            } else {
                delta.getDynamicObject()->setProperty("value", change.value);
            }
            last = array;
            changes.add(delta);
        }
        item->setProperty("changes", changes);
    }
    return data;
}

static bool validNode(const var& node, int depth) {
    if (!node.getDynamicObject() || node["kind"].toString().isEmpty() || depth > 2
            || node.hasProperty("state") || node.hasProperty("decodedAudio")) {
        return false;
    }
    if (auto* children = node["children"].getArray()) {
        for (const auto& child : *children) {
            if (!validNode(child, depth + 1)) {
                return false;
            }
        }
        return true;
    }
    return !node.hasProperty("children");
}

bool JournalFile::decodeChange(const var& data, Change& change) {
    const auto* path = data["path"].getArray();
    if (!path || path->size() > 2 || !data["kind"].isInt()
            || !isPositiveAndNotGreaterThan((int) data["kind"], (int) Change::Kind::Move)) {
        return false;
    }
    for (const auto& part : *path) {
        if (!part.isInt() || (int) part < 0) {
            return false;
        }
        change.path.push_back(part);
    }
    change.kind = (Change::Kind) (int) data["kind"];
    change.index = data["index"];
    change.destination = data["destination"];
    if (change.kind == Change::Kind::Set || change.kind == Change::Kind::Erase) {
        const String key = data["key"];
        if (key.isEmpty() || key == "kind" || key == "children" || key == "projectId" || key == "variation") {
            return false;
        }
        change.key = Identifier(key);
        return isScoreProperty(change.key);
    }
    return change.kind != Change::Kind::Insert || validNode(change.value, path->size() + 1);
}

bool JournalFile::decode(const var& data, EditJournal& journal) {
    const auto* entries = data["entries"].getArray();
    const auto validFrame = [&](const var& frame) {
        return frame["kind"].toString() == "project" && frame["projectId"] == data["projectId"]
                && frame.getProperty("variation", "Main") == data["variation"] && validNode(frame, 0);
    };
    if ((int) data["format"] != 1 || !entries || data["baseId"].toString().isEmpty()
            || data["projectId"] != journal.base["projectId"]
            || data["variation"] != journal.base.getProperty("variation", "Main") || !validFrame(data["base"])) {
        return false;
    }
    journal.base = data["base"];
    journal.baseId = data["baseId"].toString();
    std::set<String> ids { journal.baseId };
    auto checking = EditJournal::copyNodes(journal.base);
    for (const auto& item : *entries) {
        EditJournal::Entry entry;
        entry.id = item["id"].toString();
        entry.operation = item["operation"].toString();
        entry.label = item["label"].toString();
        entry.plugin = item["pluginEdit"];
        entry.created = item["created"].toString();
        entry.abandoned = item["abandonedId"].toString();
        entry.resumedFrom = item["resumedFrom"].toString();
        if (entry.id.isEmpty() || !ids.insert(entry.id).second || item["beforeId"] != journal.tip()
                || entry.operation.isEmpty() || entry.created.length() < 10) {
            return false;
        }
        if ((bool) item["keyframe"]) {
            entry.frame = item["frame"];
            if (!validFrame(entry.frame)) {
                return false;
            }
            checking = EditJournal::copyNodes(entry.frame);
            journal.sinceFrame = journal.deltaBytes = 0;
        } else {
            const auto* changes = item["changes"].getArray();
            if (!changes || changes->isEmpty() || ++journal.sinceFrame >= EditJournal::interval) {
                return false;
            }
            for (const auto& delta : *changes) {
                Change change;
                if ((bool) delta["linked"]) {
                    if (entry.changes.empty() || !entry.changes.back().value.isArray()) {
                        return false;
                    }
                    change.value = entry.changes.back().value;
                } else {
                    change.value = delta["value"];
                }
                if (!decodeChange(delta, change) || !change.apply(checking)) {
                    return false;
                }
                entry.changes.push_back(std::move(change));
            }
        }
        entry.bytes = EditJournal::cost(entry);
        if (!entry.frame.isObject()) {
            journal.deltaBytes += entry.bytes;
        }
        journal.bytes += entry.bytes;
        journal.entries.push_back(std::move(entry));
    }
    journal.trim();
    const auto navigation = journal.cursor();
    journal.undoDepth = navigation.redo.size();
    if (journal.undoDepth) {
        journal.undoneTip = navigation.redo.front().after;
    }
    return true;
}

}
