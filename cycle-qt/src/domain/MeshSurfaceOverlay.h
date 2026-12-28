#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_set>
#include <vector>

#include <App/MeshDepthLineSource.h>
#include <App/MeshLibrary.h>
#include <Curve/Mesh/DepthVert.h>
#include <Curve/Mesh/MeshCubeIndex.h>
#include <Inter/MeshSurfaceSelection.h>
#include <UI/Presentation/SurfaceOverlayPresentation.h>

#include "PointInteractionContext.h"

class MorphPositioner;
class Settings;
class SingletonRepo;

namespace CycleQt {

// One admitted surface's borrowed slice and owning paint publications. Source
// services certify binding; the session owns retirement and opposite-panel routing.
class MeshSurfaceOverlay final {
public:
    using Admission = std::function<bool(const MeshLibrary::LayerTarget&, const Mesh*)>;
    using SelectedFrames = std::function<const std::vector<VertexFrame>&()>;

    struct Facts {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        Dimensions dimensions { Vertex::Time, Vertex::Phase, Vertex::Red, Vertex::Blue };
        bool wraps {};
        bool ignoresTime {};
        bool scratchesTime { true };
        std::optional<int> selectedGroup;
        std::optional<std::vector<Mesh2DSelection::DepthRange>> viewableRanges;
        juce::Range<float> phaseLimits;
        SurfaceOverlayPresentation::Context paths;
        MeshDepthLineSource::Scratch scratch;
    };

    struct Product {
        std::shared_ptr<const SurfaceOverlayPresentation::Prepared> paths;
        std::shared_ptr<const std::vector<int>> pairCubes;
        std::shared_ptr<const PointOverlayPresentation::Geometry> geometry;
        std::shared_ptr<const PointOverlayPresentation::Selection> selection;
        std::uint64_t geometryRevision {};
        std::uint64_t selectionRevision {};
        bool valid {};
        bool visible {};
        bool tagsVisible {};
        int pointSizeScale { 1 };
    };

    struct Hover {
        bool accepted {};
        bool changed {};
        bool repaint {};
    };

    struct Counts {
        std::size_t slices {};
        std::size_t cubeVisits {};
        std::size_t indexVisits {};
        std::size_t geometryCopies {};
        std::size_t copiedPoints {};
        std::size_t viewableVisits {};
        std::size_t selectionCopies {};
        std::size_t selectedPoints {};
        std::size_t hitSearches {};
        std::size_t retiredPairVisits {};
        std::size_t retiredFreeVisits {};
        MeshSurfaceSelection::BoxCounts marquee;
        MeshDepthLineSource::Counts paths;
    };

    MeshSurfaceOverlay(SingletonRepo& repo, Admission admission);

    bool prepare(const Facts& facts);
    // Refresh ordinals after an admitted storage write, retaining the old slice.
    void indexStorage();
    void awaitPrepared();
    void awaitStorageChange();
    void retireElements(const std::unordered_set<VertCube*>& cubes, const std::unordered_set<Vertex*>& vertices);
    void resumePrepared();
    void refreshSelection(bool coordinatesChanged = false);
    void retire();
    void retireBinding(const MeshLibrary::LayerTarget& target);
    void retireGroup(int group);
    void retireReplaced(int group, const Mesh* successor);
    bool admitted() const;
    Product product() const;
    Counts operationCounts() const;
    void setView(const MeshSelectionGeometry::Viewport& viewport);
    void setMouseOver(bool mouseOver) { m_mouseOver = mouseOver; }
    void setPointer(const PointInteractionContext& context, Vertex2 pointer);
    Hover hover(const PointInteractionContext& context);
    Hover locateLinked(Vertex2 pointer);
    // Membership roles query the retained slice before its numeric successor.
    Hover locateRetained();
    void leave();
    Vertex2 pointer() const { return m_pointer; }
    int currentCubeIndex() const;
    const MeshLibrary::LayerTarget& target() const { return m_target; }
    int selectedGroup() const { return m_selectedGroup; }
    const Mesh* mesh() const { return m_mesh; }
    const Dimensions& dimensions() const { return m_dimensions; }
    bool wrapsVertices() const { return m_wraps; }
    const MeshCubeIndex& cubeIndex() const { return m_cubeIndices; }
    juce::Range<float> phaseLimits() const { return m_phaseLimits; }
    MorphPosition selectionMorph() const;
    // Borrowed only by the session's admitted selection companion.
    MeshSurfaceSelection::Current& selectionCurrent() { return m_current; }
    const MeshSurfaceSelection::Current& selectionCurrent() const { return m_current; }
    std::vector<MeshSelectionGeometry::VertexMatch> interceptsInBox(
            const MeshSelectionGeometry::Viewport& viewport, juce::Rectangle<int> box);
    void setSelectedFrames(SelectedFrames frames);
    bool hasScratchDependency() const;
    bool envelopeAffectsPaths(int group) const;
    bool guideAffectsPaths(int channel) const;

private:
    bool bound() const;
    void publishCurrent();
    Hover locate(Vertex2 pointer, bool retained = false);
    MorphPosition interactionMorph() const;

    MeshLibrary& m_library;
    MorphPositioner& m_positioner;
    Settings& m_settings;
    MeshDepthLineSource m_depth;
    Admission m_admission;
    SelectedFrames m_selectedFrames;
    MeshLibrary::LayerTarget m_target;
    Mesh* m_mesh {};
    bool m_ready {};
    bool m_paintAvailable {};
    bool m_mouseOver {};
    bool m_wraps {};
    bool m_ignoresTime {};
    bool m_scratchesTime { true };
    int m_selectedGroup { -1 };
    bool m_indexed {};
    Dimensions m_dimensions;
    juce::Range<float> m_phaseLimits;
    MeshDepthLineSource::Scratch m_scratch;
    Vertex2 m_pointer;
    std::optional<MeshSelectionGeometry::Viewport> m_view;
    MeshSurfaceSelection::Current m_current { nullptr, nullptr, 0, 0 };
    VertCube::ReductionData m_reduction;
    std::vector<SimpleIcpt> m_pairs;
    std::vector<DepthVert> m_freePoints;
    MeshCubeIndex m_cubeIndices;
    std::vector<Vertex*> m_selected;
    std::shared_ptr<const PointOverlayPresentation::Points> m_selectedPoints;
    Product m_product;
    Counts m_counts;
};

}
