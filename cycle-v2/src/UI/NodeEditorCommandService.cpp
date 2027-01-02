#include "UI/NodeEditorHost.h"

#include "Graph/NodeParameterMap.h"
#include "Graph/MeshDimensionality.h"
#include "Runtime/FingerprintBuilder.h"
#include "Nodes/Curve/Editor/CurveEditorWidget.h"
#include "Nodes/Curve/Model/CurveNodeModels.h"
#include "Nodes/Trimesh/Editor/TrimeshGuideAttachmentMenu.h"
#include "Nodes/Trimesh/Model/TrimeshMeshState.h"
#include "Nodes/Trimesh/Model/TrimeshMorphValue.h"
#include "Nodes/Trimesh/Editor/TrimeshWidget.h"

namespace CycleV2 {

namespace {

class ScopedNodeEditorOperation final {
public:
    ScopedNodeEditorOperation(
            NodeEditorPerformanceObserver* observerToUse,
            NodeEditorPerformanceOperation operationToUse) :
            observer(observerToUse)
        ,   operation(operationToUse)
        ,   startedAt(Time::getMillisecondCounterHiRes()) {
    }

    ~ScopedNodeEditorOperation() {
        if (observer != nullptr) {
            observer->nodeEditorOperationCompleted(
                    operation,
                    (uint64_t) ((Time::getMillisecondCounterHiRes() - startedAt) * 1000.0));
        }
    }

private:
    NodeEditorPerformanceObserver* observer;
    NodeEditorPerformanceOperation operation;
    double startedAt;
};

var editorStateWithSelectedVertex(const Node& node, int vertexId) {
    auto result = std::make_unique<DynamicObject>();
    if (const auto* current = node.editorState.getDynamicObject()) {
        for (const auto& property : current->getProperties()) {
            result->setProperty(property.name, property.value);
        }
    }
    result->setProperty("selectedVertexId", vertexId);
    return var(result.release());
}

}

NodeEditorCommandService::NodeEditorCommandService(
        Component& ownerToUse,
        GraphDocument& documentToUse,
        GraphCommandDispatcher& commandsToUse,
        NodeEditorPresentation& presentationToUse,
        NodeEditorResources& resourcesToUse,
        NodeEditorPerformanceObserver* performanceObserverToUse) :
        owner               (&ownerToUse)
    ,   document            (documentToUse)
    ,   commands            (commandsToUse)
    ,   presentation        (presentationToUse)
    ,   resources           (resourcesToUse)
    ,   performanceObserver (performanceObserverToUse)
    ,   modelCommands       (documentToUse, commandsToUse, presentationToUse) {
}

const Node* NodeEditorCommandService::findNode(const String& nodeId) const {
    return commands.editingGraph().findNode(nodeId);
}

bool NodeEditorCommandService::beginNodeParameterEdit(
        const String& nodeId,
        const String& parameterId,
        const String& label,
        float value) {
    if (findNode(nodeId) == nullptr) {
        return false;
    }
    if (!presentation.beginNodeEditorGesture(nodeId, commands, document)) {
        return false;
    }
    activeParameterNodeId = nodeId;
    activeParameterId = parameterId;
    activeParameterLabel = label;
    activeParameterField = parameterId;
    presentation.selectEditedNode(nodeId);
    return updateNodeParameterEditValue(value);
}

bool NodeEditorCommandService::updateNodeParameterEditValue(float value) {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            NodeEditorPerformanceOperation::NodeParameterUpdate);
    if (activeParameterNodeId.isEmpty() || activeParameterId.isEmpty()) {
        return false;
    }
    const auto result = commands.setNodeParameter(
            activeParameterNodeId,
            activeParameterId,
            activeParameterLabel,
            String(value, 6));
    if (!result.succeeded()) {
        return false;
    }
    if (!result.changed) {
        return true;
    }
    presentation.recordNodeEditorMovement(
            activeParameterNodeId,
            activeParameterId,
            static_cast<uint64_t>(String(value, 9).hashCode64()),
            UpdateProduct::LocalSlice);
    presentation.repaintNodeEditor(false);
    return true;
}

