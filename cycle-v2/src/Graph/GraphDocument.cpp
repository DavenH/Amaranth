#include "Graph/GraphDocument.h"

namespace CycleV2 {

namespace {

// Structural commands already own a snapshot. Only a potentially cancelling
// edit with unchanged collection sizes needs a full equality check.
bool sameSnapshot(const NodeGraph& a, const NodeGraph& b) {
    return a.getNodes().size() == b.getNodes().size()
            && a.getEdges().size() == b.getEdges().size()
            && a.getNodeGroups().size() == b.getNodeGroups().size()
            && a.getSignalProbes().size() == b.getSignalProbes().size()
            && a.getGuideCurves().size() == b.getGuideCurves().size()
            && a.getGuideAssignments().size() == b.getGuideAssignments().size()
            && a.getAudioResources().size() == b.getAudioResources().size()
            && a.getGuideHeatmaps().size() == b.getGuideHeatmaps().size()
            && JSONUtils::deepEqual(GraphSerializer().writeJSON(a), GraphSerializer().writeJSON(b));
}

}

GraphDocument::GraphDocument() : GraphDocument(NodeGraph()) {}

GraphDocument::GraphDocument(NodeGraph initialGraph, size_t budget) :
        currentGraph(std::move(initialGraph))
    ,   journal(currentGraph, presetPresentation, budget) {}

GraphDocument GraphDocument::openOrDefault(
        const juce::File& source,
        NodeGraph fallback) {
    if (source.existsAsFile()) {
        GraphLoadResult loaded = GraphSerializer().loadJsonString(source.loadFileAsString());
        if (loaded.succeeded() && !loaded.graph.getNodes().empty()) {
            GraphDocument document(std::move(loaded.graph));
            document.presetPresentation = std::move(loaded.presentation);
            document.journal.presentation(document.presetPresentation, true);
            document.currentFile = source;
            return document;
        }
    }
    return GraphDocument(std::move(fallback));
}

bool GraphDocument::save(const juce::File& destination, std::optional<PresetPreviewImage> preview) {
    if (destination == juce::File() || destination.getParentDirectory().createDirectory().failed()) {
        return false;
    }
    auto saved = presetPresentation;
    if (preview) {
        saved.preview = std::move(*preview);
    }
    if (!destination.replaceWithText(GraphSerializer().toJsonString(currentGraph, saved), false, false, "\n")) {
        return false;
    }

    if (preview) {
        presetPresentation = std::move(saved);
        publishPresentationChange(true);
    }
    currentFile = destination;
    savedStateId = currentStateId;
    savedPresentationRevision = presentationRevision;
    return true;
}

bool GraphDocument::load(const juce::File& source) {
    if (!source.existsAsFile() || !loadJson(source.loadFileAsString())) {
        return false;
    }

    currentFile = source;
    savedStateId = currentStateId;
    savedPresentationRevision = presentationRevision;
    return true;
}

bool GraphDocument::loadJson(const juce::String& json, bool recordUndo) {
    auto loaded = GraphSerializer().loadJsonString(json);
    if (recordUndo) {
        return replacePreset(std::move(loaded));
    }
    if (!loaded.succeeded() || loaded.graph.getNodes().empty()) {
        return false;
    }
    undoHistory.clear();
    redoHistory.clear();
    currentGraph = std::move(loaded.graph);
    presetPresentation = std::move(loaded.presentation);
    journal.reset(currentGraph, presetPresentation);
    publishPreset();
    return true;
}

bool GraphDocument::replacePreset(GraphLoadResult loaded, std::function<void()> exchange) {
    if (!loaded.succeeded() || loaded.graph.getNodes().empty()) {
        return false;
    }

    GraphSnapshot snapshot { std::move(currentGraph), std::move(presetPresentation), std::move(exchange) };
    currentGraph = std::move(loaded.graph);
    presetPresentation = std::move(loaded.presentation);
    if (snapshot.exchange) {
        snapshot.exchange();
    }
    record({ std::move(snapshot), currentStateId, nextStateId++ });
    publishPreset();
    return true;
}

void GraphDocument::publishPreset() {
    ++presentationRevision;
    GraphChangeSet change;
    change.topologyChanged = true;
    change.layoutChanged = true;
    publishChange(std::move(change));
}

juce::String GraphDocument::toJson() const {
    return GraphSerializer().toJsonString(currentGraph, presetPresentation);
}

void GraphDocument::setPresentation(PresetPresentation presentation) {
    presetPresentation = std::move(presentation);
    publishPresentationChange();
}

void GraphDocument::syncPack(const String& pack) {
    presetPresentation.pack = pack;
    journal.presentation(presetPresentation, true);
}

bool GraphDocument::endCompound(bool graphChanged, bool cancel) {
    grouping = false;
    if (!stagedPresentation) {
        return false;
    }
    if (cancel) {
        presetPresentation = journal.committedPresentation();
        stagedPresentation = false;
        return false;
    }
    if (!graphChanged) {
        stagedPresentation = false;
        publishPresentationChange();
    }
    return true;
}

void GraphDocument::publishPresentationChange(bool silent) {
    if (grouping) {
        stagedPresentation = true;
        return;
    }
    journal.presentation(presetPresentation, silent);
    ++presentationRevision;
    if (listener) {
        GraphChangeSet change;
        change.editorStateChanged = true;
        listener(documentRevision, change);
    }
}

void GraphDocument::setOutputSpyPosition(std::optional<juce::Point<float>> position) {
    if (presetPresentation.outputSpyPosition == position) {
        return;
    }
    presetPresentation.outputSpyPosition = position;
    publishPresentationChange();
}

bool GraphDocument::undo() {
    return travel(false);
}

bool GraphDocument::redo() {
    return travel(true);
}

bool GraphDocument::travel(bool forward) {
    auto& source = forward ? redoHistory : undoHistory;
    auto& destination = forward ? undoHistory : redoHistory;
    if (source.empty()) {
        return false;
    }
    HistoryEntry entry = std::move(source.back());
    source.pop_back();
    GraphChangeSet change;
    if (auto* snapshot = std::get_if<GraphSnapshot>(&entry.edit)) {
        std::swap(currentGraph, snapshot->graph);
        if (snapshot->presentation) {
            std::swap(presetPresentation, *snapshot->presentation);
            if (snapshot->exchange) {
                snapshot->exchange();
            }
        }
        change.topologyChanged = true;
        change.layoutChanged = true;
    } else if (const auto* explanation = std::get_if<ExplanationEdit>(&entry.edit)) {
        explanation->apply(currentGraph, presetPresentation, forward);
        change.explanationsChanged = true;
    } else {
        const auto& delta = *std::get<DocumentHistory::Delta>(entry.edit);
        if (forward) {
            delta.applyForward(currentGraph);
        } else {
            delta.applyInverse(currentGraph);
        }
        change = delta.change();
    }
    journalEntry(entry, forward);
    const auto target = forward ? entry.afterStateId : entry.beforeStateId;
    destination.push_back(std::move(entry));
    publishChangeAtState(std::move(change), target);
    return true;
}

void GraphDocument::journalEntry(HistoryEntry& entry, bool forward) {
    DocumentHistory::Step step;
    bool replacement = false;
    if (auto* snapshot = std::get_if<GraphSnapshot>(&entry.edit)) {
        replacement = snapshot->presentation.has_value();
        if (!replacement && !entry.transaction.sequence && sameSnapshot(snapshot->graph, currentGraph)) {
            return;
        }
    } else if (const auto* delta = std::get_if<DocumentHistory::Delta>(&entry.edit)) {
        step = *delta;
    } else {
        step = std::get<ExplanationEdit>(entry.edit);
    }
    journal.commit(currentGraph, presetPresentation, std::move(step),
            entry.transaction, forward, replacement, stagedPresentation);
}

void GraphDocument::recordExternalChange(NodeGraph beforeGraph, GraphChangeSet change) {
    recordBeforeChange(std::move(beforeGraph));
    publishChange(std::move(change));
}

void GraphDocument::recordBeforeChange(NodeGraph graph) {
    const uint64_t newStateId = nextStateId++;
    GraphSnapshot snapshot { std::move(graph), {}, {} };
    record({ std::move(snapshot), currentStateId, newStateId });
}

void GraphDocument::recordDelta(GraphDelta delta) {
    if (!delta.empty()) {
        record({ std::make_shared<const GraphDelta>(std::move(delta)), currentStateId, nextStateId++ });
    }
}

void GraphDocument::record(HistoryEntry entry) {
    pendingStateId = entry.afterStateId;
    undoHistory.push_back(std::move(entry));
    redoHistory.clear();
    if (undoHistory.size() > maximumHistoryDepth) {
        undoHistory.erase(undoHistory.begin());
    }
}

void GraphDocument::publishChange(GraphChangeSet change) {
    const uint64_t stateId = pendingStateId.has_value()
            ? *pendingStateId
            : nextStateId++;
    if (pendingStateId) {
        journalEntry(undoHistory.back(), true);
    }
    if (stagedPresentation) {
        stagedPresentation = false;
        // A compound may contain only a presentation change after coalescing.
        journal.presentation(presetPresentation, false);
        ++presentationRevision;
        change.editorStateChanged = true;
    }
    pendingStateId.reset();
    publishChangeAtState(std::move(change), stateId);
}

void GraphDocument::publishChangeAtState(GraphChangeSet change, uint64_t stateId) {
    latestChange = std::move(change);
    currentStateId = stateId;
    ++documentRevision;
    if (listener) {
        listener(documentRevision, latestChange);
    }
}

}
