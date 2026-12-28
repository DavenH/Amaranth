#include <algorithm>
#include <unordered_map>
#include <unordered_set>
#include <utility>

#include "Mesh.h"
#include "MeshCubeRemoval.h"

namespace {

using Counts = MeshCubeRemoval::Counts;

void count(Counts* work, std::size_t Counts::*field) {
    if (work != nullptr) {
        ++(work->*field);
    }
}

template<class Entry, class Object>
bool orderedIndices(const std::vector<Entry>& entries, const std::vector<Object*>& storage) {
    std::size_t previous {};
    bool first = true;
    for (const auto& entry : entries) {
        if ((!first && entry.index <= previous) || entry.index >= storage.size()) {
            return false;
        }
        previous = entry.index;
        first = false;
    }
    return true;
}

template<class Object, class Entry>
void detach(std::vector<Object*>& storage, const std::vector<Entry>& entries,
            std::vector<std::unique_ptr<Object>>& owned, Counts* work, std::size_t Counts::*field) {
    if (entries.empty()) {
        return;
    }
    std::size_t destination {};
    std::size_t affected {};
    for (std::size_t source = 0; source < storage.size(); ++source) {
        count(work, field);
        if (affected < entries.size() && entries[affected].index == source) {
            owned[affected++].reset(storage[source]);
        } else {
            storage[destination++] = storage[source];
        }
    }
    storage.resize(destination);
}

template<class Object, class Entry>
void restore(std::vector<Object*>& storage, const std::vector<Entry>& entries,
             std::vector<std::unique_ptr<Object>>& owned, Counts* work, std::size_t Counts::*field) {
    if (entries.empty()) {
        return;
    }
    auto source = storage.size();
    auto affected = entries.size();
    storage.resize(source + affected);
    for (auto destination = storage.size(); destination > 0;) {
        --destination;
        count(work, field);
        if (affected > 0 && entries[affected - 1].index == destination) {
            storage[destination] = owned[--affected].release();
        } else {
            storage[destination] = storage[--source];
        }
    }
}

}

MeshCubeRemoval::MeshCubeRemoval(Plan plan) : plan(std::move(plan)) {
    detachedCubes.resize(this->plan.cubes.size());
    detachedVertices.resize(this->plan.vertices.size());
    retainedOwners.resize(this->plan.vertices.size());
    for (const auto& entry : this->plan.cubes) {
        removedCubes.insert(entry.cube);
    }
}

MeshCubeRemoval::~MeshCubeRemoval() = default;
MeshCubeRemoval::MeshCubeRemoval(MeshCubeRemoval&&) noexcept = default;
MeshCubeRemoval& MeshCubeRemoval::operator=(MeshCubeRemoval&&) noexcept = default;

std::optional<MeshCubeRemoval> MeshCubeRemoval::prepare(const Mesh& mesh, Plan plan, Counts* work) {
    if (mesh.getVerts().size() != plan.vertexCount || mesh.getCubes().size() != plan.cubeCount
            || (plan.cubes.empty() && plan.vertices.empty())
            || !orderedIndices(plan.cubes, mesh.getCubes()) || !orderedIndices(plan.vertices, mesh.getVerts())) {
        return std::nullopt;
    }
    MeshCubeRemoval removal(std::move(plan));
    if (!removal.membershipMatches(mesh, false, work) || !removal.cornersMatch(work)
            || !removal.captureOwners(mesh, work)) {
        return std::nullopt;
    }
    return removal;
}

bool MeshCubeRemoval::adoptRemoved(const Mesh& mesh, std::vector<std::unique_ptr<VertCube>>& cubes,
                                  std::vector<std::unique_ptr<Vertex>>& vertices) {
    if (appliedState || cubes.size() != plan.cubes.size() || vertices.size() != plan.vertices.size()
            || !cornersMatch()) {
        return false;
    }
    const std::unordered_set<VertCube*> currentCubes(mesh.getCubes().begin(), mesh.getCubes().end());
    const std::unordered_set<Vertex*> currentVertices(mesh.getVerts().begin(), mesh.getVerts().end());
    std::unordered_set<VertCube*> ownedCubes;
    std::unordered_set<Vertex*> ownedVertices;
    for (std::size_t index = 0; index < cubes.size(); ++index) {
        auto* cube = cubes[index].get();
        if (cube == nullptr || cube != plan.cubes[index].cube || detachedCubes[index] != nullptr
                || currentCubes.count(cube) != 0 || !ownedCubes.insert(cube).second) {
            return false;
        }
    }
    for (std::size_t index = 0; index < vertices.size(); ++index) {
        auto* vertex = vertices[index].get();
        if (vertex == nullptr || vertex != plan.vertices[index].vertex || detachedVertices[index] != nullptr
                || currentVertices.count(vertex) != 0 || !ownedVertices.insert(vertex).second
                || !vertex->owners.isEmpty()) {
            return false;
        }
    }
    for (auto* cube : mesh.getCubes()) {
        for (auto* vertex : cube->lineVerts) {
            if (ownedVertices.count(vertex) != 0) {
                return false;
            }
        }
    }
    for (auto* vertex : mesh.getVerts()) {
        for (auto* owner : vertex->owners) {
            if (ownedCubes.count(owner) != 0) {
                return false;
            }
        }
    }
    detachedCubes = std::move(cubes);
    detachedVertices = std::move(vertices);
    appliedState = true;
    return true;
}

