#pragma once

#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "Vertex.h"
#include "VertexValueBatch.h"

// Sparse numeric inverse. The host admits the captured point identities before
// any operation that reads them; this owner never retains topology or a Mesh.
class VertexCoordinateChange final {
public:
    using Movement = std::vector<std::vector<VertexValueDelta>>;
    using Direction = VertexValueBatch::Direction;

    struct Binding {
        Vertex* vertex {};
        std::vector<int> dimensions;
    };

    struct Entry {
        Vertex* vertex {};
        std::vector<VertexValueDelta> deltas;
    };

    struct Counts {
        std::size_t preparations {};
        std::size_t writes {};
    };

    bool include(const std::vector<Binding>& bindings);
    bool update(const Movement& movement, Counts* counts = nullptr);
    // Already-applied ordered writes; rejection leaves the inverse unchanged.
    // The caller still owns rejected writes and must restore their packet.
    bool adoptApplied(const VertexValueBatch& packet, Counts* counts = nullptr);
    bool preparePacket(Direction direction, VertexValueBatch& packet) const;
    bool apply(Direction direction, Counts* counts = nullptr) const;
    bool changed(std::uint32_t dimensionMask = (1u << Vertex::numElements) - 1) const;
    bool contains(const Vertex* vertex) const;
    std::size_t pointCount() const { return points.size(); }
    const std::vector<Entry>& entries() const { return points; }
    void clear();

private:
    static bool composeInto(std::vector<VertexValueDelta>& deltas, const VertexValueDelta& movement);
    static bool initialDeltas(const Binding& binding, Entry& entry);

    std::vector<Entry> points;
    std::unordered_map<const Vertex*, std::size_t> indices;
};
