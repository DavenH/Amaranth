#include <deque>
#include <future>

#include "Graph/DocumentHistory.h"
#include "Graph/GraphSerializer.h"
#include "Graph/JournalDelta.h"
#include "Graph/PatchDiff.h"

namespace CycleV2 {

NodeGraph DetachedDocument::freeze(NodeGraph copy) {
    for (auto& node : copy.nodes) {
        node.editorState = node.editorState.clone();
    }
    return copy;
}

String DetachedDocument::toJson() const {
    return GraphSerializer().toJsonString(graph, presentation);
}

var DetachedDocument::writeJSON() const {
    return GraphSerializer().writeJSON(graph, presentation);
}

namespace {

using Metadata = std::shared_ptr<const PresetPresentation>;
using Frame = std::shared_future<NodeGraph>;

Frame checkpoint(const NodeGraph& source) {
    std::promise<NodeGraph> result;
    result.set_value(DetachedDocument::freeze(source));
    return result.get_future().share();
}

bool matches(const Metadata& a, const Metadata& b) {
    return a == b || JSONUtils::deepEqual(PresetPresentationCodec::writeJSON(*a),
            PresetPresentationCodec::writeJSON(*b));
}

struct PointState {
    uint64_t id;
    uint64_t cursor;
    Metadata metadata;
};

}

// The chronological chain is independent of branch identity. A repeated point
// can always be read from its most recent occurrence, even after its birth
// event expires. A frame owns its input and never borrows the working graph.
struct DocumentHistory::Store {
    struct Action {
        Step step;
        bool forward {};

        void apply(NodeGraph& graph) const {
            if (auto* delta = std::get_if<Delta>(&step)) {
                if (forward) {
                    (*delta)->applyForward(graph);
                } else {
                    (*delta)->applyInverse(graph);
                }
            } else if (auto* explanation = std::get_if<ExplanationEdit>(&step)) {
                PresetPresentation ignored;
                explanation->apply(graph, ignored, forward);
            }
        }
    };

    struct Entry {
        DocumentEvent event;
        PointState before;
        PointState after;
        Action action;
        Frame frame;
        size_t bytes {};
        var rows;
        JournalDelta::Storage shared;
    };

    struct Replay {
        Frame frame;
        std::vector<Action> actions;

        NodeGraph run() const {
            NodeGraph result(frame.get());
            for (const auto& action : actions) {
                action.apply(result);
            }
            return result;
        }
    };

    Store(const NodeGraph& graph, const PresetPresentation& presentation, size_t limit) :
            budget(limit)
        ,   graphSize(JournalDelta::graphBytes(graph))
        ,   base(checkpoint(graph))
        ,   current { 1, 0, std::make_shared<const PresetPresentation>(presentation) } {}

    const Entry& at(uint64_t seq) const {
        return entries.at((size_t) (seq - oldest - 1));
    }

    std::optional<PointState> find(uint64_t id) const {
        if (current.id == id) {
            return current;
        }
        auto found = points.find(id);
        if (found == points.end()) {
            return {};
        }
        return *found->second;
    }

    void forget(const PointState& point) {
        if (auto it = points.find(point.id); it != points.end() && it->second == &point) {
            points.erase(it);
        }
    }

    Replay plan(uint64_t cursor) const {
        auto start = cursor;
        while (start > oldest && !at(start).frame.valid()) {
            --start;
        }
        Replay result { start == oldest ? base : at(start).frame, {} };
        while (start < cursor) {
            result.actions.push_back(at(++start).action);
        }
        return result;
    }

    Frame schedule(uint64_t cursor) {
        if (!worker) {
            worker = std::make_unique<ThreadPool>(1);
        }
        // Back-pressure for a burst of oversized edits, especially with a tiny budget.
        if (pending.size() >= 2) {
            pending.front().wait();
            pending.pop_front();
        }
        auto task = std::make_shared<std::packaged_task<NodeGraph()>>(
                [input = plan(cursor)] { return input.run(); });
        auto result = task->get_future().share();
        auto complete = std::make_shared<std::promise<void>>();
        pending.push_back(complete->get_future());
        worker->addJob([task, complete] {
            (*task)();
            complete->set_value();
        });
        return result;
    }

