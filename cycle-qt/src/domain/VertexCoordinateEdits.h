#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/VertexCoordinateChange.h>

#include "SessionHistory.h"

namespace CycleQt {

// Checked coordinate deltas compose into one inverse history action. Domain
// preparation and publication happen only after this quiet write is recorded.
class VertexCoordinateEdits final : private SessionHistory::Gesture {
public:
    struct Target {
        // Checked control-thread lookup. It validates ownership without mutating
        // or publishing, and returns null after the captured target is retired.
        std::function<Vertex*()> resolve;
        int layer { -1 };
        int index { -1 };
        // A retired domain target may consume its history entry without a write,
        // preserving unrelated transactions in JUCE's shared undo manager.
        bool skipRetiredReplay {};
        // Durable storage identity, independent of which source is displayed.
        std::optional<MeshLibrary::LayerTarget> binding;
    };

    using Counts = VertexCoordinateChange::Counts;

    struct Binding {
        Target target;
        std::vector<int> dimensions;
    };

    using Movement = VertexCoordinateChange::Movement;

    explicit VertexCoordinateEdits(SessionHistory& history);
    ~VertexCoordinateEdits() override;

    VertexCoordinateEdits(const VertexCoordinateEdits&) = delete;
    VertexCoordinateEdits& operator=(const VertexCoordinateEdits&) = delete;

    bool begin(Target target, const std::vector<int>& dimensions);
    bool update(const std::vector<VertexValueDelta>& movement);
    // Ordinals remain fixed for one gesture on one captured layer. Bindings
    // validate their checked point identities before any batch write.
    bool beginBatch(std::vector<Binding> bindings);
    bool updateBatch(const Movement& movement);
    // Capture only newly touched points while retaining the same checked gesture.
    bool includeBatch(std::vector<Binding> bindings);
    // Adopt quiet writes which the admitted mesh owner has already applied.
    // Target capture/resolve must be read-only and must not publish or prepare.
    // On false the gesture and values are unchanged; the caller still owns the
    // packet and must roll it back before releasing admission or publishing.
    bool adoptApplied(const VertexValueBatch& packet, const std::function<Target(Vertex*)>& captureTarget);
    void abandon(bool preserveModified = false);
    bool commit();
    bool cancel();
    bool active() const { return gesture.has_value(); }
    std::optional<Target> takeReplayedTarget();
    Counts operationCounts() const { return counts; }

private:
    class Action;

    struct Edit {
        std::vector<Target> targets;
        VertexCoordinateChange change;
    };

    struct Admission {
        std::vector<Target> targets;
        std::vector<VertexCoordinateChange::Binding> bindings;
    };

    using Direction = VertexValueBatch::Direction;

    static bool targetsCurrent(const Edit& edit);
    static bool targetsCurrent(const Admission& admitted);
    static bool sameBinding(const std::optional<MeshLibrary::LayerTarget>& first,
                            const std::optional<MeshLibrary::LayerTarget>& second);
    static bool sameContext(const Target& target, const Target& context);
    static std::optional<Admission> capture(std::vector<Binding> bindings, const Edit& existing);
    bool changed() const override;
    void retire() override;

    SessionHistory& history;
    Counts counts;
    std::optional<Edit> gesture;
    std::optional<Target> replayedTarget;
};

}
