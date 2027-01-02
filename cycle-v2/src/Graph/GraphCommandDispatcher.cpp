#include <algorithm>
#include <cmath>

#include "Graph/GraphCommandDispatcher.h"
#include "Graph/DefaultOutputProbeResolver.h"
#include "Graph/GraphEditor.h"
#include "Graph/GraphNodeStateEditor.h"
#include "Nodes/Guide/GuideGraphEditor.h"

namespace CycleV2 {

bool GraphCommandDispatcher::setWaveformColourStyle(const juce::String& styleId) {
    return setPresentationStyle(document.presetPresentation.waveformColourStyle, styleId);
}

bool GraphCommandDispatcher::setTimeSurfaceStyle(const juce::String& styleId) {
    return setPresentationStyle(document.presetPresentation.timeSurfaceStyle, styleId);
}

bool GraphCommandDispatcher::setBipolarSpectralSurfaceStyle(
        const juce::String& styleId) {
    return setPresentationStyle(
            document.presetPresentation.bipolarSpectralSurfaceStyle,
            styleId);
}

bool GraphCommandDispatcher::setPresentationStyle(
        juce::String& currentStyleId,
        const juce::String& styleId) {
    if (hasTransientEdit() || currentStyleId == styleId) {
        return false;
    }
    // Presentation metadata is dirty without a DSP revision or graph undo entry.
    currentStyleId = styleId;
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::setPresetSequence(PresetMidiSequence sequence) {
    if (hasTransientEdit()) {
        return false;
    }
    document.presetPresentation.sequence = std::move(sequence);
    document.presetPresentation.patternId.clear();
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::setAuditionNote(int midiNote) {
    if (hasTransientEdit() || !juce::isPositiveAndBelow(midiNote, 128)
            || document.presetPresentation.auditionNote == midiNote) {
        return false;
    }
    document.presetPresentation.auditionNote = midiNote;
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::setPresetPatternId(const juce::String& id) {
    if (hasTransientEdit() || id.isEmpty()
            || (document.presetPresentation.patternId == id
                    && !document.presetPresentation.sequence.has_value())) {
        return false;
    }
    document.presetPresentation.patternId = id;
    document.presetPresentation.sequence.reset();
    document.publishPresentationChange();
    return true;
}

void GraphCommandDispatcher::syncSavedPresetPack(const juce::String& pack) {
    // The library already saved this field. Preserve any unrelated unsaved edits.
    document.syncPack(pack);
}

bool GraphCommandDispatcher::setPresetTags(juce::StringArray tags) {
    if (hasTransientEdit() || (document.presetPresentation.tagsSpecified
            && document.presetPresentation.tags == tags)) {
        return false;
    }
    document.presetPresentation.tags = std::move(tags);
    document.presetPresentation.tagsSpecified = true;
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::setPresetTitle(const juce::String& title) {
    if (hasTransientEdit() || document.presetPresentation.title == title) {
        return false;
    }
    document.presetPresentation.title = title;
    document.publishPresentationChange();
    return true;
}

GraphEditResult GraphCommandDispatcher::addNode(NodeKind kind, juce::Point<float> position) {
    return apply([&](auto& graph) {
        return GraphEditor().addNode(graph, kind, position);
    });
}

GraphEditResult GraphCommandDispatcher::removeNode(const juce::String& nodeId) {
    return apply([&](auto& graph) {
        return GraphEditor().removeNode(graph, nodeId);
    });
}

GraphEditResult GraphCommandDispatcher::removeEdgeAt(size_t edgeIndex) {
    return applyIncremental(
            [&](auto& delta, const auto& graph) {
                if (edgeIndex < graph.getEdges().size()) {
                    const Edge& edge = graph.getEdges()[edgeIndex];
                    delta.captureEdgesToInput(graph, edge.destNodeId, edge.destPortId);
                }
            },
            [&](auto& graph) {
                return GraphEditor().removeEdgeAt(graph, edgeIndex);
            });
}

GraphEditResult GraphCommandDispatcher::removeCable(
        const std::vector<size_t>& edgeIndices) {
    const auto plan = GraphEditor().planCableDeletion(editingGraph(), edgeIndices);
    if (!plan.has_value()) {
        return { GraphEditCode::MissingEdge, {}, {} };
    }
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureCableDeletion(graph, *plan);
            },
            [&](NodeGraph& graph) {
                return GraphEditor().removeCable(graph, *plan);
            });
}

GraphEditResult GraphCommandDispatcher::connect(const PortAddress& first, const PortAddress& second) {
    const PortAddress& destination = first.input ? first : second;
    return applyIncremental(
            [&](auto& delta, const auto& graph) {
                delta.captureEdgesToInput(graph, destination.nodeId, destination.portId);
            },
            [&](auto& graph) {
                return GraphEditor().connect(graph, first, second);
            });
}

GraphEditResult GraphCommandDispatcher::toggleSignalProbe(
        size_t edgeIndex,
        float tapPosition) {
    return apply([&](auto& graph) {
        return GraphEditor().toggleSignalProbe(graph, edgeIndex, tapPosition);
    });
}

GraphEditResult GraphCommandDispatcher::removeSignalProbe(const juce::String& probeId) {
    return apply([&](auto& graph) {
        return GraphEditor().removeSignalProbe(graph, probeId);
    });
}

GraphEditResult GraphCommandDispatcher::moveSignalProbe(
        const juce::String& probeId,
        juce::Point<float> position) {
    return applyIncremental(
            [&](auto& delta, const auto& graph) {
                delta.captureSignalProbePosition(graph, probeId);
            },
            [&](auto& graph) {
                return GraphEditor().moveSignalProbe(graph, probeId, position);
            });
}

bool GraphCommandDispatcher::moveDefaultOutputSpy(juce::Point<float> position) {
    if (hasTransientEdit()
            || document.presetPresentation.outputSpyPosition == position) {
        return false;
    }
    document.setOutputSpyPosition(position);
    return true;
}

bool GraphCommandDispatcher::setDefaultOutputSpyVisible(bool visible) {
    if (hasTransientEdit() || document.presetPresentation.outputSpyVisible == visible) {
        return false;
    }
    document.presetPresentation.outputSpyVisible = visible;
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::setDefaultOutputSpyFrequencyView(bool frequencyView) {
    return setDefaultOutputSpyView(frequencyView ? PresetPreviewView::Spectrum : PresetPreviewView::Time);
}

bool GraphCommandDispatcher::setDefaultOutputSpyView(PresetPreviewView view) {
    if (hasTransientEdit()
            || document.presetPresentation.outputSpyView == view) {
        return false;
    }
    document.presetPresentation.outputSpyView = view;
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::setSpyNoteOffTime(const juce::String& probeId, double noteOffTime) {
    if (hasTransientEdit() || !std::isfinite(noteOffTime)
            || (probeId != DefaultOutputProbeResolver::probeId
                    && editingGraph().findSignalProbe(probeId) == nullptr)) {
        return false;
    }
    const double time = juce::jlimit(0., 1., noteOffTime);
    auto& times = document.presetPresentation.spyNoteOffTimes;
    const auto found = times.find(probeId);
    if ((found != times.end() ? found->second : 1.) == time) {
        return false;
    }
    if (time < 1.) {
        times[probeId] = time;
    } else {
        times.erase(probeId);
    }
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::pinComparisonSpy(const juce::String& probeId) {
    auto& pins = document.presetPresentation.comparisonSpyPins;
    if (hasTransientEdit() || probeId.isEmpty() || pins.size() >= 32
            || (probeId != DefaultOutputProbeResolver::probeId
                    && editingGraph().findSignalProbe(probeId) == nullptr)
            || std::find(pins.begin(), pins.end(), probeId) != pins.end()) {
        return false;
    }
    pins.push_back(probeId);
    document.publishPresentationChange();
    return true;
}

bool GraphCommandDispatcher::unpinComparisonSpy(const juce::String& probeId) {
    auto& pins = document.presetPresentation.comparisonSpyPins;
    if (hasTransientEdit()) {
        return false;
    }
    const auto found = std::find(pins.begin(), pins.end(), probeId);
    if (found == pins.end()) {
        return false;
    }
    pins.erase(found);
    document.publishPresentationChange();
    return true;
}

GraphEditResult GraphCommandDispatcher::setSignalProbeFrequencyView(
        const juce::String& probeId, bool frequencyView) {
    return setSignalProbeView(probeId, frequencyView ? PresetPreviewView::Spectrum : PresetPreviewView::Time);
}

GraphEditResult GraphCommandDispatcher::setSignalProbeView(
        const juce::String& probeId, PresetPreviewView view) {
    return apply([&](auto& graph) {
        SignalProbe* probe = graph.findSignalProbeForEditing(probeId);
        if (probe == nullptr) {
            return GraphEditResult { GraphEditCode::MissingNode, probeId, {} };
        }
        probe->view = view;
        graph.markChanged();
        GraphEditResult result { GraphEditCode::Connected, probeId, {} };
        result.changes.probesChanged = true;
        return result;
    });
}

GraphEditResult GraphCommandDispatcher::reattachSignalProbe(
        const juce::String& probeId,
        size_t edgeIndex,
        float tapPosition) {
    return apply([&](auto& graph) {
        return GraphEditor().reattachSignalProbe(graph, probeId, edgeIndex, tapPosition);
    });
}

GraphEditResult GraphCommandDispatcher::spliceNodeIntoEdge(
        size_t edgeIndex,
        const juce::String& nodeId) {
    return applyIncremental(
            [&](auto& delta, const auto& graph) {
                if (edgeIndex < graph.getEdges().size()) {
                    const Edge& edge = graph.getEdges()[edgeIndex];
                    delta.captureEdgesToInput(graph, edge.destNodeId, edge.destPortId);
                }
                const Node* node = graph.findNode(nodeId);
                if (node != nullptr) {
                    for (const auto& input : node->inputs) {
                        delta.captureEdgesToInput(graph, nodeId, input.id);
                    }
                }
            },
            [&](auto& graph) {
                return GraphEditor().spliceNodeIntoEdge(graph, edgeIndex, nodeId);
            });
}

GraphEditResult GraphCommandDispatcher::createGuideCurve() {
    return apply([&](auto& graph) {
        return GuideGraphEditor().createGuideCurve(graph);
    });
}

GraphEditResult GraphCommandDispatcher::duplicateGuideCurve(const juce::String& guideId) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().duplicateGuideCurve(graph, guideId);
    });
}

GraphEditResult GraphCommandDispatcher::reorderGuideCurve(
        const juce::String& guideId,
        int shelfOrder) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().reorderGuideCurve(graph, guideId, shelfOrder);
    });
}

