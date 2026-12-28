#pragma once

#include <vector>

#include "VertexValueEdit.h"

// Ordered scalar writes retain aliases. The mesh owner must outlive the packet;
// target admission, gesture history and render preparation belong to its host.
class VertexValueBatch final {
public:
    struct ScalarWrite {
        Vertex* vertex;
        VertexValueDelta delta;
    };

    enum class Direction { Forward, Inverse };

    std::vector<ScalarWrite> writes;

    // Expected-before failures restore every earlier write in the packet.
    bool apply(Direction direction = Direction::Forward) const;
};
