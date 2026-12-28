#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Inter/HiddenPencilEdit.h>
#include <Inter/MeshSelectionGeometry.h>
#include <Inter/PencilInteraction.h>
#include <UI/Presentation/PencilPathPresentation.h>

#include "VertexCoordinateEdits.h"

class AutoModeller;

namespace CycleQt {

// Captured hidden-point strokes. The parent owns source admission, membership
// and preparation; shared Pencil math and fitting own numeric behavior.
class MeshPencil final : private SessionHistory::Gesture {
public:
    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget;
    };

    struct Context {
        const Rasterization::SnapshotView& prepared;
        MorphPosition interactionMorph;
        MeshSelectionGeometry::Viewport viewport;
        MeshSelectionGeometry::Links links;
        bool globalEligible {};
    };

    struct Movement {
        bool valid {};
        bool prepareLocal {};
        bool firstMove {};
    };

    struct Completion {
        Binding binding;
        bool accepted {};
        // Preparation includes an actual recorded inverse; release intent keeps
        // only the original touched/source request.
        bool prepareLocal {};
        bool releaseIntent {};
        bool recorded {};
        bool membershipChanged {};
    };

    struct Counts {
        PencilInteraction::HiddenEditCounts work;
        VertexCoordinateEdits::Counts edits;
        std::size_t pathCopies {};
        std::size_t copiedPathPoints {};
        std::size_t adoptions {};
        std::size_t fits {};
    };

    using CommitCreate = std::function<bool(const Binding&, std::vector<Intercept>,
            Rasterization::SnapshotView, MorphPosition)>;

    explicit MeshPencil(SessionHistory& history, const Dimensions& dimensions, CommitCreate commitCreate = {});
    MeshPencil(SessionHistory& history, const Dimensions& dimensions, VertexCoordinateEdits& edits,
               CommitCreate commitCreate = {});
    ~MeshPencil() override;
    MeshPencil(const MeshPencil&) = delete;
    MeshPencil& operator=(const MeshPencil&) = delete;

    bool begin(Binding binding, const Vertex2& pointer, PencilInteraction::Action action = PencilInteraction::Action::Edit);
    Movement update(const Vertex2& pointer, const Context& context);
    std::optional<Completion> finish(const Context& context, bool captureLost);
    void abandon();
    bool active() const;
    bool creating() const;
    std::shared_ptr<const PencilPathPresentation::State> publication() const;
    std::optional<VertexCoordinateEdits::Target> takeReplayedTarget();
    Counts operationCounts() const;

private:
    struct Stroke {
        Binding binding;
        PencilInteraction::Action action;
        Vertex2 pointer;
        std::vector<Vertex2> path;
        bool firstMove { true };
        bool touched {};
    };

    std::optional<bool> apply(const Context& context);
    void publishPath(bool copyCoordinates);
    void recordWork(const PencilInteraction::HiddenEditCounts& work);
    Completion finishCreate(const Context& context, bool captureLost);
    bool changed() const override { return false; }
    void retire() override;

    SessionHistory& history;
    const Dimensions dimensions;
    std::unique_ptr<VertexCoordinateEdits> ownedEdits;
    VertexCoordinateEdits& edits;
    CommitCreate commitCreate;
    std::unique_ptr<AutoModeller> modeller;
    std::optional<Stroke> gesture;
    std::shared_ptr<const PencilPathPresentation::State> product;
    Counts counts;
};

}