GraphEditResult GraphCommandDispatcher::assignGuideCurve(
        const juce::String& guideId,
        const juce::String& meshNodeId,
        int vertexIndex,
        const juce::String& parameterField) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().assignGuideCurveToMeshComponent(
                graph,
                guideId,
                meshNodeId,
                vertexIndex,
                parameterField);
    });
}

GraphEditResult GraphCommandDispatcher::detachGuideCurve(
        const juce::String& meshNodeId,
        int vertexIndex,
        const juce::String& parameterField) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().detachGuideCurveFromMeshComponent(
                graph, meshNodeId, vertexIndex, parameterField);
    });
}

GraphEditResult GraphCommandDispatcher::convertPhaseBend(const juce::String& nodeId, int vertexIndex) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().convertPhaseBend(graph, nodeId, vertexIndex);
    });
}

GraphEditResult GraphCommandDispatcher::createAndAssignGuideCurve(
        const juce::String& meshNodeId,
        int vertexIndex,
        const juce::String& parameterField) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().createGuideCurveAndAssignToMeshComponent(
                graph,
                meshNodeId,
                vertexIndex,
                parameterField);
    });
}

GraphEditResult GraphCommandDispatcher::removeGuideCurve(const juce::String& guideId) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().removeGuideCurve(graph, guideId);
    });
}

