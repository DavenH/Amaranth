#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include "FlatPointAuthoredView.h"
#include "FlatPointInstallation.h"
#include "FlatPointSource.h"
#include "MeshPointDrag.h"
#include "PreparedMeshSelection.h"
#include "SelectionGesture.h"

class CollisionDetector;
class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

// One flat authored cache, retained movement/selection frames and scalar source.
// Input receipts and gesture ordering stay in FlatPointEditor; source policy is
// supplied by value and never owns another cache or scalar publisher.
class FlatPointState final {
    struct Lifetime;

public:
    using Context = PointInteractionContext;
    using Target = MeshLibrary::LayerTarget;
    using Publication = FlatPointAuthoredView::Publication;

    using Spec = FlatPointSpec;
    using Frames = FlatPointFrames;

    struct Counts {
        std::size_t framePreparations {};
        std::size_t rawPreparations {};
        std::size_t detailDispatches {};
        std::size_t globalRefreshes {};
    };

    // Immediate role facts for the current serialized input turn, never a
    // deferred source receipt or a retained mesh ownership claim.
    struct BindingUpdate {
        Target target;
        Mesh* mesh {};
        bool preview {};
        bool bindingChanged {};
    };

    FlatPointState(SingletonRepo& repo, SessionHistory& history, VertexCoordinateEdits& edits,
                   Spec spec, FlatPointSource source);
    ~FlatPointState();
    FlatPointState(const FlatPointState&) = delete;
    FlatPointState& operator=(const FlatPointState&) = delete;

    bool bound() const;
    BindingUpdate bindingUpdate() const;
    void bind(const BindingUpdate& update);
    void clearBinding();
    void clearInteraction();
    void preparePreview(const BindingUpdate& update, const Publication& facts);
    bool adoptGeometry(const Publication& facts, bool bindingChanged);
    std::optional<FlatPointInstallation> prepareInstallation(const Target& target,
            const Rasterization::SnapshotView& raw, const Publication& facts,
            const SurfaceEditEffects::Source& captured);

    void prepareFrames(const Publication& facts);
    void prepareSelectedFrames(const Publication& facts);
    void clearClickSelection(const Publication& facts);
    bool select(const Context& context, const std::function<bool()>& prepared);
    MeshPointDrag::Context dragContext(const Context& context, const Vertex2& world);
    SelectionGesture::Binding selectionBinding();
    Mesh2DSelection::MovingFrames movingPacks();
    Frames movingFrames() const;

    SurfaceEditEffects::Source captureEffects(FlatPointSource::PreparationPurpose purpose) const;
    void invalidateBinding();
    void prepareScalar(const SurfaceEditEffects::Source& captured);
    void retireContextQuiet();
    void retireContext();
    void observe(VertexScalarContext::Observer observer);
    void notify(bool focused) const;
    void setEraseCommand(EraseSelectedCommand command);
    VertexScalarContext::Context context() const;
    void publishUnprepared(const Target& target);

    PreparedMeshSelection& cache() { return points; }
    const PreparedMeshSelection& cache() const { return points; }
    SelectionGesture& selectionGesture() { return selection; }
    FlatPointAuthoredView& authoredView() { return view; }
    const Dimensions& pointDimensions() const { return dimensions; }
    const std::shared_ptr<CollisionDetector>& collisionDetector() const { return collision; }
    const Spec& specification() const { return spec; }
    Counts operationCounts() const { return counts; }

private:
    static FlatPointState* resolve(const std::shared_ptr<Lifetime>& held, std::uint64_t epoch);
    void clearMovingFrames();
    bool installPrepared(const Target& target, const Rasterization::SnapshotView& raw,
                         const Publication& facts);
    VertexScalarContext::Context captureScalar(const SurfaceEditEffects::Source& captured);

    MeshLibrary& library;
    Settings& settings;
    MorphPositioner& positioner;
    Spec spec;
    FlatPointSource source;
    const Dimensions dimensions { Vertex::Phase, Vertex::Amp };
    PreparedMeshSelection points;
    SelectionGesture selection;
    FlatPointAuthoredView view;
    std::shared_ptr<CollisionDetector> collision;
    VertexScalarContextPublisher scalar;
    std::shared_ptr<Lifetime> lifetime;
    std::vector<VertexFrame> xy;
    std::vector<VertexFrame> horizontal;
    std::vector<VertexFrame> all;
    SelectionTransform::Pivots pivots {};
    std::optional<std::array<Vertex2, 4>> cornersStart;
    Counts counts;
};

}
