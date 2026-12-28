#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshCubeRemoval.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

namespace {

struct OwningMesh : Mesh {
    ~OwningMesh() override { destroy(); }
};

std::vector<VertCube*> joined(OwningMesh& mesh, int count = 3) {
    std::vector<VertCube*> cubes;
    for (int cubeIndex = 0; cubeIndex < count; ++cubeIndex) {
        auto cube = std::make_unique<VertCube>();
        for (int corner = 0; corner < int(VertCube::numVerts); ++corner) {
            Vertex* vertex;
            if (cubeIndex > 0 && corner < 4) {
                vertex = cubes.back()->getVertex(corner + 4);
            } else {
                vertex = new Vertex(0.125f * float(cubeIndex + 1), 0.25f);
                vertex->values[Vertex::Time] = float(cubeIndex + corner / 4) * 0.25f;
                vertex->values[Vertex::Red] = float(corner / 2 % 2);
                vertex->values[Vertex::Blue] = float(corner % 2);
                mesh.addVertex(vertex);
            }
            REQUIRE(cube->setVertex(vertex, corner));
            vertex->addOwner(cube.get());
        }
        cubes.push_back(cube.get());
        mesh.addCube(cube.release());
    }
    mesh.validate();
    return cubes;
}

using Owners = std::vector<std::vector<VertCube*>>;

Owners owners(const Mesh& mesh) {
    Owners result;
    for (const auto* vertex : mesh.getVerts()) {
        result.emplace_back(vertex->owners.begin(), vertex->owners.end());
    }
    return result;
}

void requireNoCopies(const MeshOperationDiagnostics::Counts& before) {
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

void requireOwned(const Mesh& mesh) {
    for (auto* cube : mesh.getCubes()) {
        for (auto* vertex : cube->lineVerts) {
            REQUIRE(std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex) != mesh.getVerts().end());
            REQUIRE(vertex->owners.contains(cube));
        }
    }
}

}

TEST_CASE("Removing one shared-face cube preserves survivors and replays exact index and owner order",
          "[mesh][cube-removal][history]") {
    OwningMesh mesh;
    const auto cubes = joined(mesh);
    const auto points = mesh.getVerts();
    const auto beforeOwners = owners(mesh);
    const auto diagnostics = MeshOperationDiagnostics::counts();
    MeshCubeRemovalPlan::Counts planning;
    auto plan = MeshCubeRemovalPlan::selected(mesh, { cubes[0]->getVertex(0) }, &planning);
    REQUIRE(plan);
    REQUIRE(plan->cubes.size() == 1);
    REQUIRE(plan->cubes[0].index == 0);
    REQUIRE(plan->cubes[0].cube == cubes[0]);
    REQUIRE(plan->vertices.size() == 4);
    REQUIRE(planning.vertexVisits == points.size() * 2);
    REQUIRE(planning.cubeVisits == cubes.size());
    REQUIRE(planning.cornerVisits == VertCube::numVerts);
    auto removal = MeshCubeRemoval::prepare(mesh, std::move(*plan));
    REQUIRE(removal);
    REQUIRE_FALSE(removal->applied());
    REQUIRE(mesh.getVerts() == points);
    REQUIRE(owners(mesh) == beforeOwners);
    MeshCubeRemoval::Counts applied;
    REQUIRE(removal->redo(mesh, &applied));
    REQUIRE(removal->isApplied(mesh));
    REQUIRE_FALSE(removal->redo(mesh));
    REQUIRE(mesh.getCubes() == std::vector<VertCube*> { cubes[1], cubes[2] });
    REQUIRE(mesh.getVerts() == std::vector<Vertex*>(points.begin() + 4, points.end()));
    for (int index = 0; index < 4; ++index) {
        REQUIRE(removal->vertices()[std::size_t(index)].vertex == points[std::size_t(index)]);
        REQUIRE(points[std::size_t(index)]->owners.contains(cubes[0]));
        REQUIRE(points[std::size_t(index + 4)]->owners.size() == 1);
        REQUIRE(points[std::size_t(index + 4)]->owners[0] == cubes[1]);
    }
    REQUIRE(applied.vertexVisits < points.size() * 3);
    requireOwned(mesh);

    SECTION("Undo and redo preserve identities without overwriting unrelated scalar values") {
        points.back()->values[Vertex::Amp] = 0.875f;
        REQUIRE(removal->undo(mesh));
        REQUIRE_FALSE(removal->undo(mesh));
        REQUIRE(mesh.getVerts() == points);
        REQUIRE(mesh.getCubes() == cubes);
        REQUIRE(owners(mesh) == beforeOwners);
        REQUIRE(points.back()->values[Vertex::Amp] == 0.875f);
        REQUIRE(removal->redo(mesh));
        requireOwned(mesh);
        removal.reset();
        requireOwned(mesh);
    }
    SECTION("Detached history can outlive destruction of the surviving source") {
        mesh.destroy();
        removal.reset();
        REQUIRE(mesh.getVerts().empty());
        REQUIRE(mesh.getCubes().empty());
    }
    SECTION("Applied undo history can be dropped after its objects return to the mesh") {
        REQUIRE(removal->undo(mesh));
        removal.reset();
        REQUIRE(mesh.getVerts() == points);
        REQUIRE(owners(mesh) == beforeOwners);
        requireOwned(mesh);
    }
    requireNoCopies(diagnostics);
}

