#include <algorithm>
#include <iterator>
#include <memory>
#include <unordered_set>
#include <utility>
#include <vector>

#include "Mesh.h"
#include "MeshSurfaceCut.h"
#include "SurfaceLine.h"
#include "../Rasterization/Interpolation/TrilinearMeshSlicer.h"
#include "../../Util/NumberUtils.h"

namespace {

struct Crossing {
    std::size_t index {};
    VertCube* cube {};
    float proportion {};
};

// Only the synchronous initial write borrows Mesh. An accepted Cut and both
// owning packets have Mesh-independent destructors, including after a load.
class InitialWrite final {
public:
    explicit InitialWrite(Mesh& mesh) :
            mesh     (mesh)
        ,   vertices (mesh.getVerts())
        ,   cubes    (mesh.getCubes()) {
    }

    ~InitialWrite() {
        if (writing) {
            for (auto& cube : removedCubes) {
                juce::ignoreUnused(cube.release());
            }
            for (auto& vertex : removedVertices) {
                juce::ignoreUnused(vertex.release());
            }
            mesh.getVerts().swap(vertices);
            mesh.getCubes().swap(cubes);
            mesh.validate();
        }
    }

    void commit(const std::unordered_set<Vertex*>& present) noexcept {
        for (auto& cube : createdCubes) {
            juce::ignoreUnused(cube.release());
        }
        for (auto& vertex : createdVertices) {
            if (vertex != nullptr && present.count(vertex.get()) != 0) {
                juce::ignoreUnused(vertex.release());
            }
        }
        writing = false;
    }

    void destroy(Vertex* vertex) {
        const auto found = std::find_if(createdVertices.begin(), createdVertices.end(),
                [vertex](const auto& owned) { return owned.get() == vertex; });
        jassert(found != createdVertices.end());
        if (found != createdVertices.end()) {
            found->reset();
        }
    }

    Mesh& mesh;
    std::vector<Vertex*> vertices;
    std::vector<VertCube*> cubes;
    std::vector<std::unique_ptr<Vertex>> createdVertices;
    std::vector<std::unique_ptr<VertCube>> createdCubes;
    std::vector<std::unique_ptr<Vertex>> removedVertices;
    std::vector<std::unique_ptr<VertCube>> removedCubes;
    bool writing {};
};

MeshCubeRemoval::Plan oldPlan(const Mesh& mesh, const std::vector<Crossing>& crossings) {
    MeshCubeRemoval::Plan plan;
    plan.vertexCount = mesh.getVerts().size();
    plan.cubeCount = mesh.getCubes().size();
    for (const auto& crossing : crossings) {
        MeshCubeRemoval::CubeEntry entry { crossing.index, crossing.cube, {} };
        std::copy(std::begin(crossing.cube->lineVerts), std::end(crossing.cube->lineVerts), entry.corners.begin());
        plan.cubes.push_back(entry);
    }
    // The original cleanup also removes already-free points. Capture only those
    // absent old points; every exterior corner is reused by a child.
    const auto free = mesh.freeVertices();
    const std::unordered_set<Vertex*> freeSet(free.begin(), free.end());
    for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
        if (freeSet.count(mesh.getVerts()[index]) != 0) {
            plan.vertices.push_back({ index, mesh.getVerts()[index] });
        }
    }
    return plan;
}

MeshCubeRemoval::Plan newPlan(const Mesh& mesh, const InitialWrite& initial) {
    MeshCubeRemoval::Plan plan;
    plan.vertexCount = mesh.getVerts().size();
    plan.cubeCount = mesh.getCubes().size();
    std::unordered_set<VertCube*> cubes;
    std::unordered_set<Vertex*> vertices;
    for (const auto& cube : initial.createdCubes) {
        cubes.insert(cube.get());
    }
    for (const auto& vertex : initial.createdVertices) {
        if (vertex != nullptr) {
            vertices.insert(vertex.get());
        }
    }
    for (std::size_t index = 0; index < mesh.getCubes().size(); ++index) {
        auto* cube = mesh.getCubes()[index];
        if (cubes.count(cube) != 0) {
            MeshCubeRemoval::CubeEntry entry { index, cube, {} };
            std::copy(std::begin(cube->lineVerts), std::end(cube->lineVerts), entry.corners.begin());
            plan.cubes.push_back(entry);
        }
    }
    for (std::size_t index = 0; index < mesh.getVerts().size(); ++index) {
        if (vertices.count(mesh.getVerts()[index]) != 0) {
            plan.vertices.push_back({ index, mesh.getVerts()[index] });
        }
    }
    return plan;
}

}

