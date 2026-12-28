#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/MeshBeforeDetaching.h>
#include <Curve/Mesh/MeshCubeRemovalPlan.h>
#include <Curve/Mesh/MeshSurfaceConnection.h>
#include <Curve/Mesh/MeshSurfaceCut.h>
#include <Curve/Mesh/MeshSurfaceNoHit.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Inter/MeshSelectionGeometry.h>
#include <Inter/MeshMembershipChange.h>
#include <Inter/SurfaceExtrusion.h>

#include "SessionHistory.h"

class AppConstants;
class CollisionDetector;
class MeshCubeInsertion;
class MeshCubeRemoval;
class MorphPositioner;
class Settings;
class SingletonRepo;
class SynthAudioSource;

namespace CycleQt {

// Quiet hidden-cube membership and its owning inverse. The source editor owns
// preparation and publication; construction and storage remain shared with C1.
class MeshPointMembership final : private SessionHistory::Gesture {
public:
    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        // Logical selection may be owned by a different group than storage.
        int selectedGroup { target.group };
        // This is the input view, independent of construction's opposite view.
        bool is3D {};
    };

    struct Point {
        float phase {};
        float amplitude {};
        float curve {};
        std::size_t outerInterceptCount {};
        bool is3D {};
    };

    struct Context {
        // Literal original construction inputs; the caller supplies its domain
        // facts without a source-family inference in the storage owner.
        Point point;
        Dimensions dimensions;
        Rasterization::SnapshotView prepared;
        Vertex2 world;
        MorphPosition interactionMorph;
        MeshSelectionGeometry::Viewport viewport;
        std::shared_ptr<CollisionDetector> collision;
    };

    struct Replay {
        Binding binding;
        bool removal {};
        bool forward {};
        bool replacement {};
    };

    struct Created {
        Vertex* vertex {};
        VertCube* cube {};
        int index { -1 };
    };

    struct PencilCreation {
        Dimensions dimensions;
        Rasterization::SnapshotView prepared;
        std::vector<Intercept> fitted;
        MorphPosition interactionMorph;
    };

    struct AxeOutcome {
        std::vector<Vertex*> selected;
        bool removal {};
    };

    struct ExtrusionOutcome {
        std::vector<Vertex*> selected;
    };

    struct Counts : MeshMembershipChange::ReplayCounts {
        std::size_t insertions {};
        std::size_t collisionChecks {};
        std::size_t normalizationCubeVisits {};
        std::size_t replays {};
        std::size_t removals {};
        std::size_t removedCubes {};
        std::size_t removedVertices {};
        std::size_t replacements {};
        std::size_t replacedCubes {};
        std::size_t createdPencilCubes {};
        std::size_t cuts {};
        std::size_t noHits {};
        std::size_t connections {};
        std::size_t extrusions {};
    };

    struct Preparation {
        bool accepted {};
        // The source decides whether preparation may clear its logical selection.
        bool clearSelection {};
    };

    using Before = std::function<Preparation(const Binding&, bool interactive)>;
    // Quiet construction adjustment before insertion ordering and collision.
    using AdjustCreatedCube = std::function<void(VertCube&)>;
    // Quiet captured-mesh cleanup after an accepted storage write. No source
    // preparation, observer publication, history or reentrant commands.
    using PostStorage = std::function<void(const Binding&)>;
    // Immediate quiet alias retirement at each admitted detach, including
    // rollback. The exact affected lists remain borrowed only through return.
    using BeforeDetaching = std::function<void(const Binding&, const std::vector<VertCube*>&,
                                              const std::vector<Vertex*>&)>;

    MeshPointMembership(SingletonRepo& repo, SessionHistory& history, Before before,
                        AdjustCreatedCube adjustCreatedCube = {}, PostStorage postStorage = {},
                        BeforeDetaching beforeDetaching = {});
    ~MeshPointMembership() override;
    MeshPointMembership(const MeshPointMembership&) = delete;
    MeshPointMembership& operator=(const MeshPointMembership&) = delete;

    std::optional<Created> create(const Binding& binding, const Context& context,
                                  const std::function<bool()>& stillCurrent = {});
    std::optional<AxeOutcome> axe(const Binding& binding, const Dimensions& dimensions,
            const MorphPosition& morph, MeshSurfaceCut::Segment segment,
            std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent);
    bool eraseSelected(const Binding& binding, std::shared_ptr<CollisionDetector> collision,
                       const std::function<bool()>& stillCurrent = {});
    bool connectSelected(const Binding& binding, const MeshSurfaceConnection::Context& context,
                         std::shared_ptr<CollisionDetector> collision,
                         const std::function<bool()>& stillCurrent);
    std::optional<ExtrusionOutcome> extrudeSelected(const Binding& binding, const SurfaceExtrusion::Context& context,
            std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent);
    bool replaceRange(const Binding& binding, PencilCreation creation,
                      std::shared_ptr<CollisionDetector> collision,
                      const std::function<bool()>& stillCurrent);
    std::optional<Replay> takeReplayedTarget();
    Counts operationCounts() const { return counts; }

private:
    struct Lifetime;
    class Action;

    static bool admitted(const std::shared_ptr<Lifetime>& lifetime,
                         const SessionHistory::Operation& operation, const Binding& binding);
    Mesh* resolve(const Binding& binding) const;
    bool current(const Binding& binding) const;
    void completeStorage(const Binding& binding);
    MeshBeforeDetaching detaching(const Binding& binding, std::shared_ptr<CollisionDetector> collision) const;
    bool prepareMutation(const Binding& binding, bool interactive,
                         const std::function<bool()>& stillCurrent = {});
    bool record(const Binding& binding, MeshMembershipChange change,
                std::shared_ptr<CollisionDetector> collision, const SessionHistory::Operation& operation);
    bool recordApplied(const Binding& binding, MeshMembershipChange change,
            std::shared_ptr<CollisionDetector> collision, const SessionHistory::Operation& operation);
    bool changed() const override;
    void retire() override;

    MeshLibrary& library;
    Settings& settings;
    SynthAudioSource& audio;
    AppConstants& constants;
    MorphPositioner& positioner;
    SessionHistory& history;
    Before before;
    AdjustCreatedCube adjustCreatedCube;
    PostStorage postStorage;
    BeforeDetaching beforeDetaching;
    std::shared_ptr<Lifetime> lifetime;
    std::optional<Replay> replayed;
    Counts counts;
    bool pending {};
};

}
