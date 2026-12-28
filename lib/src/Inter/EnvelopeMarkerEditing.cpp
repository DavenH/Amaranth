#include <algorithm>
#include <set>

#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Mesh/MeshCubeIndex.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Mesh/VertexValueBatch.h>
#include <Curve/Rasterization/Policies/Envelope/EnvelopePolicies.h>

#include "EnvelopeMarkerEditing.h"

namespace EnvelopeMarkerEditing {
namespace {

using MarkerNodes = std::array<std::set<VertCube*>, 2>;

std::set<VertCube*>& memberships(EnvelopeMesh& mesh, std::size_t index) {
    return index == 0 ? mesh.loopCubes : mesh.sustainCubes;
}

const std::set<VertCube*>& memberships(const EnvelopeMesh& mesh, std::size_t index) {
    return index == 0 ? mesh.loopCubes : mesh.sustainCubes;
}

unsigned markerBits(const EnvelopeMesh& mesh, VertCube* cube) {
    return unsigned(mesh.loopCubes.count(cube)) | (unsigned(mesh.sustainCubes.count(cube)) << 1);
}

// This temporary scope alone borrows Mesh. Allocation is complete before it
// extracts nodes; failed topology replay restores the exact source subset.
class MarkerWrite final {
public:
    explicit MarkerWrite(EnvelopeMesh& mesh) : mesh(mesh) {}

    ~MarkerWrite() {
        if (!completed) {
            for (std::size_t index = 0; index < removed.size(); ++index) {
                memberships(mesh, index).merge(removed[index]);
            }
        }
    }

    void extract(VertCube* cube) {
        for (std::size_t index = 0; index < removed.size(); ++index) {
            auto node = memberships(mesh, index).extract(cube);
            if (!node.empty()) {
                removed[index].insert(std::move(node));
            }
        }
    }