MeshSurfaceCut::MeshSurfaceCut(MeshCubeRemoval removed, MeshCubeRemoval additions,
        std::vector<Vertex*> selection, std::size_t vertices, std::size_t cubes) noexcept :
        removed          (std::move(removed))
    ,   additions        (std::move(additions))
    ,   selection        (std::move(selection))
    ,   originalVertices (vertices)
    ,   originalCubes    (cubes) {
}

MeshSurfaceCut::~MeshSurfaceCut() = default;
MeshSurfaceCut::MeshSurfaceCut(MeshSurfaceCut&&) noexcept = default;
MeshSurfaceCut& MeshSurfaceCut::operator=(MeshSurfaceCut&&) noexcept = default;

MeshSurfaceCut::Segment MeshSurfaceCut::verticalSegment(const Vertex2& centre, float radius) {
    return { centre + Vertex2(0, radius), centre - Vertex2(0, radius) };
}

void MeshSurfaceCut::transferProperties(const VertCube& from, VertCube& low, VertCube& high) {
    low.setPropertiesFrom(&from);
    high.setPropertiesFrom(&from);
}

// Own the quiet extension callback throughout the initial operation.
std::optional<MeshSurfaceCut> MeshSurfaceCut::apply(Mesh& mesh, const Dimensions& dimensions,
        const MorphPosition& morph, const Segment& segment, Counts* work, const MeshBeforeDetaching& beforeDetaching,
        TransferProperties transfer, Outcome* outcome) { // NOLINT(performance-unnecessary-value-param)
    if (outcome != nullptr) {
        *outcome = Outcome::Rejected;
    }
    std::vector<Crossing> crossings;
    VertCube::ReductionData reduction;
    for (std::size_t index = 0; index < mesh.getCubes().size(); ++index) {
        auto* cube = mesh.getCubes()[index];
        if (work != nullptr) {
            ++work->cubeTests;
        }
        if (!cube->intersectsMorphRect(dimensions.x, reduction, morph)) {
            continue;
        }
        if (work != nullptr) {
            ++work->slicedCubes;
        }
        Rasterization::TrilinearMeshSlicer().slice(*cube, dimensions.x, reduction, morph);
        SurfaceLine line(&reduction.v0, &reduction.v1, dimensions.x);
        const auto point = line.getCrossPoint(segment.start, segment.end, dimensions.x, dimensions.y);
        if (point == Vertex2(-1, -1)) {
            continue;
        }
        const float maximum = reduction.v0.values[dimensions.x];
        const float minimum = reduction.v1.values[dimensions.x];
        float proportion = (point.x - minimum) / (maximum - minimum);
        NumberUtils::constrain(proportion, 0.f, 1.f);
        crossings.push_back({ index, cube, proportion });
    }
    if (work != nullptr) {
        work->hitCubes += crossings.size();
    }
    if (crossings.empty()) {
        if (outcome != nullptr) {
            *outcome = Outcome::NoHit;
        }
        return std::nullopt;
    }
    auto removed = MeshCubeRemoval::prepare(mesh, oldPlan(mesh, crossings), work != nullptr ? &work->removed : nullptr);
    if (!removed) {
        return std::nullopt;
    }
    InitialWrite initial(mesh);
    if (work != nullptr) {
        work->copiedCubePointers += initial.cubes.size();
        work->copiedVertexPointers += initial.vertices.size();
    }
    initial.createdVertices.reserve(crossings.size() * VertCube::numVerts / 2);
    initial.createdCubes.reserve(crossings.size() * 2);
    initial.removedCubes.reserve(removed->cubes().size());
    initial.removedVertices.reserve(removed->vertices().size());
    if (beforeDetaching) {
        std::vector<VertCube*> cubes;
        std::vector<Vertex*> vertices;
        for (const auto& entry : removed->cubes()) {
            cubes.push_back(entry.cube);
        }
        for (const auto& entry : removed->vertices()) {
            vertices.push_back(entry.vertex);
        }
        beforeDetaching(cubes, vertices);
    }
    if (!removed->canRedo(mesh)) {
        return std::nullopt;
    }
    initial.writing = true;
    std::vector<Vertex*> newVertices;
    std::vector<VertCube*> newCubes;
    for (const auto& crossing : crossings) {
        auto* cube = crossing.cube;
        cube->orphanVerts();
        const auto lowFace = cube->getFace(dimensions.x, VertCube::LowPole);
        const auto highFace = cube->getFace(dimensions.x, VertCube::HighPole);
        VertCube::Face face(dimensions.x);
        for (int index = 0; index < VertCube::numVerts / 2; ++index) {
            auto vertex = std::make_unique<Vertex>(*lowFace[index] * (1 - crossing.proportion)
                    + *highFace[index] * crossing.proportion);
            face.set(index, vertex.get());
            mesh.addVertex(vertex.get());
            newVertices.push_back(vertex.get());
            initial.createdVertices.push_back(std::move(vertex));
            if (work != nullptr) {
                ++work->createdVertices;
            }
        }
        auto low = std::make_unique<VertCube>();
        auto high = std::make_unique<VertCube>();
        if (transfer) {
            transfer(*cube, *low, *high);
        } else {
            transferProperties(*cube, *low, *high);
        }
        low->setFace(lowFace, dimensions.x, VertCube::LowPole);
        low->setFace(face, dimensions.x, VertCube::HighPole);
        high->setFace(face, dimensions.x, VertCube::LowPole);
        high->setFace(highFace, dimensions.x, VertCube::HighPole);
        newCubes.push_back(low.get());
        newCubes.push_back(high.get());
        initial.createdCubes.push_back(std::move(low));
        initial.createdCubes.push_back(std::move(high));
    }
    for (auto* cube : newCubes) {
        mesh.addCube(cube);
    }
    for (const auto& entry : removed->cubes()) {
        if (!mesh.removeCube(entry.cube)) {
            return std::nullopt;
        }
        initial.removedCubes.emplace_back(entry.cube);
    }
    MeshVertexCoalescing::removeDuplicates(mesh, newVertices, newCubes, true,
            { {}, [&initial](Vertex* vertex) { initial.destroy(vertex); } },
            work != nullptr ? &work->coalescing : nullptr);
    const std::unordered_set<Vertex*> present(mesh.getVerts().begin(), mesh.getVerts().end());
    for (const auto& entry : removed->vertices()) {
        if (present.count(entry.vertex) != 0) {
            return std::nullopt;
        }
        initial.removedVertices.emplace_back(entry.vertex);
    }
    auto additions = MeshCubeRemoval::prepare(mesh, newPlan(mesh, initial), work != nullptr ? &work->added : nullptr);
    if (!additions) {
        return std::nullopt;
    }
    std::vector<Vertex*> selected;
    selected.reserve(newCubes.size());
    for (auto* cube : newCubes) {
        selected.push_back(cube->findClosestVertex(morph));
    }
    if (!removed->adoptRemoved(mesh, initial.removedCubes, initial.removedVertices)) {
        return std::nullopt;
    }
    MeshSurfaceCut result(std::move(*removed), std::move(*additions), std::move(selected),
            initial.vertices.size(), initial.cubes.size());
    initial.commit(present);
    if (outcome != nullptr) {
        *outcome = Outcome::Applied;
    }
    return result;
}