TEST_CASE("Selected shared owners and free points remove each object once with stable survivors",
          "[mesh][cube-removal][selection]") {
    bool freeOnly = false;
    int unrelated {};
    SECTION("Both owners of a shared selected corner are removed") {}
    SECTION("A selected free point alone preserves every cube") { freeOnly = true; }
    SECTION("Unrelated cube storage increases scans but not the affected delta or owner work") { unrelated = 17; }
    OwningMesh mesh;
    const auto selectedCubes = joined(mesh, 2);
    if (unrelated != 0) {
        joined(mesh, unrelated);
    }
    const auto cubes = mesh.getCubes();
    auto* selectedFree = new Vertex(0.375f, 0.75f);
    auto* survivor = new Vertex(0.625f, 0.875f);
    mesh.addVertex(selectedFree);
    mesh.addVertex(survivor);
    const auto points = mesh.getVerts();
    const auto beforeOwners = owners(mesh);
    const auto diagnostics = MeshOperationDiagnostics::counts();
    std::vector<Vertex*> selection = freeOnly ? std::vector<Vertex*> { selectedFree }
            : std::vector<Vertex*> { selectedCubes[0]->getVertex(4), selectedFree, selectedCubes[0]->getVertex(4) };
    MeshCubeRemovalPlan::Counts planning;
    auto plan = MeshCubeRemovalPlan::selected(mesh, selection, &planning);
    REQUIRE(plan);
    REQUIRE(plan->cubes.size() == (freeOnly ? 0 : 2));
    REQUIRE(plan->vertices.size() == (freeOnly ? 1 : 13));
    REQUIRE(planning.vertexVisits == points.size() * 2);
    REQUIRE(planning.cubeVisits == cubes.size());
    REQUIRE(planning.cornerVisits == (freeOnly ? 0 : 16));
    REQUIRE(planning.ownerVisits == (freeOnly ? 0 : 18));
    auto removal = MeshCubeRemoval::prepare(mesh, std::move(*plan));
    REQUIRE(removal);
    MeshCubeRemoval::Counts applied;
    REQUIRE(removal->redo(mesh, &applied));
    REQUIRE(applied.ownerVisits == (freeOnly ? 0 : 16));
    REQUIRE(applied.cornerVisits == (freeOnly ? 0 : 16));
    if (freeOnly) {
        REQUIRE(mesh.getCubes() == cubes);
        REQUIRE(mesh.getVerts().size() == points.size() - 1);
    } else {
        REQUIRE(mesh.getCubes() == std::vector<VertCube*>(cubes.begin() + 2, cubes.end()));
        auto expected = std::vector<Vertex*>(points.begin() + 12, points.end());
        expected.erase(std::find(expected.begin(), expected.end(), selectedFree));
        REQUIRE(mesh.getVerts() == expected);
    }
    REQUIRE(removal->undo(mesh));
    REQUIRE(mesh.getVerts() == points);
    REQUIRE(mesh.getCubes() == cubes);
    REQUIRE(owners(mesh) == beforeOwners);
    REQUIRE(removal->redo(mesh));
    REQUIRE(removal->undo(mesh));
    REQUIRE(mesh.getVerts() == points);
    requireOwned(mesh);
    requireNoCopies(diagnostics);
}

