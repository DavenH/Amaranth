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
    const auto matches = [&](var previous) {
        // Explicit variation and installed build metadata can change during save.
        if (current.hasProperty("variation")) {
            previous.getDynamicObject()->setProperty("variation", current["variation"]);
        } else {
            previous.getDynamicObject()->removeProperty("variation");
        }
        for (int t = 0; t < jmin(previous["children"].size(), current["children"].size()); ++t) {
            auto& slots = previous["children"][t]["children"];
            const auto& now = current["children"][t]["children"];
            for (int i = 0; i < jmin(slots.size(), now.size()); ++i) {
                if (slots[i].hasProperty("plugin")) {
                    if (now[i].hasProperty("savedBuild")) {
                        slots[i].getDynamicObject()->setProperty("savedBuild", now[i]["savedBuild"]);
                    } else {
                        slots[i].getDynamicObject()->removeProperty("savedBuild");
                    }
                }
            }
        }
        return JSONUtils::deepEqual(previous, current);
    };
    if (!matches(entries.empty() ? copyNodes(base) : reconstruct(entries.size() - 1))) {
        // Opening an older archive must not patch its edits onto the later score.
        Entry point { Uuid().toString(), "resume", Time::getCurrentTime().toISO8601(true), {} };
        point.frame = current.clone();
        point.abandoned = tip();
        // A file can be reopened after later unsaved edits. Resume only from
        // an exact retained score, never by undoing the intervening branch.
        for (size_t i = entries.size(); i > 1 && entries.size() - i < 2 * interval; --i) {
            if (matches(reconstruct(i - 2))) {
                point.resumedFrom = entries[i - 2].id;
                break;
            }
        }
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

String EditJournal::describeOperation(const String& operation) {
    if (operation == "setCCLane" || operation == "editCCPoints") {
        return "Edit automation";
    }
    if (operation == "resume") {
        return "Loaded score";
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

void EditJournal::Transaction::commit(EditJournal& journal, const String& operation, Time now,
        const String& label, var plugin) {
    if (!changes.empty()) {
        Entry entry { Uuid().toString(), operation, now.toISO8601(true), std::move(changes) };
        entry.label = label;
        entry.plugin = std::move(plugin);
        journal.append(std::move(entry));
    }
}

void EditJournal::travel(Tree project, bool undo, const String& label) {
    Entry entry { Uuid().toString(), undo ? "undo" : "redo", Time::getCurrentTime().toISO8601(true), {} };
    entry.label = (undo ? "Undo " : "Redo ") + label;
    entry.frame = describe(project).clone();
    append(std::move(entry));
}

bool EditJournal::restoreSetting(Tree slot) const {
    const String digest = slot["pluginEditId"];
    if (digest.isEmpty()) {
        return false;
    }
    for (auto it = entries.rbegin(); it != entries.rend(); ++it) {
        const auto& plugin = it->plugin;
        if (plugin["id"] == slot["id"] && plugin["type"] == slot["plugin"] && plugin["digest"] == digest) {
            MemoryOutputStream data;
            if (Base64::convertFromBase64(data, plugin["after"].toString()) && data.getDataSize()
                    && SHA256(data.getData(), data.getDataSize()).toHexString() == digest) {
                slot.setProperty("state", var(data.getMemoryBlock()), nullptr);
                return true;
            }
            break;
        }
    }
    return false;
}

// Stack heads are indices into the chronological log. Each edit links to
// its previous undo head. Each undo links to its previous redo head. This
// keeps earlier positions available for resume without copying stacks.
std::vector<EditJournal::Position> EditJournal::positions() const {
    std::vector<Position> result(entries.size() + 1);
    std::map<String, int> sources;
    for (const auto& entry : entries) {
        if (entry.resumedFrom.isNotEmpty()) {
            sources.emplace(entry.resumedFrom, 0);
        }
    }
    for (int i = 0; i < (int) entries.size(); ++i) {
        const auto& entry = entries[i];
        const auto& prior = result[i];
        auto& next = result[i + 1];
        if (entry.operation == "undo") {
            if (prior.undo >= 0) {
                next = { result[prior.undo].undo, i, prior.undo };
            }
        } else if (entry.operation == "redo") {
            if (prior.redo >= 0) {
                const auto& reverted = result[prior.redo];
                next = { reverted.undo, reverted.redo, reverted.undo + 1 };
            }
        } else if (entry.operation == "resume") {
            if (const auto it = sources.find(entry.resumedFrom); it != sources.end()) {
                next = result[it->second];
                next.target = -1;
            }
        } else if (entry.operation != "dayCheckpoint"
                && !(entry.plugin.isObject() && entry.plugin["before"].toString().isEmpty())) {
            next.undo = i;
        }
        if (const auto it = sources.find(entry.id); it != sources.end()) {
            it->second = i + 1;
        }
    }
    return result;
}

EditJournal::Cursor EditJournal::cursor() const {
    const auto path = positions();
    const auto step = [&](int i) {
        const auto& entry = entries[i];
        const auto label = entry.label.isEmpty() ? describeOperation(entry.operation) : entry.label;
        const auto owner = entry.changes.empty() ? std::vector<int>() : entry.changes.front().path;
        return Step { i ? entries[i - 1].id : baseId, entry.id, entry.operation, label, owner, entry.plugin };
    };
    Cursor result;
    for (int i = path.back().undo; i >= 0; i = path[i].undo) {
        result.undo.push_back(step(i));
    }
    for (int i = path.back().redo; i >= 0; i = path[i].redo) {
        result.redo.push_back(step(path[i].undo));
    }
    std::reverse(result.undo.begin(), result.undo.end());
    std::reverse(result.redo.begin(), result.redo.end());
    return result;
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
    size_t size = sizeof(Entry) + entry.label.getNumBytesAsUTF8() + payloadSize(entry.plugin);
    if (entry.frame.isObject()) {
        return size + payloadSize(entry.frame);
    }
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
        end.resumedFrom.clear();
        end.label.clear();
        end.plugin = var();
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
void EditJournal::Review::record(const var& node, const Identifier& key, const var& next) {
    const auto name = key.toString();
    const auto id = name == "notes" || name == "cc" ? node.getProperty("patternId", node["id"])
            : node["kind"] == "project" ? node["projectId"] : node["id"];
    if (!changed) {
        // Keep the review cache independent of score and plug-in payloads.
        const auto scalar = [](const var& v) {
            return v.isVoid() || v.isBool() || v.isInt() || v.isDouble() || v.isInt64();
        };
        subject = node["name"].toString();
        kind = node["kind"].toString();
        if (name == "notes") {
            notes = NoteComparison::summarize(node[key], next);
        }
        if (scalar(node[key]) && scalar(next)) {
            original = node[key];
            edited = next;
        }
        property = name;
        element = id.toString();
    } else {
        if (property != name) {
            property.clear();
        }
        if (element != id.toString() || kind != node["kind"].toString()) {
            element.clear();
            subject.clear();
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
        subject.clear();
        return;
    }
    for (const auto& field : a.getDynamicObject()->getProperties()) {
        if (field.name != Identifier("children") && !sameProperty(b, field.name, field.value)) {
            record(a, field.name, b[field.name]);
        }
    }
    for (const auto& field : b.getDynamicObject()->getProperties()) {
        if (!a.hasProperty(field.name) && !sameProperty(a, field.name, field.value)) {
            record(a, field.name, field.value);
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
                    result.record(node, it->key, it->value);
                }
            }
        }
    } else if (changes.size() == 1) {
        const auto& change = changes.front();
        const auto child = change.kind == Change::Kind::Insert ? change.value
                : change.target(score)["children"][change.index];
        result.subject = child["name"].toString();
        result.kind = child["kind"].toString();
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
    const auto path = positions();
    for (size_t i = 0; i < entries.size(); ++i) {
        const auto& entry = entries[i];
        auto item = object({ { "id", entry.id }, { "beforeId", before }, { "operation", entry.operation },
                { "created", entry.created }, { "keyframe", entry.frame.isObject() } });
        if (const int target = path[i + 1].target; target >= 0) {
            item.getDynamicObject()->setProperty("targetId", target ? entries[target - 1].id : baseId);
        }
        if (entry.resumedFrom.isNotEmpty()) {
            item.getDynamicObject()->setProperty("resumedFrom", entry.resumedFrom);
        }
        if (entry.label.isNotEmpty()) {
            item.getDynamicObject()->setProperty("label", entry.label);
        }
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
            if (entry.plugin["review"].isObject()) {
                item.getDynamicObject()->setProperty("pluginReview", entry.plugin["review"]);
            }
            const auto& detail = *entry.review;
            auto* fields = item.getDynamicObject();
            if (!detail.changed) {
                fields->setProperty("unchanged", true);
            }
            if (detail.subject.isNotEmpty() || detail.element.isNotEmpty()) {
                fields->setProperty("subject", detail.subject);
                fields->setProperty("objectKind", detail.kind);
            }
            if (detail.property.isNotEmpty()) {
                fields->setProperty("property", detail.property);
                if (detail.element.isNotEmpty()) {
                    fields->setProperty("elementId", detail.element);
                    if (detail.property == "notes") {
                        const auto& notes = detail.notes;
                        fields->setProperty("noteChange", object({ { "field", notes.field }, { "event", notes.event },
                                { "count", notes.count }, { "before", notes.before }, { "after", notes.after } }));
                    }
                    if (!detail.original.isVoid() || !detail.edited.isVoid()) {
                        fields->setProperty("original", detail.original);
                        fields->setProperty("edited", detail.edited);
                    }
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
