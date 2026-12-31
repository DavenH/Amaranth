#include <algorithm>
#include <functional>
#include <optional>
#include <unordered_map>
#include <unordered_set>

#include "UI/NodeCanvasAuthoring.h"

#include "Graph/GraphEdgeIndex.h"
#include "Graph/NodeParameterMap.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Envelope/EnvelopePurpose.h"
#include "UI/ModulationCableBundle.h"
#include "UI/NodeInputQuickCreate.h"
#include "UI/NodePortLayout.h"
#include "UI/NodeViewModule.h"

namespace CycleV2 {

namespace {

bool outputSideControlSupported(NodeKind kind) {
    return NodeViewModuleRegistry::instance()
            .moduleFor(kind)
            .capabilities()
            .outputSideControl;
}

bool hasEditor(NodeKind kind) {
    const auto& capabilities = NodeViewModuleRegistry::instance().moduleFor(kind).capabilities();
    return capabilities.expandedEditor;
}

float snapPanValue(float value) {
    const float normalized = jlimit(0.f, 1.f, value);
    if (normalized <= 0.05f) {
        return 0.f;
    }
    if (normalized >= 0.45f && normalized <= 0.55f) {
        return 0.5f;
    }
    if (normalized >= 0.95f) {
        return 1.f;
    }
    return normalized;
}

}

NodeCanvasAuthoring::NodeCanvasAuthoring(
        GraphDocument& documentToUse,
        GraphCommandDispatcher& commandsToUse,
        GraphPresentationModel& presentationToUse,
        NodeEditorCommands& editorCommandsToUse) :
        document(documentToUse)
    ,   commands(commandsToUse)
    ,   presentation(presentationToUse)
    ,   editorCommands(editorCommandsToUse) {
}

void NodeCanvasAuthoring::setSession(NodeCanvasAuthoringSession sessionToUse) {
    authoringSession = std::move(sessionToUse);
    if (authoringSession.selectedNodeIds.empty()
            && authoringSession.selectedNodeId.isNotEmpty()) {
        authoringSession.selectedNodeIds.push_back(authoringSession.selectedNodeId);
    }
}

void NodeCanvasAuthoring::selectNode(const String& nodeId) {
    authoringSession.selectedNodeId = nodeId;
    authoringSession.selectedNodeIds.clear();
    if (nodeId.isNotEmpty()) {
        authoringSession.selectedNodeIds.push_back(nodeId);
    }
    authoringSession.selectedEdgeIndex = -1;
}

void NodeCanvasAuthoring::makeNodePrimary(const String& nodeId) {
    if (!isNodeSelected(nodeId)) {
        selectNode(nodeId);
        return;
    }
    authoringSession.selectedNodeId = nodeId;
    authoringSession.selectedEdgeIndex = -1;
}

bool NodeCanvasAuthoring::toggleNodeSelection(const String& nodeId) {
    auto& selected = authoringSession.selectedNodeIds;
    const auto found = std::find(selected.begin(), selected.end(), nodeId);
    if (found != selected.end()) {
        selected.erase(found);
        if (authoringSession.selectedNodeId == nodeId) {
            authoringSession.selectedNodeId = selected.empty() ? String() : selected.back();
        }
        return false;
    }

    selected.push_back(nodeId);
    authoringSession.selectedNodeId = nodeId;
    authoringSession.selectedEdgeIndex = -1;
    return true;
}

bool NodeCanvasAuthoring::addNodesToSelection(const std::vector<String>& nodeIds) {
    bool changed = false;
    for (const auto& nodeId : nodeIds) {
        if (nodeId.isEmpty()
                || findNode(nodeId) == nullptr
                || isNodeSelected(nodeId)) {
            continue;
        }
        authoringSession.selectedNodeIds.push_back(nodeId);
        changed = true;
    }

    if (authoringSession.selectedNodeId.isEmpty()
            && !authoringSession.selectedNodeIds.empty()) {
        authoringSession.selectedNodeId = authoringSession.selectedNodeIds.front();
    }
    if (changed) {
        authoringSession.selectedEdgeIndex = -1;
    }
    return changed;
}

bool NodeCanvasAuthoring::isNodeSelected(const String& nodeId) const {
    const auto& selected = authoringSession.selectedNodeIds;
    return std::find(selected.begin(), selected.end(), nodeId) != selected.end();
}

void NodeCanvasAuthoring::selectEdge(int edgeIndex) {
    authoringSession.selectedNodeId = {};
    authoringSession.selectedNodeIds.clear();
    authoringSession.selectedEdgeIndex = edgeIndex;
}

bool NodeCanvasAuthoring::clearSelection() {
    if (authoringSession.selectedNodeId.isEmpty()
            && authoringSession.expandedNodeId.isEmpty()
            && authoringSession.selectedEdgeIndex < 0) {
        return false;
    }

    clearDocumentSelection();
    return true;
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::saveGraph(const File& file, std::optional<PresetPreviewImage> preview) {
    const bool saved = document.save(file, std::move(preview));
    return handledResult(saved, saved ? "Saved " + file.getFileName() : "Save failed", { true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::loadGraph(const File& file) {
    presentation.cancelPendingRefreshes();
    if (!document.load(file)) {
        return handledResult(false, "Open failed", { true });
    }

    clearDocumentSelection();
    presentation.restorePresetControls(document.presentation());
    refreshPresentation();
    return restoredDocumentResult("Opened " + file.getFileName());
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::saveSnapshot(const File& file) {
    const bool saved = document.save(file);
    return handledResult(saved, saved ? "Saved snapshot" : "Save failed", { true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::loadSnapshot(const File& file) {
    if (!file.existsAsFile()) {
        return handledResult(false, "No snapshot", { true });
    }
    presentation.cancelPendingRefreshes();
    if (!document.load(file)) {
        return handledResult(false, "Load failed", { true });
    }

    clearDocumentSelection();
    presentation.restorePresetControls(document.presentation());
    refreshPresentation();
    return restoredDocumentResult("Loaded snapshot");
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::undo() {
    if (!document.nextUndoIsExplanation()) {
        presentation.cancelPendingRefreshes();
    }
    if (!document.undo()) {
        return handledResult(false, "Nothing to undo", { true });
    }

    return restoreGraphJson({}, "Undo");
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::redo() {
    if (!document.nextRedoIsExplanation()) {
        presentation.cancelPendingRefreshes();
    }
    if (!document.redo()) {
        return handledResult(false, "Nothing to redo", { true });
    }

    return restoreGraphJson({}, "Redo");
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::restoreGraphJson(
        const String& json,
        const String& statusMessage) {
    if (json.isNotEmpty() && !document.loadJson(json, false)) {
        return handledResult(false, "Restore failed", { true });
    }

    if (json.isEmpty() && document.lastChange().explanationsChanged) {
        return handledResult(true, statusMessage, { true });
    }
    if (json.isNotEmpty() || document.lastChange().topologyChanged) {
        presentation.restorePresetControls(document.presentation());
    }
    reconcileDocumentSelection();
    refreshPresentation();
    return restoredDocumentResult(statusMessage);
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::openEditor(const String& nodeId) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || !hasEditor(node->kind)) {
        return {};
    }

    selectNode(nodeId);
    authoringSession.expandedNodeId = nodeId;
    return handledResult(true, "Opened editor: " + nodeId, { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::addNode(NodeKind kind, Point<float> position) {
    const auto edit = commands.addNode(kind, position);
    if (!edit.succeeded()) {
        return graphEditResult(edit, {}, {});
    }

    authoringSession.expandedNodeId = {};
    return graphEditResult(edit, "Node added: " + edit.nodeId, edit.nodeId, { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::createInputSource(
        const PortAddress& destination) {
    const Node* destinationNode = document.graph().findNode(destination.nodeId);
    const GraphEdgeIndex edgeIndex(document.graph().getEdges());
    if (!NodeInputQuickCreate::canCreate(destinationNode, destination, edgeIndex)) {
        return handledResult(false,
                "Port is occupied or has no quick-create source",
                { true });
    }
    const auto source = NodeInputQuickCreate::sourceFor(*destinationNode, destination);
    jassert(source.has_value());

    const NodeInputQuickCreateLayout layout = NodeInputQuickCreate::layoutFor(
            document.graph(), *destinationNode, destination, *source);
    commands.beginCompoundEdit();
    for (const auto& move : layout.moves) {
        const auto moved = commands.moveNode(move.nodeId, move.position);
        if (!moved.succeeded()) {
            commands.cancelCompoundEdit();
            return graphEditResult(moved, "Could not make room for source", {});
        }
    }
    const auto added = commands.addNode(source->kind, layout.position);
    if (!added.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(added, "Could not create source", {});
    }
    if (source->envelopePurpose.isNotEmpty()) {
        const auto purpose = commands.setNodeParameter(
                added.nodeId, "purpose", "Purpose", source->envelopePurpose);
        if (!purpose.succeeded()) {
            commands.cancelCompoundEdit();
            return graphEditResult(purpose, "Could not set envelope purpose", {});
        }
        const Node* envelope = commands.editingGraph().findNode(added.nodeId);
        if (envelope == nullptr || envelope->model == nullptr) {
            commands.cancelCompoundEdit();
            return handledResult(false, "Envelope model is missing", { true });
        }
        EnvelopeNodeModel defaultModel(
                envelopePurposeFromString(source->envelopePurpose));
        const uint64_t revision = envelope->model->revision();
        const auto model = CurveNodeModelState::copyOf(
                defaultModel, 0.5f, 0.5f, revision + 1);
        const auto replaced = commands.replaceNodeModel(
                added.nodeId, revision, model);
        if (!replaced.succeeded()) {
            commands.cancelCompoundEdit();
            return graphEditResult(replaced, "Could not set envelope shape", {});
        }
    }

    const PortAddress output { added.nodeId, source->outputPortId, false };
    const auto routes = ModulationCableBundle::routes(document.graph(), output, destination);
    GraphEditResult connectedEdit;
    if (routes.empty()) {
        connectedEdit = commands.connect(output, destination);
    } else {
        for (const auto& route : routes) {
            connectedEdit = commands.connect(route.source, route.destination);
            if (!connectedEdit.succeeded()) {
                break;
            }
        }
    }
    if (!connectedEdit.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(connectedEdit, "Could not connect source", {});
    }

    commands.commitCompoundEdit();
    authoringSession.expandedNodeId = {};
    auto result = graphEditResult(
            connectedEdit, "Created " + labelForNodeKind(source->kind),
            added.nodeId, { true, true, false });
    result.nodeId = added.nodeId;
    return result;
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::insertPanIntoEdge(
        int edgeIndex,
        Point<float> position) {
    if (edgeIndex < 0 || edgeIndex >= (int) document.graph().getEdges().size()) {
        return {};
    }

    commands.beginCompoundEdit();
    const auto added = commands.addNode(NodeKind::SpectralLayer, position);
    if (!added.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(added, "Could not add panning", {});
    }

    const auto spliced = commands.spliceNodeIntoEdge((size_t) edgeIndex, added.nodeId);
    if (!spliced.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(spliced, "Cable does not support panning", {});
    }

    commands.commitCompoundEdit();
    authoringSession.expandedNodeId = {};
    return graphEditResult(
            spliced,
            "Panning added to cable",
            added.nodeId,
            { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::removePanFromCable(const String& nodeId) {
    const Node* pan = document.graph().findNode(nodeId);
    if (pan == nullptr || pan->kind != NodeKind::SpectralLayer) {
        return {};
    }

    std::optional<PortAddress> source;
    std::optional<PortAddress> destination;
    for (const auto& edge : document.graph().getEdges()) {
        if (edge.destNodeId == nodeId && edge.destPortId == "in") {
            source = PortAddress { edge.sourceNodeId, edge.sourcePortId, false };
        } else if (edge.sourceNodeId == nodeId && edge.sourcePortId == "out") {
            destination = PortAddress { edge.destNodeId, edge.destPortId, true };
        }
    }
    if (!source.has_value() || !destination.has_value()) {
        return handledResult(false, "Panning cable is incomplete", { true });
    }

    commands.beginCompoundEdit();
    const auto removed = commands.removeNode(nodeId);
    if (!removed.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(removed, "Could not stop panning", nodeId);
    }
    const auto connected = commands.connect(*source, *destination);
    if (!connected.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(connected, "Could not reconnect cable", nodeId);
    }
    commands.commitCompoundEdit();
    return graphEditResult(
            connected,
            "Panning removed from cable",
            {},
            { true, true, true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::moveNode(
        const String& nodeId,
        Point<float> position) {
    if (findNode(nodeId) == nullptr) {
        return {};
    }

    return graphEditResult(
            commands.moveNode(nodeId, position),
            "Node moved: " + nodeId,
            nodeId,
            { true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::toggleSignalProbe(
        int edgeIndex,
        float tapPosition) {
    if (edgeIndex < 0 || edgeIndex >= (int) document.graph().getEdges().size()) {
        return {};
    }
    return graphEditResult(
            commands.toggleSignalProbe((size_t) edgeIndex, tapPosition),
            "Signal probe toggled",
            {},
            { true, false, true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::removeSignalProbe(const String& probeId) {
    return graphEditResult(
            commands.removeSignalProbe(probeId),
            "Signal probe removed",
            {},
            { true, false, true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::removeGuideCurve(const String& guideId) {
    return graphEditResult(
            commands.removeGuideCurve(guideId),
            "Guide Curve deleted",
            {},
            { true, false, true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::reattachSignalProbe(
        const String& probeId,
        int edgeIndex,
        float tapPosition) {
    if (edgeIndex < 0 || edgeIndex >= (int) document.graph().getEdges().size()) {
        return {};
    }
    return graphEditResult(
            commands.reattachSignalProbe(probeId, (size_t) edgeIndex, tapPosition),
            "Signal probe reattached",
            {},
            { true, false, true });
}

void NodeCanvasAuthoring::beginNodeMoveGesture() {
    commands.beginCompoundEdit();
}

bool NodeCanvasAuthoring::resizeNodeDuringGesture(
        const String& nodeId,
        Rectangle<float> bounds) {
    return commands.resizeNode(nodeId, bounds).succeeded();
}

bool NodeCanvasAuthoring::moveSelectedNodesDuringGesture(
        const std::vector<String>& nodeIds,
        const String& primaryNodeId,
        Rectangle<float> primaryBounds) {
    const Node* primary = commands.editingGraph().findNode(primaryNodeId);
    if (primary == nullptr || nodeIds.empty()) {
        return false;
    }

    const Point<float> offset = primaryBounds.getPosition()
            - primary->bounds.getPosition();
    return commands.translateNodes(nodeIds, offset).succeeded();
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::commitNodeMoveGesture() {
    const bool changed = commands.commitCompoundEdit();
    if (changed) {
        refreshPresentation();
    }

    NodeCanvasAuthoringResult result = handledResult(
            true,
            changed ? "Node moved" : String(),
            { changed });
    result.graphChanged = changed;
    return result;
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::connectPorts(
        const PortAddress& source,
        const PortAddress& destination) {
    const auto bundleRoutes = ModulationCableBundle::routes(
            document.graph(),
            source,
            destination);
    if (!bundleRoutes.empty()) {
        commands.beginCompoundEdit();
        GraphEditResult edit;
        for (const auto& route : bundleRoutes) {
            edit = commands.connect(route.source, route.destination);
            if (!edit.succeeded()) {
                commands.cancelCompoundEdit();
                return graphEditResult(edit, {}, {});
            }
        }
        commands.commitCompoundEdit();
        return graphEditResult(
                edit,
                "Connected modulation bundle " + source.nodeId
                        + " -> " + destination.nodeId,
                destination.input ? destination.nodeId : source.nodeId,
                { true });
    }

    const auto edit = commands.connect(source, destination);
    return graphEditResult(
            edit,
            "Connected " + source.nodeId + "." + source.portId
                    + " -> " + destination.nodeId + "." + destination.portId,
            destination.nodeId,
            { true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::deleteNode(const String& nodeId) {
    const auto edit = commands.removeNode(nodeId);
    if (!edit.succeeded()) {
        return graphEditResult(edit, {}, {});
    }

    const bool editorClosed = authoringSession.expandedNodeId == nodeId;
    clearDocumentSelection();
    return graphEditResult(edit, "Node deleted: " + nodeId, {}, { true, editorClosed, true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::deleteEdge(int edgeIndex) {
    if (edgeIndex < 0 || edgeIndex >= (int) document.graph().getEdges().size()) {
        return {};
    }

    const auto bundleIndices = ModulationCableBundle::edgeIndices(document.graph(), edgeIndex);
    std::vector<size_t> indices(bundleIndices.begin(), bundleIndices.end());
    const auto edit = commands.removeCable(indices);
    if (!edit.succeeded()) {
        return graphEditResult(edit, {}, {});
    }
    const bool editorClosed = authoringSession.expandedNodeId.isNotEmpty()
            && document.graph().findNode(authoringSession.expandedNodeId) == nullptr;
    reconcileDocumentSelection();
    return graphEditResult(edit, "Edge deleted: " + String(edgeIndex), {}, { true, editorClosed, true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::setNodeParameter(
        const String& nodeId,
        const String& parameterId,
        const String& label,
        const String& value) {
    if (findNode(nodeId) == nullptr || parameterId.isEmpty()) {
        return {};
    }

    return graphEditResult(
            commands.setNodeParameter(
                    nodeId,
                    parameterId,
                    label.isEmpty() ? parameterId : label,
                    value),
            "Parameter set: " + nodeId + "." + parameterId,
            nodeId,
            { true, true });
}

bool NodeCanvasAuthoring::getNodeParameter(
        const String& nodeId,
        const String& parameterId,
        String& value) const {
    const Node* node = findNode(nodeId);
    if (node == nullptr) {
        return false;
    }

    const NodeParameterMap parameters(*node);
    if (parameters.contains(parameterId)) {
        value = parameters.stringValue(parameterId);
        return true;
    }

    return false;
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::setTrimeshMorph(
        const String& nodeId,
        const String& axis,
        float value) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::TrilinearMesh
            || (axis != "yellow" && axis != "red" && axis != "blue")) {
        return {};
    }

    authoringSession.expandedNodeId = nodeId;
    if (!editorCommands.beginTrimeshMorphEdit(nodeId, axis, jlimit(0.f, 1.f, value))) {
        return handledResult(false, {}, { false, true, false });
    }

    editorCommands.endTrimeshMorphEdit();
    selectNode(nodeId);
    return handledResult(true, "Morph set: " + nodeId + "." + axis, { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::setTrimeshPrimaryAxis(
        const String& nodeId,
        const String& axis) {
    if (findNode(nodeId) == nullptr) {
        return {};
    }

    authoringSession.expandedNodeId = nodeId;
    const bool changed = editorCommands.setTrimeshPrimaryAxisValue(nodeId, axis);
    return handledResult(changed, changed ? "Primary axis: " + axis : String(), { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::toggleTrimeshLink(
        const String& nodeId,
        const String& axis) {
    if (findNode(nodeId) == nullptr) {
        return {};
    }

    authoringSession.expandedNodeId = nodeId;
    const bool changed = editorCommands.toggleTrimeshLinkAxisValue(nodeId, axis);
    return handledResult(changed, changed ? "Link toggled: " + axis : String(), { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::selectTrimeshVertex(
        const String& nodeId,
        int vertexIndex) {
    if (findNode(nodeId) == nullptr) {
        return {};
    }

    authoringSession.expandedNodeId = nodeId;
    const bool selected = editorCommands.selectTrimeshVertexIndex(nodeId, vertexIndex);
    return handledResult(selected, {}, { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::setTrimeshVertexParameter(
        const String& nodeId,
        const String& parameterId,
        float value) {
    if (findNode(nodeId) == nullptr) {
        return {};
    }

    authoringSession.expandedNodeId = nodeId;
    if (!editorCommands.beginTrimeshVertexParameterEdit(
            nodeId,
            parameterId,
            jlimit(0.f, 1.f, value))) {
        editorCommands.endTrimeshVertexParameterEdit();
        return handledResult(false, {}, { false, true, false });
    }

    editorCommands.endTrimeshVertexParameterEdit();
    selectNode(nodeId);
    return handledResult(true, "Vertex parameter set: " + parameterId, { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::spliceSelectedNodeIntoEdge(int edgeIndex) {
    const Node* node = findNode(authoringSession.selectedNodeId);
    const auto& edges = document.graph().getEdges();
    if (node == nullptr || edgeIndex < 0 || edgeIndex >= (int) edges.size()) {
        return {};
    }

    const String selectedNodeId = node->id;
    const Edge originalEdge = edges[(size_t) edgeIndex];
    commands.beginCompoundEdit();
    const auto edit = commands.spliceNodeIntoEdge((size_t) edgeIndex, selectedNodeId);

    if (!edit.succeeded()) {
        commands.cancelCompoundEdit();
        const String status = edit.code == GraphEditCode::ValidationRejected
                ? "Cable insert incompatible"
                : String();
        return graphEditResult(edit, status, selectedNodeId);
    }

    spaceNodesAfterSplice(originalEdge.sourceNodeId, edit.nodeId, originalEdge.destNodeId);
    commands.commitCompoundEdit();

    authoringSession.expandedNodeId = {};
    return graphEditResult(
            edit,
            "Inserted node into cable",
            edit.nodeId,
            { true, true, false });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::cycleOperationPortLayout(const String& nodeId) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || !supportsOperationPortLayout(*node)) {
        return {};
    }

    const OperationPortLayout layout = nextOperationPortLayout(operationPortLayout(*node));
    const auto edit = commands.editNodePresentation(nodeId, [layout](Node& edited) {
        applyOperationPortLayout(edited, layout);
    });

    return graphEditResult(edit, {}, nodeId, { true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::cycleSinglePortLayout(const String& nodeId) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || !supportsSinglePortLayout(*node)) {
        return {};
    }

    const SinglePortLayout layout = nextSinglePortLayout(singlePortLayout(*node));
    const auto edit = commands.editNodePresentation(nodeId, [layout](Node& edited) {
        applySinglePortLayout(edited, layout);
    });
    return graphEditResult(edit, {}, nodeId, { true });
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::cycleOutputSide(const String& nodeId) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || !outputSideControlSupported(node->kind) || node->outputs.empty()) {
        return {};
    }

    const PortSide side = nextOutputPortSide(*node);
    const auto edit = commands.editNodePresentation(nodeId, [side](Node& edited) {
        edited.outputs[0].side = side;
    });
    return graphEditResult(edit, {}, nodeId, { true });
}

bool NodeCanvasAuthoring::beginSpectralPanGesture(const String& nodeId) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::SpectralLayer) {
        return false;
    }

    commands.beginCompoundEdit();
    spectralPanGestureNodeId = nodeId;
    spectralPanGestureChanged = false;
    selectNode(nodeId);
    return true;
}

bool NodeCanvasAuthoring::updateSpectralPanGesture(float value) {
    if (spectralPanGestureNodeId.isEmpty()) {
        return false;
    }

    const String normalized = String(snapPanValue(value), 6);
    const auto result = commands.setNodeParameter(
            spectralPanGestureNodeId,
            "pan",
            "Pan",
            normalized);
    spectralPanGestureChanged = spectralPanGestureChanged || result.changed;
    authoringSession.statusMessage = "Pan: " + normalized;
    return result.succeeded();
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::endSpectralPanGesture() {
    if (spectralPanGestureNodeId.isEmpty()) {
        return {};
    }

    const String nodeId = std::move(spectralPanGestureNodeId);
    const bool changed = spectralPanGestureChanged;
    spectralPanGestureChanged = false;
    commands.commitCompoundEdit();
    refreshPresentation();
    return {
            true,
            true,
            changed,
            GraphEditCode::Connected,
            nodeId,
            { true, false, true }
    };
}

bool NodeCanvasAuthoring::beginOutputGainGesture(const String& nodeId) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::Gain) {
        return false;
    }

    commands.beginTransientEdit();
    outputGainGestureNodeId = nodeId;
    outputGainGestureChanged = false;
    selectNode(nodeId);
    return true;
}

bool NodeCanvasAuthoring::updateOutputGainGesture(float value) {
    if (outputGainGestureNodeId.isEmpty()) {
        return false;
    }

    const String normalized = String(jlimit(0.f, 1.f, value), 6);
    const auto result = commands.setNodeParameter(
            outputGainGestureNodeId,
            "gain",
            "Gain",
            normalized);
    outputGainGestureChanged = outputGainGestureChanged || result.changed;
    authoringSession.statusMessage = "Output gain: " + normalized;
    return result.succeeded();
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::endOutputGainGesture() {
    if (outputGainGestureNodeId.isEmpty()) {
        return {};
    }

    const String nodeId = std::move(outputGainGestureNodeId);
    const bool changed = outputGainGestureChanged;
    outputGainGestureChanged = false;
    commands.commitTransientEdit();
    refreshPresentation();
    return {
            true,
            true,
            changed,
            GraphEditCode::Connected,
            nodeId,
            { true, false, true }
    };
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::setTransformMode(
        const String& nodeId,
        TransformMode mode) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || !TransformCompactEditor::supports(node->kind)) {
        return {};
    }

    const String value = TransformCompactEditor::parameterValue(mode);
    if (NodeParameterMap(*node).stringValue("mode") == value) {
        return handledResult(true, TransformCompactEditor::status(node->kind, mode), { true });
    }

    commands.beginCompoundEdit();
    const auto parameterEdit = commands.setNodeParameter(nodeId, "mode", "Mode", value);
    if (!parameterEdit.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(parameterEdit, {}, {});
    }

    const NodeKind kind = node->kind;
    const auto presentationEdit = commands.editNodePresentation(nodeId, [kind, mode](Node& edited) {
        edited.subtitle = TransformCompactEditor::subtitle(kind, mode);
    });
    if (!presentationEdit.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(presentationEdit, {}, {});
    }

    commands.commitCompoundEdit();
    selectNode(nodeId);
    refreshPresentation();
    authoringSession.statusMessage = TransformCompactEditor::status(kind, mode);
    return { true, true, true, GraphEditCode::Connected, nodeId, { true, false, true } };
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::graphEditResult(
        const GraphEditResult& edit,
        const String& statusMessage,
        const String& selectedNodeId,
        NodeCanvasAuthoringEffects effects) {
    NodeCanvasAuthoringResult result;
    result.handled = true;
    result.succeeded = edit.succeeded();
    result.graphChanged = edit.succeeded() && edit.changed;
    result.graphEditCode = edit.code;
    result.nodeId = edit.nodeId;
    result.effects = effects;

    if (!edit.succeeded()) {
        if (statusMessage.isNotEmpty()) {
            authoringSession.statusMessage = statusMessage;
        }
        return result;
    }

    if (selectedNodeId.isNotEmpty()) {
        selectNode(selectedNodeId);
    } else {
        authoringSession.selectedEdgeIndex = -1;
    }
    refreshPresentation();
    authoringSession.statusMessage = statusMessage;
    return result;
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::handledResult(
        bool succeeded,
        const String& statusMessage,
        NodeCanvasAuthoringEffects effects) {
    authoringSession.statusMessage = statusMessage;
    return { true, succeeded, false, GraphEditCode::Connected, {}, effects };
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::restoredDocumentResult(
        const String& statusMessage) {
    authoringSession.statusMessage = statusMessage;
    return {
            true,
            true,
            true,
            GraphEditCode::Connected,
            {},
            { true, true, true }
    };
}

NodeCanvasAuthoringResult NodeCanvasAuthoring::setVoiceContextParameter(
        const String& nodeId,
        const String& parameterId,
        const String& label,
        const String& value,
        const String& statusMessage) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::VoiceContext) {
        return {};
    }
    if (NodeParameterMap(*node).stringValue(parameterId) == value) {
        return handledResult(true, statusMessage, { true });
    }

    commands.beginCompoundEdit();
    const auto parameterEdit = commands.setNodeParameter(nodeId, parameterId, label, value);
    if (!parameterEdit.succeeded()) {
        commands.cancelCompoundEdit();
        return graphEditResult(parameterEdit, {}, {});
    }

    if (parameterId == "domain") {
        const auto presentationEdit = commands.editNodePresentation(nodeId, [value](Node& edited) {
            edited.subtitle = value == "spectral" ? "spectral start" : "waveform start";
        });
        if (!presentationEdit.succeeded()) {
            commands.cancelCompoundEdit();
            return graphEditResult(presentationEdit, {}, {});
        }
    }

    commands.commitCompoundEdit();
    selectNode(nodeId);
    refreshPresentation();
    authoringSession.statusMessage = statusMessage;
    return { true, true, true, GraphEditCode::Connected, nodeId, { true, false, true } };
}

void NodeCanvasAuthoring::refreshPresentation() {
    presentation.refresh(document.graph(), document.revision(), document.lastChange());
}

void NodeCanvasAuthoring::clearDocumentSelection() {
    authoringSession.selectedNodeId = {};
    authoringSession.selectedNodeIds.clear();
    authoringSession.expandedNodeId = {};
    authoringSession.selectedEdgeIndex = -1;
    authoringSession.spliceTargetEdgeIndex = -1;
}

void NodeCanvasAuthoring::reconcileDocumentSelection() {
    const NodeGraph& restored = document.graph();
    auto& selected = authoringSession.selectedNodeIds;
    selected.erase(std::remove_if(selected.begin(), selected.end(),
            [&restored](const String& id) {
                return restored.findNode(id) == nullptr;
            }), selected.end());

    if (restored.findNode(authoringSession.selectedNodeId) == nullptr) {
        authoringSession.selectedNodeId = selected.empty() ? String() : selected.front();
    }
    const Node* expanded = restored.findNode(authoringSession.expandedNodeId);
    if (expanded == nullptr || !hasEditor(expanded->kind)) {
        authoringSession.expandedNodeId = {};
    }
    authoringSession.selectedEdgeIndex = -1;
    authoringSession.spliceTargetEdgeIndex = -1;
}

void NodeCanvasAuthoring::spaceNodesAfterSplice(
        const String& upstreamNodeId,
        const String& insertedNodeId,
        const String& downstreamNodeId) {
    constexpr float neighbourSpacing = 56.f;
    const Node* upstreamNode = findNode(upstreamNodeId);
    const Node* insertedNode = findNode(insertedNodeId);
    if (upstreamNode == nullptr || insertedNode == nullptr) {
        return;
    }

    const float desiredInsertedLeft = upstreamNode->bounds.getRight() + neighbourSpacing;
    if (insertedNode->bounds.getX() < desiredInsertedLeft) {
        commands.resizeNode(insertedNodeId, insertedNode->bounds.withX(desiredInsertedLeft));
    }

    insertedNode = findNode(insertedNodeId);
    const Node* downstreamNode = findNode(downstreamNodeId);
    if (insertedNode == nullptr || downstreamNode == nullptr) {
        return;
    }

    const float desiredDownstreamLeft = insertedNode->bounds.getRight() + neighbourSpacing;
    const float xOffset = desiredDownstreamLeft - downstreamNode->bounds.getX();
    if (xOffset <= 0.f) {
        return;
    }

    std::unordered_map<std::string, std::vector<String>> adjacency;
    for (const auto& edge : document.graph().getEdges()) {
        adjacency[edge.sourceNodeId.toStdString()].push_back(edge.destNodeId);
    }

    std::vector<String> downstreamNodeIds { downstreamNodeId };
    std::unordered_set<std::string> visited { downstreamNodeId.toStdString() };
    for (size_t index = 0; index < downstreamNodeIds.size(); ++index) {
        const auto found = adjacency.find(downstreamNodeIds[index].toStdString());
        if (found == adjacency.end()) {
            continue;
        }

        for (const auto& candidate : found->second) {
            if (candidate == insertedNodeId || !visited.insert(candidate.toStdString()).second) {
                continue;
            }

            downstreamNodeIds.push_back(candidate);
        }
    }

    commands.translateNodes(downstreamNodeIds, { xOffset, 0.f });
}

const Node* NodeCanvasAuthoring::findNode(const String& nodeId) const {
    return document.graph().findNode(nodeId);
}

}