bool NodeEditorCommandService::beginNodeParameterPairEdit(
        const String& nodeId,
        const String& firstParameterId,
        const String& firstLabel,
        float firstValue,
        const String& secondParameterId,
        const String& secondLabel,
        float secondValue) {
    if (findNode(nodeId) == nullptr) {
        return false;
    }
    if (!presentation.beginNodeEditorGesture(nodeId, commands, document)) {
        return false;
    }
    activeParameterNodeId = nodeId;
    activeParameterId = firstParameterId;
    activeParameterLabel = firstLabel;
    secondaryParameterId = secondParameterId;
    secondaryParameterLabel = secondLabel;
    activeParameterField = firstParameterId + "+" + secondParameterId;
    presentation.selectEditedNode(nodeId);
    return updateNodeParameterPairEditValues(firstValue, secondValue);
}

bool NodeEditorCommandService::updateNodeParameterPairEditValues(
        float firstValue,
        float secondValue) {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            NodeEditorPerformanceOperation::NodeParameterUpdate);
    if (activeParameterNodeId.isEmpty() || activeParameterId.isEmpty()
            || secondaryParameterId.isEmpty()) {
        return false;
    }
    const auto first = commands.setNodeParameter(
            activeParameterNodeId,
            activeParameterId,
            activeParameterLabel,
            String(firstValue, 6));
    const auto second = commands.setNodeParameter(
            activeParameterNodeId,
            secondaryParameterId,
            secondaryParameterLabel,
            String(secondValue, 6));
    if (!first.succeeded() || !second.succeeded()) {
        return false;
    }
    if (!first.changed && !second.changed) {
        return true;
    }
    const uint64_t fingerprint = FingerprintBuilder(
            static_cast<uint64_t>(String(firstValue, 9).hashCode64()))
            .add(String(secondValue, 9))
            .value();
    presentation.recordNodeEditorMovement(
            activeParameterNodeId,
            activeParameterField,
            fingerprint,
            UpdateProduct::LocalSlice);
    presentation.repaintNodeEditor(false);
    return true;
}

void NodeEditorCommandService::endNodeParameterEdit() {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            NodeEditorPerformanceOperation::NodeParameterCommit);
    if (activeParameterNodeId.isEmpty()) {
        return;
    }
    presentation.finishNodeEditorGesture(
            activeParameterNodeId,
            commands,
            document);
    activeParameterNodeId = {};
    activeParameterId = {};
    activeParameterLabel = {};
    secondaryParameterId = {};
    secondaryParameterLabel = {};
    activeParameterField = {};
}

bool NodeEditorCommandService::setNodeParameterValue(
        const String& nodeId,
        const String& parameterId,
        const String& label,
        float value) {
    const Node* node = findNode(nodeId);
    if (node == nullptr) {
        return false;
    }
    const ParameterDefinition* definition =
            NodeDefinitionRegistry::instance().findParameter(node->kind, parameterId);
    const String serializedValue = definition != nullptr
                    && definition->type == ParameterType::Boolean
            ? String(value >= 0.5f ? 1 : 0)
            : String(value, 6);
    const auto result = commands.setNodeParameter(
            nodeId, parameterId, label, serializedValue);
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.rebindNodeEditor();
    presentation.repaintNodeEditor(false);
    return true;
}

bool NodeEditorCommandService::setNodeParameterText(
        const String& nodeId,
        const String& parameterId,
        const String& label,
        const String& value) {
    const auto result = commands.setNodeParameter(nodeId, parameterId, label, value);
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.rebindNodeEditor();
    presentation.repaintNodeEditor(false);
    return true;
}

bool NodeEditorCommandService::setNodeAudioResource(NodeAudioResourceEdit edit) {
    const String nodeId = edit.nodeId;
    const auto result = commands.setNodeAudioResource(std::move(edit));
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.rebindNodeEditor();
    presentation.repaintNodeEditor(true);
    return true;
}

bool NodeEditorCommandService::removeNodeAudioResource(const String& nodeId) {
    const auto result = commands.removeNodeAudioResource(nodeId);
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.rebindNodeEditor();
    presentation.repaintNodeEditor(true);
    return true;
}

