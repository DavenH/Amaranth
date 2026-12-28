#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include <App/MeshDepthLineSource.h>
#include <UI/Presentation/PencilPathPresentation.h>

#include "MeshSelectionView.h"

class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

// Owning authored paint and retained Spectrum view facts. The parent admits
// sources and input; the existing cache and gesture own storage/frame lifetime.
class SpectrumAuthoredView final {
public:
    using Context = PointInteractionContext;

    struct Product {
        MeshLibrary::LayerTarget target;
        std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
        std::shared_ptr<const PointOverlayPresentation::Selection> selection;
        std::shared_ptr<const DepthLinePresentation::Prepared> depthLines;
        std::shared_ptr<const SelectionOverlayPresentation::State> selectionOverlay;
        std::shared_ptr<const PencilPathPresentation::State> pencilPath;
        std::uint64_t geometryRevision {};
        std::uint64_t selectionRevision {};
        std::uint64_t depthRevision {};
        std::uint64_t publicationRevision {};
        std::uint64_t pressedToken {};
        bool valid {};
        bool pressed {};
        bool visible {};
        bool leftSelectionAvailable {};
        bool rightSelectionAvailable {};
        int pointSizeScale { 1 };
        float outlineWidth { 1.f };
        SelectionCursorPresentation::Kind cursor { SelectionCursorPresentation::Kind::Cross };
    };

    struct Publication {
        bool admitted {};
        bool displayBound {};
        // Presentation only; input receipt ownership remains with the parent.
        std::uint64_t pressedToken {};
        bool leftAvailable {};
        bool rightAvailable {};
        int tool {};
        std::shared_ptr<const PencilPathPresentation::State> pencilPath;
    };

    struct GeometryUpdate {
        bool geometryChanged {};
        bool selectionChanged {};
        bool retainsCoordinates {};
        bool linksChanged {};
    };

    struct PreparedStage {
        PreparedStage(const MeshLibrary::LayerTarget& target, Mesh* expectedMesh,
                      Rasterization::SnapshotView snapshot, Product product);

        MeshLibrary::LayerTarget target;
        Mesh* expectedMesh {};
        Rasterization::SnapshotView snapshot;
        std::optional<PreparedMeshSelection::PreparedGeometry> geometry;
        Product product;
        std::uint64_t scratchRevision {};
        int stage {};
        bool depthPrepared {};
    };

    SpectrumAuthoredView(SingletonRepo& repo, PreparedMeshSelection& cache, SelectionGesture& selection);

    void setPhaseLimits(juce::Range<float> limits) { pointer.setPhaseLimits(limits); }
    GeometryUpdate adoptGeometry(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const Rasterization::SnapshotView& snapshot, std::vector<Mesh2DSelection::DepthRange> ranges,
            MeshSelectionGeometry::Links links, bool bindingChanged, PreparedStage* staged = nullptr);
    Product preparePresentation(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const Rasterization::SnapshotView& snapshot, std::vector<Mesh2DSelection::DepthRange> ranges,
            bool bindingChanged, std::uint64_t scratchRevision);
    std::optional<PreparedStage> takePrepared(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const Rasterization::SnapshotView& snapshot, const std::vector<Mesh2DSelection::DepthRange>& ranges);
    void discardPrepared();
    void copySelectionCoordinates(bool includeLogical);
    void refreshDepth(bool geometryChanged, std::uint64_t nextScratchRevision, PreparedStage* staged = nullptr);
    void clearInteraction();
    void retire();
    void guidePublished(const MeshLibrary::LayerTarget& target, bool published, bool global);
    void envelopePublished(int group, bool global);

    void beginPointer();
    void position(const Context& context);
    bool hover(const Context& context, const MorphPosition& interactionMorph);
    bool locateLinked(const Vertex2& world, const MeshSelectionGeometry::Viewport& viewport,
                      const MorphPosition& interactionMorph);
    void relocate(const MorphPosition& interactionMorph);
    void leave();
    void retainView(const Context& context);
    void reprojectView(bool notifying);
    void refreshBounds();
    void resetBox();
    SelectionGesture::Context groupContext(const Context& context) const;
    PointListInteraction::SelectorAction action(const Context& context, bool selectWithRight) const;

    bool publish(const Publication& facts, bool selectionChanged = false);
    bool presentationVisible() const;
    const Product& product() const { return current; }
    MeshDepthLineSource::Counts depthCounts() const { return depth.counts(); }
    std::size_t publicationCount() const { return publications; }
    const PointPointerFeedback& pointerFeedback() const { return pointer.pointer(); }
    const std::optional<Context>& context() const { return pointer.context(); }
    Vertex2 world() const { return locatedWorld; }
    int highlightedEdge() const { return pointer.highlightedEdge(); }

private:
    bool matchesPrepared(const MeshLibrary::LayerTarget& target, Mesh* mesh,
            const Rasterization::SnapshotView& snapshot, const std::vector<Mesh2DSelection::DepthRange>& ranges) const;
    std::shared_ptr<const DepthLinePresentation::Prepared> prepareDepth(
            const Rasterization::SnapshotView& snapshot, int group, int stage, bool bindingChanged);

    MeshLibrary& library;
    Settings& settings;
    MorphPositioner& positioner;
    PreparedMeshSelection& cache;
    SelectionGesture& selection;
    MeshDepthLineSource depth;
    MeshSelectionView pointer;
    Product current;
    std::optional<PreparedStage> preparedStage;
    std::shared_ptr<const DepthLinePresentation::Prepared> lines;
    // Opposite hover can move this without changing physical feedback.world.
    Vertex2 locatedWorld;
    std::uint64_t scratchRevision {};
    std::uint64_t geometryRevisions {};
    std::uint64_t selectionRevisions {};
    std::uint64_t depthRevisions {};
    std::size_t publications {};
    int stage {};
    bool depthInvalidated { true };
};

}
