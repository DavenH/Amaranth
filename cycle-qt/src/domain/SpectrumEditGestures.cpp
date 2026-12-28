#include <utility>

#include "SpectrumEditGestures.h"

namespace CycleQt {

SpectrumEditGestures::SpectrumEditGestures(MeshLibrary& library, SessionHistory& history,
        Settings& settings, const Dimensions& dimensions, juce::CriticalSection& writeLock,
        MeshPencil::CommitCreate commitCreate) :
        m_dimensions (dimensions)
    ,   m_writeLock  (writeLock)
    ,   m_history    (history)
    ,   m_edits      (history)
    ,   m_effects    (history, settings)
    ,   m_point      (history, settings, dimensions, m_edits, m_effects)
    ,   m_curve      (history)
    ,   m_group      (library, history, m_edits, { -1, dimensions, false })
    ,   m_pencil     (history, dimensions, m_edits, std::move(commitCreate)) {
}

SpectrumEditGestures::~SpectrumEditGestures() { abandonQuiet(); }

void SpectrumEditGestures::prepareFrames(const Mesh2DSelection::Current& current,
        const MorphPosition& interaction, MeshSelectionGeometry::Links links) {
    m_point.prepareFrames(current, interaction, links);
}

bool SpectrumEditGestures::clearPreparedFrames() { return m_point.clearPreparedFrames(); }

bool SpectrumEditGestures::setSurface(int group, bool wraps) {
    return m_group.setSurface({ group, m_dimensions, wraps });
}

void SpectrumEditGestures::captureGroupBasis(const SelectionTransform::Pivots& pivots) {
    m_groupBasis.pivots = pivots;
    const auto overlay = m_group.overlay({}, -1, false);
    if (overlay.transformedCorners) {
        m_groupBasis.cornersStart = overlay.transformedCorners->points;
    } else {
        m_groupBasis.cornersStart.reset();
    }
}

bool SpectrumEditGestures::capturePoint(MeshPointDrag::Binding binding, const Mesh2DSelection::Current& trailing,
        const MeshPointDrag::Context& context, Source source, const std::function<bool()>& captureCurrent,
        bool refreshOnClickRelease, MeshPointDrag::Origin origin) {
    if (m_curve.active() || m_group.active() || m_pencil.active()) {
        return false;
    }
    m_refreshOnClickRelease = refreshOnClickRelease;
    return m_point.capture(std::move(binding), trailing, context, std::move(source), captureCurrent, origin);
}

void SpectrumEditGestures::setCurrent(Vertex* vertex, VertCube* cube) { m_point.setCurrent(vertex, cube); }

bool SpectrumEditGestures::preparePointCreation() {
    if (!m_point.captured() || !m_point.creationOrigin()) {
        return false;
    }
    const auto event = m_effects.beginEvent();
    return m_effects.prepareCaptured({ true, false }, event);
}

bool SpectrumEditGestures::captureCurve(CurveReshapeGesture::Target target, VertCube* cube, float startY,
        Source source, const std::function<bool()>& captureCurrent) {
    if (captured()) {
        return false;
    }
    const auto operation = m_history.operation();
    if (!m_effects.capture(std::move(source)) || !operation.valid()) {
        return false;
    }
    const auto event = m_effects.beginEvent();
    if (!event.run(captureCurrent) || !m_curve.begin(std::move(target), startY)) {
        return false;
    }
    m_curveCube = cube;
    return event.valid();
}

bool SpectrumEditGestures::capturePencil(MeshPencil::Binding binding, const Vertex2& pointer, Source source,
        const std::function<bool()>& captureCurrent, PencilInteraction::Action action) {
    if (captured()) {
        return false;
    }
    const auto operation = m_history.operation();
    if (!m_effects.capture(std::move(source)) || !operation.valid()) {
        return false;
    }
    const auto event = m_effects.beginEvent();
    return event.run(captureCurrent) && m_pencil.begin(std::move(binding), pointer, action) && event.valid();
}

bool SpectrumEditGestures::captureGroup(SelectionGesture::Binding binding, const SelectionGesture::Context& context,
        Source source, const std::function<bool()>& captureCurrent, std::optional<int> edge) {
    if (captured()) {
        return false;
    }
    const auto operation = m_history.operation();
    if (!m_effects.capture(std::move(source)) || !operation.valid()) {
        return false;
    }
    const auto event = m_effects.beginEvent();
    if (!event.run(captureCurrent)) {
        return false;
    }
    const bool began = edge ? m_group.beginHandle(std::move(binding), context, *edge)
                            : m_group.beginMarquee(std::move(binding), context);
    return began && event.valid();
}

bool SpectrumEditGestures::captureMarquee(SelectionGesture::Binding binding, const SelectionGesture::Context& context,
        Source source, const std::function<bool()>& captureCurrent) {
    return captureGroup(std::move(binding), context, std::move(source), captureCurrent, {});
}

bool SpectrumEditGestures::captureHandle(SelectionGesture::Binding binding, const SelectionGesture::Context& context,
        int edge, Source source, const std::function<bool()>& captureCurrent) {
    return captureGroup(std::move(binding), context, std::move(source), captureCurrent, edge);
}

MeshPointDrag::Movement SpectrumEditGestures::movePoint(const MeshPointDrag::Context& context,
                                                       const std::function<bool()>& firstTouch) {
    return m_point.move(context, firstTouch);
}

CurveReshapeGesture::Movement SpectrumEditGestures::moveCurve(float pointerY, float verticalZoom,
        const Rasterization::SnapshotView& snapshot, const FrameAccepted& frameAccepted) {
    const auto event = m_effects.beginEvent();
    if (!event.valid()) {
        return {};
    }
    const auto movement = m_curve.update(pointerY, verticalZoom, snapshot,
            [&event, accepted = frameAccepted, cube = m_curveCube](Vertex* vertex)
                    -> std::optional<CurveReshapeGesture::MovingTargets> {
        if (!event.valid() || !accepted) {
            return std::nullopt;
        }
        auto moving = accepted(vertex, cube);
        return event.valid() ? std::move(moving) : std::nullopt;
    }, &m_writeLock);
    return event.valid() ? movement : CurveReshapeGesture::Movement {};
}

SelectionGesture::Movement SpectrumEditGestures::moveGroup(const SelectionGesture::Context& context) {
    const auto event = m_effects.beginEvent();
    if (!event.valid()) {
        return {};
    }
    const auto movement = m_group.update(context);
    return event.valid() ? movement : SelectionGesture::Movement {};
}

MeshPencil::Movement SpectrumEditGestures::movePencil(const Vertex2& pointer, const MeshPencil::Context& context) {
    const auto event = m_effects.beginEvent();
    if (!event.valid()) {
        return {};
    }
    const auto movement = m_pencil.update(pointer, context);
    return event.valid() ? movement : MeshPencil::Movement {};
}

bool SpectrumEditGestures::sealGroup() { return m_group.seal(); }

CurveReshapeGesture::MovingTargets SpectrumEditGestures::curveTargets(VertCube* cube, Vertex* vertex,
        const CurveReshapeStrategy::ScaleContext& scale, MeshSelectionGeometry::Links links,
        std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget) {
    return { MeshSelectionGeometry::linkedTargets(cube, vertex, scale.dimensions, links),
             CurveReshapeStrategy::movementScale(cube, scale),
             [capture = std::move(captureTarget)](Vertex* point) {
        const auto target = capture ? capture(point) : VertexCoordinateEdits::Target {};
        return target.resolve ? target.resolve() : nullptr;
    } };
}

bool SpectrumEditGestures::refreshMovement(const MeshPointDrag::Movement& movement) {
    return m_point.refreshMovement(movement);
}

bool SpectrumEditGestures::refreshMovement(const CurveReshapeGesture::Movement& movement) {
    const auto event = m_effects.beginEvent();
    return m_effects.refreshMovement({ movement.valid, movement.changed, movement.firstMove,
                                      movement.loweredDetail }, event);
}

bool SpectrumEditGestures::refreshMovement(const SelectionGesture::Movement& movement) {
    const auto event = m_effects.beginEvent();
    return m_effects.refreshMovement({ movement.valid, movement.prepareLocal, movement.firstMove,
                                      movement.loweredDetail }, event);
}

bool SpectrumEditGestures::refreshMovement(const MeshPencil::Movement& movement) {
    const auto event = m_effects.beginEvent();
    return m_effects.refreshMovement({ movement.valid, movement.prepareLocal, movement.firstMove, false }, event);
}

bool SpectrumEditGestures::finish(const std::function<bool()>& physicalUp) {
    if (m_pencil.active()) {
        return false;
    }
    if (m_group.active()) {
        const auto event = m_effects.beginEvent();
        const auto completed = m_group.finish(false, {}, false);
        if (!completed || !event.valid()) {
            return false;
        }
        // C1 reaches generic release for group actions. With no attempted change,
        // the shared effects have no raw/detail/canonical work to perform.
        return m_effects.finish({ completed->accepted, true, completed->recorded }, event, physicalUp);
    }
    if (!m_curve.active()) {
        return m_point.finish(physicalUp);
    }
    const auto event = m_effects.beginEvent();
    const auto completed = m_curve.finish();
    if (!completed || !event.valid()) {
        return false;
    }
    m_curveCube = nullptr;
    // Curve always reaches release refresh, including a press with no movement.
    return m_effects.finish({ true, true, false }, event, physicalUp);
}

bool SpectrumEditGestures::finishPencil(const MeshPencil::Context& context, bool captureLost,
                                      const std::function<bool()>& physicalUp) {
    const auto event = m_effects.beginEvent();
    if (!event.valid()) {
        return false;
    }
    std::optional<MeshPencil::Completion> completed;
    if (m_pencil.creating()) {
        completed = m_pencil.finish(context, captureLost);
    } else {
        const juce::ScopedLock gate(m_writeLock);
        completed = m_pencil.finish(context, captureLost);
    }
    if (!completed || !event.valid()) {
        return false;
    }
    return m_effects.finish({ completed->accepted, true, completed->recorded,
                             SurfaceEditEffects::ReleaseState { completed->releaseIntent, false } }, event, physicalUp);
}

void SpectrumEditGestures::abandonQuiet() {
    m_effects.abandonQuiet();
    m_pencil.abandon();
    if (const auto* binding = m_group.target()) {
        m_group.retire(binding->target);
    }
    m_group.resetBox();
    m_curve.abandon();
    m_point.abandonQuiet();
    m_curveCube = nullptr;
    m_refreshOnClickRelease = true;
    m_groupBasis = {};
}

void SpectrumEditGestures::flushPending() { m_effects.flushPending(); }

bool SpectrumEditGestures::prepareReplay(Source source,
        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared) {
    if (captured()) {
        return false;
    }
    return m_effects.prepareReplay(m_edits.takeReplayedTarget(), std::move(source), unprepared);
}

bool SpectrumEditGestures::prepareTargetReplay(const MeshLibrary::LayerTarget& target, Source source,
        const std::function<void(const MeshLibrary::LayerTarget&)>& unprepared) {
    return !captured() && m_effects.prepareTargetReplay(target, std::move(source), unprepared);
}

bool SpectrumEditGestures::captured() const {
    return m_point.captured() || m_curve.active() || m_group.active() || m_pencil.active();
}
bool SpectrumEditGestures::creationOrigin() const { return m_point.creationOrigin(); }
bool SpectrumEditGestures::curveActive() const { return m_curve.active(); }
bool SpectrumEditGestures::groupActive() const { return m_group.active(); }
bool SpectrumEditGestures::pencilActive() const { return m_pencil.active(); }
bool SpectrumEditGestures::pencilCreating() const { return m_pencil.creating(); }
bool SpectrumEditGestures::pointClick() const {
    return m_refreshOnClickRelease && m_point.captured() && !m_point.moved() && !m_point.creationOrigin();
}
bool SpectrumEditGestures::pending() const { return m_effects.pending(); }
SpectrumEditGestures::Frames SpectrumEditGestures::movingFrames() const { return m_point.movingFrames(); }
MeshPointDrag::Counts SpectrumEditGestures::pointCounts() const { return m_point.operationCounts(); }
std::size_t SpectrumEditGestures::reshapeWrites() const { return m_curve.writeCount(); }
MeshSelectionTransform::Counts SpectrumEditGestures::groupCounts() const { return m_group.operationCounts(); }
std::size_t SpectrumEditGestures::groupIndexVisits() const { return m_group.indexVisits(); }
MeshPencil::Counts SpectrumEditGestures::pencilCounts() const { return m_pencil.operationCounts(); }
std::shared_ptr<const PencilPathPresentation::State> SpectrumEditGestures::pencilPath() const { return m_pencil.publication(); }
void SpectrumEditGestures::clearSelection() { m_group.clearSelection(); }

}