bool NodeEditorCommandService::publishCurveState(
        const String& nodeId,
        NodeModelStatePtr model,
        const std::vector<NodeParameter>& controls) {
    const Node* node = findNode(nodeId);
    if (node == nullptr) {
        return false;
    }
    uint64_t durableBaseRevision = node->model != nullptr ? node->model->revision() : 0;
    if (curveTransactionActive) {
        const Node* durableNode = document.graph().findNode(nodeId);
        if (durableNode == nullptr || (curveTransactionBaseRevision.has_value()
                && curveTransactionNodeId != nodeId)) {
            return false;
        }
        if (!curveTransactionBaseRevision.has_value()) {
            curveTransactionBaseRevision = durableNode->model != nullptr
                    ? durableNode->model->revision()
                    : 0;
            curveTransactionNodeId = nodeId;
        }
        durableBaseRevision = *curveTransactionBaseRevision;
    }
    const auto result = commands.publishCurveState({
            nodeId,
            durableBaseRevision,
            model,
            controls
    });
    if (!result.succeeded() || !result.changed) {
        return result.succeeded();
    }
    if (curveTransactionActive) {
        curvePublicationPending = true;
        curvePublicationNodeId = nodeId;
        curvePublicationFingerprint = FingerprintBuilder()
                .add(model->schemaId())
                .add(model->revision())
                .value();
    } else {
        presentation.scheduleNodeEditorRefresh();
    }
    presentation.repaintNodeEditor(true);
    return true;
}

bool NodeEditorCommandService::publishNodeModel(
        const String& nodeId,
        NodeModelStatePtr model) {
    return modelCommands.publish(nodeId, std::move(model));
}

bool NodeEditorCommandService::beginNodeModelEdit(const String& nodeId) {
    return modelCommands.begin(nodeId);
}

void NodeEditorCommandService::endNodeModelEdit() {
    modelCommands.finish();
}

void NodeEditorCommandService::beginCurveTransaction() {
    curveTransactionActive = true;
    curvePublicationPending = false;
    curvePublicationNodeId = {};
    curvePublicationFingerprint = 0;
    curveTransactionBaseRevision.reset();
    curveTransactionNodeId = {};
    commands.beginTransientEdit();
}

void NodeEditorCommandService::commitCurveTransaction() {
    presentation.settleNodeEditorPreviewWork();
    commands.commitTransientEdit();
    curveTransactionActive = false;
    curveTransactionBaseRevision.reset();
    curveTransactionNodeId = {};
    if (!curvePublicationPending) {
        return;
    }
    curvePublicationPending = false;
    if (PresentationRefreshPolicy::schedulesDownstreamDuringMovement(
                presentation.probeRefreshMode())) {
        presentation.commitNodeEditorLocalState(
                curvePublicationNodeId,
                "curve",
                curvePublicationFingerprint,
                document.revision());
    }
    presentation.scheduleNodeEditorRefresh();
    curvePublicationNodeId = {};
    curvePublicationFingerprint = 0;
    presentation.repaintNodeEditor(true);
}

bool NodeEditorCommandService::cancelCurveTransaction() {
    if (!curveTransactionActive) {
        return false;
    }
    presentation.settleNodeEditorPreviewWork();
    commands.cancelTransientEdit();
    curveTransactionActive = false;
    curveTransactionBaseRevision.reset();
    curveTransactionNodeId = {};
    curvePublicationPending = false;
    curvePublicationNodeId = {};
    curvePublicationFingerprint = 0;
    presentation.scheduleNodeEditorRefresh();
    return true;
}

bool NodeEditorCommandService::setTrimeshPrimaryAxisValue(
        const String& nodeId,
        const String& axis) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::TrilinearMesh) {
        return false;
    }
    if (NodeParameterMap(*node).stringValue("primaryAxis", "yellow") == axis) {
        return true;
    }
    const auto result = commands.setNodeParameter(nodeId, "primaryAxis", "Primary Axis", axis);
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.setNodeEditorStatus("Primary axis: " + axis);
    presentation.repaintNodeEditor(true);
    return true;
}

bool NodeEditorCommandService::toggleTrimeshLinkAxisValue(
        const String& nodeId,
        const String& axis) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::TrilinearMesh) {
        return false;
    }
    const String parameterId = "link." + axis;
    const String defaultValue = axis == "yellow" ? "1" : "0";
    const bool enabled = NodeParameterMap(*node).boolValue(
            parameterId,
            defaultValue.getIntValue() != 0);
    const auto result = commands.setNodeParameter(
            nodeId, parameterId, "Link " + axis, enabled ? "0" : "1");
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.setNodeEditorStatus("Link " + axis + (enabled ? " disabled" : " enabled"));
    presentation.repaintNodeEditor(true);
    return true;
}

