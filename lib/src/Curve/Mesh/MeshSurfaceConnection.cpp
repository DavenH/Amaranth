#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <memory>
#include <unordered_set>
#include <utility>
#include <vector>

#include "CollisionDetector.h"
#include "Mesh.h"
#include "MeshCubeConstruction.h"
#include "MeshCubeInsertion.h"
#include "MeshSurfaceConnection.h"
#include "../../Array/VecOps.h"
#include "../../Util/CommonEnums.h"

namespace {

struct Candidate {
    std::unique_ptr<VertCube> cube;
    std::vector<std::unique_ptr<Vertex>> vertices;
    std::vector<Vertex*> endpoints;
};

bool currentEndpoints(const Mesh& mesh, std::initializer_list<Vertex*> endpoints,
                      MeshSurfaceConnection::Counts* work) {
    const std::unordered_set<Vertex*> vertices(mesh.getVerts().begin(), mesh.getVerts().end());
    const std::unordered_set<VertCube*> cubes(mesh.getCubes().begin(), mesh.getCubes().end());
    if (work != nullptr) {
        work->vertexVisits += mesh.getVerts().size();
        work->cubeVisits += mesh.getCubes().size();
    }
    for (auto* vertex : endpoints) {
        if (vertex == nullptr || vertices.count(vertex) == 0) {
            return false;
        }
        for (auto* owner : vertex->owners) {
            if (work != nullptr) {
                ++work->ownerVisits;
            }
            if (owner == nullptr || cubes.count(owner) == 0 || owner->indexOf(vertex) == CommonEnums::Null) {
                return false;
            }
            for (auto* corner : owner->lineVerts) {
                if (corner == nullptr || vertices.count(corner) == 0) {
                    return false;
                }
            }
        }
    }
    return true;
}

// Original Interactor3D connection construction. The candidate owns only newly
// allocated objects; shared faces and consumed free endpoints remain borrowed.
Candidate construct(Vertex* a, Vertex* b, const Vertex* valueOnly,
                    const MeshSurfaceConnection::Context& context) {
    Candidate candidate;
    if (a->unattached() && b->unattached()) {
        auto allocated = MeshCubeInsertion::allocate();
        candidate.cube = std::move(allocated.cube);
        candidate.vertices.reserve(VertCube::numVerts);
        for (auto& vertex : allocated.vertices) {
            candidate.vertices.push_back(std::move(vertex));
        }
        candidate.cube->initVerts(context.offsetPosition);
        Vertex* poles[] { a, b };
        for (int pole = 0; pole < 2; ++pole) {
            auto face = candidate.cube->getFace(context.dimensions.x, pole > 0);
            for (int corner = 0; corner < face.size(); ++corner) {
                face[corner]->values[context.dimensions.x] = poles[pole]->values[context.dimensions.x];
                face[corner]->values[context.dimensions.y] = poles[pole]->values[context.dimensions.y];
            }
        }
        for (auto* endpoint : { a, b }) {
            if (endpoint != valueOnly) {
                candidate.endpoints.push_back(endpoint);
            }
        }
    } else if (a->unattached() || b->unattached()) {
        auto* freeVertex = a->unattached() ? a : b;
        auto* connected = a->unattached() ? b : a;
        VertCube* cube {};
        for (auto* owner : connected->owners) {
            if (owner->indexOf(connected) != CommonEnums::Null) {
                cube = owner;
            }
        }
        if (cube == nullptr) {
            return candidate;
        }
        auto face = cube->getFace(context.primaryAxis, connected);
        const bool polarity = cube->poleOf(context.primaryAxis, connected);
        candidate.cube = std::make_unique<VertCube>();
        candidate.cube->setFace(face, context.primaryAxis, !polarity);
        const Vertex difference = *freeVertex - *connected;
        VertCube::Face opposite(context.dimensions.x);
        candidate.vertices.reserve(std::size_t(face.size()));
        for (int corner = 0; corner < face.size(); ++corner) {
            auto vertex = std::make_unique<Vertex>(*face[corner] + difference);
            opposite.set(corner, vertex.get());
            candidate.vertices.push_back(std::move(vertex));
        }
        candidate.cube->setFace(opposite, context.primaryAxis, polarity);
        if (freeVertex != valueOnly) {
            candidate.endpoints.push_back(freeVertex);
        }
    } else {
        auto* ownsA = a->owners.getFirst();
        auto* ownsB = b->owners.getFirst();
        const auto faceA = ownsA->getFace(context.primaryAxis, a);
        const auto faceB = ownsB->getFace(context.primaryAxis, b);
        const bool polarity = ownsA->poleOf(context.primaryAxis, a);
        candidate.cube = std::make_unique<VertCube>();
        candidate.cube->setFace(faceA, context.primaryAxis, !polarity);
        candidate.cube->setFace(faceB, context.primaryAxis, polarity);
    }
    return candidate;
}

// Only this synchronous staging scope borrows Mesh and the collider. Failed
// construction/collision restores storage before candidate objects are freed.
class InitialWrite final {
public:
    InitialWrite(Mesh& mesh, Candidate& candidate, std::optional<MeshCubeRemoval>& endpoints,
                 CollisionDetector& collision) :
            mesh      (mesh)
        ,   candidate (candidate)
        ,   endpoints (endpoints)
        ,   collision (collision) {
    }