bool MeshCubeRemoval::captureOwners(const Mesh& mesh, Counts* work) {
    std::unordered_map<Vertex*, std::unordered_set<VertCube*>> affected;
    for (const auto& cube : plan.cubes) {
        for (auto* vertex : cube.corners) {
            affected[vertex].insert(cube.cube);
        }
    }
    std::unordered_set<Vertex*> detached;
    for (const auto& entry : plan.vertices) {
        detached.insert(entry.vertex);
        affected.try_emplace(entry.vertex);
    }
    std::vector<VertexEntry> checked;
    for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
        count(work, &Counts::vertexVisits);
        if (affected.count(mesh.getVerts()[index]) != 0) {
            checked.push_back({ index, mesh.getVerts()[index] });
        }
    }
    if (checked.size() != affected.size()) {
        return false;
    }
    std::size_t removedBefore {};
    for (const auto& entry : checked) {
        while (removedBefore < plan.vertices.size() && plan.vertices[removedBefore].index < entry.index) {
            ++removedBefore;
        }
        if (!captureOwnerLinks(entry, removedBefore, std::move(affected.at(entry.vertex)),
                               detached.count(entry.vertex) != 0, work)) {
            return false;
        }
    }
    return true;
}

bool MeshCubeRemoval::captureOwnerLinks(const VertexEntry& entry, std::size_t removedBefore,
        std::unordered_set<VertCube*> expected, bool detached, Counts* work) {
    SharedPoint point { entry, entry.index - removedBefore, entry.vertex->owners.size(), {} };
    for (int index = 0; index < entry.vertex->owners.size(); ++index) {
        count(work, &Counts::ownerVisits);
        auto* owner = entry.vertex->owners[index];
        if (removedCubes.count(owner) != 0) {
            if (expected.erase(owner) == 0) {
                return false;
            }
            point.removed.push_back({ index, owner });
        } else if (detached) {
            return false;
        }
    }
    if (!expected.empty()) {
        return false;
    }
    if (detached) {
        retainedOwners[removedBefore] = std::move(point.removed);
    } else if (!point.removed.empty()) {
        shared.push_back(std::move(point));
    }
    return true;
}

bool MeshCubeRemoval::membershipMatches(const Mesh& mesh, bool absent, Counts* work) const {
    if (mesh.getVerts().size() != plan.vertexCount - (absent ? plan.vertices.size() : 0)
            || mesh.getCubes().size() != plan.cubeCount - (absent ? plan.cubes.size() : 0)) {
        return false;
    }
    for (std::size_t index = 0; index < plan.cubes.size(); ++index) {
        count(work, &Counts::cubeVisits);
        const auto& entry = plan.cubes[index];
        if (entry.cube == nullptr || (absent ? detachedCubes[index].get() != entry.cube
                : mesh.getCubes()[entry.index] != entry.cube || detachedCubes[index] != nullptr)) {
            return false;
        }
    }
    for (std::size_t index = 0; index < plan.vertices.size(); ++index) {
        count(work, &Counts::vertexVisits);
        const auto& entry = plan.vertices[index];
        if (entry.vertex == nullptr || (absent ? detachedVertices[index].get() != entry.vertex
                : mesh.getVerts()[entry.index] != entry.vertex || detachedVertices[index] != nullptr)) {
            return false;
        }
    }
    for (const auto& point : shared) {
        count(work, &Counts::vertexVisits);
        const auto index = absent ? point.afterIndex : point.point.index;
        if (index >= mesh.getVerts().size() || mesh.getVerts()[index] != point.point.vertex) {
            return false;
        }
    }
    return true;
}

bool MeshCubeRemoval::cornersMatch(Counts* work) const {
    for (const auto& entry : plan.cubes) {
        for (std::size_t index = 0; index < entry.corners.size(); ++index) {
            count(work, &Counts::cornerVisits);
            if (entry.corners[index] == nullptr || entry.cube->getVertex(int(index)) != entry.corners[index]) {
                return false;
            }
        }
    }
    return true;
}