bool NodeEditorCommandService::beginTrimeshMorphEdit(
        const String& nodeId,
        const String& parameterId,
        float value) {
    return beginTrimeshMorphGesture(nodeId, parameterId, value, false);
}

bool NodeEditorCommandService::beginTrimeshMorphGesture(
        const String& nodeId, const String& parameterId, float value, bool paired) {
    const Node* node = findNode(nodeId);
    if (node == nullptr || node->kind != NodeKind::TrilinearMesh
            || MeshDimensionality::axisForPort(parameterId) < 0) {
        return false;
    }
    const bool navigation = !paired && NodeParameterMap(*node).stringValue(
            "primaryAxis", "yellow") == parameterId;
    if (!navigation && !presentation.beginNodeEditorGesture(
                nodeId, commands, document, false)) {
        return false;
    }
    activeMorphNodeId = nodeId;
    activeMorphParameterId = parameterId;
    activeMorphNavigation = navigation;
    presentation.selectEditedNode(nodeId);
    return updateTrimeshMorphEditValue(value);
}

bool NodeEditorCommandService::updateTrimeshMorphEditValue(float value) {
    return updateTrimeshMorphAxisValue(activeMorphParameterId, value);
}

bool NodeEditorCommandService::beginTrimeshMorphPairEdit(
        const String& nodeId, const String& firstId, const String& secondId, Point<float> values) {
    if (!beginTrimeshMorphGesture(nodeId, firstId, values.x, true)) {
        return false;
    }
    return updateTrimeshMorphAxisValue(secondId, values.y);
}

bool NodeEditorCommandService::updateTrimeshMorphAxisValue(const String& parameterId, float value) {
    const Node* node = findNode(activeMorphNodeId);
    if (node == nullptr || parameterId.isEmpty()) {
        return false;
    }
    const String label = parameterId.substring(0, 1).toUpperCase()
            + parameterId.substring(1);
    if (activeMorphNavigation) {
        if (auto* widget = resources.findTrimeshWidget(activeMorphNodeId)) {
            widget->setEditorMorphPosition(
                    MeshDimensionality::axisForPort(parameterId),
                    formatTrimeshMorphValue(value).getFloatValue());
            widget->syncFromNode(*node);
        }
        presentation.setNodeEditorStatus("Morph " + label + " = " + String(value, 2));
        presentation.repaintNodeEditor(false);
        return true;
    }
    const auto result = commands.setNodeParameter(
            activeMorphNodeId,
            parameterId,
            label,
            formatTrimeshMorphValue(value));
    if (!result.succeeded()) {
        return false;
    }
    if (!result.changed) {
        return true;
    }
    presentation.recordNodeEditorMovement(
            activeMorphNodeId,
            parameterId,
            static_cast<uint64_t>(String(value, 9).hashCode64()),
            std::nullopt);
    presentation.setNodeEditorStatus("Morph " + label + " = " + String(value, 2));
    presentation.repaintNodeEditor(false);
    return true;
}

void NodeEditorCommandService::endTrimeshMorphEdit() {
    if (activeMorphNodeId.isEmpty()) {
        return;
    }
    if (!activeMorphNavigation) {
        presentation.finishNodeEditorGesture(activeMorphNodeId, commands, document, {});
    }
    activeMorphNodeId = {};
    activeMorphParameterId = {};
    activeMorphNavigation = false;
}

bool NodeEditorCommandService::beginTrimeshVertexParameterEdit(
        const String& nodeId,
        const String& parameterId,
        float value) {
    const Node* node = findNode(nodeId);
    TrimeshWidget* widget = node != nullptr ? resources.trimeshWidget(*node) : nullptr;
    if (node == nullptr || widget == nullptr || node->kind != NodeKind::TrilinearMesh) {
        return false;
    }
    int vertexIndex = (int) node->editorState.getProperty("selectedVertexId", -1);
    if (vertexIndex < 0) {
        vertexIndex = widget->resolvedSelectedVertexIndexForNode(*node);
    }
    if (vertexIndex < 0) {
        return false;
    }
    if (!presentation.beginNodeEditorGesture(
                nodeId, commands, document, false)) {
        return false;
    }
    if ((int) node->editorState.getProperty("selectedVertexId", -1) < 0) {
        commands.setNodeEditorState(
                nodeId, editorStateWithSelectedVertex(*node, vertexIndex));
    }
    activeVertexNodeId = nodeId;
    activeVertexParameterId = parameterId;
    activeVertexWidget = widget;
    activeVertexIndex = vertexIndex;
    activeVertexDelta.reset();
    activeCubeCurveBefore = parameterId == "vertex.curve"
            ? widget->cubeCurveValuesForVertex(vertexIndex)
            : std::nullopt;
    presentation.selectEditedNode(nodeId);
    return updateTrimeshVertexParameterEditValue(value);
}

