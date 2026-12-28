#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_map>
#include <vector>

#include <App/MeshLibrary.h>
#include <Inter/PencilInteraction.h>
#include <UI/Presentation/PencilPathPresentation.h>

#include "PointListMembership.h"
#include "VertexCoordinateEdits.h"

class AutoModeller;

namespace CycleQt {

// Captured flat point-list strokes. Numeric path/edit/fitting rules remain the original
// shared cores; the parent owns tokens, admission and source/publication effects.
class PointListPencil final : private SessionHistory::Gesture {
    struct Lifetime;
    struct Capture;
    struct Finished;

public:
    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::function<VertexCoordinateEdits::Target(int, Vertex*)> captureTarget;
    };

    struct Movement {
        bool valid {};
        bool prepareLocal {};
        bool firstMove {};
    };

    struct Completion {
        Binding binding;
        bool accepted {};
        bool prepareLocal {};
        bool releaseIntent {};
        bool recorded {};
        bool membershipChanged {};
    };

    struct Counts {
        std::size_t pathCopies {};
        std::size_t copiedPathPoints {};
        std::size_t fits {};
        std::size_t pointVisits {};
    };

    // Source completion is supplied for this finish only. It runs after the
    // quiet range replacement, while the owning endpoint-inclusive path remains
    // published. The alias must pass the host's checked storage lookup before use.
    using AfterReplacement = std::function<bool(const Completion&, Vertex*)>;

    PointListPencil(SessionHistory& history, VertexCoordinateEdits& edits, PointListMembership& membership);
    ~PointListPencil() override;
    PointListPencil(const PointListPencil&) = delete;
    PointListPencil& operator=(const PointListPencil&) = delete;

    bool begin(Binding binding, PencilInteraction::Action action, Vertex2 pointer);
    Movement update(Vertex2 pointer);
    // Capture loss retains accepted Edit values; an uncommitted Create path is
    // discarded. Normal completion appends the original raw release endpoint.
    // The optional existing write gate covers only quiet Edit application.
    // History scopes and replacement completion always run after it is released.
    std::optional<Completion> finish(bool captureLost, AfterReplacement afterReplacement = {},
                                     const juce::CriticalSection* writeGate = nullptr);
    void abandon();
    bool active() const;
    // Quiet phase fact for the host's membership-alias retirement. It is false
    // before any source observer or AfterReplacement callback is delivered.
    [[nodiscard]] bool committingMembership() const;
    const Binding* target() const;
    std::shared_ptr<const PencilPathPresentation::State> publication() const { return active() ? product : nullptr; }
    Counts operationCounts() const { return counts; }

private:
    struct Point {
        VertexCoordinateEdits::Target target;
        Vertex* vertex {};
    };

    struct Stroke {
        Binding binding;
        PencilInteraction::Action action;
        Vertex2 pointer;
        std::vector<Vertex2> path;
        std::vector<Point> points;
        std::unordered_map<Vertex*, std::size_t> slots;
        bool firstMove { true };
        bool prepareLocal {};
        bool completing {};
        bool committingMembership {};
    };

    bool include(const std::vector<PencilInteraction::Edit>& proposals);
    bool applyEdits();
    std::optional<VertexCoordinateEdits::Movement> movement(
            const std::vector<PencilInteraction::Edit>& proposals) const;
    void publishPath(bool copyCoordinates);
    std::optional<Finished> finishCreate(bool captureLost, bool publishReplacementPath, const Capture& capture);
    std::optional<Completion> finishEdit(bool captureLost, const Capture& capture,
                                         const juce::CriticalSection* writeGate);
    bool changed() const override { return false; }
    void retire() override;

    SessionHistory& history;
    VertexCoordinateEdits& edits;
    PointListMembership& membership;
    std::shared_ptr<Lifetime> lifetime;
    std::unique_ptr<AutoModeller> modeller;
    std::optional<Stroke> gesture;
    std::shared_ptr<const PencilPathPresentation::State> product;
    Counts counts;
};

}