GraphEditResult GraphCommandDispatcher::renameGuideCurve(
        const juce::String& guideId,
        const juce::String& name) {
    return apply([&](auto& graph) {
        return GuideGraphEditor().renameGuideCurve(graph, guideId, name);
    });
}

GraphEditResult GraphCommandDispatcher::setGuideHeatmap(
        const juce::String& guideId,
        uint64_t expectedRevision,
        GuideHeatmapAssetPtr asset) {
    return apply([&](auto& graph) {
        const GuideCurveResource* guide = graph.findGuideCurve(guideId);
        if (guide == nullptr) {
            return GraphEditResult { GraphEditCode::MissingNode, guideId, {} };
        }
        if (guide->revision != expectedRevision) {
            return GraphEditResult { GraphEditCode::StaleRevision, guideId, {} };
        }
        return GuideGraphEditor().setGuideHeatmap(graph, guideId, std::move(asset));
    });
}

GraphEditResult GraphCommandDispatcher::clearGuideHeatmap(
        const juce::String& guideId,
        uint64_t expectedRevision) {
    return apply([&](auto& graph) {
        const GuideCurveResource* guide = graph.findGuideCurve(guideId);
        if (guide == nullptr) {
            return GraphEditResult { GraphEditCode::MissingNode, guideId, {} };
        }
        if (guide->revision != expectedRevision) {
            return GraphEditResult { GraphEditCode::StaleRevision, guideId, {} };
        }
        return GuideGraphEditor().clearGuideHeatmap(graph, guideId);
    });
}

