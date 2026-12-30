#pragma once

#include "Graph/GraphDelta.h"

namespace CycleV2 {

struct ExplanationTextEdit {
    String before;
    String after;
};

struct InformationCardPlacementEdit {
    std::optional<Point<float>> before;
    std::optional<Point<float>> after;
};

struct ExplanationEdit {
    ExplanationTarget target;
    std::variant<ExplanationTextEdit, InformationCardPlacementEdit> value;

    static String* text(NodeGraph&, PresetPresentation&, const ExplanationTarget&);
    void apply(NodeGraph&, PresetPresentation&, bool forward) const;
};

struct DetachedDocument {
    NodeGraph graph;
    PresetPresentation presentation;

    static NodeGraph freeze(NodeGraph);
    String toJson() const;
    var writeJSON() const;
};

struct DocumentEvent {
    uint64_t sequence {};
    uint64_t original {};
    uint64_t before {};
    uint64_t after {};
    String operation;
    String created;
};

class DocumentHistory {
public:
    DocumentHistory(const DocumentHistory&) = delete;
    DocumentHistory(DocumentHistory&&) = default;
    DocumentHistory& operator=(DocumentHistory&&) = default;
    explicit DocumentHistory(const NodeGraph&, const PresetPresentation&, size_t budget = 32 * 1024 * 1024);

    const String& epoch() const;
    uint64_t sequence() const;
    uint64_t oldestCursor() const;
    uint64_t head() const;
    size_t retainedBytes() const;
    bool oversized() const;
    size_t replayDistance(uint64_t point) const;
    DocumentEvent event(uint64_t sequence) const;
    std::optional<DetachedDocument> describe(uint64_t point) const;
    var compare(uint64_t before, uint64_t after) const;
    var changes(uint64_t sequence) const;

private:
    friend class GraphDocument;
    using Delta = std::shared_ptr<const GraphDelta>;
    using Step = std::variant<std::monostate, Delta, ExplanationEdit>;
    struct Store;
    std::shared_ptr<Store> store;

    void reset(const NodeGraph&, const PresetPresentation&);
    const PresetPresentation& committedPresentation() const;
    void presentation(const PresetPresentation&, bool silent);
    void commit(const NodeGraph&, const PresetPresentation&, Step, DocumentEvent&, bool forward, bool replace, bool metadataChanged);
};

}
