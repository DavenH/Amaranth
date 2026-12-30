#include <algorithm>
#include <map>
#include <set>

#include "Graph/PatchDiff.h"

namespace CycleV2::State {

namespace {

String segment(const String& text) {
    return text.replace("~", "~0").replace("/", "~1");
}

struct Entry {
    String id;
    String kind;
    String label;
    String owner;
    String field;
};

Entry parameterEntry(const String& node, const String& field) {
    return { "node/" + segment(node) + "/parameter/" + segment(field), "parameter",
            node + String::fromUTF8(" · ") + field, node, field };
}

bool scalar(const var& value) {
    return !value.isVoid() && !value.isObject() && !value.isArray()
            && (!value.isString() || value.toString().length() <= 160);
}

struct Collection {
    std::map<String, var> members;
    std::vector<String> order;

    Collection(const var& list, bool edges) {
        for (int i = 0; i < list.size(); ++i) {
            const auto& item = list[i];
            const String id = edges ? segment(item["sourceNodeId"]) + "/" + segment(item["sourcePortId"])
                    + "/" + segment(item["destNodeId"]) + "/" + segment(item["destPortId"])
                    : segment(item["id"]);
            if (id.isEmpty() || !members.emplace(id, item).second) {
                throw Error { "invalidState", "Missing or duplicate graph identity" };
            }
            order.push_back(id);
        }
    }

    std::vector<String> common(const Collection& other) const {
        std::vector<String> result;
        for (const auto& id : order) {
            if (other.members.count(id)) {
                result.push_back(id);
            }
        }
        return result;
    }
};

// The host chooses opaque IDs, never paths to arbitrary JSON values. Both
// operations enumerate exactly the same set of legal changes.
class Changes {
public:
    explicit Changes(const var* take) : composing(take != nullptr) {
        if (take) {
            if (!take->isArray()) {
                throw Error { "invalidSelection", "Expected a take array" };
            }
            for (const auto& id : *take->getArray()) {
                if (!id.isString() || !remaining.insert(id.toString()).second) {
                    throw Error { "invalidSelection", "Expected unique change IDs" };
                }
            }
        }
    }

    var walk(const var& before, const var& after) {
        auto candidate = composing ? before.clone() : var();
        const auto& a = before["data"];
        const auto& b = after["data"];
        const auto& target = candidate["data"];
        field(a, b, target, "title", { "title", "title", "Patch title" });
        for (const auto key : { "unison", "delay", "reverb" }) {
            field(a, b, target, key, { "assignment/" + String(key), "assignment", String(key) + " target" });
        }
        for (int i = 0; i < a["utilities"].size(); ++i) {
            const auto index = String(i + 1);
            if (choose({ "utility/" + index, "assignment", "Utility " + index + " target" },
                    a["utilities"][i], b["utilities"][i])) {
                target["utilities"].getArray()->set(i, b["utilities"][i]);
            }
        }
        properties(a["values"], b["values"], target["values"], "host", "hostParameter", "Host");
        graph(a["patch"], b["patch"], target["patch"]);
        if (!remaining.empty()) {
            throw Error { "invalidSelection", "Unknown or stale change ID" };
        }
        return composing ? candidate : var(std::move(rows));
    }

    var document(const var& before, const var& after) {
        documentOnly = true;
        graph(before, after, {});
        return var(std::move(rows));
    }

    var parameter(const String& node, const String& field, const var& before, const var& after) {
        documentOnly = true;
        choose(parameterEntry(node, field), before, after);
        return rows.isEmpty() ? var() : rows[0];
    }

private:
    bool choose(const Entry& item, const var& a, const var& b) {
        if (JSONUtils::deepEqual(a, b)) {
            return false;
        }
        if (composing) {
            return remaining.erase(item.id) != 0;
        }
        auto row = object({ { "id", item.id }, { "kind", item.kind }, { "label", item.label },
                { "operation", a.isVoid() ? "add" : b.isVoid() ? "remove" : "replace" } });
        if (documentOnly && item.owner.isNotEmpty()) {
            row.getDynamicObject()->setProperty("owner", item.owner);
            row.getDynamicObject()->setProperty("field", item.field);
        }
        if (scalar(a)) {
            row.getDynamicObject()->setProperty("before", a);
        }
        if (scalar(b)) {
            row.getDynamicObject()->setProperty("after", b);
        }
        rows.add(std::move(row));
        return false;
    }

    void field(const var& a, const var& b, const var& target, const Identifier& key, const Entry& item) {
        if (choose(item, a[key], b[key])) {
            if (b.hasProperty(key)) {
                target.getDynamicObject()->setProperty(key, b[key]);
            } else {
                target.getDynamicObject()->removeProperty(key);
            }
        }
    }