GraphEditResult GraphCommandDispatcher::setNodeParameter(
        const juce::String& nodeId,
        const juce::String& parameterId,
        const juce::String& label,
        const juce::String& value) {
    if (parameterId == "dimensionCount") {
        if (value.length() != 1 || !value.containsOnly("0123")) {
            return { GraphEditCode::InvalidParameterValue, nodeId, {} };
        }
        return setMeshDimensions(nodeId, value.getIntValue());
    }
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeParameter(graph, nodeId, parameterId);
            },
            [&](auto& graph) {
                return GraphNodeStateEditor().setNodeParameter(
                        graph, nodeId, parameterId, label, value);
            });
}

GraphEditResult GraphCommandDispatcher::replaceNodeModel(
        const juce::String& nodeId,
        uint64_t expectedRevision,
        NodeModelStatePtr model) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeModel(graph, nodeId);
            },
            [&](auto& graph) {
                if (!transientEdit.has_value()) {
                    return GraphNodeStateEditor().replaceNodeModel(
                            graph, nodeId, expectedRevision, std::move(model));
                }
                const Node* durableNode = document.graph().findNode(nodeId);
                const Node* transientNode = graph.findNode(nodeId);
                if (durableNode == nullptr || transientNode == nullptr) {
                    return GraphEditResult { GraphEditCode::MissingNode, nodeId, {} };
                }
                const uint64_t durableRevision = durableNode->model != nullptr
                        ? durableNode->model->revision() : 0;
                if (expectedRevision != durableRevision) {
                    return GraphEditResult { GraphEditCode::StaleRevision, nodeId, {} };
                }
                const uint64_t transientRevision = transientNode->model != nullptr
                        ? transientNode->model->revision() : 0;
                if (model != nullptr && transientRevision > durableRevision
                        && model->revision() == transientRevision) {
                    return GraphNodeStateEditor().replaceTransientNodeModel(
                            graph, nodeId, transientRevision, std::move(model));
                }
                return GraphNodeStateEditor().replaceNodeModel(
                        graph, nodeId, transientRevision, std::move(model));
            });
}

GraphEditResult GraphCommandDispatcher::setNodeEditorState(
        const juce::String& nodeId,
        juce::var editorState) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeEditorState(graph, nodeId);
            },
            [&](auto& graph) {
                return GraphNodeStateEditor().setNodeEditorState(
                        graph, nodeId, std::move(editorState));
            });
}

GraphEditResult GraphCommandDispatcher::setNodeAudioResource(
        NodeAudioResourceEdit edit) {
    return apply([&](auto& graph) {
        return GraphNodeStateEditor().setNodeAudioResource(graph, std::move(edit));
    });
}

GraphEditResult GraphCommandDispatcher::removeNodeAudioResource(
        const juce::String& nodeId) {
    return apply([&](auto& graph) {
        return GraphNodeStateEditor().removeNodeAudioResource(graph, nodeId);
    });
}

GraphEditResult GraphCommandDispatcher::moveNode(
        const juce::String& nodeId,
        juce::Point<float> position) {
    const Node* node = document.graph().findNode(nodeId);
    if (node == nullptr) {
        GraphEditResult result;
        result.code = GraphEditCode::MissingNode;
        return result;
    }
    return setNodeBounds(nodeId, node->bounds.withPosition(position));
}

