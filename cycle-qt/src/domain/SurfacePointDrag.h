#pragma once

#include <functional>
#include <memory>
#include <optional>

#include "MeshPointDrag.h"
#include "SurfaceEditEffects.h"

namespace CycleQt {

// One held-point receipt over shared coordinate inverses and source effects.
// Geometry, frame expansion and writes remain with the shared movement core.
class SurfacePointDrag final {
public:
    using Source = SurfaceEditEffects::Source;

    SurfacePointDrag(SessionHistory& history, Settings& settings,
                     VertexCoordinateEdits& edits, SurfaceEditEffects& effects);
    ~SurfacePointDrag();
    bool capture(MeshPointDrag::Binding binding, Vertex* current, VertCube* cube,
                 const Dimensions& dimensions, Mesh2DSelection::MovingFrames frames,
                 const MeshPointDrag::Context& context, Source source,
                 const std::function<bool()>& captureCurrent = {},
                 MeshPointDrag::Origin origin = MeshPointDrag::Origin::Selection, bool envelope = false);
    void setCurrent(Vertex* vertex, VertCube* cube);
    MeshPointDrag::Movement move(const MeshPointDrag::Context& context,
                                const std::function<bool()>& selectedAdded);
    bool refreshMovement(const MeshPointDrag::Movement& movement);
    bool finish(const std::function<bool()>& physicalUp = {});
    // Retain release facts while the caller retires input and changes storage.
    std::optional<SurfaceEditEffects::Completion> finishCoordinates();
    // Commit coordinates, apply a quiet structural delta, then prepare the
    // resulting source once through the existing release effects.
    bool finishMembership(const std::function<bool()>& commit);
    void abandon();
    void flushPending();
    bool captured() const;
    bool creationOrigin() const;
    bool moved() const { return m_moved; }
    bool pending() const { return m_effects.pending(); }
    MeshPointDrag::Counts operationCounts() const;

private:
    bool finish(const std::function<bool()>& physicalUp, bool membershipChange);
    std::optional<SurfaceEditEffects::Completion> completeCoordinates(
            const SurfaceEditEffects::Event& event, bool membershipChange);
    void retainWork();

    SessionHistory& m_history;
    Settings& m_settings;
    VertexCoordinateEdits& m_edits;
    SurfaceEditEffects& m_effects;
    std::unique_ptr<MeshPointDrag> m_drag;
    MeshPointDrag::Counts m_previousWork;
    bool m_moved {};
};

}