std::size_t MeshSurfaceCut::afterCubeCount() const {
    return originalCubes - removed.cubes().size() + additions.cubes().size();
}

std::size_t MeshSurfaceCut::afterVertexCount() const {
    return originalVertices - removed.vertices().size() + additions.vertices().size();
}

bool MeshSurfaceCut::isApplied(const Mesh& mesh) const {
    return applied && removed.applied() && !additions.applied()
            && mesh.getVerts().size() == afterVertexCount() && mesh.getCubes().size() == afterCubeCount()
            && additions.canRedo(mesh);
}

bool MeshSurfaceCut::canUndo(const Mesh& mesh) const { return isApplied(mesh); }

bool MeshSurfaceCut::canRedo(const Mesh& mesh) const {
    return !applied && !removed.applied() && additions.applied() && removed.canRedo(mesh);
}

bool MeshSurfaceCut::undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canUndo(mesh) || !additions.redo(mesh, work != nullptr ? &work->added : nullptr, beforeDetaching)) {
        return false;
    }
    if (!removed.undo(mesh, work != nullptr ? &work->removed : nullptr)) {
        const bool restored = additions.undo(mesh, work != nullptr ? &work->added : nullptr);
        jassert(restored);
        return false;
    }
    applied = false;
    return true;
}

bool MeshSurfaceCut::redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canRedo(mesh) || !removed.redo(mesh, work != nullptr ? &work->removed : nullptr, beforeDetaching)) {
        return false;
    }
    if (!additions.undo(mesh, work != nullptr ? &work->added : nullptr)) {
        const bool restored = removed.undo(mesh, work != nullptr ? &work->removed : nullptr);
        jassert(restored);
        return false;
    }
    applied = true;
    return true;
}