GraphEditResult GraphCommandDispatcher::resizeNode(
        const juce::String& nodeId,
        juce::Rectangle<float> bounds) {
    return setNodeBounds(nodeId, bounds);
}

GraphEditResult GraphCommandDispatcher::editNodePresentation(
        const juce::String& nodeId,
        const std::function<void(Node&)>& edit) {
    return apply([&](auto& graph) {
        GraphEditResult result;
        Node* node = graph.findNodeForEditing(nodeId);
        if (node == nullptr) {
            result.code = GraphEditCode::MissingNode;
            return result;
        }
        edit(*node);
        graph.markChanged();
        result.nodeId = nodeId;
        result.changes.nodeIds.push_back(nodeId);
        result.changes.layoutChanged = true;
        return result;
    });
}

GraphEditResult GraphCommandDispatcher::translateNodes(
        const std::vector<juce::String>& nodeIds,
        juce::Point<float> offset) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                for (const auto& nodeId : nodeIds) {
                    delta.captureNodeBounds(graph, nodeId);
                }
            },
            [&](auto& graph) {
                graph.translateNodes(nodeIds, offset);
                GraphEditResult result;
                result.changes.nodeIds = nodeIds;
                result.changes.layoutChanged = true;
                return result;
            });
}

GraphEditResult GraphCommandDispatcher::groupNodes(
        const std::vector<juce::String>& nodeIds,
        const juce::String& title) {
    const String groupId = "group-" + Uuid().toString();
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeGroup(graph, groupId);
            },
            [&](NodeGraph& graph) {
                GraphEditResult result;
                NodeGroup group { groupId, title.trim().isEmpty() ? "Group" : title.trim(),
                        nodeIds, false };
                if (!graph.addNodeGroup(std::move(group))) {
                    result.code = GraphEditCode::ValidationRejected;
                    result.changed = false;
                    return result;
                }
                result.nodeId = groupId;
                result.changes.nodeIds = nodeIds;
                result.changes.layoutChanged = true;
                return result;
            });
}

GraphEditResult GraphCommandDispatcher::setNodeGroupCollapsed(
        const juce::String& groupId,
        bool collapsed) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeGroup(graph, groupId);
            },
            [&](NodeGraph& graph) {
                GraphEditResult result;
                const NodeGroup* existing = graph.findNodeGroup(groupId);
                if (existing == nullptr) {
                    result.code = GraphEditCode::ValidationRejected;
                    result.changed = false;
                    return result;
                }
                if (existing->collapsed == collapsed) {
                    result.changed = false;
                    return result;
                }
                NodeGroup updated = *existing;
                updated.collapsed = collapsed;
                result.changes.nodeIds = updated.nodeIds;
                graph.replaceNodeGroup(std::move(updated));
                result.nodeId = groupId;
                result.changes.layoutChanged = true;
                return result;
            });
}

GraphEditResult GraphCommandDispatcher::renameNodeGroup(
        const juce::String& groupId,
        const juce::String& title) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeGroup(graph, groupId);
            },
            [&](NodeGraph& graph) {
                GraphEditResult result;
                const NodeGroup* existing = graph.findNodeGroup(groupId);
                const String trimmed = title.trim();
                if (existing == nullptr || trimmed.isEmpty()) {
                    result.code = GraphEditCode::ValidationRejected;
                    result.changed = false;
                    return result;
                }
                if (existing->title == trimmed) {
                    result.changed = false;
                    return result;
                }
                NodeGroup updated = *existing;
                updated.title = trimmed;
                result.changes.nodeIds = updated.nodeIds;
                graph.replaceNodeGroup(std::move(updated));
                result.nodeId = groupId;
                result.changes.layoutChanged = true;
                return result;
            });
}

GraphEditResult GraphCommandDispatcher::ungroupNodes(const juce::String& groupId) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeGroup(graph, groupId);
            },
            [&](NodeGraph& graph) {
                GraphEditResult result;
                const NodeGroup* existing = graph.findNodeGroup(groupId);
                if (existing == nullptr) {
                    result.code = GraphEditCode::ValidationRejected;
                    result.changed = false;
                    return result;
                }
                result.changes.nodeIds = existing->nodeIds;
                graph.removeNodeGroup(groupId);
                result.changes.layoutChanged = true;
                return result;
            });
}