    // Charge a shared model, resource or undo payload only once, even when
    // the same edit is traversed repeatedly or appears in multiple frames.
    size_t retain(const JournalDelta::Storage& shared) {
        size_t added {};
        for (const auto& item : shared) {
            if (item.first && ++references[item.first] == 1) {
                added += item.second;
            }
        }
        return added;
    }

    void release(const JournalDelta::Storage& shared) {
        for (const auto& item : shared) {
            if (item.first && --references.at(item.first) == 0) {
                references.erase(item.first);
                bytes -= item.second;
            }
        }
    }

    void trim() {
        while (bytes > budget && entries.size() > 1) {
            size_t count = 1;
            while (count + 1 < entries.size() && !entries[count - 1].frame.valid()) {
                ++count;
            }
            auto& last = entries[count - 1];
            base = last.frame.valid() ? last.frame : schedule(last.event.sequence);
            for (size_t i = 0; i < count; ++i) {
                bytes -= entries.front().bytes;
                release(entries.front().shared);
                forget(entries.front().before);
                forget(entries.front().after);
                entries.pop_front();
                ++oldest;
            }
        }
    }

    void append(Entry entry) {
        entry.bytes += sizeof(Entry) + 128;
        if (entry.before.metadata != entry.after.metadata) {
            entry.shared.emplace_back(entry.after.metadata.get(), JournalDelta::presentationBytes(*entry.after.metadata));
        }
        entry.bytes += entry.shared.capacity() * sizeof(JournalDelta::Storage::value_type);
        auto added = retain(entry.shared);
        bytes += added;
        current = entry.after;
        entries.push_back(std::move(entry));
        auto& last = entries.back();
        points[last.before.id] = &last.before;
        points[last.after.id] = &last.after;
        accumulated += last.bytes + added;
        if (!last.frame.valid() && (++distance >= 32 || accumulated >= 1024 * 1024)) {
            last.frame = schedule(current.cursor);
        }
        if (last.frame.valid()) {
            last.bytes += graphSize;
            accumulated = 0;
            distance = 0;
        }
        bytes += last.bytes;
        trim();
    }

