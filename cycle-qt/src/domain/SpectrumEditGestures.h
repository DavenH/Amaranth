#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>

#include <Inter/CurveReshapeStrategy.h>

#include "CurveReshapeGesture.h"
#include "MeshPencil.h"
#include "SelectionGesture.h"
#include "SpectrumPointDrag.h"

namespace CycleQt {

// Stable Spectrum gesture composition. Numeric children share one coordinate
// inverse owner and source-effect receipt; the parent retains selection/admission.
class SpectrumEditGestures final {
public:
    using Source = SurfaceEditEffects::Source;
    using Frames = SpectrumPointDrag::Frames;
    using FrameAccepted = std::function<std::optional<CurveReshapeGesture::MovingTargets>(Vertex*, VertCube*)>;

    struct GroupBasis {
        SelectionTransform::Pivots pivots {};
        std::optional<std::array<Vertex2, 4>> cornersStart;
    };

    SpectrumEditGestures(MeshLibrary& library, SessionHistory& history, Settings& settings,
                         const Dimensions& dimensions, juce::CriticalSection& writeLock,
                         MeshPencil::CommitCreate commitCreate = {});
    ~SpectrumEditGestures();
    SpectrumEditGestures(const SpectrumEditGestures&) = delete;
    SpectrumEditGestures& operator=(const SpectrumEditGestures&) = delete;

    void prepareFrames(const Mesh2DSelection::Current& current, const MorphPosition& interaction,
                       MeshSelectionGeometry::Links links);
    bool clearPreparedFrames();
    bool setSurface(int group, bool wraps);
    void captureGroupBasis(const SelectionTransform::Pivots& pivots);
    const GroupBasis& groupBasis() const { return m_groupBasis; }
    bool capturePoint(MeshPointDrag::Binding binding, const Mesh2DSelection::Current& trailing,
                      const MeshPointDrag::Context& context, Source source,
                      const std::function<bool()>& captureCurrent, bool refreshOnClickRelease = true,
                      MeshPointDrag::Origin origin = MeshPointDrag::Origin::Selection);
    void setCurrent(Vertex* vertex, VertCube* cube);
    bool preparePointCreation();
    bool captureCurve(CurveReshapeGesture::Target target, VertCube* cube, float startY, Source source,
                      const std::function<bool()>& captureCurrent);
    bool capturePencil(MeshPencil::Binding binding, const Vertex2& pointer, Source source,
                       const std::function<bool()>& captureCurrent,
                       PencilInteraction::Action action = PencilInteraction::Action::Edit);
    bool captureMarquee(SelectionGesture::Binding binding, const SelectionGesture::Context& context,
                        Source source, const std::function<bool()>& captureCurrent);
    bool captureHandle(SelectionGesture::Binding binding, const SelectionGesture::Context& context,
                       int edge, Source source, const std::function<bool()>& captureCurrent);
    MeshPointDrag::Movement movePoint(const MeshPointDrag::Context& context,
                                     const std::function<bool()>& firstTouch);
    CurveReshapeGesture::Movement moveCurve(float pointerY, float verticalZoom,
            const Rasterization::SnapshotView& snapshot, const FrameAccepted& frameAccepted);
    SelectionGesture::Movement moveGroup(const SelectionGesture::Context& context);
    MeshPencil::Movement movePencil(const Vertex2& pointer, const MeshPencil::Context& context);
    bool sealGroup();
    static CurveReshapeGesture::MovingTargets curveTargets(VertCube* cube, Vertex* vertex,
            const CurveReshapeStrategy::ScaleContext& scale, MeshSelectionGeometry::Links links,
            std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget);
    bool refreshMovement(const MeshPointDrag::Movement& movement);
    bool refreshMovement(const CurveReshapeGesture::Movement& movement);
    bool refreshMovement(const SelectionGesture::Movement& movement);
    bool refreshMovement(const MeshPencil::Movement& movement);
    bool finish(const std::function<bool()>& physicalUp = {});
    bool finishPencil(const MeshPencil::Context& context, bool captureLost,
                      const std::function<bool()>& physicalUp = {});
    void abandonQuiet();
    void flushPending();
    bool prepareReplay(Source source, const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared);
    bool prepareTargetReplay(const MeshLibrary::LayerTarget& target, Source source,
                             const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared);
    bool captured() const;
    bool creationOrigin() const;
    bool curveActive() const;
    bool groupActive() const;
    bool pencilActive() const;
    bool pencilCreating() const;
    bool pointClick() const;
    bool pending() const;
    Frames movingFrames() const;
    MeshPointDrag::Counts pointCounts() const;
    std::size_t reshapeWrites() const;
    MeshSelectionTransform::Counts groupCounts() const;
    std::size_t groupIndexVisits() const;
    MeshPencil::Counts pencilCounts() const;
    std::shared_ptr<const PencilPathPresentation::State> pencilPath() const;
    SelectionGesture& selection() { return m_group; }
    void clearSelection();

private:
    bool captureGroup(SelectionGesture::Binding binding, const SelectionGesture::Context& context,
                      Source source, const std::function<bool()>& captureCurrent, std::optional<int> edge);

    const Dimensions m_dimensions;
    juce::CriticalSection& m_writeLock;
    SessionHistory& m_history;
    VertexCoordinateEdits m_edits;
    SurfaceEditEffects m_effects;
    SpectrumPointDrag m_point;
    CurveReshapeGesture m_curve;
    SelectionGesture m_group;
    MeshPencil m_pencil;
    VertCube* m_curveCube {};
    bool m_refreshOnClickRelease { true };
    GroupBasis m_groupBasis;
};

}
