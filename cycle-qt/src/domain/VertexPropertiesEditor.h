#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>

#include <App/MeshLibrary.h>
#include <Inter/VertexPropertySpec.h>

#include "AuthoringSelection.h"
#include "GraphicRefreshRoute.h"

class SingletonRepo;

namespace CycleQt {

class SessionHistory;
struct VertexScalarContext;

// Explicitly routed scalar edits; VertexInspector owns source focus eligibility.
// Numeric preparation stays in the coalesced UI phase, and immutable contexts
// retain checked affected identities independently of later publications.
class VertexPropertiesEditor final {
public:
    struct Row {
        bool applicable { true };
        juce::String caption;
    };

    struct Product {
        std::array<double, Vertex::numElements> values {};
        std::array<Row, Vertex::numElements> rows;
        bool valid {};
        bool editing {};
        bool pending {};
        std::uint64_t gestureToken {};
    };

    struct Change {
        MeshLibrary::LayerTarget target;
        bool prepared {};
        bool globalRefresh {};
        bool pending {};
        GraphicRefreshRoute graphics { GraphicRefreshRoute::Target };
    };

    struct Counts {
        std::size_t summaries {};
        std::size_t beginPins {};
        std::size_t targetPreflights {};
        std::size_t scalarWrites {};
        std::size_t localPreparations {};
    };

    VertexPropertiesEditor(SingletonRepo& repo, SessionHistory& history,
                           std::function<void(const Change&)> changed);
    ~VertexPropertiesEditor();
    VertexPropertiesEditor(const VertexPropertiesEditor&) = delete;
    VertexPropertiesEditor& operator=(const VertexPropertiesEditor&) = delete;

    void focus(std::shared_ptr<const VertexScalarContext> context);
    void selectionContextChanged(std::shared_ptr<const VertexScalarContext> context);
    void preparedContextChanged(std::shared_ptr<const VertexScalarContext> context);
    void retire(const MeshLibrary::LayerTarget& target);
    void retire();
    Product product() const;
    Counts operationCounts() const;
    std::uint64_t begin(int dimension, const std::function<void(std::uint64_t)>& onAccepted = {});
    bool update(std::uint64_t token, double value);
    bool finish(std::uint64_t token);
    bool cancel(std::uint64_t token);
    bool setDiscrete(int dimension, double value, bool wheel);
    bool finishInput();
    void flushPending();
    bool hasFocus() const;
    std::optional<CubeSelectionSnapshot> selectedCube() const;
    AuthoringSelectionSnapshot authoringSelection() const;

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}
