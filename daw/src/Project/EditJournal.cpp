#include <algorithm>

#include "Project/EditJournal.h"

namespace Daw {

using namespace juce;

EditJournal::EditJournal(Tree project, size_t byteBudget) : byteLimit(byteBudget) {
    reset(project);
}

void EditJournal::reset(Tree project) {
    entries.clear();
    sinceFrame = deltaBytes = undoDepth = 0;
    undoneTip.clear();
    cachedId.clear();
    cached = var();
    bytes = 0;
    base = describe(project).clone();
    baseId = Uuid().toString();
}

void EditJournal::resume(Tree project) {
    auto current = describe(project);
    auto previous = entries.empty() ? copyNodes(base) : reconstruct(entries.size() - 1);
    // Recalled revisions have explicit variation names, even on the original Main.
    if (current.hasProperty("variation")) {
        previous.getDynamicObject()->setProperty("variation", current["variation"]);
    } else {
        previous.getDynamicObject()->removeProperty("variation");
    }
    if (!JSONUtils::deepEqual(previous, current)) {
        // Opening an older archive must not patch its edits onto the later score.
        Entry point { Uuid().toString(), "resume", Time::getCurrentTime().toISO8601(true), {} };
        point.frame = current.clone();
        point.abandoned = tip();
        append(std::move(point));
    }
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

void EditJournal::Transaction::commit(EditJournal& journal, const String& operation, Time now) {
    if (!changes.empty()) {
        journal.append({ Uuid().toString(), operation, now.toISO8601(true), std::move(changes) });
    }
}

// Replay only mutates node properties and child lists. Share frozen event arrays
// until the requested endpoint is detached, even across many edits to one lane.
var EditJournal::copyNodes(const var& source) {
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

var EditJournal::Change::target(const var& score) const {
    var node = score;
    for (const auto child : path) {
        if (!isPositiveAndBelow(child, node["children"].size())) {
            return {};
        }
        node = node["children"][child];
    }
    return node;
}

bool EditJournal::Change::apply(var& score) const {
    auto node = target(score);
    auto* data = node.getDynamicObject();
    if (!data) {
        return false;
    }
    const auto count = node["children"].size();
    switch (kind) {
        case Kind::Set:
            data->setProperty(key, value);
            break;
        case Kind::Erase:
            data->removeProperty(key);
            break;
        case Kind::Insert:
            if (!isPositiveAndNotGreaterThan(index, count)) {
                return false;
            }
            if (!node.hasProperty("children")) {
                data->setProperty("children", Array<var>());
            }
            node["children"].getArray()->insert(index, copyNodes(value));
            break;
        case Kind::Remove:
            if (!isPositiveAndBelow(index, count)) {
                return false;
            }
            node["children"].getArray()->remove(index);
            if (!node["children"].size()) {
                data->removeProperty("children");
            }
            break;
        case Kind::Move:
            if (!isPositiveAndBelow(index, count) || !isPositiveAndBelow(destination, count)) {
                return false;
            }
            node["children"].getArray()->move(index, destination);
            break;
    }
    return true;
}

size_t EditJournal::cost(const Entry& entry) {
    if (entry.frame.isObject()) {
        return payloadSize(entry.frame);
    }
    size_t size = sizeof(Entry);
    const Array<var>* last = nullptr;
    for (const auto& change : entry.changes) {
        size += sizeof(Change) + change.path.size() * sizeof(int);
        const auto* array = change.value.getArray();
        if (!array || array != last) {
            size += payloadSize(change.value) - sizeof(var);
        }
        last = array;
    }
    return size;
}

void EditJournal::append(Entry entry) {
    const bool newDay = !entries.empty() && entry.operation != "resume"
            && (entries.back().operation == "resume" || !entries.back().created.startsWith(entry.created.substring(0, 10)));
    if (entry.operation == "undo") {
        if (undoDepth++ == 0) {
            undoneTip = tip();
        }
    } else if (entry.operation == "redo") {
        if (undoDepth && --undoDepth == 0) {
            undoneTip.clear();
        }
    } else {
        if (undoneTip.isNotEmpty()) {
            entry.abandoned = undoneTip;
        }
        undoDepth = 0;
        undoneTip.clear();
    }
    entries.push_back(std::move(entry));
    auto& newest = entries.back();
    newest.bytes = cost(newest);
    deltaBytes += newest.bytes;
    if (!newest.frame.isObject() && (++sinceFrame >= interval || deltaBytes >= 1024 * 1024)) {
        newest.frame = reconstruct(entries.size() - 1);
        newest.changes.clear();
        newest.changes.shrink_to_fit();
        newest.bytes = cost(newest);
    }
    if (newest.frame.isObject()) {
        sinceFrame = deltaBytes = 0;
    }
    bytes += newest.bytes;
    if (newDay) {
        compactDays();
    }
    trim();
}

void EditJournal::compactDays() {
    std::set<String> dates;
    for (size_t i = entries.size(); i-- > 0;) {
        auto& end = entries[i];
        if (end.operation == "dayCheckpoint") {
            break;
        }
        const auto day = end.created.substring(0, 10);
        if (end.operation != "resume") {
            dates.insert(day);
        }
        if (dates.size() <= activeDays) {
            continue;
        }
        size_t first = i;
        while (first && entries[first - 1].created.startsWith(day)) {
            --first;
        }
        auto frame = reconstruct(i);
        for (size_t n = first; n <= i; ++n) {
            bytes -= entries[n].bytes;
        }
        end.frame = std::move(frame);
        end.operation = "dayCheckpoint";
        end.review.reset();
        end.changes.clear();
        end.bytes = cost(end);
        bytes += end.bytes;
        entries.erase(entries.begin() + first, entries.begin() + i);
        i = first;
    }
}

void EditJournal::trim() {
    while (entries.size() > 1 && bytes > byteLimit) {
        const auto& oldest = entries.front();
        if (oldest.frame.isObject()) {
            base = copyNodes(oldest.frame);
        } else {
            for (const auto& change : oldest.changes) {
                change.apply(base);
            }
        }
        baseId = oldest.id;
        bytes -= oldest.bytes;
        entries.pop_front();
    }
}

// A reset can make an implicit mixer default explicit, including in older journals.
static bool sameProperty(const var& node, const Identifier& key, const var& previous) {
    const auto& next = node[key];
    if ((node["kind"] == "track" || node["kind"] == "master") && previous.isVoid() != next.isVoid()) {
        return isDefaultMixValue(key, previous.isVoid() ? next : previous);
    }
    return JSONUtils::deepEqual(previous, next);
}

// Note and CC arrays are shared by a pattern. Placement properties belong
// to individual clips, even when their pattern is the same.
void EditJournal::Review::record(const var& node, const Identifier& key) {
    const auto name = key.toString();
    const auto id = name == "notes" || name == "cc" ? node.getProperty("patternId", node["id"])
            : node["kind"] == "project" ? node["projectId"] : node["id"];
    if (!changed) {
        property = name;
        element = id.toString();
    } else {
        if (property != name) {
            property.clear();
        }
        if (element != id.toString()) {
            element.clear();
        }
    }
    changed = true;
}

// Storage keyframes replace their deltas. Recover the same identity while
// checking them for changes, including when reopening an older journal.
void EditJournal::Review::compare(const var& a, const var& b) {
    const auto& left = a["children"];
    const auto& right = b["children"];
    if (left.size() != right.size() || a["id"] != b["id"] || a["kind"] != b["kind"]) {
        changed = true;
        property.clear();
        element.clear();
        return;
    }
    for (const auto& field : a.getDynamicObject()->getProperties()) {
        if (field.name != Identifier("children") && !sameProperty(b, field.name, field.value)) {
            record(a, field.name);
        }
    }
    for (const auto& field : b.getDynamicObject()->getProperties()) {
        if (!a.hasProperty(field.name) && !sameProperty(a, field.name, field.value)) {
            record(b, field.name);
        }
    }
    for (int i = 0; i < left.size() && !(changed && property.isEmpty()); ++i) {
        compare(left[i], right[i]);
    }
}

// Walk the journal once. Only the final write to each property matters.
// Structural batches can change paths, so compare those as a whole.
EditJournal::Review EditJournal::Entry::advanceReview(var& score) const {
    Review result;
    if (frame.isObject()) {
        result.compare(score, frame);
        score = copyNodes(frame);
        return result;
    }
    const auto property = [](const Change& change) {
        return change.kind == Change::Kind::Set || change.kind == Change::Kind::Erase;
    };
    var previous;
    if (std::all_of(changes.begin(), changes.end(), property)) {
        std::set<std::pair<std::vector<int>, String>> seen;
        for (auto it = changes.rbegin(); it != changes.rend(); ++it) {
            if (changes.size() == 1 || seen.emplace(it->path, it->key.toString()).second) {
                const auto node = it->target(score);
                if (!sameProperty(node, it->key, it->value)) {
                    result.record(node, it->key);
                }
            }
        }
    } else if (changes.size() == 1) {
        result.changed = true;
    } else {
        previous = copyNodes(score);
    }
    for (const auto& change : changes) {
        change.apply(score);
    }
    if (previous.isObject()) {
        result.compare(previous, score);
    }
    return result;
}

var EditJournal::inspect(bool review) const {
    var score;
    Array<var> edits;
    auto before = baseId;
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        auto item = object({ { "id", entry.id }, { "beforeId", before }, { "operation", entry.operation },
                { "created", entry.created }, { "keyframe", entry.frame.isObject() } });
        if (review) {
            // While history is open, replay only new transactions from the nearest frame.
            if (!entry.review) {
                if (!score.isObject()) {
                    score = i == 0 ? copyNodes(base) : reconstruct(i - 1);
                }
                entry.review = entry.advanceReview(score);
            } else {
                score = var();
            }
            const auto& detail = *entry.review;
            if (!detail.changed) {
                item.getDynamicObject()->setProperty("unchanged", true);
            } else if (detail.property.isNotEmpty()) {
                item.getDynamicObject()->setProperty("property", detail.property);
                if (detail.element.isNotEmpty()) {
                    item.getDynamicObject()->setProperty("elementId", detail.element);
                }
            }
        }
        if (entry.abandoned.isNotEmpty()) {
            item.getDynamicObject()->setProperty("abandonedId", entry.abandoned);
        }
        edits.add(item);
        before = entry.id;
    }
    return object({ { "projectId", base["projectId"] }, { "variation", base.getProperty("variation", "Main") },
            { "baseId", baseId }, { "entries", edits } });
}

var EditJournal::reconstruct(size_t index) const {
    size_t start = index + 1;
    const var* source = &base;
    while (start > 0) {
        const auto& current = entries[start - 1];
        if (current.frame.isObject() || current.id == cachedId) {
            source = current.frame.isObject() ? &current.frame : &cached;
            break;
        }
        --start;
    }
    auto result = copyNodes(*source);
    for (; start <= index; ++start) {
        for (const auto& change : entries[start].changes) {
            if (!change.apply(result)) {
                return {};
            }
        }
    }
    return result;
}

var EditJournal::score(const String& id) const {
    if (id == baseId) {
        return base.clone();
    }
    const auto target = std::find_if(entries.begin(), entries.end(), [&](const Entry& entry) { return entry.id == id; });
    if (target == entries.end()) {
        return {};
    }
    if (cachedId != id) {
        cached = reconstruct((size_t) (target - entries.begin()));
        cachedId = id;
    }
    return cached.clone();
}

}
