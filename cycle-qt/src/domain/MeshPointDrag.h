#pragma once

#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <vector>

#include <App/MeshLibrary.h>
#include <Inter/MeshVertexMovement.h>

#include "VertexCoordinateEdits.h"

class Settings;

namespace CycleQt {

// Quiet hidden-mesh point movement. The parent admits durable storage and owns
// preparation/publication; the shared movement core owns collision and wrapping.
class MeshPointDrag final {
public:
    enum class Origin { Selection, Created, RejectedCreation };

    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::function<VertexCoordinateEdits::Target(Vertex*)> captureTarget;
        std::shared_ptr<CollisionDetector> collision;
    };

    struct Context {
        Vertex2 world;
        PointListInteraction::Grid grid;
        PointListInteraction::Modifiers keys;
        bool left {};
        bool right {};
        std::vector<Vertex*>& selected;
        MorphPosition interactionMorph;
        MorphPosition ownerMorph;
        MeshSelectionGeometry::Links links;
        std::function<juce::Range<float>(Vertex*)> phaseLimits;
        bool wrapsPhase { true };
        // Quiet source facts, queried only while rebuilding moving frames.
        std::function<std::vector<VertCube*>(VertCube*)> slidingLines;
        juce::Range<float> yLimits { 0.f, 1.f };
        bool is3D {};
        bool dimensionCheck { true };
        // Snapping reads the original global key state independently of the
        // event keys used for axis locking. Existing hosts use event keys.
        std::optional<PointListInteraction::Modifiers> snapModifiers;
        // The host supplies actual tool admission independently of buttons.
        bool selectorEligible { true };
    };

    struct Movement {
        bool valid {};
        bool prepareLocal {};
        bool firstMove {};
        bool loweredDetail {};
        Vertex* selectedAdded {};
    };

    struct Completion {
        Binding binding;
        bool accepted {};
        bool prepareLocal {};
        bool releaseIntent {};
        bool loweredDetail {};
        bool recorded {};
        bool clickOnly {};
        bool creationOrigin {};
    };

    struct Counts {
        MeshVertexMovement::Counts movement;
        std::size_t framePreparations {};
        std::size_t targetPreflights {};
        std::size_t adoptions {};
        VertexCoordinateEdits::Counts edits;
    };

    MeshPointDrag(SessionHistory& history, VertexCoordinateEdits& edits, Settings& settings,
                  const Dimensions& dimensions, bool envelope);
    ~MeshPointDrag();
    MeshPointDrag(const MeshPointDrag&) = delete;
    MeshPointDrag& operator=(const MeshPointDrag&) = delete;

    bool begin(Binding binding, Vertex* cachedVertex, VertCube* cachedCube, const Context& context,
               Origin origin = Origin::Selection);
    // Borrow the owner's exact down-prepared frames. The vectors must outlive
    // capture; movement updates their lastValid coordinates in place. History
    // starts only after the first update's selection callback has continued.
    bool captureRetained(Binding binding, Vertex* cachedVertex, VertCube* cachedCube,
                         Mesh2DSelection::MovingFrames frames, const Context& context,
                         Origin origin = Origin::Selection);
    void setCurrent(Vertex* vertex, VertCube* cube);
    // The host rechecks its input/source/history ownership after first-touch
    // selection notification. False returns before any further gesture access.
    Movement update(const Context& context, const std::function<bool()>& onSelectedAdded = {});
    // Adopt already-applied completion writes without changing movement intent.
    // On false this packet is rolled back; the prior gesture remains unchanged.
    bool adoptApplied(const VertexValueBatch& packet);
    std::optional<Completion> finish(bool inverse = false);
    void abandon(bool preserveModified = true);
    // A retained receipt can exist before the coordinate batch is active.
    bool captured() const;
    bool active() const;
    bool creationOrigin() const;
    const Binding* target() const;
    Vertex* current() const;
    std::optional<VertexCoordinateEdits::Target> takeReplayedTarget();
    Counts operationCounts() const;

private:
    struct Gesture;

    bool capture(Binding binding, Vertex* cachedVertex, VertCube* cachedCube, const Context& context,
                 Origin origin);
    bool prepareFrames(const Context& context);
    bool captureTargets();
    bool preflight();
    bool activate();
    bool addCurrent(const Context& context, Vertex*& selectedAdded);
    PointListInteraction::Motion motion(const Context& context, const PointListInteraction::Drag& drag,
                                        juce::Range<float> phaseLimits) const;
    std::optional<bool> applyMovement(const Context& context, const PointListInteraction::Drag& drag);
    void recordWork(const MeshVertexMovement::Counts& work);

    SessionHistory& history;
    Settings& settings;
    VertexCoordinateEdits& edits;
    const Dimensions dimensions;
    const bool envelope;
    Counts counts;
    std::unique_ptr<Gesture> gesture;
};

}
