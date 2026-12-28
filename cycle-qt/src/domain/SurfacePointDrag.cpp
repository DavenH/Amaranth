#include <utility>

#include "SurfacePointDrag.h"

namespace CycleQt {
namespace {

void addWork(MeshPointDrag::Counts& total, const MeshPointDrag::Counts& work) {
    total.movement.frameVisits += work.movement.frameVisits;
    total.movement.collisionSetups += work.movement.collisionSetups;
    total.movement.collisionChecks += work.movement.collisionChecks;
    total.movement.refinementSteps += work.movement.refinementSteps;
    total.movement.phaseCubeVisits += work.movement.phaseCubeVisits;
    total.framePreparations += work.framePreparations;
    total.targetPreflights += work.targetPreflights;
    total.adoptions += work.adoptions;
}

}

SurfacePointDrag::SurfacePointDrag(SessionHistory& history, Settings& settings,
        VertexCoordinateEdits& edits, SurfaceEditEffects& effects) :
        m_history  (history)
    ,   m_settings (settings)
    ,   m_edits    (edits)
    ,   m_effects  (effects) {
}

SurfacePointDrag::~SurfacePointDrag() { abandon(); }

void SurfacePointDrag::retainWork() {
    if (m_drag) {
        addWork(m_previousWork, m_drag->operationCounts());
        m_drag.reset();
    }
}

bool SurfacePointDrag::capture(MeshPointDrag::Binding binding, Vertex* currentVertex, VertCube* cube,
        const Dimensions& dimensions, Mesh2DSelection::MovingFrames frames,
        const MeshPointDrag::Context& context, Source source, const std::function<bool()>& captureCurrent,
        MeshPointDrag::Origin origin, bool envelope) {
    if (captured()) {
        return false;
    }
    // Capture can flush an earlier source's deferred publication. Keep that
    // publication scope open until the new numeric receipt is fully installed.
    const auto operation = m_history.operation();
    if (!m_effects.capture(std::move(source)) || !operation.valid()) {
        return false;
    }
    const auto event = m_effects.beginEvent();
    if (!event.run(captureCurrent)) {
        return false;
    }
    retainWork();
    m_moved = false;
    m_drag = std::make_unique<MeshPointDrag>(m_history, m_edits, m_settings, dimensions, envelope);
    return m_drag->captureRetained(std::move(binding), currentVertex, cube, frames, context, origin);
}

void SurfacePointDrag::setCurrent(Vertex* vertex, VertCube* cube) {
    if (m_drag) {
        m_drag->setCurrent(vertex, cube);
    }
}

MeshPointDrag::Movement SurfacePointDrag::move(const MeshPointDrag::Context& context,
                                               const std::function<bool()>& selectedAdded) {
    if (!captured()) {
        return {};
    }
    const auto event = m_effects.beginEvent();
    if (!event.valid()) {
        return {};
    }
    const auto result = m_drag->update(context, [&event, callback = selectedAdded] { return event.run(callback); });
    if (!event.valid()) {
        return {};
    }
    m_moved |= result.valid;
    return result;
}

bool SurfacePointDrag::refreshMovement(const MeshPointDrag::Movement& movement) {
    const auto event = m_effects.beginEvent();
    return m_effects.refreshMovement({ movement.valid, movement.prepareLocal, movement.firstMove,
                                     movement.loweredDetail }, event);
}

bool SurfacePointDrag::finish(const std::function<bool()>& physicalUp) {
    return finish(physicalUp, false);
}

std::optional<SurfaceEditEffects::Completion> SurfacePointDrag::finishCoordinates() {
    if (!captured()) {
        return std::nullopt;
    }
    const auto event = m_effects.beginEvent();
    const auto completion = completeCoordinates(event, false);
    if (!completion) {
        return std::nullopt;
    }
    return m_effects.captureCompletion(*completion);
}

bool SurfacePointDrag::finishMembership(const std::function<bool()>& commit) {
    if (!captured() || !commit) {
        return false;
    }
    return finish(commit, true);
}

bool SurfacePointDrag::finish(const std::function<bool()>& physicalUp, bool membershipChange) {
    if (!captured()) {
        return true;
    }
    const auto event = m_effects.beginEvent();
    const auto completion = completeCoordinates(event, membershipChange);
    return completion && m_effects.finish(*completion, event, physicalUp);
}

std::optional<SurfaceEditEffects::Completion> SurfacePointDrag::completeCoordinates(
        const SurfaceEditEffects::Event& event, bool membershipChange) {
    if (!event.alive()) {
        return std::nullopt;
    }
    const bool wasMoved = m_moved;
    const auto completion = m_drag->finish();
    if (!completion || !event.valid()) {
        return std::nullopt;
    }
    const auto release = membershipChange
            ? std::optional<SurfaceEditEffects::ReleaseState>(
                    SurfaceEditEffects::ReleaseState { true, completion->loweredDetail }) : std::nullopt;
    return SurfaceEditEffects::Completion {
        completion->accepted, wasMoved || completion->creationOrigin || membershipChange,
        completion->recorded || membershipChange, release
    };
}

void SurfacePointDrag::flushPending() { m_effects.flushPending(); }

void SurfacePointDrag::abandon() {
    m_effects.abandonQuiet();
    if (m_drag) {
        m_drag->abandon(true);
    }
    m_moved = false;
}

bool SurfacePointDrag::captured() const { return m_drag && m_drag->captured(); }
bool SurfacePointDrag::creationOrigin() const { return m_drag && m_drag->creationOrigin(); }
MeshPointDrag::Counts SurfacePointDrag::operationCounts() const {
    auto result = m_previousWork;
    if (m_drag) {
        addWork(result, m_drag->operationCounts());
    }
    result.edits = m_edits.operationCounts();
    return result;
}

}
