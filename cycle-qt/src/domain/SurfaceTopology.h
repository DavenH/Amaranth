#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "MeshPointMembership.h"
#include "SurfaceEditEffects.h"

class SingletonRepo;

namespace CycleQt {

class MeshSurfaceOverlay;

// One selection's structural storage and its original source-completion roles.
// Input, frames, scalar context and continuation ownership remain in Selection.
class SurfaceTopology final {
public:
    struct Candidate {
        Rasterization::SnapshotView prepared;
        std::size_t outerInterceptCount {};
        bool is3D { true };
    };

    struct Hooks {
        MeshPointMembership::Before before;
        MeshPointMembership::PostStorage stored;
        MeshPointMembership::BeforeDetaching detaching;
        std::function<std::optional<Candidate>(const MeshPointMembership::Binding&)> candidate;
    };

    struct View {
        // Synchronous borrows from the owner's existing continuation. A View
        // and every callback it carries are consumed before the call returns.
        std::function<bool()> current;
        std::function<bool()> alive;
        std::function<bool()> clearSelection;
        std::function<bool()> raw;
        // Quiet capture of the existing owning source value, including after
        // raw observers have run. This callback performs no preparation.
        std::function<SurfaceEditEffects::Source()> source;
        std::function<void(const MeshLibrary::LayerTarget&)> unprepared;
    };

    struct CommandResult {
        bool accepted {};
        // Selection alone restores its local frames/context after rejection.
        bool restoreSelection {};
        // The owner captures its original post-storage continuation scope.
        bool complete {};
        // Actual shared-command continuation, borrowed only while View is current.
        std::vector<Vertex*> selected;
    };

    SurfaceTopology(SingletonRepo& repo, SessionHistory& history, SurfaceEditEffects& effects,
                    MeshSurfaceOverlay& surface, Hooks hooks);
    std::optional<Candidate> candidate(MeshPointMembership::Binding binding) const;
    std::optional<MeshPointMembership::Created> create(
            const MeshPointMembership::Binding& binding, const MeshPointMembership::Context& context,
            const std::function<bool()>& stillCurrent);
    std::optional<MeshPointMembership::AxeOutcome> axe(const MeshPointMembership::Binding& binding,
            const Dimensions& dimensions, const MorphPosition& morph, MeshSurfaceCut::Segment segment,
            std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent);
    MeshPointMembership::Counts operationCounts() const { return m_membership.operationCounts(); }
    CommandResult erase(MeshPointMembership::Binding binding, std::shared_ptr<CollisionDetector> collision,
                        SurfaceEditEffects::Completion input, View view);
    CommandResult connect(MeshPointMembership::Binding binding, const MeshSurfaceConnection::Context& context,
                          std::shared_ptr<CollisionDetector> collision,
                          SurfaceEditEffects::Completion input, View view);
    CommandResult extrude(MeshPointMembership::Binding binding, const SurfaceExtrusion::Context& context,
                          std::shared_ptr<CollisionDetector> collision,
                          SurfaceEditEffects::Completion input, View view);
    std::optional<MeshPointMembership::Replay> takeReplayedTarget();
    bool complete(MeshPointMembership::Binding binding, bool forward, bool removal, bool initial,
                  View view, std::optional<SurfaceEditEffects::Completion> input = {},
                  bool preserveInitialSelection = false);
    void published();
    void retire();
    bool pending() const { return m_pending; }

private:
    static CommandResult finishCommand(const MeshPointMembership::Binding& binding, bool accepted,
            SurfaceEditEffects::Completion input, View view, SurfaceEditEffects* effects, SessionHistory* history);

    MeshLibrary& m_library;
    SessionHistory& m_history;
    SurfaceEditEffects& m_effects;
    MeshSurfaceOverlay& m_surface;
    MeshPointMembership m_membership;
    std::function<std::optional<Candidate>(const MeshPointMembership::Binding&)> m_candidate;
    bool m_pending {};
};

}
