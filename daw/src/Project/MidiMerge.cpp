#include <unordered_map>
#include <unordered_set>

#include "Project/MidiMerge.h"

namespace Daw {

using namespace juce;

namespace {

const Identifier fields[] { "beat", "duration", "pitch", "velocity", "expression" };

var value(const var& note, const Identifier& field) {
    return field == Identifier("velocity") ? note.getProperty(field, 100) : note[field];
}

bool equal(const var& a, const var& b, const Identifier& field) {
    const auto left = value(a, field);
    const auto right = value(b, field);
    if (field == Identifier("expression")) {
        return readExpression(left) == readExpression(right);
    }
    return std::abs((double) left - (double) right) < 1.e-8;
}

bool sameNote(const var& a, const var& b) {
    if (a.isVoid() || b.isVoid()) {
        return a.isVoid() && b.isVoid();
    }
    for (const auto& field : fields) {
        if (!equal(a, b, field)) {
            return false;
        }
    }
    return true;
}

struct Event {
    var base, current, incoming;
};

struct Selection {
    explicit Selection(const var& request) {
        if (request.hasProperty("beats")) {
            const auto& bounds = request["beats"];
            const auto numeric = [](const var& n) {
                return (n.isDouble() || n.isInt() || n.isInt64()) && std::isfinite((double) n);
            };
            if (request.hasProperty("eventIds") || !bounds.isArray() || bounds.size() != 2
                    || !numeric(bounds[0]) || !numeric(bounds[1]) || (double) bounds[0] < 0.
                    || (double) bounds[0] >= (double) bounds[1]) {
                throw String("Choose an increasing beat range or individual events");
            }
            beats = { (double) bounds[0], (double) bounds[1] };
        }
        if (request.hasProperty("eventIds")) {
            const auto* list = request["eventIds"].getArray();
            if (!list || list->isEmpty()) {
                throw String("Choose at least one note");
            }
            for (const auto& id : *list) {
                if (!id.isString() || id.toString().isEmpty() || !ids.insert(id.toString()).second) {
                    throw String("Invalid or duplicate event ID");
                }
            }
        }
        readDecisions(request);
    }

    void readDecisions(const var& request) {
        if (request.hasProperty("resolutions")) {
            const auto* list = request["resolutions"].getArray();
            if (!list) {
                throw String("Expected a list of MIDI conflict decisions");
            }
            for (const auto& item : *list) {
                const String choice = item["take"];
                if ((choice != "current" && choice != "incoming")
                        || !decisions.emplace(std::make_pair(item["eventId"].toString(), item["field"].toString()), choice).second) {
                    throw String("Invalid or duplicate MIDI conflict decision");
                }
            }
        }
    }

    bool includes(const Event& event) const {
        // A move across either boundary must stay a single note operation.
        return beats.isEmpty() || (!event.base.isVoid() && beats.contains(event.base["beat"]))
                || (!event.incoming.isVoid() && beats.contains(event.incoming["beat"]));
    }

    Range<double> beats;
    std::unordered_set<String> ids;
    std::map<std::pair<String, String>, String> decisions;
};

struct Merge {
    explicit Merge(const var& request) : selection(request) {}

    void index(const var& lane, var Event::*member) {
        if (!lane.isArray()) {
            throw String("Expected a MIDI note pattern");
        }
        for (const auto& note : *lane.getArray()) {
            const String id = note["eventId"];
            auto [it, first] = events.try_emplace(id);
            if (!note["eventId"].isString() || id.isEmpty() || !(it->second.*member).isVoid()) {
                throw String("Missing or duplicate note identity");
            }
            if (first) {
                order.push_back(id);
            }
            it->second.*member = note;
        }
    }

    void advance(const var& change) {
        const String id = change["eventId"];
        const String field = change["field"];
        const auto found = events.find(id);
        if (found == events.end() || !change.hasProperty("value")) {
            return;
        }
        auto& base = found->second.base;
        if (field == "note") {
            base = change["value"];
        } else if (base.getDynamicObject()) {
            for (const auto& key : fields) {
                if (key.toString() == field) {
                    base = base.clone();
                    base.getDynamicObject()->setProperty(key, change["value"]);
                    return;
                }
            }
            throw String("Unknown field in MIDI transfer history");
        }
    }

    bool accept(const String& id, const String& field, const var& base, const var& current,
            const var& incoming, bool conflict) {
        auto change = object({ { "eventId", id }, { "field", field } });
        if (conflict) {
            auto* data = change.getDynamicObject();
            data->setProperty("base", base);
            data->setProperty("current", current);
            data->setProperty("incoming", incoming);
            result.conflicts.add(change);
            const auto choice = selection.decisions.find({ id, field });
            if (choice == selection.decisions.end()) {
                ++result.unresolved;
                return false;
            }
            const auto take = choice->second;
            selection.decisions.erase(choice);
            data->setProperty("take", take);
            if (take == "current") {
                return false;
            }
        }
        result.accepted.add(object({ { "eventId", id }, { "field", field }, { "value", incoming } }));
        return true;
    }

    var reconcile(const String& id, const Event& event) {
        const auto& [base, current, incoming] = event;
        if (base.isVoid() || current.isVoid() || incoming.isVoid()) {
            if (sameNote(base, incoming) || sameNote(current, incoming)) {
                return current;
            }
            return accept(id, "note", base, current, incoming, !sameNote(base, current)) ? incoming : current;
        }

        var merged;
        for (const auto& field : fields) {
            if (equal(base, incoming, field) || equal(current, incoming, field)) {
                continue;
            }
            if (!accept(id, field.toString(), value(base, field), value(current, field), value(incoming, field),
                    !equal(base, current, field))) {
                continue;
            }
            if (merged.isVoid()) {
                merged = current.clone();
            }
            if (incoming.hasProperty(field)) {
                merged.getDynamicObject()->setProperty(field, incoming[field]);
            } else {
                merged.getDynamicObject()->removeProperty(field);
            }
        }
        return merged.isVoid() ? current : merged;
    }

    MidiMerge finish() {
        const bool all = selection.ids.empty();
        for (const auto& id : order) {
            const auto& event = events.at(id);
            const bool selected = all ? selection.includes(event) : selection.ids.erase(id) != 0;
            const auto note = selected ? reconcile(id, event) : event.current;
            if (!note.isVoid()) {
                result.notes.add(note);
            }
        }
        if (!selection.ids.empty() || !selection.decisions.empty()) {
            throw String("Unknown MIDI note or stale conflict decision");
        }
        return std::move(result);
    }

    Selection selection;
    std::unordered_map<String, Event> events;
    std::vector<String> order;
    MidiMerge result;
};

}

MidiMerge MidiMerge::prepare(const var& base, const var& current, const var& incoming, const var& selection,
        const Array<var>& prior) {
    Merge merge(selection);
    merge.index(current, &Event::current);
    merge.index(incoming, &Event::incoming);
    merge.index(base, &Event::base);
    for (const auto& change : prior) {
        merge.advance(change);
    }
    return merge.finish();
}

}