bool NodeEditorCommandService::updateTrimeshVertexParameterEditValue(float value) {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            NodeEditorPerformanceOperation::TrimeshVertexUpdate);
    const Node* node = findNode(activeVertexNodeId);
    if (node == nullptr || activeVertexWidget == nullptr
            || activeVertexParameterId.isEmpty() || activeVertexIndex < 0) {
        return false;
    }
    String label = activeVertexParameterId.fromFirstOccurrenceOf(".", false, false);
    if (label.isEmpty()) {
        label = activeVertexParameterId;
    }
    const bool editingGuideGain = activeVertexParameterId.startsWith("guideGain.");
    if (activeCubeCurveBefore.has_value()) {
        const auto before = activeVertexWidget->cubeCurveValuesForVertex(activeVertexIndex);
        if (!before.has_value()
                || !activeVertexWidget->setVertexParameter(
                        activeVertexIndex, activeVertexParameterId, value)) {
            return false;
        }
        if (before == activeVertexWidget->cubeCurveValuesForVertex(activeVertexIndex)) {
            return true;
        }
    } else {
        const auto movement = editingGuideGain
                ? TrimeshVertexEditCore::prepareGuideGain(
                        activeVertexWidget->currentMesh(),
                        activeVertexIndex,
                        activeVertexParameterId,
                        value)
                : TrimeshVertexEditCore::prepareVertexValue(
                        activeVertexWidget->currentMesh(),
                        activeVertexIndex,
                        activeVertexParameterId,
                        value,
                        MeshDimensionality::dimensions(*node).axisCount());
        if (!movement.has_value()) {
            return false;
        }
        const auto accumulated = activeVertexDelta.has_value()
                ? TrimeshVertexEditCore::compose(*activeVertexDelta, *movement)
                : movement;
        if (!accumulated.has_value()) {
            return false;
        }
        if (!movement->changed()) {
            return true;
        }
        const bool modelUpdated = editingGuideGain
                ? activeVertexWidget->setVertexGuideGain(
                        activeVertexIndex,
                        activeVertexParameterId,
                        value)
                : activeVertexWidget->setVertexParameter(
                        activeVertexIndex,
                        activeVertexParameterId,
                        value);
        if (!modelUpdated) {
            return false;
        }
        activeVertexDelta = *accumulated;
    }
    const uint64_t fingerprint = FingerprintBuilder()
            .add(activeVertexParameterId)
            .add(String(value, 9))
            .value();
    presentation.recordNodeEditorMovement(
            activeVertexNodeId,
            activeVertexParameterId,
            fingerprint,
            std::nullopt);
    const String valueText = editingGuideGain
            ? String((value * 2.f - 1.f) * 30.f, 1) + " dB"
            : String(value, 2);
    presentation.setNodeEditorStatus(
            "Vertex #" + String(activeVertexIndex) + " " + label + " = " + valueText);
    presentation.repaintNodeEditor(false);
    return true;
}

void NodeEditorCommandService::endTrimeshVertexParameterEdit() {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            NodeEditorPerformanceOperation::TrimeshVertexCommit);
    if (activeVertexNodeId.isEmpty()) {
        return;
    }
    const bool changed = activeCubeCurveBefore.has_value()
            ? activeVertexWidget != nullptr
                    && activeCubeCurveBefore
                            != activeVertexWidget->cubeCurveValuesForVertex(activeVertexIndex)
            : activeVertexDelta.has_value() && activeVertexDelta->changed();
    bool published = !changed;
    if (findNode(activeVertexNodeId) != nullptr && activeVertexWidget != nullptr) {
        const Node* node = findNode(activeVertexNodeId);
        if (changed) {
            const uint64_t modelRevision = node != nullptr && node->model != nullptr
                    ? node->model->revision()
                    : 0;
            const auto result = commands.replaceNodeModel(
                    activeVertexNodeId,
                    modelRevision,
                    TrimeshNodeModelState::copyOf(
                            activeVertexWidget->currentMesh(), modelRevision + 1));
            published = result.succeeded();
        }
    } else {
        published = false;
    }
    if (published) {
        presentation.finishNodeEditorGesture(
                activeVertexNodeId,
                commands,
                document);
    } else {
        presentation.cancelNodeEditorGesture(activeVertexNodeId, commands);
    }
    if (activeVertexWidget != nullptr) {
        if (const Node* committedNode = findNode(activeVertexNodeId)) {
            activeVertexWidget->syncFromNode(*committedNode);
        }
    }
    activeVertexNodeId = {};
    activeVertexParameterId = {};
    activeVertexWidget = nullptr;
    activeVertexIndex = -1;
    activeVertexDelta.reset();
    activeCubeCurveBefore.reset();
}