    void commit(MarkerNodes& target) {
        for (std::size_t index = 0; index < target.size(); ++index) {
            memberships(mesh, index).merge(target[index]);
        }
        completed = true;
    }

private:
    EnvelopeMesh& mesh;
    MarkerNodes removed;
    bool completed {};
};

}

bool TopologyMembership::canonical(const EnvelopeMesh& mesh) {
    MeshCubeIndex live;
    live.rebuild(mesh.getCubes());
    for (std::size_t index = 0; index < 2; ++index) {
        for (auto* cube : memberships(mesh, index)) {
            if (live.indexOf(cube) < 0) {
                return false;
            }
        }
    }
    return true;
}

void TopologyMembership::replace(const EnvelopeMesh& mesh, const VertCube& before, VertCube* low, VertCube* high) {
    auto* const identity = const_cast<VertCube*>(&before);
    const unsigned inherited = markerBits(mesh, identity);
    entries.push_back({ identity, inherited, 0 });
    for (auto* child : { low, high }) {
        if (child != nullptr) {
            entries.push_back({ child, 0, inherited });
            for (std::size_t index = 0; index < initialNodes.size(); ++index) {
                if ((inherited & (1u << index)) != 0) {
                    initialNodes[index].insert(child);
                }
            }
        }
    }
}

bool TopologyMembership::commitInitial(EnvelopeMesh& mesh) {
    for (const auto& entry : entries) {
        if (markerBits(mesh, entry.cube) != entry.before) {
            return false;
        }
    }
    MarkerWrite write(mesh);
    for (const auto& entry : entries) {
        write.extract(entry.cube);
    }
    write.commit(initialNodes);
    return true;
}

bool TopologyMembership::allows(const EnvelopeMesh& mesh, bool forward) const {
    return std::all_of(entries.begin(), entries.end(), [&](const auto& entry) {
        const unsigned expected = forward ? entry.before : entry.after;
        // Mature source pruning may erase expected memberships between replays.
        // A new marker on an originally unmarked identity is a real conflict.
        return (markerBits(mesh, entry.cube) & ~expected) == 0;
    });
}

bool TopologyMembership::write(EnvelopeMesh& mesh, bool forward, const std::function<bool()>& topology) const {
    if (!allows(mesh, forward)) {
        return false;
    }
    MarkerNodes target;
    for (const auto& entry : entries) {
        const unsigned desired = forward ? entry.after : entry.before;
        for (std::size_t index = 0; index < target.size(); ++index) {
            if ((desired & (1u << index)) != 0) {
                target[index].insert(entry.cube);
            }
        }
    }
    MarkerWrite write(mesh);
    for (const auto& entry : entries) {
        write.extract(entry.cube);
    }
    if (!topology()) {
        return false;
    }
    write.commit(target);
    return true;
}

namespace {

bool removeMissingCubes(std::set<VertCube*>& markers, const std::set<VertCube*>& live,
                        TopologyCounts* counts) {
    bool changed = false;
    for (auto iter = markers.begin(); iter != markers.end();) {
        if (counts != nullptr) {
            ++counts->markerVisits;
        }
        if (live.find(*iter) == live.end()) {
            iter = markers.erase(iter);
            changed = true;
            if (counts != nullptr) {
                ++counts->missingRemovals;
            }
        } else {
            ++iter;
        }
    }
    return changed;
}

VertCube* selectedFirstOwner(const std::vector<Intercept>& intercepts, Vertex& vertex) {
    VertCube* result {};
    for (const auto& intercept : intercepts) {
        for (int index = 0; index < vertex.getNumOwners(); ++index) {
            auto* owner = vertex.owners[index];
            if (intercept.cube == owner && owner != nullptr) {
                result = owner;
            }
            // The original toggle examines only the first owner of each vertex.
            break;
        }
    }
    return result;
}

void recordWrite(Sync& result, Vertex& vertex, int dimension, float before, VertexValueBatch* applied) {
    const float after = vertex.values[dimension];
    if (before != after) {
        result.scalarChanged = true;
        ++result.scalarWrites;
        if (applied != nullptr) {
            applied->writes.push_back({ &vertex, { dimension, before, after } });
        }
    }
}

void maximizeSharpness(Vertex& vertex, Sync& result, VertexValueBatch* applied) {
    const float before = vertex.values[Vertex::Curve];
    vertex.setMaxSharpness();
    recordWrite(result, vertex, Vertex::Curve, before, applied);
}

}

bool pruneMissingCubes(EnvelopeMesh& mesh, TopologyCounts* counts) {
    std::set<VertCube*> live;
    for (auto* cube : mesh.getCubes()) {
        live.insert(cube);
        if (counts != nullptr) {
            ++counts->liveCubeVisits;
        }
    }
    bool changed = removeMissingCubes(mesh.loopCubes, live, counts);
    changed |= removeMissingCubes(mesh.sustainCubes, live, counts);
    return changed;
}

bool pruneLateLoopCubes(EnvelopeMesh& mesh, const std::vector<Intercept>& intercepts,
                        int sustainIndex, int minimumSpacing, TopologyCounts* counts) {
    if (sustainIndex < 0) {
        return false;
    }
    bool changed = false;
    for (int index = 0; index < static_cast<int>(intercepts.size()); ++index) {
        if (counts != nullptr) {
            ++counts->interceptVisits;
        }
        auto* cube = intercepts[static_cast<std::size_t>(index)].cube;
        if (cube != nullptr && mesh.loopCubes.find(cube) != mesh.loopCubes.end()
                && index > sustainIndex - minimumSpacing) {
            mesh.loopCubes.erase(cube);
            changed = true;
            if (counts != nullptr) {
                ++counts->lateLoopRemovals;
            }
        }
    }
    return changed;
}

Toggle toggleMembership(EnvelopeMesh* mesh, const std::vector<Intercept>& intercepts,
                        const std::vector<Vertex*>& selected, Marker marker, bool drawWave) {
    if (selected.size() != 1) {
        return { Rejection::SingleSelection };
    }
    if (mesh == nullptr) {
        return { Rejection::MissingMesh };
    }
    if (drawWave) {
        return { Rejection::WaveDraw };
    }
    auto* cube = selectedFirstOwner(intercepts, *selected.front());
    if (cube == nullptr) {
        return { Rejection::MissingCube };
    }
    auto& markers = marker == Marker::Loop ? mesh->loopCubes : mesh->sustainCubes;
    const bool wasSelected = markers.find(cube) != markers.end();
    Toggle result;
    for (const auto& intercept : intercepts) {
        const auto found = markers.find(intercept.cube);
        if (found != markers.end()) {
            markers.erase(found);
            result.membershipChanged = true;
        }
    }
    if (!wasSelected) {
        result.membershipChanged |= markers.insert(cube).second;
    }
    result.buttonSelected = markers.find(cube) != markers.end();
    result.legacyChanged = result.buttonSelected != wasSelected;
    return result;
}

Sync synchronize(const std::vector<Intercept>& intercepts,
                 Rasterization::EnvelopeMarkerResult effective, bool fromLoop, VertexValueBatch* applied) {
    auto* sustain = effective.sustainIndex >= 0 ? intercepts[effective.sustainIndex].cube : nullptr;
    auto* loop = effective.loopIndex >= 0 ? intercepts[effective.loopIndex].cube : nullptr;
    Sync result;
    if (sustain != nullptr && loop != nullptr) {
        auto* destination = fromLoop ? sustain : loop;
        auto* source = fromLoop ? loop : sustain;
        for (int index = 0; index < VertCube::numVerts; ++index) {
            auto& target = *destination->getVertex(index);
            const float before = target.values[Vertex::Amp];
            target.values[Vertex::Amp] = source->getVertex(index)->values[Vertex::Amp];
            recordWrite(result, target, Vertex::Amp, before, applied);
            if (destination->getCompGuideCurve() < 0) {
                maximizeSharpness(target, result, applied);
            }
            if (source->getCompGuideCurve() < 0) {
                maximizeSharpness(*source->getVertex(index), result, applied);
            }
        }
        result.legacyChanged = true;
    } else if (sustain != nullptr && sustain->guideCurveAt(Vertex::Time) < 0) {
        for (int index = 0; index < VertCube::numVerts; ++index) {
            maximizeSharpness(*sustain->getVertex(index), result, applied);
        }
    }
    return result;
}

SelectionFacts selectionFacts(const std::vector<Vertex*>& selected) {
    SelectionFacts result { selected.size() };
    if (selected.size() == 1) {
        result.owners = selected.front()->owners.getRawDataPointer();
        result.ownerCount = static_cast<std::size_t>(selected.front()->getNumOwners());
    }
    return result;
}

Selection inspectAndRepairSelection(EnvelopeMesh& mesh, const std::vector<Intercept>& intercepts,
                                    SelectionFacts selected,
                                    Rasterization::EnvelopeMarkerResult effective, int minimumSpacing) {
    Selection result;
    if (selected.vertexCount != 1 || intercepts.empty()) {
        return result;
    }
    int selectedIndex = -1;
    for (std::size_t index = 0; index < intercepts.size(); ++index) {
        if (selected.ownerCount > 0 && std::find(selected.owners, selected.owners + selected.ownerCount,
                intercepts[index].cube) != selected.owners + selected.ownerCount) {
            selectedIndex = int(index);
        }
    }
    result.loopApplicable = selectedIndex >= 0 && selectedIndex <= effective.sustainIndex - minimumSpacing;
    if (effective.sustainIndex >= 0 && effective.loopIndex >= 0 && selectedIndex >= 0
            && effective.sustainIndex - effective.loopIndex < minimumSpacing) {
        result.membershipChanged = mesh.loopCubes.erase(intercepts[selectedIndex].cube) != 0;
        result.reevaluateRequested = true;
        // Original highlight clears even when the selected cube was not a marker.
        effective.loopIndex = -1;
    }
    result.loopSelected = selectedIndex == effective.loopIndex && selectedIndex >= 0;
    result.sustainSelected = selectedIndex == effective.sustainIndex && selectedIndex >= 0;
    return result;
}

Selection inspectAndRepairSelection(EnvelopeMesh& mesh, const std::vector<Intercept>& intercepts,
                                    const std::vector<Vertex*>& selected,
                                    Rasterization::EnvelopeMarkerResult effective, int minimumSpacing) {
    return inspectAndRepairSelection(mesh, intercepts,
            intercepts.empty() ? SelectionFacts {} : selectionFacts(selected), effective, minimumSpacing);
}

ImplicitSync implicitDirection(const EnvelopeMesh& mesh, const std::vector<Vertex*>& selected,
                               Vertex* currentVertex, VertCube* currentCube) {
    ImplicitSync result;
    auto* vertexToSyncFrom = currentVertex;
    if (!selected.empty()) {
        for (auto* vertex : selected) {
            // Both original marker scans stop after the first owner.
            auto* owner = vertex->getNumOwners() > 0 ? vertex->owners[0] : nullptr;
            if (owner != nullptr && mesh.loopCubes.find(owner) != mesh.loopCubes.end()) {
                result.movingLoop = true;
                vertexToSyncFrom = vertex;
            }
            if (owner != nullptr && mesh.sustainCubes.find(owner) != mesh.sustainCubes.end()) {
                result.movingSustain = true;
                vertexToSyncFrom = vertex;
            }
        }
    } else if (currentCube != nullptr) {
        result.movingLoop = mesh.loopCubes.find(currentCube) != mesh.loopCubes.end();
        result.movingSustain = mesh.sustainCubes.find(currentCube) != mesh.sustainCubes.end();
    }
    // A loop match requests synchronization even when the current vertex is null.
    result.synchronize = (vertexToSyncFrom != nullptr && result.movingSustain) || result.movingLoop;
    return result;
}

}
