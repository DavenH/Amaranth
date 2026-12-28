#include <utility>

#include "PencilInteraction.h"
#include "../Algo/Resampling.h"
#include "../Array/ScopedAlloc.h"
#include "../Curve/Mesh/Vertex.h"
#include "../Util/NumberUtils.h"

namespace PencilInteraction {

Action action(bool left, bool right, bool selectWithRight) {
    if ((left && selectWithRight) || (right && !selectWithRight)) {
        return Action::Create;
    }
    if ((left && !selectWithRight) || (right && selectWithRight)) {
        return Action::Edit;
    }
    return Action::Idle;
}

bool appendPath(std::vector<Vertex2>& path, const Vertex2& previousRaw, const Vertex2& currentRaw, float smoothing) {
    if (path.size() >= 2048) {
        return false;
    }
    if (path.empty()) {
        path.push_back(previousRaw);
        path.push_back(currentRaw);
    } else {
        path.push_back(path.back() + (currentRaw - path.back()) * smoothing);
    }
    return true;
}

void appendEndpoint(std::vector<Vertex2>& path, const Vertex2& currentRaw) {
    path.push_back(currentRaw);
}

std::vector<Edit> editProposals(const std::vector<Vertex*>& vertices, const Dimensions& dimensions,
        const std::vector<Vertex2>& path, std::size_t* visited) {
    if (visited != nullptr) {
        *visited = 0;
    }
    if (path.size() < 2) {
        return {};
    }
    auto a = path[path.size() - 2];
    auto b = path.back();
    if (a.x > b.x) {
        std::swap(a, b);
    }
    if (a.x == b.x) {
        return {};
    }
    std::vector<Edit> result;
    std::vector<float> positions;
    if (visited != nullptr) {
        *visited = vertices.size();
    }
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        auto* vertex = vertices[index];
        const float x = vertex->values[dimensions.x];
        if (!NumberUtils::within(x, a.x, b.x)) {
            continue;
        }
        positions.push_back(x);
        result.push_back({ vertex, static_cast<int>(index),
                { dimensions.y, vertex->values[dimensions.y], 0.f } });
    }
    if (result.empty()) {
        return result;
    }

    ScopedAlloc<float> values(static_cast<int>(positions.size()));
    Resampling::lerp(a.x, a.y, b.x, b.y,
            Buffer<float>(positions.data(), static_cast<int>(positions.size())), values);
    values.clip(0.f, 1.f);
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index].delta.after = values[static_cast<int>(index)];
    }
    return result;
}

}