void NodeEditorCommandService::persistTrimeshMeshEdits(
        const String& nodeId,
        bool gestureComplete) {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            gestureComplete
                    ? NodeEditorPerformanceOperation::TrimeshPointCommit
                    : NodeEditorPerformanceOperation::TrimeshPointUpdate);
    const Node* node = findNode(nodeId);
    TrimeshWidget* widget = node != nullptr ? resources.findTrimeshWidget(nodeId) : nullptr;
    if (node == nullptr || widget == nullptr || node->kind != NodeKind::TrilinearMesh) {
        return;
    }

    if (activeMeshNodeId != nodeId) {
        if (activeMeshNodeId.isNotEmpty()) {
            commands.cancelTransientEdit();
        }
        commands.beginTransientEdit();
        activeMeshNodeId = nodeId;
        activeMeshUpdateSequence = 0;
        activeMeshChanged = false;
        presentation.selectEditedNode(nodeId);
    }

    const int selectedVertex = widget->selectedVertexIndexForPanel();
    if (!gestureComplete) {
        activeMeshChanged = true;
        const uint64_t fingerprint = FingerprintBuilder()
                .add(static_cast<uint64_t>(selectedVertex))
                .add(++activeMeshUpdateSequence)
                .value();
        presentation.recordNodeEditorMovement(
                nodeId, "mesh", fingerprint, std::nullopt);
        presentation.repaintNodeEditor(true);
        return;
    }

    const uint64_t modelRevision = node->model != nullptr ? node->model->revision() : 0;
    const auto topology = commands.replaceNodeModel(
            nodeId,
            modelRevision,
            TrimeshNodeModelState::copyOf(widget->currentMesh(), modelRevision + 1));
    auto editor = std::make_unique<DynamicObject>();
    editor->setProperty("selectedVertexId", selectedVertex);
    const auto selection = commands.setNodeEditorState(nodeId, var(editor.release()));
    if (!topology.succeeded() || !selection.succeeded()) {
        commands.cancelTransientEdit();
        activeMeshNodeId = {};
        activeMeshChanged = false;
        return;
    }

    if (topology.changed || selection.changed) {
        activeMeshChanged = true;
        const uint64_t fingerprint = FingerprintBuilder()
                .add(modelRevision + 1)
                .add(static_cast<uint64_t>(selectedVertex))
                .value();
        presentation.recordNodeEditorMovement(
                nodeId, "mesh", fingerprint, std::nullopt);
        presentation.repaintNodeEditor(true);
    }

    if (!gestureComplete) {
        return;
    }

    commands.commitTransientEdit();
    if (activeMeshChanged) {
        presentation.refreshNodeEditorPresentation();
    }
    activeMeshNodeId = {};
    activeMeshUpdateSequence = 0;
    activeMeshChanged = false;
}

