#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <unordered_set>
#include <vector>

#include <Inter/Mesh2DSelection.h>

#include "PointInteractionContext.h"
#include "SelectionGesture.h"
#include "VertexCoordinateEdits.h"

namespace CycleQt {

// Quiet original frame/box preparation for one 3D source. The input owner
// certifies storage and owns notification, inspector and physical completion.
class SurfaceSelectionFrames final {
public:
    struct GroupBinding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::function<std::vector<MeshSelectionGeometry::VertexMatch>(
                const SelectionGesture::Context&, juce::Rectangle<int>)> hits;
        std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget;
        std::shared_ptr<CollisionDetector> collision;
        juce::Range<float> yLimits;
        std::function<bool()> checkCollisions;
    };

    SurfaceSelectionFrames(MeshLibrary& library, SessionHistory& history, VertexCoordinateEdits& edits);
    bool setSurface(int group, const Dimensions& dimensions, bool wraps, bool envelope, int selectedGroup);
    void clear(bool resetBox = true);
    void clearSelection();
    void prepare(Vertex* current, VertCube* cube, const MorphPosition& interaction,
                 const MorphPosition& owner, MeshSelectionGeometry::Links links);
    void prepareSelected(const MorphPosition& owner, MeshSelectionGeometry::Links links);
    void prepareSelection(const MorphPosition& owner, MeshSelectionGeometry::Links links);
    Mesh2DSelection::MovingFrames moving() { return { m_xy, m_horizontal, m_all }; }
    bool beginMarquee(GroupBinding binding, const PointInteractionContext& context, const Vertex2& world);
    bool beginHandle(GroupBinding binding, const PointInteractionContext& context, const Vertex2& world, int edge);
    SelectionGesture::Movement update(const PointInteractionContext& context, const Vertex2& world);
    bool seal();
    std::optional<SelectionGesture::Completion> finish(bool inverse, bool refreshBounds = false);
    void retire(const MeshLibrary::LayerTarget& target);
    bool active() const;
    bool boxing() const;
    bool transforming() const;
    MeshSelectionTransform::Counts operationCounts() const;
    std::size_t indexVisits() const;
    void refreshBounds(const PointInteractionContext& context, const Vertex2& world);
    void viewChanged(const PointInteractionContext& context, const Vertex2& world);
    void retagView(const PointInteractionContext& context);
    MeshSelectionGeometry::SelectionHandle handle(const PointInteractionContext& context, const Vertex2& world);
    bool contains(const PointInteractionContext& context, const Vertex2& world) const;
    void retireElements(const std::unordered_set<Vertex*>& removed);
    void copyLogicalCoordinates();
    SelectionOverlayPresentation::State overlay(int edge, bool mouseOver) const;
    const std::vector<VertexFrame>& selected() const { return m_selected; }
    const std::vector<VertexFrame>& xy() const { return m_xy; }
    const std::vector<VertexFrame>& horizontal() const { return m_horizontal; }
    const std::vector<VertexFrame>& all() const { return m_all; }
    const SelectionTransform::Pivots& pivots() const { return m_pivots; }

private:
    static SelectionGesture::Context view(const PointInteractionContext& context, const Vertex2& world);
    SelectionGesture::Binding groupBinding(GroupBinding binding);

    MeshLibrary& m_library;
    SessionHistory& m_history;
    VertexCoordinateEdits& m_edits;
    std::unique_ptr<SelectionGesture> m_box;
    int m_selectedGroup { -1 };
    Dimensions m_dimensions;
    bool m_wraps {};
    bool m_envelope {};
    VertCube::ReductionData m_reduction;
    std::vector<VertexFrame> m_xy;
    std::vector<VertexFrame> m_horizontal;
    std::vector<VertexFrame> m_all;
    std::vector<VertexFrame> m_selected;
    SelectionTransform::Pivots m_pivots {};
    std::shared_ptr<const PointOverlayPresentation::Points> m_logical;
};

}