void GraphCommandDispatcher::beginCompoundEdit() {
    if (compoundActive) {
        ++compoundDepth;
        return;
    }
    compoundBefore.reset();
    compoundDelta = {};
    compoundChanges = {};
    compoundActive = true;
    document.grouping = true;
    compoundChanged = false;
    compoundDepth = 1;
    compoundGraphRevision = document.graph().getRevision();
}

bool GraphCommandDispatcher::commitCompoundEdit() {
    if (!compoundActive) {
        return false;
    }
    if (--compoundDepth > 0) {
        return false;
    }
    const bool changed = document.endCompound(compoundChanged, false) || compoundChanged;
    if (compoundChanged) {
        if (compoundBefore.has_value()) {
            document.recordBeforeChange(std::move(*compoundBefore));
        } else {
            document.recordDelta(compoundDelta.finish(
                    document.graph(), compoundChanges));
        }
        document.publishChange(std::move(compoundChanges));
    }
    compoundBefore.reset();
    compoundDelta = {};
    compoundActive = false;
    compoundChanged = false;
    compoundChanges = {};
    compoundDepth = 0;
    return changed;
}

void GraphCommandDispatcher::cancelCompoundEdit() {
    document.endCompound(false, true);
    if (compoundActive && compoundChanged) {
        if (compoundBefore.has_value()) {
            document.graphForCommand() = std::move(*compoundBefore);
        } else {
            compoundDelta.restore(document.graphForCommand(), compoundChanges);
        }
        document.graphForCommand().revision = compoundGraphRevision;
    }
    compoundBefore.reset();
    compoundDelta = {};
    compoundActive = false;
    compoundChanged = false;
    compoundChanges = {};
    compoundDepth = 0;
}

void GraphCommandDispatcher::beginTransientEdit() {
    if (transientEdit.has_value()) {
        ++transientEdit->depth;
        return;
    }
    transientEdit.emplace(TransientEdit {
            NodeGraph::createEditingOverlay(document.graph())
    });
}

void GraphCommandDispatcher::commitTransientEdit() {
    if (!transientEdit.has_value() || --transientEdit->depth > 0) {
        return;
    }
    if (transientEdit->changed) {
        GraphDelta delta = transientEdit->delta.finish(
                transientEdit->graph, transientEdit->changes);
        delta.applyForward(document.graphForCommand());
        document.recordDelta(std::move(delta));
        document.publishChange(std::move(transientEdit->changes));
    }
    transientEdit.reset();
}

void GraphCommandDispatcher::cancelTransientEdit() {
    transientEdit.reset();
}

const NodeGraph& GraphCommandDispatcher::editingGraph() const {
    return transientEdit.has_value() ? transientEdit->graph : document.graph();
}

const GraphChangeSet& GraphCommandDispatcher::transientChanges() const {
    static const GraphChangeSet noChanges;
    return transientEdit.has_value() ? transientEdit->changes : noChanges;
}

std::shared_ptr<const NodeGraph> GraphCommandDispatcher::snapshotTransientEditForWorker() const {
    if (!transientEdit.has_value()) {
        return {};
    }
    auto stableBase = std::shared_ptr<const NodeGraph>(
            &document.graph(), [](const NodeGraph*) {});
    return std::make_shared<const NodeGraph>(
            transientEdit->graph.snapshotNodeEdits(std::move(stableBase)));
}

GraphEditResult GraphCommandDispatcher::apply(
        const std::function<GraphEditResult(NodeGraph&)>& command) {
    if (transientEdit.has_value()) {
        jassertfalse;
        return { GraphEditCode::ValidationRejected, {}, {} };
    }
    if (compoundActive && !compoundBefore.has_value()) {
        NodeGraph before = document.graph();
        compoundDelta.restore(before, compoundChanges);
        compoundBefore.emplace(std::move(before));
    }
    NodeGraph before = compoundActive ? NodeGraph() : document.graph();
    GraphEditResult result = command(document.graphForCommand());
    if (!result.succeeded()) {
        return result;
    }
    if (!result.changed) {
        return result;
    }

    if (compoundActive) {
        compoundChanged = true;
        accumulateCompoundChange(result.changes);
    } else {
        document.recordBeforeChange(std::move(before));
        document.publishChange(result.changes);
    }
    return result;
}

