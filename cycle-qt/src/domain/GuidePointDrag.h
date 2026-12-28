#pragma once

#include <cstddef>
#include <functional>
#include <optional>

#include <App/MeshLibrary.h>
#include <Inter/PointListInteraction.h>

#include "VertexCoordinateEdits.h"

class Settings;

namespace CycleQt {

// Quiet single-point drag state. The parent owns hit selection, input tokens,
// preparation and publication; existing shared point math owns every proposal.
class GuidePointDrag final {
public:
    struct Point {
        Vertex* vertex {};
        int index { -1 };
    };

    struct Binding {
        MeshLibrary::LayerTarget target;
        Mesh* mesh {};
        std::function<VertexCoordinateEdits::Target(int, Vertex*)> captureTarget;
        std::function<juce::Range<float>(Vertex*, bool, float)> phaseLimits;
    };

    struct Context {
        Vertex2 world;
        PointListInteraction::Grid grid;
        PointListInteraction::Modifiers keys;
        bool left {};
        bool right {};
        std::size_t selectedCount {};
        bool currentSelected {};
        float xMaximum { 1.f };
    };

    struct Movement {
        bool valid {};
        bool prepareLocal {};
        bool firstMove {};
        bool loweredDetail {};
        // Already applied by the quiet callback before this movement's write.
        std::optional<Point> selectedAdded;
    };

    struct Completion {
        Binding binding;
        bool accepted {};
        bool prepareLocal {};
        bool releaseIntent {};
        bool loweredDetail {};
        bool recorded {};
        bool clickOnly {};
    };

    GuidePointDrag(SessionHistory& history, VertexCoordinateEdits& edits, Settings& settings);
    ~GuidePointDrag();
    GuidePointDrag(const GuidePointDrag&) = delete;
    GuidePointDrag& operator=(const GuidePointDrag&) = delete;

    bool begin(Binding binding, Point pressed, const Context& context);
    void setCurrent(Point point);
    // Internal, synchronous and nonpublishing callback: apply the shared Add,
    // remember its identity and refresh the cached box before any point write.
    Movement update(const Context& context, const std::function<void(Point)>& onSelectedAdded = {});
    std::optional<Completion> finish(bool inverse);
    void abandon(bool preserveModified = true);
    bool active() const { return gesture.has_value() && edits.active(); }
    const Binding* target() const;
    Point moving() const;
    Point current() const;

private:
    struct Gesture {
        Binding binding;
        Point current;
        Point moving;
        VertexCoordinateEdits::Target currentTarget;
        VertexCoordinateEdits::Target movingTarget;
        Vertex2 start;
        Vertex2 previous;
        Vertex2 origin;
        bool requestedPreparation {};
        bool firstMove { true };
        bool loweredDetail {};
    };

    struct Proposal {
        bool lowersDetail {};
        PointListInteraction::Motion motion;
        PointListInteraction::Translation deltas;
    };

    bool updateMovingTarget(Context& context, const std::function<void(Point)>& onSelectedAdded,
                            std::optional<Point>& selectedAdded);
    PointListInteraction::MotionFacts motionFacts(const Context& context, Vertex* vertex,
                                                const PointListInteraction::Drag& movement) const;
    std::optional<Proposal> propose(const Context& context);

    SessionHistory& history;
    VertexCoordinateEdits& edits;
    Settings& settings;
    std::optional<Gesture> gesture;
};

}
