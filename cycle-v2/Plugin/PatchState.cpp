#include "PatchState.h"
#include "Graph/GraphSerializer.h"

namespace CycleV2::State {

var object(std::initializer_list<NamedValueSet::NamedValue> fields) {
    auto result = std::make_unique<DynamicObject>();
    result->getProperties() = NamedValueSet(fields);
    return var(result.release());
}

var capture(const String& patch, const String& title, const Assignments& ids, const PluginParameters& parameters) {
    Array<var> utilities;
    for (const auto& id : ids.utilities) {
        utilities.add(id);
    }
    return object({ { "version", 1 }, { "patch", patch }, { "title", title },
            { "unison", ids.unison }, { "delay", ids.delay }, { "reverb", ids.reverb },
            { "utilities", utilities }, { "values", parameters.snapshot() } });
}

Assignments readAssignments(const var& state) {
    Assignments ids { state["unison"].toString(), state["delay"].toString(), state["reverb"].toString() };
    const auto& utilities = state["utilities"];
    for (int i = 0; i < jmin((int) utilityCount, utilities.size()); ++i) {
        ids.assignUtility((size_t) i, utilities[i].toString());
    }
    return ids;
}

var describe(const var& captured) {
    if (!captured.isObject()) {
        throw Error { "unavailable", "No saved state has been captured" };
    }
    // Use the same migrations and defaults as normal recall. Never change the saved bytes.
    GraphSerializer serializer;
    const auto loaded = serializer.loadJsonString(captured["patch"]);
    if (!loaded.succeeded()) {
        throw Error { "invalidState", loaded.issues.front().message };
    }
    auto data = captured.clone();
    data.getDynamicObject()->setProperty("patch", serializer.writeJSON(loaded.graph, loaded.presentation));
    return object({ { "provider", provider }, { "schema", schema }, { "data", data } });
}

void validate(const var& state, PluginParameters& parameters) {
    if (!state["provider"].isString() || state["provider"].toString() != provider
            || !state["schema"].isInt() || (int) state["schema"] != schema) {
        throw Error { "incompatibleState", "Expected a Cycle 2 schema 1 snapshot" };
    }
    const auto& data = state["data"];
    const auto& utilities = data["utilities"];
    if (!data.isObject() || data.getDynamicObject()->getProperties().size() != 8
            || !data["version"].isInt() || (int) data["version"] != 1 || !data["title"].isString()
            || !data["unison"].isString() || !data["delay"].isString() || !data["reverb"].isString()
            || !utilities.isArray() || utilities.size() != (int) utilityCount
            || !parameters.acceptsSnapshot(data["values"])) {
        throw Error { "invalidState", "Invalid patch fields or host parameter values" };
    }
    const auto& patch = data["patch"];
    if (!patch["formatVersion"].isInt() || (int) patch["formatVersion"] != GraphSerializer::currentFormatVersion) {
        throw Error { "incompatibleState", "Unsupported patch format" };
    }
    GraphSerializer serializer;
    const auto loaded = serializer.readJSON(patch);
    if (!loaded.succeeded()) {
        throw Error { "invalidState", loaded.issues.front().message };
    }
    // The normal file loader can migrate old formats and drop unknown fields.
    // A v1 candidate must round-trip without those repairs.
    if (!JSONUtils::deepEqual(patch, serializer.writeJSON(loaded.graph, loaded.presentation))) {
        throw Error { "invalidState", "Patch does not match the saved graph schema" };
    }
    if (loaded.graph.getNodes().empty() || loaded.presentationWarning.isNotEmpty()
            || !GraphCompiler().compile(loaded.graph).succeeded()) {
        throw Error { "invalidState", "Invalid presentation or unplayable graph" };
    }

    // Detect any implicit rebinding or discarded duplicate. Supply detached
    // values so the assignment resolver never resets live authored controls.
    auto ids = readAssignments(data);
    var detached;
    parameters.resolveAssignments(ids, loaded.graph, &detached);
    if (ids.unison != data["unison"].toString() || ids.delay != data["delay"].toString()
            || ids.reverb != data["reverb"].toString()) {
        throw Error { "invalidState", "A host assignment needs its matching node" };
    }
    for (int i = 0; i < utilities.size(); ++i) {
        if (!utilities[i].isString() || utilities[i].toString() != ids.utilities[(size_t) i]) {
            throw Error { "invalidState", "Invalid modulation utility assignment" };
        }
    }
}

}