bool MeshCubeRemoval::ownersMatch(bool absent, Counts* work) const {
    for (const auto& point : shared) {
        const auto& owners = point.point.vertex->owners;
        if (owners.size() != point.ownerCount - (absent ? int(point.removed.size()) : 0)) {
            return false;
        }
        if (absent) {
            for (auto* owner : owners) {
                count(work, &Counts::ownerVisits);
                if (removedCubes.count(owner) != 0) {
                    return false;
                }
            }
        } else {
            for (const auto& edge : point.removed) {
                count(work, &Counts::ownerVisits);
                if (owners[edge.index] != edge.cube) {
                    return false;
                }
            }
        }
    }
    for (std::size_t index = 0; index < plan.vertices.size(); ++index) {
        const auto& owners = plan.vertices[index].vertex->owners;
        const auto& expected = retainedOwners[index];
        if (owners.size() != int(expected.size())) {
            return false;
        }
        for (std::size_t edge = 0; edge < expected.size(); ++edge) {
            count(work, &Counts::ownerVisits);
            if (owners[int(edge)] != expected[edge].cube) {
                return false;
            }
        }
    }
    return true;
}

bool MeshCubeRemoval::canRedo(const Mesh& mesh) const {
    return !appliedState && membershipMatches(mesh, false) && cornersMatch() && ownersMatch(false);
}

bool MeshCubeRemoval::canUndo(const Mesh& mesh) const {
    return appliedState && membershipMatches(mesh, true) && cornersMatch() && ownersMatch(true);
}

bool MeshCubeRemoval::isApplied(const Mesh& mesh) const { return canUndo(mesh); }

void MeshCubeRemoval::removeOwners(Counts* work) {
    for (const auto& point : shared) {
        auto& owners = point.point.vertex->owners;
        int destination {};
        std::size_t edge {};
        const int original = owners.size();
        for (int source = 0; source < original; ++source) {
            count(work, &Counts::ownerVisits);
            if (edge < point.removed.size() && point.removed[edge].index == source) {
                ++edge;
            } else {
                owners.getReference(destination++) = owners[source];
            }
        }
        owners.removeRange(destination, original - destination);
    }
}

void MeshCubeRemoval::restoreOwners(Counts* work) {
    for (const auto& point : shared) {
        auto& owners = point.point.vertex->owners;
        int source = owners.size();
        std::size_t edge = point.removed.size();
        while (owners.size() < point.ownerCount) {
            owners.add(nullptr);
        }
        for (int destination = point.ownerCount; destination > 0;) {
            --destination;
            count(work, &Counts::ownerVisits);
            if (edge > 0 && point.removed[edge - 1].index == destination) {
                owners.getReference(destination) = point.removed[--edge].cube;
            } else {
                owners.getReference(destination) = owners[--source];
            }
        }
    }
}

bool MeshCubeRemoval::redo(Mesh& mesh, Counts* work, const MeshBeforeDetaching& beforeDetaching) {
    if (appliedState || !membershipMatches(mesh, false, work) || !cornersMatch(work) || !ownersMatch(false, work)) {
        return false;
    }
    if (beforeDetaching) {
        std::vector<VertCube*> cubes;
        std::vector<Vertex*> vertices;
        cubes.reserve(plan.cubes.size());
        vertices.reserve(plan.vertices.size());
        for (const auto& entry : plan.cubes) {
            cubes.push_back(entry.cube);
        }
        for (const auto& entry : plan.vertices) {
            vertices.push_back(entry.vertex);
        }
        beforeDetaching(cubes, vertices);
    }
    removeOwners(work);
    detach(mesh.getCubes(), plan.cubes, detachedCubes, work, &Counts::cubeVisits);
    detach(mesh.getVerts(), plan.vertices, detachedVertices, work, &Counts::vertexVisits);
    appliedState = true;
    return true;
}

bool MeshCubeRemoval::undo(Mesh& mesh, Counts* work) {
    if (!appliedState || !membershipMatches(mesh, true, work) || !cornersMatch(work) || !ownersMatch(true, work)) {
        return false;
    }
    mesh.getVerts().reserve(plan.vertexCount);
    mesh.getCubes().reserve(plan.cubeCount);
    for (const auto& point : shared) {
        point.point.vertex->owners.ensureStorageAllocated(point.ownerCount);
    }
    restore(mesh.getVerts(), plan.vertices, detachedVertices, work, &Counts::vertexVisits);
    restore(mesh.getCubes(), plan.cubes, detachedCubes, work, &Counts::cubeVisits);
    restoreOwners(work);
    appliedState = false;
    return true;
}
