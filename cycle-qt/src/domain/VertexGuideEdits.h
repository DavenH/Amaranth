#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <vector>

#include <App/MeshLibrary.h>
#include <Inter/VertexGuideEditing.h>

#include "AuthoringSelection.h"
#include "GraphicRefreshRoute.h"

class SingletonRepo;

namespace CycleQt {

class SessionHistory;
struct VertexScalarContext;

// Explicitly routed assignments and gain edits against captured logical owners.
// VertexInspector owns source focus eligibility; leases and replay retain pins.
class VertexGuideEdits final {
public:
    struct Product {
        std::array<double, Vertex::numElements> gains;
        std::array<int, Vertex::numElements> channels;
        std::array<bool, Vertex::numElements> applicable;
        juce::StringArray dimensionNames;
        bool valid {};
        bool editing {};
        bool pending {};
        std::uint64_t gestureToken {};
        std::uint64_t menuToken {};
    };

    struct Menu {
        std::uint64_t token {};
        int dimension { -1 };
        int currentIndex {};
        std::vector<juce::String> labels;
    };

    struct Change {
        MeshLibrary::LayerTarget target;
        bool prepared {};
        bool globalRefresh {};
        bool pending {};
        GraphicRefreshRoute graphics { GraphicRefreshRoute::Global };
        std::shared_ptr<const void> preparedProduct;
    };

    struct Counts {
        std::size_t summaries {};
        std::size_t beginPins {};
        std::size_t cubeChecks {};
        std::size_t vertexChecks {};
        std::size_t gainVisits {};
        std::size_t gainWrites {};
        std::size_t assignmentWrites {};
        std::size_t dependencyRebuilds {};
        std::size_t rawPreparations {};
    };

    VertexGuideEdits(SingletonRepo& repo, SessionHistory& history,
                    std::function<void(const Change&)> changed);
    ~VertexGuideEdits();
    VertexGuideEdits(const VertexGuideEdits&) = delete;
    VertexGuideEdits& operator=(const VertexGuideEdits&) = delete;

    void focus(std::shared_ptr<const VertexScalarContext> context,
               const AuthoringSelectionSnapshot& selection);
    void selectionContextChanged(std::shared_ptr<const VertexScalarContext> context,
                                 const AuthoringSelectionSnapshot& selection);
    void preparedContextChanged(std::shared_ptr<const VertexScalarContext> context);
    void retire(const MeshLibrary::LayerTarget& target);
    void retire();
    Product product() const;
    Counts operationCounts() const;

    Menu openMenu(int dimension);
    bool choose(std::uint64_t menuToken, int itemIndex);
    bool closeMenu(std::uint64_t menuToken);
    void choicesChanged();

    std::uint64_t beginGain(int dimension, const std::function<void(std::uint64_t)>& accepted = {});
    bool updateGain(std::uint64_t token, double value);
    bool finishGain(std::uint64_t token);
    bool cancelGain(std::uint64_t token);
    bool setDiscreteGain(int dimension, double value, bool wheel);
    bool finishInput();
    void flushPending();

private:
    class Impl;
    std::unique_ptr<Impl> impl;
};

}
