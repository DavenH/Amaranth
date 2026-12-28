#pragma once

#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "MeshPointMembership.h"
#include "PreparedMeshSelection.h"

namespace CycleQt {

// Structural storage and its completion receipt. The parent retains checked
// source/input admission; the existing effects owner prepares and publishes.
class SpectrumTopology final {
public:
    using Binding = MeshPointMembership::Binding;

    struct Completion {
        Binding binding;
        bool relocate {};
    };

    SpectrumTopology(SingletonRepo& repo, SessionHistory& history, PreparedMeshSelection& cache,
                     MeshPointMembership::Before before, MeshPointMembership::BeforeDetaching beforeDetaching);

    std::optional<MeshPointMembership::Created> create(const Binding& binding,
                                                     const MeshPointMembership::Context& context);
    bool eraseSelected(const Binding& binding, std::shared_ptr<CollisionDetector> collision);
    bool replacePencilRange(const Binding& binding, std::vector<Intercept> fitted,
                           Rasterization::SnapshotView prepared, const MorphPosition& interactionMorph,
                           std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent);
    std::optional<MeshPointMembership::Replay> takeReplayedTarget();
    std::optional<Completion> takePreparedCompletion(const Binding& binding,
                                                  const Rasterization::SnapshotView& prepared);
    void retire();
    MeshPointMembership::Counts operationCounts() const { return membership.operationCounts(); }

private:
    struct Pending {
        Completion completion;
        Rasterization::SnapshotView previous;
    };

    bool ownsCache(const Binding& binding) const;
    void retainCompletion(const Binding& binding, bool relocate);

    PreparedMeshSelection& cache;
    MeshPointMembership membership;
    std::optional<Pending> pending;
};

}
