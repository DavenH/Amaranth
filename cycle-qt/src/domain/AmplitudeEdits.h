#pragma once

#include "VertexCoordinateEdits.h"

namespace CycleQt {

class AmplitudeEdits final {
public:
    using Target = VertexCoordinateEdits::Target;
    using Counts = VertexCoordinateEdits::Counts;

    explicit AmplitudeEdits(SessionHistory& history);

    bool begin(Target target);
    bool update(float amplitude);
    bool commit() { return edits.commit(); }
    bool cancel() { return edits.cancel(); }
    bool active() const { return edits.active(); }
    std::optional<Target> takeReplayedTarget() { return edits.takeReplayedTarget(); }
    Counts operationCounts() const;

private:
    VertexCoordinateEdits edits;
    std::optional<Target> target;
    std::size_t preparations {};
};

}
