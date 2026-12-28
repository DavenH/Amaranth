#include <unordered_set>
#include <utility>

#include "Mesh.h"
#include "MeshCubeRemovalPlan.h"

namespace MeshCubeRemovalPlan {
namespace {

void count(Counts* work, std::size_t Counts::*field) {
    if (work != nullptr) {
        ++(work->*field);
    }
}

CubeEntry rangeEntry(VertCube* cube, std::size_t index, std::unordered_set<Vertex*>& removed, Counts* work) {
    CubeEntry entry { index, cube, {} };
    for (std::size_t corner = 0; corner < entry.corners.size(); ++corner) {
        count(work, &Counts::cornerVisits);
        auto* vertex = cube->getVertex(int(corner));
        entry.corners[corner] = vertex;
        count(work, &Counts::ownerVisits);
        if (vertex->getNumOwners() == 1) {
            removed.insert(vertex);
        }
    }
    return entry;
}

bool rangeVertices(const Mesh& mesh, const std::unordered_set<Vertex*>& removed, Plan& plan, Counts* work) {
    if (!removed.empty()) {
        for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
            count(work, &Counts::vertexVisits);
            if (removed.count(mesh.getVerts()[index]) != 0) {
                plan.vertices.push_back({ index, mesh.getVerts()[index] });
            }
        }
    }
    return plan.vertices.size() == removed.size();
}

}

std::optional<Plan> selected(const Mesh& mesh, const std::vector<Vertex*>& selection, Counts* work) {
    if (selection.empty()) {
        return std::nullopt;
    }
    std::unordered_set<Vertex*> requested;
    for (auto* vertex : selection) {
        count(work, &Counts::selectedVisits);
        if (vertex == nullptr) {
            return std::nullopt;
        }
        requested.insert(vertex);
    }
    // Check selected identities before dereferencing a potentially retired input.
    std::size_t found {};
    for (auto* vertex : mesh.getVerts()) {
        count(work, &Counts::vertexVisits);
        found += requested.count(vertex);
    }
    if (found != requested.size()) {
        return std::nullopt;
    }
    std::unordered_set<VertCube*> removed;
    for (auto* vertex : requested) {
        for (auto* cube : vertex->owners) {
            count(work, &Counts::ownerVisits);
            if (cube == nullptr) {
                return std::nullopt;
            }
            removed.insert(cube);
        }
    }

    Plan plan { mesh.getVerts().size(), mesh.getCubes().size() };
    auto affected = requested;
    for (std::size_t index = 0; index < mesh.getCubes().size(); ++index) {
        count(work, &Counts::cubeVisits);
        auto* cube = mesh.getCubes()[index];
        if (removed.count(cube) == 0) {
            continue;
        }
        CubeEntry entry { index, cube, {} };
        for (std::size_t corner = 0; corner < entry.corners.size(); ++corner) {
            count(work, &Counts::cornerVisits);
            entry.corners[corner] = cube->getVertex(int(corner));
            affected.insert(entry.corners[corner]);
        }
        plan.cubes.push_back(entry);
    }
    if (plan.cubes.size() != removed.size()) {
        return std::nullopt;
    }

    std::vector<VertexEntry> checked;
    for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
        count(work, &Counts::vertexVisits);
        if (affected.count(mesh.getVerts()[index]) != 0) {
            checked.push_back({ index, mesh.getVerts()[index] });
        }
    }
    if (checked.size() != affected.size()) {
        return std::nullopt;
    }
    for (const auto& entry : checked) {
        bool allRemoved = !entry.vertex->owners.isEmpty();
        for (auto* owner : entry.vertex->owners) {
            count(work, &Counts::ownerVisits);
            allRemoved &= removed.count(owner) != 0;
        }
        if (allRemoved || (entry.vertex->owners.isEmpty() && requested.count(entry.vertex) != 0)) {
            plan.vertices.push_back(entry);
        }
    }
    return plan.cubes.empty() && plan.vertices.empty() ? std::nullopt : std::optional<Plan>(std::move(plan));
}

std::optional<Plan> range(const Mesh& mesh, juce::Range<float> interval,
        const MorphPosition& morph, int xDimension, VertCube::ReductionData& reduction, Counts* work) {
    Plan plan { mesh.getVerts().size(), mesh.getCubes().size() };
    std::unordered_set<Vertex*> removed;
    for (std::size_t index = 0; index < mesh.getCubes().size(); ++index) {
        count(work, &Counts::cubeVisits);
        auto* cube = mesh.getCubes()[index];
        cube->getFinalIntercept(reduction, morph);
        if (!reduction.pointOverlaps || !interval.contains(reduction.v.values[xDimension])) {
            continue;
        }
        plan.cubes.push_back(rangeEntry(cube, index, removed, work));
    }
    if (!rangeVertices(mesh, removed, plan, work)) {
        return std::nullopt;
    }
    return plan.cubes.empty() ? std::nullopt : std::optional<Plan>(std::move(plan));
}

}
