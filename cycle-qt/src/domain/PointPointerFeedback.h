#pragma once

#include <cstdint>

#include <Curve/Mesh/Vertex2.h>

namespace CycleQt {

// One input attempt, independent of whether its located element changed.
// Source preparation never turns a retained position into a new input event.
struct PointPointerFeedback {
    std::uint64_t sequence {};
    Vertex2 world;
    bool admitted {};
    bool selectionInterior {};

    void begin() {
        ++sequence;
        admitted = false;
        selectionInterior = false;
    }

    void accept(bool interior = false) {
        admitted = true;
        selectionInterior = interior;
    }
};

}