    void properties(const var& a, const var& b, const var& target, const String& prefix,
            const String& kind, const String& label) {
        std::set<String> keys;
        for (const auto* data : { &a, &b }) {
            for (const auto& property : data->getDynamicObject()->getProperties()) {
                keys.insert(property.name.toString());
            }
        }
        for (const auto& key : keys) {
            const auto entry = kind == "parameter" ? parameterEntry(label, key)
                    : Entry { prefix + "/" + segment(key), kind, label + String::fromUTF8(" · ") + key };
            field(a, b, target, key, entry);
        }
    }

    void node(const String& id, const var& a, const var& b, const var& result) {
        const auto name = a["id"].toString();
        const auto prefix = "node/" + id;
        properties(a["parameters"], b["parameters"], result["parameters"], prefix + "/parameter", "parameter", name);
        field(a, b, result, "model", { prefix + "/model", "model",
                name + String::fromUTF8(" · ") + a["kind"].toString(), name, "model" });
        for (const auto key : { "position", "rationale", "portSides", "reverseInputPortOrder", "editor" }) {
            field(a, b, result, key, { prefix + "/" + key, "presentation",
                    name + String::fromUTF8(" · ") + key, name, key });
        }
    }

    void collection(const var& a, const var& b, const var& target, const String& key, const String& kind) {
        const bool edges = kind == "connection";
        const Identifier property(key);
        const Collection left(a[property], edges), right(b[property], edges);
        std::map<String, var> chosen;
        const auto visit = [&](const String& id, const var& old, const var& next, int index) {
            if (kind == "node" && old.isObject() && next.isObject() && old["kind"] == next["kind"]
                    && old["definitionVersion"] == next["definitionVersion"]) {
                const auto result = composing ? target[property][index] : var();
                node(id, old, next, result);
                chosen.emplace(id, result);
                return;
            }
            const auto& item = old.isObject() ? old : next;
            const auto label = edges ? item["sourceNodeId"].toString() + "." + item["sourcePortId"].toString()
                    + String::fromUTF8(" → ") + item["destNodeId"].toString() + "." + item["destPortId"].toString()
                    : item["id"].toString();
            const auto& selected = choose({ kind + "/" + id, kind, label }, old, next) ? next : old;
            if (!selected.isVoid()) {
                chosen.emplace(id, selected);
            }
        };
        for (int i = 0; i < (int) left.order.size(); ++i) {
            const auto& id = left.order[(size_t) i];
            const auto found = right.members.find(id);
            visit(id, left.members.at(id), found == right.members.end() ? var() : found->second, i);
        }
        for (const auto& id : right.order) {
            if (!left.members.count(id)) {
                visit(id, {}, right.members.at(id), -1);
            }
        }
        const bool reordered = left.common(right) != right.common(left);
        const bool incomingOrder = reordered
                && choose({ "order/" + key, "order", key + " order" }, a[property], b[property]);
        if (!composing) {
            return;
        }
        // When retained members have the same order, preserve the source's
        // insertion points if no destination-only members need to stay.
        const bool useRight = incomingOrder || (!reordered && std::all_of(chosen.begin(), chosen.end(),
                [&](const auto& entry) { return right.members.count(entry.first); }));
        Array<var> result;
        for (const auto* list : { useRight ? &right : &left, useRight ? &left : &right }) {
            for (const auto& id : list->order) {
                if (auto member = chosen.find(id); member != chosen.end()) {
                    result.add(member->second);
                    chosen.erase(member);
                }
            }
        }
        target.getDynamicObject()->setProperty(key, result);
    }

    void graph(const var& a, const var& b, const var& target) {
        collection(a, b, target, "nodes", "node");
        collection(a, b, target, "edges", "connection");
        collection(a, b, target, "guides", "guide");
        collection(a, b, target, "probes", "probe");
        for (const auto key : { "nodeGroups", "audioResources", "audioResourceBindings",
                "guideHeatmaps", "guideAssignments", "presetPresentation" }) {
            field(a, b, target, key, { "graph/" + String(key), key, key });
        }
    }

    bool documentOnly {};
    bool composing;
    std::set<String> remaining;
    Array<var> rows;
};

}

var object(std::initializer_list<NamedValueSet::NamedValue> fields) {
    auto result = std::make_unique<DynamicObject>();
    result->getProperties() = NamedValueSet(fields);
    return var(result.release());
}

var parameterChange(const String& node, const String& field, const var& before, const var& after) {
    return Changes(nullptr).parameter(node, field, before, after);
}

var compareGraph(const var& before, const var& after) {
    return Changes(nullptr).document(before, after);
}

var compare(const var& before, const var& after) {
    return Changes(nullptr).walk(before, after);
}

var compose(const var& before, const var& after, const var& take) {
    return Changes(&take).walk(before, after);
}

}
