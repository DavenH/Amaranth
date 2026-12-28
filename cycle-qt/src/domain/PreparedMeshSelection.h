#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Curve/Mesh/MeshCubeIndex.h>
#include <Curve/Rasterization/Rasterizer/RasterizerViews.h>
#include <Inter/Mesh2DSelection.h>
#include <UI/Presentation/PointOverlayPresentation.h>

#include "MeshPointStorage.h"
#include "SelectionGesture.h"

class CollisionDetector;

namespace CycleQt {

// One admitted mesh view: stable storage indices, cached current hit and
// owning point products. Hosts supply morph/dimension facts and own source phases.
class PreparedMeshSelection final {
public:
    enum class FrameRetention { Copy, Borrow };

    struct GroupHandleFacts {
        SelectionTransform::Pivots pivots {};
        std::optional<std::array<Vertex2, 4>> cornersStart;
        std::shared_ptr<CollisionDetector> collision;
        juce::Range<float> xLimits;
        juce::Range<float> yLimits;
        std::function<juce::Range<float>(Vertex*, const Vertex2&,
                const SelectionGesture::Context&)> phaseLimits;
        std::function<bool()> collisionEnabled;
        std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget;
        FrameRetention retention { FrameRetention::Copy };
    };

    struct Counts {
        std::size_t geometryCopies {};
        std::size_t copiedPoints {};
        std::size_t selectionCopies {};
        std::size_t selectedFrameCopies {};
        std::size_t hitSearches {};
        std::size_t indexVisits {};
        std::size_t cubeIndexVisits {};
        std::size_t viewableVisits {};
        std::size_t marqueeQueries {};
    };

    struct PreparedGeometry {
        PreparedGeometry(const PreparedGeometry&) = delete;
        PreparedGeometry& operator=(const PreparedGeometry&) = delete;
        PreparedGeometry(PreparedGeometry&&) noexcept = default;
        PreparedGeometry& operator=(PreparedGeometry&&) noexcept = default;

        bool matches(const MeshLibrary::LayerTarget& target, const Mesh* expectedMesh,
                     const Rasterization::SnapshotView& snapshot,
                     const std::vector<Mesh2DSelection::DepthRange>& ranges) const;

        MeshLibrary::LayerTarget target;
        Mesh* expectedMesh {};
        Rasterization::SnapshotView snapshot;
        std::vector<Mesh2DSelection::DepthRange> ranges;
        // Control-path aliases only; install checks their captured storage first.
        std::vector<DepthVert> viewable;
        std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;

    private:
        friend class PreparedMeshSelection;
        PreparedGeometry(MeshLibrary* library, const MeshLibrary::LayerTarget& target, Mesh* expectedMesh,
                         Rasterization::SnapshotView snapshot,
                         std::vector<Mesh2DSelection::DepthRange> ranges);

        juce::WeakReference<MeshLibrary> library;
    };

