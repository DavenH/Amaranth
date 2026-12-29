#include <algorithm>

#include "Project/EditJournal.h"

namespace Daw {

using namespace juce;

EditJournal::EditJournal(Tree project, size_t byteBudget) : byteLimit(byteBudget) {
    reset(project);
}

void EditJournal::reset(Tree project) {
    entries.clear();
    bytes = 0;
    base = describe(project).clone();
    baseId = Uuid().toString();
}

EditJournal::Transaction::Transaction(Tree root) : project(root) {
    project.addListener(this);
}

EditJournal::Transaction::~Transaction() {
    project.removeListener(this);
}

// Positions address the tree immediately before each mutation, never a later revision.
std::vector<int> EditJournal::Transaction::path(Tree node) const {
    std::vector<int> result;
    while (node != project) {
        auto parent = node.getParent();
        result.push_back(parent.indexOf(node));
        node = parent;
    }
    std::reverse(result.begin(), result.end());
    return result;
}

void EditJournal::Transaction::valueTreePropertyChanged(Tree& node, const Identifier& key) {
    if (!isScoreProperty(key)) {
        return;
    }
    const auto kind = node.hasProperty(key) ? Change::Kind::Set : Change::Kind::Erase;
    const auto& source = node[key];
    // replaceLane publishes the same immutable event array to every linked placement.
    if (source.isArray() && source.getArray() != lastArray.getArray()) {
        lastArray = source;
        frozenArray = source.clone();
    }
    changes.push_back({ kind, path(node), key, source.isArray() ? frozenArray : source.clone() });
}

void EditJournal::Transaction::valueTreeChildAdded(Tree& parent, Tree& child) {
    changes.push_back({ Change::Kind::Insert, path(parent), {}, describe(child).clone(), parent.indexOf(child) });
}

void EditJournal::Transaction::valueTreeChildRemoved(Tree& parent, Tree&, int index) {
    changes.push_back({ Change::Kind::Remove, path(parent), {}, {}, index });
}

void EditJournal::Transaction::valueTreeChildOrderChanged(Tree& parent, int from, int to) {
    changes.push_back({ Change::Kind::Move, path(parent), {}, {}, from, to });
}

static size_t payloadSize(const var& value) {
    size_t total = sizeof(var);
    if (const auto* array = value.getArray()) {
        for (const auto& item : *array) {
            total += payloadSize(item);
        }
    } else if (auto* data = value.getDynamicObject()) {
        total += sizeof(DynamicObject);
        for (const auto& pair : data->getProperties()) {
            total += sizeof(Identifier) + payloadSize(pair.value);
        }
    } else if (value.isString()) {
        total += value.toString().getNumBytesAsUTF8();
    }
    return total;
}

void EditJournal::Transaction::commit(EditJournal& journal, const String& operation) {
    if (!changes.empty()) {
        journal.append({ Uuid().toString(), operation, Time::getCurrentTime().toISO8601(true), std::move(changes) });
    }
}

// Replay only mutates node properties and child lists. Share frozen event arrays
// until the requested endpoint is detached, even across many edits to one lane.
static var copyNodes(const var& source) {
    auto copy = object({});
    auto* data = copy.getDynamicObject();
    data->getProperties() = source.getDynamicObject()->getProperties();
    if (auto* children = source["children"].getArray()) {
        Array<var> nodes;
        for (const auto& child : *children) {
            nodes.add(copyNodes(child));
        }
        data->setProperty("children", std::move(nodes));
    }
    return copy;
}

void EditJournal::Change::apply(var& score) const {
    var node = score;
    for (const auto child : path) {
        node = node["children"][child];
    }
    auto* data = node.getDynamicObject();
    switch (kind) {
        case Kind::Set:
            data->setProperty(key, value);
            break;
        case Kind::Erase:
            data->removeProperty(key);
            break;
        case Kind::Insert:
            if (!node.hasProperty("children")) {
                data->setProperty("children", Array<var>());
            }
            node["children"].getArray()->insert(index, copyNodes(value));
            break;
        case Kind::Remove:
            node["children"].getArray()->remove(index);
            if (!node["children"].size()) {
                data->removeProperty("children");
            }
            break;
        case Kind::Move:
            node["children"].getArray()->move(index, destination);
            break;
    }
}

void EditJournal::append(Entry entry) {
    const Array<var>* last = nullptr;
    for (const auto& change : entry.changes) {
        entry.bytes += sizeof(Change) + change.path.size() * sizeof(int);
        const auto* array = change.value.getArray();
        if (!array || array != last) {
            entry.bytes += payloadSize(change.value) - sizeof(var);
        }
        last = array;
    }
    bytes += entry.bytes;
    entries.push_back(std::move(entry));
    while (entries.size() > limit || (entries.size() > 1 && bytes > byteLimit)) {
        const auto& oldest = entries.front();
        for (const auto& change : oldest.changes) {
            change.apply(base);
        }
        baseId = oldest.id;
        bytes -= oldest.bytes;
        entries.pop_front();
    }
}

var EditJournal::inspect() const {
    Array<var> edits;
    auto before = baseId;
    for (const auto& entry : entries) {
        edits.add(object({ { "id", entry.id }, { "beforeId", before }, { "operation", entry.operation },
                { "created", entry.created } }));
        before = entry.id;
    }
    return object({ { "projectId", base["projectId"] }, { "variation", base.getProperty("variation", "Main") },
            { "baseId", baseId }, { "entries", edits } });
}

var EditJournal::score(const String& id) const {
    if (id == baseId) {
        return base.clone();
    }
    const auto target = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.id == id; });
    if (target == entries.end()) {
        return {};
    }
    auto result = copyNodes(base);
    for (auto it = entries.begin(); it != std::next(target); ++it) {
        for (const auto& change : it->changes) {
            change.apply(result);
        }
    }
    return result.clone();
}

}
