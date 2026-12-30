#include <map>
#include <tuple>

#include "Graph/GraphSerializer.h"
#include "Graph/JournalDelta.h"
#include "Graph/PatchDiff.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Guide/GuideHeatmapAsset.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"

namespace CycleV2 {

namespace {

bool same(const NodeModelStatePtr& a, const NodeModelStatePtr& b) {
    return a == b || (a && b && a->equals(*b));
}

bool same(const GuideCurveResource& a, const GuideCurveResource& b) {
    const auto fields = [](const auto& guide) {
        return std::tie(guide.id, guide.shortLabel, guide.name, guide.colourIndex, guide.shelfOrder,
                guide.enabled, guide.noise, guide.dcOffset, guide.phase, guide.noiseSeed, guide.heatmapAssetId, guide.revision);
    };
    return fields(a) == fields(b) && same(a.model, b.model);
}

bool same(const std::optional<NodeGroup>& a, const std::optional<NodeGroup>& b) {
    const auto fields = [](const auto& group) {
        return std::tie(group.id, group.title, group.nodeIds, group.collapsed, group.rationale, group.informationCardOffset);
    };
    return a && b ? fields(*a) == fields(*b) : !a && !b;
}

bool routingChanged(const std::vector<RoutingDelta>& routing) {
    using Key = std::tuple<String, String, String, String, size_t>;
    std::map<Key, int> counts;
    const auto add = [&](const auto& states, int sign) {
        for (const auto& state : states) {
            const auto& edge = state.edge;
            counts[{ edge.sourceNodeId, edge.sourcePortId, edge.destNodeId, edge.destPortId, state.index }] += sign;
        }
    };
    for (const auto& operation : routing) {
        auto* edges = std::get_if<EdgeRoutingDelta>(&operation);
        if (!edges) {
            return true;
        }
        add(edges->before, -1);
        add(edges->after, 1);
    }
    return std::any_of(counts.begin(), counts.end(), [](const auto& count) { return count.second != 0; });
}

var value(const std::optional<NodeParameter>& param, const ParameterDefinition& definition) {
    return GraphSerializer::parameterToJSON(param.value_or(NodeParameter {
            definition.id, definition.label, definition.defaultValue }), definition);
}

size_t modelBytes(const NodeModelStatePtr& model) {
    if (!model) {
        return 0;
    }
    const Mesh* mesh = nullptr;
    if (auto* surface = dynamic_cast<const TrimeshNodeModelState*>(model.get())) {
        mesh = &surface->mesh();
    } else if (auto* curve = dynamic_cast<const CurveNodeModelState*>(model.get())) {
        if (curve->flatCurve()) {
            mesh = &curve->flatCurve()->getMesh();
        } else if (curve->envelope()) {
            mesh = &curve->envelope()->getMesh();
        }
    }
    return mesh ? 512 + 256 * (size_t) mesh->getNumVerts() + 512 * (size_t) mesh->getNumCubes() : 1024;
}

size_t treeBytes(const var& value) {
    size_t bytes = sizeof(var);
    if (auto* object = value.getDynamicObject()) {
        for (const auto& field : object->getProperties()) {
            bytes += sizeof(Identifier) + treeBytes(field.value);
        }
    } else if (auto* array = value.getArray()) {
        for (const auto& item : *array) {
            bytes += treeBytes(item);
        }
    } else if (value.isString()) {
        bytes += value.toString().getNumBytesAsUTF8();
    }
    return bytes;
}

}

var JournalDelta::summary(const GraphDelta& delta, const NodeGraph& graph, bool forward) {
    if (!delta.models.empty() || !delta.editorStates.empty() || !delta.bounds.empty()
            || !delta.nodeGroups.empty() || !delta.probePositions.empty() || !delta.guides.empty()
            || !delta.routing.empty() || !delta.changes.removedGuideAssignments.empty()
            || !delta.changes.addedGuideAssignments.empty()) {
        return {};
    }
    Array<var> rows;
    for (const auto& p : delta.parameters) {
        auto* node = graph.findNode(p.nodeId);
        auto* definition = node ? NodeDefinitionRegistry::instance().findParameter(node->kind, p.parameterId) : nullptr;
        if (definition && definition->persisted) {
            auto row = State::parameterChange(p.nodeId, p.parameterId,
                    value(forward ? p.before : p.after, *definition), value(forward ? p.after : p.before, *definition));
            if (row.isObject()) {
                rows.add(row);
            }
        }
    }
    return var(std::move(rows));
}

bool JournalDelta::changed(const GraphDelta& d, const NodeGraph& graph) {
    for (const auto& p : d.models) {
        if (!same(p.before, p.after)) {
            return true;
        }
    }
    for (const auto& p : d.editorStates) {
        if (!JSONUtils::deepEqual(p.before.isObject() ? p.before : var(), p.after.isObject() ? p.after : var())) {
            return true;
        }
    }
    for (const auto& p : d.nodeGroups) {
        if (!same(p.before, p.after)) {
            return true;
        }
    }
    for (const auto& p : d.guides) {
        if (!same(p.before, p.after)) {
            return true;
        }
    }
    for (const auto& p : d.bounds) {
        if (p.before.getPosition() != p.after.getPosition()) {
            return true;
        }
    }
    for (const auto& p : d.probePositions) {
        if (p.before != p.after) {
            return true;
        }
    }
    for (const auto& p : d.parameters) {
        auto* node = graph.findNode(p.nodeId);
        auto* definition = node ? NodeDefinitionRegistry::instance().findParameter(node->kind, p.parameterId) : nullptr;
        if (definition && definition->persisted && value(p.before, *definition) != value(p.after, *definition)) {
            return true;
        }
    }
    return !d.changes.addedGuideAssignments.empty() || !d.changes.removedGuideAssignments.empty()
            || routingChanged(d.routing);
}

size_t JournalDelta::presentationBytes(const PresetPresentation& p) {
    size_t text {};
    for (const auto& tag : p.tags) {
        text += tag.getNumBytesAsUTF8();
    }
    return text + sizeof(p) + p.description.getNumBytesAsUTF8() + p.title.getNumBytesAsUTF8()
            + (p.preview ? p.preview->jpegData.getSize() : 0)
            + (p.sequence ? p.sequence->notes.size() * sizeof(PresetMidiNote)
                    + p.sequence->controls.size() * sizeof(PresetMidiControl) : 0)
            + p.spyNoteOffTimes.size() * 96 + p.comparisonSpyPins.size() * 48 + (size_t) p.tags.size() * 48;
}

void JournalDelta::account(Storage& storage, const GraphDelta& d) {
    size_t bytes = sizeof(d) + d.parameters.size() * sizeof(NodeParameterDelta)
            + d.bounds.size() * sizeof(NodeBoundsDelta) + d.nodeGroups.size() * sizeof(NodeGroupDelta)
            + d.probePositions.size() * sizeof(SignalProbePositionDelta) + d.guides.size() * sizeof(GuideCurveDelta)
            + d.changes.removedGuideAssignments.size() * sizeof(IndexedGuideAssignmentState)
            + d.changes.addedGuideAssignments.size() * sizeof(GuideCurveAssignment);
    for (const auto& group : d.nodeGroups) {
        for (auto* state : { &group.before, &group.after }) {
            if (*state) {
                bytes += (*state)->nodeIds.size() * sizeof(String) + (*state)->rationale.getNumBytesAsUTF8();
            }
        }
    }
    for (const auto& p : d.parameters) {
        bytes += p.after ? p.after->value.getNumBytesAsUTF8() : 0;
    }
    for (const auto& p : d.models) {
        bytes += sizeof(p);
        storage.emplace_back(p.before.get(), modelBytes(p.before));
        storage.emplace_back(p.after.get(), modelBytes(p.after));
    }
    for (const auto& guide : d.guides) {
        storage.emplace_back(guide.before.model.get(), modelBytes(guide.before.model));
        storage.emplace_back(guide.after.model.get(), modelBytes(guide.after.model));
    }
    for (const auto& editor : d.editorStates) {
        bytes += treeBytes(editor.before) + treeBytes(editor.after);
    }
    for (const auto& routing : d.routing) {
        bytes += sizeof(routing);
        if (auto* edges = std::get_if<EdgeRoutingDelta>(&routing)) {
            bytes += (edges->before.size() + edges->after.size()) * sizeof(IndexedEdgeState);
        } else {
            const auto& deletion = std::get<CableDeletionDelta>(routing);
            bytes += deletion.edges.size() * sizeof(IndexedEdgeState) + deletion.probes.size() * sizeof(IndexedProbeState);
        }
    }
    storage.emplace_back(&d, bytes);
}

void JournalDelta::account(Storage& storage, const NodeGraph& graph) {
    for (const auto& node : graph.getNodes()) {
        if (node.model) {
            storage.emplace_back(node.model.get(), modelBytes(node.model));
        }
    }
    for (const auto& guide : graph.getGuideCurves()) {
        storage.emplace_back(guide.model.get(), modelBytes(guide.model));
    }
    for (const auto& resource : graph.getAudioResources()) {
        storage.emplace_back(resource.samples.data(), resource.samples.capacity() * sizeof(float));
    }
    for (const auto& asset : graph.getGuideHeatmaps()) {
        storage.emplace_back(asset.get(), asset->encodedData().getSize()
                + (size_t) asset->width() * (size_t) asset->height() * 5);
    }
}

size_t JournalDelta::graphBytes(const NodeGraph& graph) {
    size_t bytes = sizeof(graph) + graph.getEdges().size() * sizeof(Edge)
            + graph.getSignalProbes().size() * sizeof(SignalProbe)
            + graph.getGuideCurves().size() * sizeof(GuideCurveResource)
            + graph.getGuideAssignments().size() * sizeof(GuideCurveAssignment)
            + graph.getNodeGroups().size() * sizeof(NodeGroup);
    for (const auto& node : graph.getNodes()) {
        bytes += sizeof(Node) + (node.inputs.size() + node.outputs.size()) * sizeof(Port)
                + node.parameters.size() * (sizeof(NodeParameter) + 64)
                + node.rationale.getNumBytesAsUTF8() + treeBytes(node.editorState);
    }
    return bytes;
}

}