    String epoch = Uuid().toString();
    size_t budget;
    size_t graphSize;
    size_t bytes {};
    size_t accumulated {};
    size_t distance {};
    uint64_t oldest {};
    uint64_t nextId = 2;
    Frame base;
    PointState current;
    std::deque<Entry> entries;
    std::unordered_map<const void*, size_t> references;
    // deque insertion keeps endpoint addresses stable until eviction.
    std::unordered_map<uint64_t, const PointState*> points;
    std::deque<std::future<void>> pending;
    std::unique_ptr<ThreadPool> worker;
};

DocumentHistory::DocumentHistory(const NodeGraph& graph, const PresetPresentation& presentation, size_t budget) :
        store(std::make_shared<Store>(graph, presentation, budget)) {}

void DocumentHistory::reset(const NodeGraph& graph, const PresetPresentation& presentation) {
    store = std::make_shared<Store>(graph, presentation, store->budget);
}

const String& DocumentHistory::epoch() const { return store->epoch; }
uint64_t DocumentHistory::sequence() const { return store->current.cursor; }
uint64_t DocumentHistory::oldestCursor() const { return store->oldest; }
uint64_t DocumentHistory::head() const { return store->current.id; }
size_t DocumentHistory::retainedBytes() const { return store->bytes; }
bool DocumentHistory::oversized() const { return store->bytes > store->budget; }

size_t DocumentHistory::replayDistance(uint64_t point) const {
    auto state = store->find(point);
    return state ? store->plan(state->cursor).actions.size() : 0;
}

DocumentEvent DocumentHistory::event(uint64_t seq) const {
    return store->at(seq).event;
}

std::optional<DetachedDocument> DocumentHistory::describe(uint64_t point) const {
    auto state = store->find(point);
    if (!state) {
        return {};
    }
    auto graph = store->plan(state->cursor).run();
    return DetachedDocument { DetachedDocument::freeze(std::move(graph)), *state->metadata };
}

var DocumentHistory::compare(uint64_t before, uint64_t after) const {
    auto a = describe(before);
    auto b = describe(after);
    if (!a || !b) {
        throw State::Error { "unknownPoint", "Document point is no longer available" };
    }
    return State::compareGraph(a->writeJSON(), b->writeJSON());
}

var DocumentHistory::changes(uint64_t seq) const {
    const auto& entry = store->at(seq);
    return entry.rows.isArray() ? entry.rows.clone() : compare(entry.event.before, entry.event.after);
}

const PresetPresentation& DocumentHistory::committedPresentation() const {
    return *store->current.metadata;
}

void DocumentHistory::presentation(const PresetPresentation& presentation, bool silent) {
    auto next = std::make_shared<const PresetPresentation>(presentation);
    if (matches(next, store->current.metadata)) {
        return;
    }
    if (silent) {
        store->current = { store->nextId++, sequence(), next };
        return;
    }
    Store::Entry entry;
    entry.before = store->current;
    entry.after = { store->nextId++, sequence() + 1, next };
    entry.event = { sequence() + 1, 0, head(), entry.after.id, "edit", Time::getCurrentTime().toISO8601(true) };
    store->append(std::move(entry));
}

void DocumentHistory::commit(const NodeGraph& graph, const PresetPresentation& presentation,
        Step step, DocumentEvent& transaction, bool forward, bool replace, bool metadataChanged) {
    Store::Entry entry;
    auto metadata = store->current.metadata;
    if (auto* delta = std::get_if<Delta>(&step)) {
        entry.rows = JournalDelta::summary(**delta, graph, forward);
        if (entry.rows.isArray() ? entry.rows.size() == 0 : !JournalDelta::changed(**delta, graph)) {
            return;
        }
        JournalDelta::account(entry.shared, **delta);
        entry.bytes += (size_t) entry.rows.size() * 384;
    } else if (auto* explanation = std::get_if<ExplanationEdit>(&step)) {
        if (explanation->target.scope == ExplanationScope::Preset) {
            if (metadata->description == presentation.description) {
                return;
            }
            metadata = std::make_shared<const PresetPresentation>(presentation);
        }
        if (auto* text = std::get_if<ExplanationTextEdit>(&explanation->value)) {
            entry.bytes += text->before.getNumBytesAsUTF8() + text->after.getNumBytesAsUTF8();
        }
    } else {
        JournalDelta::account(entry.shared, graph);
        entry.frame = checkpoint(graph);
        store->graphSize = JournalDelta::graphBytes(graph);
        if (replace) {
            metadata = std::make_shared<const PresetPresentation>(presentation);
        }
    }

    if (metadataChanged) {
        auto candidate = std::make_shared<const PresetPresentation>(presentation);
        if (!matches(metadata, candidate)) {
            metadata = std::move(candidate);
            entry.rows = var();
        }
    }
    const bool travel = transaction.sequence != 0;
    auto id = store->nextId++;
    if (travel) {
        auto target = store->find(forward ? transaction.after : transaction.before);
        if (target && matches(metadata, target->metadata)) {
            id = target->id;
            metadata = target->metadata;
        }
    }
    entry.before = store->current;
    entry.after = { id, sequence() + 1, metadata };
    entry.action = { std::move(step), forward };
    entry.event = { sequence() + 1, transaction.sequence, head(), id,
            travel ? (forward ? "redo" : "undo") : (replace ? "replace" : "edit"),
            Time::getCurrentTime().toISO8601(true) };
    if (!travel) {
        transaction = entry.event;
    }
    store->append(std::move(entry));
}

}