    PreparedMeshSelection(MeshLibrary& library, const Dimensions& dimensions, bool envelope, bool cyclicLine);
    void bind(const MeshLibrary::LayerTarget& target, Mesh* mesh);
    void indexStorage();
    void clearInteraction();
    void clear();
    // Captures owning paint without changing input snapshot, hit or frame state.
    PreparedGeometry prepareGeometry(const MeshLibrary::LayerTarget& target, Mesh* expectedMesh,
            const Rasterization::SnapshotView& snapshot, std::vector<Mesh2DSelection::DepthRange> ranges);
    // The source owner checks its completed-snapshot receipt before installation.
    // This storage check never traverses or dereferences captured vertex aliases.
    bool installGeometry(PreparedGeometry geometry);
    std::shared_ptr<const PointOverlayPresentation::Geometry> copyGeometry(
            const Rasterization::SnapshotView& snapshot, std::vector<Mesh2DSelection::DepthRange> ranges);
    void prepareSelectedFrames(MeshSelectionGeometry::Links links, const MorphPosition& ownerMorph);
    void clearSelectedFrames();
    SelectionTransform::Pivots selectionPivots(const MorphPosition& ownerMorph);
    std::optional<SelectionGesture::HandleCapture> captureHandle(GroupHandleFacts facts);
    SelectionGesture::Binding selectionBinding(const MeshLibrary::LayerTarget& target,
            std::function<MorphPosition()> interactionMorph,
            std::function<std::optional<SelectionGesture::HandleCapture>()> handle);
    // Coordinate-only preparation retains this view's original interaction basis.
    // An explicit frame preparation or source binding ends this retained phase.
    bool retainCoordinatePreparation();
    bool retainsCoordinatePreparation(const std::vector<Mesh2DSelection::DepthRange>& ranges,
                                     MeshSelectionGeometry::Links links) const;
    bool storageCurrent() const;
    VertexCoordinateEdits::Target captureCoordinateTarget(Vertex* vertex) const;
    // Marquee advances logical selection while original moving frames remain
    // retained until an explicit frame-preparation phase.
    void retainFramesForCurrentSelection();
    void copySelectionCoordinates(bool includeLogical);
    std::shared_ptr<const PointOverlayPresentation::Selection> publication(bool admitted) const;
    std::shared_ptr<const PointOverlayPresentation::Selection> displaySelection(const PreparedGeometry& geometry) const;
    bool locate(const Vertex2& world, const MeshSelectionGeometry::Viewport& viewport, const MorphPosition& interactionMorph);
    Vertex* fallback(const Vertex2& world, const MorphPosition& interactionMorph);
    bool rangesChanged(const std::vector<Mesh2DSelection::DepthRange>& next) const;
    bool selectionChanged() const;
    bool linksChanged(MeshSelectionGeometry::Links next) const;
    int indexOf(Vertex* vertex) const;
    int cubeIndexOf(VertCube* cube) const;
    int selectedIndex() const;

    const MeshLibrary::LayerTarget& target() const { return binding; }
    Mesh* mesh() const { return owner; }
    const Rasterization::SnapshotView& snapshot() const { return prepared; }
    Mesh2DSelection::Current& current() { return hit; }
    const Mesh2DSelection::Current& current() const { return hit; }
    const std::vector<Vertex*>& selected() const { return logical; }
    const std::vector<VertexFrame>& frames() const { return moving; }
    const std::vector<DepthVert>& viewable() const { return freePoints; }
    const std::shared_ptr<const PointOverlayPresentation::Geometry>& geometry() const { return geometryPoints; }
    const std::shared_ptr<const PointOverlayPresentation::Points>& selectedWorld() const { return selectedPoints; }
    const std::shared_ptr<const PointOverlayPresentation::Points>& logicalWorld() const { return logicalPoints; }
    Counts operationCounts() const { return counts; }

private:
    MeshLibrary& library;
    juce::WeakReference<MeshLibrary> libraryLifetime;
    Dimensions dimensions;
    bool envelope;
    bool cyclicLine;
    bool retainCoordinates {};
    MeshLibrary::LayerTarget binding;
    Mesh* owner {};
    Rasterization::SnapshotView prepared;
    Mesh2DSelection::Current hit;
    std::vector<DepthVert> freePoints;
    std::vector<Mesh2DSelection::DepthRange> depthRanges;
    MeshCubeIndex cubeIndices;
    MeshPointStorage storage;
    std::vector<Vertex*> logical;
    std::vector<VertexFrame> moving;
    MeshSelectionGeometry::Links links;
    VertCube::ReductionData reduction;
    std::shared_ptr<const PointOverlayPresentation::Geometry> geometryPoints;
    std::shared_ptr<const PointOverlayPresentation::Points> selectedPoints;
    std::shared_ptr<const PointOverlayPresentation::Points> logicalPoints;
    Counts counts;
};

}
