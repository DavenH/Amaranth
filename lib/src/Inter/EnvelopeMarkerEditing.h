#pragma once

#include <array>
#include <cstddef>
#include <functional>
#include <set>
#include <vector>

class EnvelopeMesh;
class Vertex;
class VertCube;
struct Intercept;
class VertexValueBatch;

namespace Rasterization {
    struct EnvelopeMarkerResult;
}

namespace EnvelopeMarkerEditing {

// Only affected cube identities and authored before/after bits survive a command.
// Replacement children are optional, allowing the same inverse to own removal.
class TopologyMembership final {
public:
    TopologyMembership() = default;
    TopologyMembership(TopologyMembership&&) noexcept = default;
    TopologyMembership& operator=(TopologyMembership&&) noexcept = default;
    TopologyMembership(const TopologyMembership&) = delete;
    TopologyMembership& operator=(const TopologyMembership&) = delete;

    static bool canonical(const EnvelopeMesh& mesh);
    void replace(const EnvelopeMesh& mesh, const VertCube& before,
                 VertCube* low = nullptr, VertCube* high = nullptr);
    bool commitInitial(EnvelopeMesh& mesh);
    bool allows(const EnvelopeMesh& mesh, bool forward) const;
    bool write(EnvelopeMesh& mesh, bool forward, const std::function<bool()>& topology) const;

private:
    struct Entry {
        VertCube* cube {};
        unsigned before {};
        unsigned after {};
    };

    std::vector<Entry> entries;
    std::array<std::set<VertCube*>, 2> initialNodes;
};

enum class Marker { Loop, Sustain };
enum class Rejection { None, SingleSelection, MissingMesh, WaveDraw, MissingCube };

struct Toggle {
    Rejection rejection { Rejection::None };
    bool buttonSelected {};
    bool membershipChanged {};
    bool legacyChanged {};

    explicit operator bool() const { return rejection == Rejection::None; }
};

struct Sync {
    bool scalarChanged {};
    bool legacyChanged {};
    std::size_t scalarWrites {};
};

struct Selection {
    bool loopApplicable {};
    bool loopSelected {};
    bool sustainSelected {};
    bool reevaluateRequested {};
    bool membershipChanged {};
};

// Borrowed owner identities for the single selected vertex. No cube or vertex
// is dereferenced while inspecting this view; the caller retains its storage.
struct SelectionFacts {
    std::size_t vertexCount {};
    VertCube* const* owners {};
    std::size_t ownerCount {};
};

struct TopologyCounts {
    std::size_t liveCubeVisits {};
    std::size_t markerVisits {};
    std::size_t interceptVisits {};
    std::size_t missingRemovals {};
    std::size_t lateLoopRemovals {};
};

struct ImplicitSync {
    bool movingLoop {};
    bool movingSustain {};
    bool synchronize {};
};

// Quiet operations over one coherent prepared view. Hosts own admission, locks,
// the existing marker evaluator, dirty/refresh decisions and notifications.
// Prune missing memberships before the host recalculates/evaluates its source.
bool pruneMissingCubes(EnvelopeMesh& mesh, TopologyCounts* counts = nullptr);
// Use the coherent post-evaluation intercepts and effective Sustain index.
bool pruneLateLoopCubes(EnvelopeMesh& mesh, const std::vector<Intercept>& intercepts,
                        int sustainIndex, int minimumSpacing, TopologyCounts* counts = nullptr);
Toggle toggleMembership(EnvelopeMesh* mesh, const std::vector<Intercept>& intercepts,
                        const std::vector<Vertex*>& selected, Marker marker, bool drawWave);
// Optional output appends actual changed scalar transitions in application order.
Sync synchronize(const std::vector<Intercept>& intercepts,
                 Rasterization::EnvelopeMarkerResult effective, bool fromLoop,
                 VertexValueBatch* applied = nullptr);
SelectionFacts selectionFacts(const std::vector<Vertex*>& selected);
Selection inspectAndRepairSelection(EnvelopeMesh& mesh, const std::vector<Intercept>& intercepts,
                                    SelectionFacts selected,
                                    Rasterization::EnvelopeMarkerResult effective, int minimumSpacing);
Selection inspectAndRepairSelection(EnvelopeMesh& mesh, const std::vector<Intercept>& intercepts,
                                    const std::vector<Vertex*>& selected,
                                    Rasterization::EnvelopeMarkerResult effective, int minimumSpacing);
ImplicitSync implicitDirection(const EnvelopeMesh& mesh, const std::vector<Vertex*>& selected,
                               Vertex* currentVertex, VertCube* currentCube);

}
