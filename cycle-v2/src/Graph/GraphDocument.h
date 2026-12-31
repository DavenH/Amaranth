#pragma once

#include <functional>
#include <optional>
#include <variant>
#include <vector>

#include "Graph/DocumentHistory.h"
#include "Graph/GraphEditTypes.h"
#include "Graph/GraphSerializer.h"

namespace CycleV2 {

class GraphCommandDispatcher;

class GraphDocument {
public:
    using Listener = std::function<void(uint64_t, const GraphChangeSet&)>;

    GraphDocument();
    explicit GraphDocument(NodeGraph initialGraph, size_t historyBudget = 32 * 1024 * 1024);
    const DocumentHistory& history() const { return journal; }
    static GraphDocument openOrDefault(
            const juce::File& source,
            NodeGraph fallback);

    const NodeGraph& graph() const { return currentGraph; }
    uint64_t revision() const { return documentRevision; }
    bool isDirty() const {
        return currentStateId != savedStateId || presentationRevision != savedPresentationRevision;
    }
    const juce::File& file() const { return currentFile; }
    const GraphChangeSet& lastChange() const { return latestChange; }
    const PresetPresentation& presentation() const { return presetPresentation; }
    void setPresentation(PresetPresentation presentation);

    bool save(const juce::File& destination, std::optional<PresetPreviewImage> preview = {});
    bool load(const juce::File& source);
    bool loadJson(const juce::String& json, bool recordUndo = true);
    bool replacePreset(GraphLoadResult loaded, std::function<void()> exchange = {});
    juce::String toJson() const;
    bool undo();
    bool redo();
    bool nextUndoIsExplanation() const {
        return !undoHistory.empty() && std::holds_alternative<ExplanationEdit>(undoHistory.back().edit);
    }
    bool nextRedoIsExplanation() const {
        return !redoHistory.empty() && std::holds_alternative<ExplanationEdit>(redoHistory.back().edit);
    }
    void recordExternalChange(NodeGraph beforeGraph, GraphChangeSet change = {});
    bool canUndo() const { return !undoHistory.empty(); }
    bool canRedo() const { return !redoHistory.empty(); }
    void setListener(Listener listenerToUse) { listener = std::move(listenerToUse); }

private:
    friend class GraphCommandDispatcher;

    void publishPresentationChange(bool silent = false);
    bool endCompound(bool graphChanged, bool cancel);
    void setOutputSpyPosition(std::optional<juce::Point<float>> position);

    NodeGraph& graphForCommand() { return currentGraph; }
    void publishPreset();
    void recordBeforeChange(NodeGraph graph);
    void recordDelta(GraphDelta delta);
    void publishChange(GraphChangeSet change);
    void publishChangeAtState(GraphChangeSet change, uint64_t stateId);
    bool travel(bool forward);

    static constexpr size_t maximumHistoryDepth = 64;

    NodeGraph currentGraph;
    PresetPresentation presetPresentation;
    juce::File currentFile;
    DocumentHistory journal;
    void recordExplanation(ExplanationEdit edit);

    struct GraphSnapshot {
        NodeGraph graph;
        std::optional<PresetPresentation> presentation;
        std::function<void()> exchange;
    };
    struct HistoryEntry {
        std::variant<GraphSnapshot, DocumentHistory::Delta, ExplanationEdit> edit;
        uint64_t beforeStateId {};
        uint64_t afterStateId {};
        DocumentEvent transaction;
    };
    void record(HistoryEntry entry);
    void journalEntry(HistoryEntry& entry, bool forward);
    void syncPack(const String& pack);

    std::vector<HistoryEntry> undoHistory;
    std::vector<HistoryEntry> redoHistory;
    GraphChangeSet latestChange;
    Listener listener;
    uint64_t documentRevision { 1 };
    uint64_t currentStateId { 1 };
    uint64_t savedStateId { 1 };
    uint64_t nextStateId { 2 };
    uint64_t presentationRevision {};
    uint64_t savedPresentationRevision {};
    std::optional<uint64_t> pendingStateId;
    bool grouping {};
    bool stagedPresentation {};
};

}
