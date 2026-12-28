#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>

#include <App/MeshLibrary.h>
#include <Inter/CurveReshapeStrategy.h>

#include "SessionHistory.h"

class Vertex;

namespace Rasterization {
class SnapshotView;
}

namespace CycleQt {

// Quiet no-undo sharpness gesture. Hosts supply admitted ordered targets and
// original drag scale; event retirement and numeric preparation stay with them.
class CurveReshapeGesture final : private SessionHistory::Gesture {
    struct Lifetime;

public:
    struct Target {
        MeshLibrary::LayerTarget binding;
        Mesh* mesh {};
        int intercept { -1 };
        std::function<Vertex*()> resolve;
    };

    struct Movement {
        bool valid {};
        bool changed {};
        bool firstMove {};
        Vertex* vertex {};
        bool frameMissing {};
        bool loweredDetail {};
    };

    struct MovingTargets {
        juce::Array<Vertex*> ordered;
        float dragScale { 1.f };
        // Pure checked lookup within the captured binding. The current point
        // already passed Target::resolve and needs no second lookup.
        std::function<Vertex*(Vertex*)> resolveMoving;
    };

    struct Completion {
        Target target;
        bool changed {};
        bool loweredDetail {};
    };

    using FrameAccepted = std::function<std::optional<MovingTargets>(Vertex*)>;

    explicit CurveReshapeGesture(SessionHistory& history);
    ~CurveReshapeGesture() override;

    CurveReshapeGesture(const CurveReshapeGesture&) = delete;
    CurveReshapeGesture& operator=(const CurveReshapeGesture&) = delete;

    bool begin(Target target, float pointerY);
    Movement update(float pointerY, float verticalZoom, const Rasterization::SnapshotView& snapshot,
                    const MovingTargets& moving);
    // Called after a valid frame and before numeric exclusion. The checked
    // provider may publish selection; only quiet revalidation/apply holds the gate.
    Movement update(float pointerY, float verticalZoom, const Rasterization::SnapshotView& snapshot,
                    const FrameAccepted& frameAccepted, const juce::CriticalSection* writeGate = nullptr);
    std::optional<Completion> finish();
    void abandon();
    bool active() const { return gesture.has_value(); }
    const Target* target() const;
    std::size_t writeCount() const { return writes; }

private:
    struct Gesture {
        Target target;
        float startY {};
        float previousY {};
        bool firstMove { true };
        bool changed {};
        bool loweredDetail {};
    };

    struct Update {
        Vertex* vertex {};
        float startY {};
        float previousY {};
        bool firstMove {};
        bool loweredDetail {};
    };

    std::optional<Update> prepareUpdate(float pointerY);
    static bool targetsCurrent(const MovingTargets& moving, Vertex* vertex);
    std::optional<CurveReshapeStrategy::Frame> frame(const Rasterization::SnapshotView& snapshot, Vertex* vertex) const;
    Movement apply(const Update& update, float pointerY, float verticalZoom,
                   const CurveReshapeStrategy::Frame& frame, const MovingTargets& moving);

    bool changed() const override;
    void retire() override;

    SessionHistory& history;
    std::shared_ptr<Lifetime> lifetime;
    std::optional<Gesture> gesture;
    std::size_t writes {};
};

}