GraphEditResult GraphCommandDispatcher::applyIncremental(
        const std::function<void(GraphDeltaBuilder&, const NodeGraph&)>& capture,
        const std::function<GraphEditResult(NodeGraph&)>& command) {
    if (transientEdit.has_value()) {
        capture(transientEdit->delta, transientEdit->graph);
        GraphEditResult result = command(transientEdit->graph);
        transientEdit->delta.finishCommand(
                transientEdit->graph, result.changes, result.succeeded() && result.changed);
        if (result.succeeded() && result.changed) {
            transientEdit->changed = true;
            accumulateChange(transientEdit->changes, result.changes);
        }
        return result;
    }

    if (compoundActive) {
        capture(compoundDelta, document.graph());
        GraphEditResult result = command(document.graphForCommand());
        compoundDelta.finishCommand(
                document.graph(), result.changes, result.succeeded() && result.changed);
        if (result.succeeded() && result.changed) {
            compoundChanged = true;
            accumulateCompoundChange(result.changes);
        }
        return result;
    }

    GraphDeltaBuilder delta;
    capture(delta, document.graph());
    GraphEditResult result = command(document.graphForCommand());
    delta.finishCommand(document.graph(), result.changes, result.succeeded() && result.changed);
    if (result.succeeded() && result.changed) {
        document.recordDelta(delta.finish(document.graph(), result.changes));
        document.publishChange(result.changes);
    }
    return result;
}

void GraphCommandDispatcher::accumulateCompoundChange(const GraphChangeSet& change) {
    accumulateChange(compoundChanges, change);
}

void GraphCommandDispatcher::accumulateChange(
        GraphChangeSet& destination,
        const GraphChangeSet& change) {
    for (const auto& nodeId : change.nodeIds) {
        if (std::find(destination.nodeIds.begin(), destination.nodeIds.end(), nodeId)
                == destination.nodeIds.end()) {
            destination.nodeIds.push_back(nodeId);
        }
    }
    destination.removedEdges.insert(
            destination.removedEdges.end(),
            change.removedEdges.begin(),
            change.removedEdges.end());
    destination.removedGuideAssignments.insert(
            destination.removedGuideAssignments.end(),
            change.removedGuideAssignments.begin(),
            change.removedGuideAssignments.end());
    destination.addedGuideAssignments.insert(
            destination.addedGuideAssignments.end(),
            change.addedGuideAssignments.begin(),
            change.addedGuideAssignments.end());
    destination.topologyChanged = destination.topologyChanged || change.topologyChanged;
    destination.layoutChanged = destination.layoutChanged || change.layoutChanged;
    destination.probesChanged = destination.probesChanged || change.probesChanged;
    destination.guidesChanged = destination.guidesChanged || change.guidesChanged;
    destination.guidePresentationChanged = destination.guidePresentationChanged
            || change.guidePresentationChanged;
    destination.parameterImpacts = destination.parameterImpacts | change.parameterImpacts;
    destination.modelChanged = destination.modelChanged || change.modelChanged;
    destination.editorStateChanged = destination.editorStateChanged || change.editorStateChanged;
    destination.explanationsChanged = destination.explanationsChanged || change.explanationsChanged;
    destination.resourcesChanged = destination.resourcesChanged || change.resourcesChanged;
}

GraphEditResult GraphCommandDispatcher::setNodeBounds(
        const juce::String& nodeId,
        juce::Rectangle<float> bounds) {
    return applyIncremental(
            [&](GraphDeltaBuilder& delta, const NodeGraph& graph) {
                delta.captureNodeBounds(graph, nodeId);
            },
            [&](auto& graph) {
                GraphEditResult result;
                if (!graph.setNodeBounds(nodeId, bounds)) {
                    result.code = GraphEditCode::MissingNode;
                    return result;
                }
                result.nodeId = nodeId;
                result.changes.nodeIds.push_back(nodeId);
                result.changes.layoutChanged = true;
                return result;
            });
}

}