    ~InitialWrite() {
        if (!committed) {
            collision.retireCube(candidate.cube.get());
            if (ownersAdded) {
                candidate.cube->orphanVerts();
            }
            if (inserted) {
                mesh.getCubes().erase(mesh.getCubes().begin() + static_cast<std::ptrdiff_t>(cubeIndex));
            }
            mesh.getVerts().resize(mesh.getVerts().size() - appended);
            if (endpoints && endpoints->applied()) {
                const bool restored = endpoints->undo(mesh);
                jassert(restored);
            }
        }
    }

    void attach(std::size_t index) {
        for (const auto& vertex : candidate.vertices) {
            mesh.addVertex(vertex.get());
            ++appended;
        }
        ownersAdded = true;
        for (auto* vertex : candidate.cube->lineVerts) {
            vertex->addOwner(candidate.cube.get());
        }
        cubeIndex = index;
        mesh.getCubes().insert(mesh.getCubes().begin() + static_cast<std::ptrdiff_t>(index), candidate.cube.get());
        inserted = true;
    }

    void commit() noexcept {
        juce::ignoreUnused(candidate.cube.release());
        for (auto& vertex : candidate.vertices) {
            juce::ignoreUnused(vertex.release());
        }
        committed = true;
    }

private:
    Mesh& mesh;
    Candidate& candidate;
    std::optional<MeshCubeRemoval>& endpoints;
    CollisionDetector& collision;
    std::size_t cubeIndex {};
    std::size_t appended {};
    bool ownersAdded {};
    bool inserted {};
    bool committed {};
};

MeshCubeRemoval::Plan addedPlan(const Mesh& mesh, const Candidate& candidate, std::size_t index) {
    MeshCubeRemoval::Plan plan { mesh.getVerts().size(), mesh.getCubes().size() };
    MeshCubeRemoval::CubeEntry cube { index, candidate.cube.get(), {} };
    std::copy(std::begin(candidate.cube->lineVerts), std::end(candidate.cube->lineVerts), cube.corners.begin());
    plan.cubes.push_back(cube);
    const auto first = mesh.getVerts().size() - candidate.vertices.size();
    for (std::size_t offset = 0; offset < candidate.vertices.size(); ++offset) {
        plan.vertices.push_back({ first + offset, candidate.vertices[offset].get() });
    }
    return plan;
}

}

MeshSurfaceConnection::MeshSurfaceConnection(std::optional<MeshCubeRemoval> endpoints,
        MeshCubeRemoval additions, std::size_t vertices, std::size_t cubes) noexcept :
        endpoints        (std::move(endpoints))
    ,   additions        (std::move(additions))
    ,   originalVertices (vertices)
    ,   originalCubes    (cubes) {
}

MeshSurfaceConnection::~MeshSurfaceConnection() = default;
MeshSurfaceConnection::MeshSurfaceConnection(MeshSurfaceConnection&&) noexcept = default;
MeshSurfaceConnection& MeshSurfaceConnection::operator=(MeshSurfaceConnection&&) noexcept = default;

std::optional<MeshSurfaceConnection> MeshSurfaceConnection::apply(Mesh& mesh, Vertex* a, Vertex* b,
        const Context& context, CollisionDetector& collision, const MeshBeforeDetaching& beforeDetaching,
        Counts* work, Outcome* outcome) {
    if (outcome != nullptr) {
        *outcome = Outcome::Rejected;
    }
    if (!currentEndpoints(mesh, { a, b }, work)) {
        return std::nullopt;
    }
    return write(mesh, a, b, nullptr, context, collision, beforeDetaching, work, outcome);
}

std::optional<MeshSurfaceConnection> MeshSurfaceConnection::extend(Mesh& mesh, Vertex* source,
        const ValueEndpoint& endpoint, const Context& context, CollisionDetector& collision,
        const MeshBeforeDetaching& beforeDetaching, Counts* work, Outcome* outcome) {
    if (outcome != nullptr) {
        *outcome = Outcome::Rejected;
    }
    if (!currentEndpoints(mesh, { source }, work)) {
        return std::nullopt;
    }
    Vertex value;
    VecOps::copy(endpoint.values.data(), value.values, Vertex::numElements);
    return write(mesh, source, &value, &value, context, collision, beforeDetaching, work, outcome);
}