bool NodeEditorCommandService::showTrimeshGuideAttachmentMenu(
        const String& nodeId,
        const String& parameterField,
        Rectangle<int> targetScreenArea) {
    if (hasOpenTrimeshGuideAttachmentMenuFor(nodeId, parameterField)) {
        ++activeGuideMenuGeneration;
        activeGuideMenuNodeId = {};
        activeGuideMenuParameterField = {};
        PopupMenu::dismissAllActiveMenus();
        return true;
    }

    const Node* node = findNode(nodeId);
    if (node == nullptr || owner == nullptr) {
        return false;
    }
    int vertexIndex = -1;
    if (node->kind == NodeKind::TrilinearMesh) {
        TrimeshWidget* widget = resources.trimeshWidget(*node);
        vertexIndex = widget != nullptr
                ? widget->resolvedSelectedVertexIndexForNode(*node)
                : -1;
    } else if (node->kind == NodeKind::Envelope) {
        CurveEditorWidget* widget = resources.curveEditorWidget(*node);
        vertexIndex = widget != nullptr ? widget->selectedEnvelopeGuideCubeIndex() : -1;
    }
    if (vertexIndex < 0) {
        return false;
    }
    const auto items = TrimeshGuideAttachmentMenu::itemsFor(
            document.graph(), nodeId, vertexIndex, parameterField);
    PopupMenu menu;
    for (const auto& item : items) {
        menu.addItem(item.menuId, item.label, true, item.attached);
    }
    PopupMenu::dismissAllActiveMenus();
    activeGuideMenuNodeId = nodeId;
    activeGuideMenuParameterField = parameterField;
    const uint64_t menuGeneration = ++activeGuideMenuGeneration;
    auto safeOwner = owner;
    menu.showMenuAsync(
            PopupMenu::Options().withTargetScreenArea(targetScreenArea),
            [this,
             safeOwner,
             nodeId,
             vertexIndex,
             parameterField,
             items,
             menuGeneration](int menuId) {
                if (menuGeneration == activeGuideMenuGeneration) {
                    activeGuideMenuNodeId = {};
                    activeGuideMenuParameterField = {};
                }
                if (safeOwner == nullptr || menuId == 0) {
                    return;
                }
                GraphEditResult result { GraphEditCode::ValidationRejected, {}, {} };
                if (menuId == TrimeshGuideAttachmentMenu::newGuideMenuId) {
                    result = commands.createAndAssignGuideCurve(
                            nodeId, vertexIndex, parameterField);
                } else if (menuId == TrimeshGuideAttachmentMenu::convertBendMenuId) {
                    result = commands.convertPhaseBend(nodeId, vertexIndex);
                } else if (menuId == TrimeshGuideAttachmentMenu::detachGuideMenuId) {
                    result = commands.detachGuideCurve(nodeId, vertexIndex, parameterField);
                } else {
                    for (const auto& item : items) {
                        if (item.menuId == menuId) {
                            result = commands.assignGuideCurve(
                                    item.guideId, nodeId, vertexIndex, parameterField);
                            break;
                        }
                    }
                }
                if (!result.succeeded()) {
                    presentation.setNodeEditorStatus(menuId == TrimeshGuideAttachmentMenu::convertBendMenuId
                            ? "Guide cannot reproduce this bend accurately" : "Guide attachment failed");
                    presentation.repaintNodeEditor(false);
                    return;
                }
                presentation.selectEditedNode(result.nodeId.isEmpty() ? nodeId : result.nodeId);
                presentation.refreshNodeEditorPresentation();
                presentation.rebindNodeEditor();
                presentation.setNodeEditorStatus(menuId == TrimeshGuideAttachmentMenu::detachGuideMenuId
                        ? "Guide " + parameterField + " detached"
                        : "Guide " + parameterField + " attached");
                presentation.repaintNodeEditor(false);
            });
    return true;
}

bool NodeEditorCommandService::hasOpenTrimeshGuideAttachmentMenuFor(
        const String& nodeId,
        const String& parameterField) const {
    return activeGuideMenuNodeId == nodeId
            && activeGuideMenuParameterField == parameterField;
}

bool NodeEditorCommandService::selectTrimeshVertexIndex(
        const String& nodeId,
        int vertexIndex) {
    ScopedNodeEditorOperation measurement(
            performanceObserver,
            NodeEditorPerformanceOperation::TrimeshVertexSelection);
    const Node* node = findNode(nodeId);
    if (node == nullptr) {
        return false;
    }
    if ((int) node->editorState.getProperty("selectedVertexId", -1) == vertexIndex) {
        return true;
    }
    const auto result = commands.setNodeEditorState(
            nodeId, editorStateWithSelectedVertex(*node, vertexIndex));
    if (!result.succeeded()) {
        return false;
    }
    presentation.selectEditedNode(nodeId);
    presentation.refreshNodeEditorPresentation();
    presentation.rebindNodeEditorTransient();
    presentation.repaintNodeEditor(false);
    presentation.setNodeEditorStatus("Selected vertex #" + String(vertexIndex));
    return true;
}

}