TEST_CASE("Cube removal rejects retired membership and owner conflicts before changing storage",
          "[mesh][cube-removal][conflict]") {
    OwningMesh mesh;
    const auto cubes = joined(mesh);
    const auto points = mesh.getVerts();
    const auto beforeOwners = owners(mesh);
    auto plan = MeshCubeRemovalPlan::selected(mesh, { cubes[0]->getVertex(0) });
    REQUIRE(plan);
    auto removal = MeshCubeRemoval::prepare(mesh, *plan);
    REQUIRE(removal);
    SECTION("A callback replaces and frees all old objects without changing vector sizes") {
        {
            OwningMesh replacement;
            joined(replacement);
            mesh.getVerts().swap(replacement.getVerts());
            mesh.getCubes().swap(replacement.getCubes());
        }
        const auto replacementPoints = mesh.getVerts();
        const auto replacementCubes = mesh.getCubes();
        REQUIRE_FALSE(MeshCubeRemoval::prepare(mesh, std::move(*plan)));
        REQUIRE_FALSE(removal->redo(mesh));
        REQUIRE(mesh.getVerts() == replacementPoints);
        REQUIRE(mesh.getCubes() == replacementCubes);
        requireOwned(mesh);
    }
    SECTION("A shared owner-edge conflict rejects the entire initial removal") {
        points[4]->removeOwner(cubes[0]);
        const auto conflicted = owners(mesh);
        REQUIRE_FALSE(removal->redo(mesh));
        REQUIRE(mesh.getVerts() == points);
        REQUIRE(mesh.getCubes() == cubes);
        REQUIRE(owners(mesh) == conflicted);
        points[4]->owners.insert(0, cubes[0]);
        REQUIRE(removal->redo(mesh));
        REQUIRE(removal->undo(mesh));
        REQUIRE(owners(mesh) == beforeOwners);
    }
    SECTION("Inverse conflicts preserve the absent packet and every current live edge") {
        REQUIRE(removal->redo(mesh));
        const auto livePoints = mesh.getVerts();
        const auto liveCubes = mesh.getCubes();
        points[4]->addOwner(cubes[2]);
        const auto conflicted = owners(mesh);
        REQUIRE_FALSE(removal->undo(mesh));
        REQUIRE(mesh.getVerts() == livePoints);
        REQUIRE(mesh.getCubes() == liveCubes);
        REQUIRE(owners(mesh) == conflicted);
        points[4]->removeOwner(cubes[2]);
        // Internal links of exclusively detached objects are preflighted too.
        points[0]->owners.clear();
        REQUIRE_FALSE(removal->undo(mesh));
        points[0]->addOwner(cubes[0]);
        REQUIRE(removal->undo(mesh));
        REQUIRE(mesh.getVerts() == points);
        REQUIRE(owners(mesh) == beforeOwners);
        requireOwned(mesh);
    }
}

TEST_CASE("Removal retirement sees exact affected identities before storage and shared owners change",
          "[mesh][cube-removal][mesh-before-detaching]") {
    OwningMesh mesh;
    const auto cubes = joined(mesh);
    const auto points = mesh.getVerts();
    const auto beforeOwners = owners(mesh);
    auto plan = MeshCubeRemovalPlan::selected(mesh, { cubes[0]->getVertex(0) });
    REQUIRE(plan);
    auto removal = MeshCubeRemoval::prepare(mesh, std::move(*plan));
    REQUIRE(removal);
    std::size_t calls {};
    std::vector<VertCube*> detachedCubes;
    std::vector<Vertex*> detachedVertices;
    std::vector<VertCube*> observedCubes;
    std::vector<Vertex*> observedVertices;
    Owners observedOwners;
    const MeshBeforeDetaching beforeDetaching = [&](const auto& affectedCubes, const auto& affectedVertices) {
        ++calls;
        detachedCubes = affectedCubes;
        detachedVertices = affectedVertices;
        observedCubes = mesh.getCubes();
        observedVertices = mesh.getVerts();
        observedOwners = owners(mesh);
    };
    REQUIRE(removal->redo(mesh, nullptr, beforeDetaching));
    REQUIRE(calls == 1);
    REQUIRE(detachedCubes == std::vector<VertCube*> { cubes[0] });
    REQUIRE(detachedVertices == std::vector<Vertex*>(points.begin(), points.begin() + 4));
    REQUIRE(observedCubes == cubes);
    REQUIRE(observedVertices == points);
    REQUIRE(observedOwners == beforeOwners);
    REQUIRE(points[4]->owners == juce::Array<VertCube*> { cubes[1] });
    REQUIRE_FALSE(removal->redo(mesh, nullptr, beforeDetaching));
    REQUIRE(calls == 1);
    REQUIRE(removal->undo(mesh));
    REQUIRE(calls == 1);
    points[4]->removeOwner(cubes[0]);
    const auto conflictedOwners = owners(mesh);
    REQUIRE_FALSE(removal->redo(mesh, nullptr, beforeDetaching));
    REQUIRE(calls == 1);
    REQUIRE(mesh.getCubes() == cubes);
    REQUIRE(mesh.getVerts() == points);
    REQUIRE(owners(mesh) == conflictedOwners);
    points[4]->owners.insert(0, cubes[0]);
    REQUIRE(removal->redo(mesh, nullptr, beforeDetaching));
    REQUIRE(calls == 2);
    REQUIRE(observedOwners == beforeOwners);
}