std::optional<MeshSurfaceConnection> MeshSurfaceConnection::write(Mesh& mesh, Vertex* a, Vertex* b,
        const Vertex* valueOnly, const Context& context, CollisionDetector& collision,
        const MeshBeforeDetaching& beforeDetaching, Counts* work, Outcome* outcome) {
    const auto vertices = mesh.getVerts().size();
    const auto cubes = mesh.getCubes().size();
    auto candidate = construct(a, b, valueOnly, context);
    if (!candidate.cube) {
        return std::nullopt;
    }
    std::optional<MeshCubeRemoval> endpoints;
    if (!candidate.endpoints.empty()) {
        auto plan = MeshCubeRemovalPlan::selected(mesh, candidate.endpoints, work != nullptr ? &work->removed : nullptr);
        if (!plan) {
            return std::nullopt;
        }
        endpoints = MeshCubeRemoval::prepare(mesh, std::move(*plan), work != nullptr ? &work->removed : nullptr);
        if (!endpoints) {
            return std::nullopt;
        }
    }
    mesh.getVerts().reserve(vertices + candidate.vertices.size());
    mesh.getCubes().reserve(cubes + 1);
    for (auto* vertex : candidate.cube->lineVerts) {
        vertex->owners.ensureStorageAllocated(vertex->owners.size() + 1);
    }
    InitialWrite initial(mesh, candidate, endpoints, collision);
    if (endpoints && !endpoints->redo(mesh, work != nullptr ? &work->removed : nullptr, beforeDetaching)) {
        return std::nullopt;
    }
    const auto index = MeshCubeConstruction::insertionIndex(mesh, *candidate.cube, context.ownerMorph, context.dimensions.x);
    initial.attach(index);
    if (context.validateCollisions) {
        if (work != nullptr) {
            ++work->collisionChecks;
        }
        collision.setCurrentSelection(&mesh, candidate.cube.get());
        if (!collision.validate()) {
            if (outcome != nullptr) {
                *outcome = Outcome::Collision;
            }
            return std::nullopt;
        }
    }
    // Capture the same canonical owner order used by the source's Cube role.
    // Both toolkits publish only reciprocal storage and stable replay ordinals.
    if (work != nullptr) {
        work->vertexVisits += mesh.getVerts().size();
        work->cubeVisits += mesh.getCubes().size();
        work->ownerVisits += mesh.getCubes().size() * VertCube::numVerts;
    }
    mesh.validate();
    auto additions = MeshCubeRemoval::prepare(mesh, addedPlan(mesh, candidate, index), work != nullptr ? &work->added : nullptr);
    if (!additions) {
        return std::nullopt;
    }
    if (work != nullptr) {
        work->createdVertices += candidate.vertices.size();
    }
    MeshSurfaceConnection result(std::move(endpoints), std::move(*additions), vertices, cubes);
    initial.commit();
    if (outcome != nullptr) {
        *outcome = Outcome::Applied;
    }
    return result;
}

std::size_t MeshSurfaceConnection::afterCubeCount() const { return originalCubes + 1; }

std::size_t MeshSurfaceConnection::afterVertexCount() const {
    return originalVertices - (endpoints ? endpoints->vertices().size() : 0) + additions.vertices().size();
}

bool MeshSurfaceConnection::isApplied(const Mesh& mesh) const {
    return appliedState && (!endpoints || endpoints->applied()) && !additions.applied()
            && mesh.getVerts().size() == afterVertexCount() && mesh.getCubes().size() == afterCubeCount()
            && additions.canRedo(mesh);
}

bool MeshSurfaceConnection::canUndo(const Mesh& mesh) const { return isApplied(mesh); }

bool MeshSurfaceConnection::canRedo(const Mesh& mesh) const {
    return !appliedState && additions.applied()
            && (endpoints ? endpoints->canRedo(mesh) : additions.canUndo(mesh))
            && mesh.getVerts().size() == originalVertices && mesh.getCubes().size() == originalCubes;
}

bool MeshSurfaceConnection::undo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canUndo(mesh) || !additions.redo(mesh, work != nullptr ? &work->added : nullptr, beforeDetaching)) {
        return false;
    }
    if (endpoints && !endpoints->undo(mesh, work != nullptr ? &work->removed : nullptr)) {
        const bool restored = additions.undo(mesh, work != nullptr ? &work->added : nullptr);
        jassert(restored);
        return false;
    }
    appliedState = false;
    return true;
}

bool MeshSurfaceConnection::redo(Mesh& mesh, const MeshBeforeDetaching& beforeDetaching, Counts* work) {
    if (!canRedo(mesh) || (endpoints && !endpoints->redo(mesh, work != nullptr ? &work->removed : nullptr, beforeDetaching))) {
        return false;
    }
    if (!additions.undo(mesh, work != nullptr ? &work->added : nullptr)) {
        if (endpoints) {
            const bool restored = endpoints->undo(mesh, work != nullptr ? &work->removed : nullptr);
            jassert(restored);
        }
        return false;
    }
    appliedState = true;
    return true;
}
