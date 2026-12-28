#pragma once

#include <vector>

#include "Dimensions.h"
#include "../Curve/Mesh/Vertex2.h"
#include "../Curve/Mesh/VertexValueEdit.h"

namespace PencilInteraction {

constexpr float defaultSmoothing = 0.2f;

enum class Action { Idle, Create, Edit };

struct Edit {
    Vertex* vertex {};
    int index { -1 };
    VertexValueDelta delta;
};

Action action(bool left, bool right, bool selectWithRight);
bool appendPath(std::vector<Vertex2>& path, const Vertex2& previousRaw, const Vertex2& currentRaw, float smoothing);
void appendEndpoint(std::vector<Vertex2>& path, const Vertex2& currentRaw);
// Every touched point is retained, including equal-valued writes. The host owns
// preparation intent, checked history and publication after applying the packet.
std::vector<Edit> editProposals(const std::vector<Vertex*>& vertices, const Dimensions& dimensions,
                                const std::vector<Vertex2>& path, std::size_t* visited = nullptr);

}
