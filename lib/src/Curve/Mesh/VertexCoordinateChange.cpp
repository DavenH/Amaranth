#include <algorithm>
#include <array>
#include <unordered_set>
#include <utility>

#include "VertexCoordinateChange.h"

namespace {

using Direction = VertexValueBatch::Direction;

bool appendChecked(VertexValueBatch& packet, Vertex& vertex,
        const std::vector<VertexValueDelta>& deltas, Direction direction) {
    for (const auto& delta : deltas) {
        const auto expected = direction == Direction::Forward ? delta : delta.inverse();
        if (!VertexValueEdit::canApply(vertex, expected)) {
            return false;
        }
        if (delta.changed()) {
            packet.writes.push_back({ &vertex, delta });
        }
    }
    return true;
}

}

bool VertexCoordinateChange::initialDeltas(const Binding& binding, Entry& entry) {
    if (binding.vertex == nullptr || binding.dimensions.empty()) {
        return false;
    }
    std::array<bool, Vertex::numElements> seen {};
    entry.vertex = binding.vertex;
    entry.deltas.reserve(binding.dimensions.size());
    for (int dimension : binding.dimensions) {
        if (dimension < 0 || dimension >= Vertex::numElements || seen[std::size_t(dimension)]) {
            return false;
        }
        seen[std::size_t(dimension)] = true;
        const auto initial = VertexValueEdit::prepareAbsolute(*binding.vertex, dimension,
                binding.vertex->values[dimension], { 0.f, 1.f });
        if (!initial) {
            return false;
        }
        entry.deltas.push_back({ dimension, initial->before, initial->before });
    }
    return true;
}

bool VertexCoordinateChange::include(const std::vector<Binding>& bindings) {
    std::unordered_set<Vertex*> identities;
    std::vector<Entry> additions;
    identities.reserve(bindings.size());
    additions.reserve(bindings.size());
    for (const auto& binding : bindings) {
        if (contains(binding.vertex) || !identities.insert(binding.vertex).second) {
            return false;
        }
        Entry entry;
        if (!initialDeltas(binding, entry)) {
            return false;
        }
        additions.push_back(std::move(entry));
    }
    points.reserve(points.size() + additions.size());
    indices.reserve(points.size() + additions.size());
    for (auto& entry : additions) {
        indices.emplace(entry.vertex, points.size());
        points.push_back(std::move(entry));
    }
    return true;
}

bool VertexCoordinateChange::composeInto(
        std::vector<VertexValueDelta>& deltas, const VertexValueDelta& movement) {
    const auto valid = VertexValueEdit::compose(
            { movement.dimension, movement.before, movement.before }, movement);
    if (!valid) {
        return false;
    }
    const auto previous = std::find_if(deltas.begin(), deltas.end(), [&](const auto& delta) {
        return delta.dimension == movement.dimension;
    });
    if (previous == deltas.end()) {
        deltas.push_back(*valid);
        return true;
    }
    const auto composed = VertexValueEdit::compose(*previous, *valid);
    if (!composed) {
        return false;
    }
    *previous = *composed;
    return true;
}

bool VertexCoordinateChange::adoptApplied(const VertexValueBatch& packet, Counts* counts) {
    VertexCoordinateChange incoming;
    std::size_t writes {};
    for (const auto& write : packet.writes) {
        if (write.vertex == nullptr) {
            return false;
        }
        const auto found = incoming.indices.emplace(write.vertex, incoming.points.size());
        if (found.second) {
            incoming.points.push_back({ write.vertex, {} });
        }
        if (!composeInto(incoming.points[found.first->second].deltas, write.delta)) {
            return false;
        }
        writes += write.delta.changed();
    }
    auto candidate = *this;
    for (auto& entry : incoming.points) {
        const auto found = candidate.indices.emplace(entry.vertex, candidate.points.size());
        if (found.second) {
            candidate.points.push_back(std::move(entry));
            continue;
        }
        for (const auto& delta : entry.deltas) {
            if (!composeInto(candidate.points[found.first->second].deltas, delta)) {
                return false;
            }
        }
    }
    VertexValueBatch inverse;
    if (!candidate.preparePacket(Direction::Inverse, inverse)) {
        return false;
    }
    *this = std::move(candidate);
    if (counts != nullptr) {
        ++counts->preparations;
        counts->writes += writes;
    }
    return true;
}

bool VertexCoordinateChange::update(const Movement& movement, Counts* counts) {
    if (movement.size() != points.size()) {
        return false;
    }
    for (std::size_t point = 0; point < points.size(); ++point) {
        if (movement[point].size() != points[point].deltas.size()) {
            return false;
        }
    }
    if (counts != nullptr) {
        ++counts->preparations;
    }
    Movement accumulated(points.size());
    VertexValueBatch packet;
    bool moved {};
    for (std::size_t point = 0; point < points.size(); ++point) {
        auto& deltas = accumulated[point];
        deltas.reserve(movement[point].size());
        for (std::size_t dimension = 0; dimension < movement[point].size(); ++dimension) {
            const auto delta = VertexValueEdit::compose(points[point].deltas[dimension], movement[point][dimension]);
            if (!delta) {
                return false;
            }
            moved |= movement[point][dimension].changed();
            deltas.push_back(*delta);
        }
        if (!appendChecked(packet, *points[point].vertex, movement[point], Direction::Forward)) {
            return false;
        }
    }
    if (!moved || !packet.apply()) {
        return false;
    }
    for (std::size_t point = 0; point < points.size(); ++point) {
        points[point].deltas = std::move(accumulated[point]);
    }
    if (counts != nullptr) {
        counts->writes += packet.writes.size();
    }
    return true;
}

bool VertexCoordinateChange::preparePacket(Direction direction, VertexValueBatch& packet) const {
    VertexValueBatch candidate;
    for (const auto& entry : points) {
        if (!appendChecked(candidate, *entry.vertex, entry.deltas, direction)) {
            return false;
        }
    }
    packet = std::move(candidate);
    return true;
}

bool VertexCoordinateChange::apply(Direction direction, Counts* counts) const {
    VertexValueBatch packet;
    if (!preparePacket(direction, packet) || !packet.apply(direction)) {
        return false;
    }
    if (counts != nullptr) {
        counts->writes += packet.writes.size();
    }
    return true;
}

bool VertexCoordinateChange::changed(std::uint32_t dimensionMask) const {
    for (const auto& entry : points) {
        for (const auto& delta : entry.deltas) {
            if ((dimensionMask & (1u << delta.dimension)) != 0 && delta.changed()) {
                return true;
            }
        }
    }
    return false;
}

bool VertexCoordinateChange::contains(const Vertex* vertex) const {
    return indices.find(vertex) != indices.end();
}

void VertexCoordinateChange::clear() {
    points.clear();
    indices.clear();
}
