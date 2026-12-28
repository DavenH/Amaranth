#include <algorithm>
#include <array>
#include <memory>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/MeshCubeReplacement.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Inter/HiddenPencilCreate.h>

namespace {

struct OwningMesh : Mesh {
    ~OwningMesh() override { destroy(); }
};

using Values = std::vector<std::array<float, Vertex::numElements>>;

struct DetachWitness {
    std::vector<VertCube*> cubes;
    std::vector<Vertex*> vertices;
    std::vector<VertCube*> liveCubes;
    std::vector<Vertex*> liveVertices;
};

void requireDetached(const DetachWitness& witness, VertCube* cube) {
    REQUIRE(witness.cubes == std::vector<VertCube*> { cube });
    REQUIRE(witness.vertices == std::vector<Vertex*>(cube->lineVerts, cube->lineVerts + VertCube::numVerts));
    REQUIRE(std::find(witness.liveCubes.begin(), witness.liveCubes.end(), cube) != witness.liveCubes.end());
    for (auto* vertex : witness.vertices) {
        REQUIRE(std::find(witness.liveVertices.begin(), witness.liveVertices.end(), vertex) != witness.liveVertices.end());
    }
}

Values values(const Mesh& mesh) {
    Values result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::copy_n(mesh.getVerts()[index]->values, Vertex::numElements, result[index].begin());
    }
    return result;
}

MeshCubeInsertion::OwnedCube point(float phase) {
    auto cube = MeshCubeInsertion::allocate();
    MeshCubeConstruction::initialisePoint(*cube.cube, { 0.f, 0.f, 0.f }, phase, 0.5f);
    MeshCubeConstruction::finishPoint(*cube.cube, 0.25f);
    return cube;
}

VertCube* append(Mesh& mesh, float phase) {
    auto insertion = MeshCubeInsertion::insert(mesh, point(phase), mesh.getCubes().size());
    REQUIRE(insertion);
    return insertion->cube();
}

VertCube* share(Mesh& mesh, VertCube& source) {
    auto cube = std::make_unique<VertCube>();
    for (int index = 0; index < int(VertCube::numVerts); ++index) {
        REQUIRE(cube->setVertex(source.getVertex(index), index));
        source.getVertex(index)->addOwner(cube.get());
    }
    auto* result = cube.get();
    mesh.addCube(cube.release());
    return result;
}

VertCube* appendNormalized(Mesh& mesh, MeshCubeReplacement& replacement, float phase) {
    const std::vector<Intercept> intercepts;
    auto insertion = MeshPointCreation::apply(mesh, { mesh, intercepts, 0,
            { 0.5f, 0.5f, 0.5f }, { 0.f, 0.f, 0.f }, phase, 0.5f, 0.25f,
            Vertex::Amp, true, false }, { 0.5f, 0.5f, 0.5f }, Vertex::Phase,
            MeshPointCreation::Order::Append);
    REQUIRE(insertion);
    auto* result = insertion->cube();
    REQUIRE(replacement.appendApplied(mesh, std::move(*insertion)));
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

}

TEST_CASE("Fitted range removal retains original sole-owner eligibility and skips unnecessary point scans",
          "[mesh][cube-replacement][range]") {
    bool shared = false;
    SECTION("Sole-owner points are captured in their original storage order") {}
    SECTION("Two removed owners leave their shared points as free storage") { shared = true; }
    OwningMesh mesh;
    auto* first = append(mesh, 0.25f);
    auto* duplicate = shared ? share(mesh, *first) : nullptr;
    auto* upper = append(mesh, 0.75f);
    const auto beforePoints = mesh.getVerts();
    const auto beforeCubes = mesh.getCubes();
    VertCube::ReductionData reduction {};
    MeshCubeRemovalPlan::Counts work;
    auto plan = MeshCubeRemovalPlan::range(mesh, { 0.25f, 0.75f }, { 0.5f, 0.5f, 0.5f },
            Vertex::Phase, reduction, &work);
    REQUIRE(plan);
    REQUIRE(plan->cubes.size() == (shared ? 2 : 1));
    REQUIRE(plan->cubes[0].cube == first);
    if (shared) {
        REQUIRE(plan->cubes[1].cube == duplicate);
    }
    REQUIRE(plan->vertices.size() == (shared ? 0 : 8));
    REQUIRE(work.cubeVisits == beforeCubes.size());
    REQUIRE(work.cornerVisits == (shared ? 16 : 8));
    REQUIRE(work.ownerVisits == work.cornerVisits);
    REQUIRE(work.vertexVisits == (shared ? 0 : beforePoints.size()));
    for (std::size_t index = 0; index < plan->vertices.size(); ++index) {
        REQUIRE(plan->vertices[index].index == index);
        REQUIRE(plan->vertices[index].vertex == first->getVertex(int(index)));
    }
    VertCube::ReductionData expected {};
    upper->getFinalIntercept(expected, { 0.5f, 0.5f, 0.5f });
    REQUIRE(reduction.pointOverlaps == expected.pointOverlaps);
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        REQUIRE(reduction.v.values[dimension] == expected.v.values[dimension]);
    }
    for (int index = 0; index < 32; ++index) {
        mesh.addVertex(new Vertex(0.5f, 0.5f));
    }
    MeshCubeRemovalPlan::Counts enlarged;
    auto larger = MeshCubeRemovalPlan::range(mesh, { 0.25f, 0.75f }, { 0.5f, 0.5f, 0.5f },
            Vertex::Phase, reduction, &enlarged);
    REQUIRE(larger);
    REQUIRE(enlarged.cubeVisits == work.cubeVisits);
    REQUIRE(enlarged.cornerVisits == work.cornerVisits);
    REQUIRE(enlarged.ownerVisits == work.ownerVisits);
    REQUIRE(enlarged.vertexVisits == (shared ? 0 : mesh.getVerts().size()));
    MeshCubeRemovalPlan::Counts noHit;
    REQUIRE_FALSE(MeshCubeRemovalPlan::range(mesh, { 0.75f, 0.75f }, { 0.5f, 0.5f, 0.5f },
            Vertex::Phase, reduction, &noHit));
    REQUIRE(noHit.vertexVisits == 0);
    REQUIRE(noHit.cornerVisits == 0);
    auto removal = MeshCubeRemoval::prepare(mesh, std::move(*larger));
    REQUIRE(removal);
    REQUIRE(removal->redo(mesh));
    REQUIRE(mesh.getCubes() == std::vector<VertCube*> { upper });
    if (shared) {
        for (auto* vertex : first->lineVerts) {
            REQUIRE(vertex->owners.isEmpty());
            REQUIRE(std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex) != mesh.getVerts().end());
        }
    }
    REQUIRE(removal->undo(mesh));
    REQUIRE(mesh.getCubes() == beforeCubes);
    REQUIRE(std::equal(beforePoints.begin(), beforePoints.end(), mesh.getVerts().begin()));
}

TEST_CASE("Fitted replacement replays ordered normalization stages and restores a conflicting prefix atomically",
          "[mesh][cube-replacement][history][mesh-before-detaching]") {
    OwningMesh mesh;
    auto* removed = append(mesh, 0.25f);
    auto* survivor = append(mesh, 1.25f);
    const auto beforePoints = mesh.getVerts();
    const auto beforeCubes = mesh.getCubes();
    const auto beforeValues = values(mesh);
    VertCube::ReductionData reduction {};
    auto plan = MeshCubeRemovalPlan::range(mesh, { 0.2f, 0.3f }, { 0.5f, 0.5f, 0.5f },
            Vertex::Phase, reduction);
    REQUIRE(plan);
    auto removal = MeshCubeRemoval::prepare(mesh, std::move(*plan));
    REQUIRE(removal);
    std::vector<DetachWitness> witnesses;
    const MeshBeforeDetaching beforeDetaching = [&](const auto& cubes, const auto& vertices) {
        witnesses.push_back({ cubes, vertices, mesh.getCubes(), mesh.getVerts() });
    };
    auto replacement = MeshCubeReplacement::begin(mesh, std::move(removal), beforeDetaching);
    REQUIRE(replacement);
    REQUIRE(witnesses.size() == 1);
    requireDetached(witnesses[0], removed);
    REQUIRE(witnesses[0].liveCubes == beforeCubes);
    REQUIRE(witnesses[0].liveVertices == beforePoints);
    auto* first = appendNormalized(mesh, *replacement, 1.5f);
    auto* second = appendNormalized(mesh, *replacement, 0.75f);
    REQUIRE(replacement->beforeCubeCount() == 2);
    REQUIRE(replacement->afterCubeCount() == 3);
    REQUIRE(replacement->insertions().size() == 2);
    REQUIRE(replacement->isApplied(mesh));
    REQUIRE(survivor->getVertex(0)->values[Vertex::Phase] == 0.25f);
    REQUIRE(first->getVertex(0)->values[Vertex::Phase] == 0.5f);
    const auto afterPoints = mesh.getVerts();
    const auto afterCubes = mesh.getCubes();
    const auto afterValues = values(mesh);
    const auto diagnostics = MeshOperationDiagnostics::counts();
    witnesses.clear();

    SECTION("Two undo-redo rounds retain exact identities ordering and values") {
        for (int replay = 0; replay < 2; ++replay) {
            REQUIRE(replacement->undo(mesh, beforeDetaching));
            REQUIRE(witnesses.size() == 2);
            requireDetached(witnesses[0], second);
            requireDetached(witnesses[1], first);
            REQUIRE_FALSE(replacement->undo(mesh, beforeDetaching));
            REQUIRE(witnesses.size() == 2);
            REQUIRE(mesh.getVerts() == beforePoints);
            REQUIRE(mesh.getCubes() == beforeCubes);
            REQUIRE(values(mesh) == beforeValues);
            REQUIRE(replacement->redo(mesh, beforeDetaching));
            REQUIRE(witnesses.size() == 3);
            requireDetached(witnesses[2], removed);
            REQUIRE_FALSE(replacement->redo(mesh, beforeDetaching));
            REQUIRE(witnesses.size() == 3);
            REQUIRE(mesh.getVerts() == afterPoints);
            REQUIRE(mesh.getCubes() == afterCubes);
            REQUIRE(values(mesh) == afterValues);
            witnesses.clear();
        }
    }
    SECTION("An early inverse conflict reapplies the already-undone later insertion") {
        survivor->getVertex(3)->values[Vertex::Phase] = 0.375f;
        const auto conflicted = values(mesh);
        REQUIRE_FALSE(replacement->undo(mesh, beforeDetaching));
        REQUIRE(witnesses.size() == 1);
        requireDetached(witnesses[0], second);
        REQUIRE(witnesses[0].liveCubes == afterCubes);
        REQUIRE(witnesses[0].liveVertices == afterPoints);
        REQUIRE(mesh.getVerts() == afterPoints);
        REQUIRE(mesh.getCubes() == afterCubes);
        REQUIRE(values(mesh) == conflicted);
        REQUIRE(first->getVertex(0)->values[Vertex::Phase] == 0.5f);
        survivor->getVertex(3)->values[Vertex::Phase] = 0.25f;
        witnesses.clear();
        REQUIRE(replacement->undo(mesh, beforeDetaching));
        REQUIRE(witnesses.size() == 2);
        requireDetached(witnesses[0], second);
        requireDetached(witnesses[1], first);
        REQUIRE(values(mesh) == beforeValues);
    }
    SECTION("A later redo conflict reverses removal and the completed insertion prefix") {
        REQUIRE(replacement->undo(mesh, beforeDetaching));
        witnesses.clear();
        first->getVertex(3)->values[Vertex::Phase] = 1.625f;
        REQUIRE_FALSE(replacement->redo(mesh, beforeDetaching));
        REQUIRE(witnesses.size() == 2);
        requireDetached(witnesses[0], removed);
        requireDetached(witnesses[1], first);
        REQUIRE(witnesses[0].liveCubes == beforeCubes);
        REQUIRE(witnesses[0].liveVertices == beforePoints);
        REQUIRE(witnesses[1].liveCubes == std::vector<VertCube*> { survivor, first });
        REQUIRE(mesh.getVerts() == beforePoints);
        REQUIRE(mesh.getCubes() == beforeCubes);
        REQUIRE(values(mesh) == beforeValues);
        REQUIRE(first->getVertex(3)->values[Vertex::Phase] == 1.625f);
        first->getVertex(3)->values[Vertex::Phase] = 1.5f;
        witnesses.clear();
        REQUIRE(replacement->redo(mesh, beforeDetaching));
        REQUIRE(witnesses.size() == 1);
        requireDetached(witnesses[0], removed);
        REQUIRE(values(mesh) == afterValues);
    }
    SECTION("Rejected non-tail append leaves its insertion owned by the caller") {
        auto insertion = MeshCubeInsertion::insert(mesh, point(0.875f), 0);
        REQUIRE(insertion);
        auto* identity = insertion->cube();
        REQUIRE_FALSE(replacement->appendApplied(mesh, std::move(*insertion)));
        REQUIRE(insertion->cube() == identity);
        REQUIRE(insertion->isApplied(mesh));
        REQUIRE(insertion->undo(mesh));
        REQUIRE(replacement->isApplied(mesh));
        REQUIRE(mesh.getCubes().back() == second);
        REQUIRE(witnesses.empty());
    }
    requireNoCopies(diagnostics);
}

TEST_CASE("Append-only fitted replacement owns detached redo objects without retaining its source",
          "[mesh][cube-replacement][lifetime]") {
    OwningMesh mesh;
    auto replacement = MeshCubeReplacement::begin(mesh);
    REQUIRE(replacement);
    REQUIRE_FALSE(replacement->removed());
    auto* first = appendNormalized(mesh, *replacement, 0.25f);
    auto* second = appendNormalized(mesh, *replacement, 0.75f);
    const auto points = mesh.getVerts();
    REQUIRE(replacement->isApplied(mesh));
    REQUIRE(replacement->beforeCubeCount() == 0);
    REQUIRE(replacement->afterCubeCount() == 2);
    REQUIRE(replacement->undo(mesh));
    REQUIRE(mesh.getVerts().empty());
    REQUIRE(mesh.getCubes().empty());
    REQUIRE(replacement->redo(mesh));
    REQUIRE(mesh.getVerts() == points);
    REQUIRE(mesh.getCubes() == std::vector<VertCube*> { first, second });
    SECTION("Redo history releases only its absent objects") {
        REQUIRE(replacement->undo(mesh));
        replacement.reset();
        REQUIRE(mesh.getVerts().empty());
        REQUIRE(mesh.getCubes().empty());
    }
    SECTION("Applied history can be destroyed after source storage") {
        mesh.destroy();
        replacement.reset();
        REQUIRE(mesh.getVerts().empty());
        REQUIRE(mesh.getCubes().empty());
    }
}

TEST_CASE("Hidden fitted creation retains removed interpolation sources and exact membership inverses",
          "[mesh][cube-replacement][construction]") {
    OwningMesh mesh;
    auto* source = append(mesh, 0.25f);
    const auto beforeCubes = mesh.getCubes();
    const auto beforeVertices = mesh.getVerts();
    const auto beforeValues = values(mesh);
    const auto diagnostics = MeshOperationDiagnostics::counts();
    const std::vector<Intercept> fitted { { 0.2f, 0.375f, nullptr, 0.625f },
                                         { 0.3f, 0.75f, nullptr, 0.875f } };
    const std::vector<Intercept> prepared { { 0.25f, 0.5f, source } };
    const HiddenPencilCreate::Context context { fitted, prepared,
            { 0.5f, 0.5f, 0.5f }, { 0.f, 0.f, 0.f },
            { Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue }, true };
    MeshCubeRemoval::Counts work;
    auto command = HiddenPencilCreate::prepare(mesh, context, &work);
    REQUIRE(command);
    REQUIRE(command->removed());
    REQUIRE(command->removed()->cubes().front().cube == source);
    REQUIRE(mesh.getCubes() == beforeCubes);
    REQUIRE(mesh.getVerts() == beforeVertices);
    std::size_t visits = 0;
    auto replacement = command->apply(mesh, context, {}, {}, &visits);
    REQUIRE(replacement);
    // Construction preserves the original copied-corner recipe. Each host
    // canonicalizes reciprocal owners after accepting the quiet storage write.
    mesh.validate();
    const auto replayDiagnostics = MeshOperationDiagnostics::counts();
    REQUIRE(replayDiagnostics.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(replayDiagnostics.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(replayDiagnostics.xmlWrites == diagnostics.xmlWrites);
    REQUIRE(visits == 1);
    REQUIRE(replacement->isApplied(mesh));
    REQUIRE(replacement->beforeVertexCount() == beforeVertices.size());
    REQUIRE(replacement->afterVertexCount() == 2 * VertCube::numVerts);
    for (std::size_t index = 0; index < fitted.size(); ++index) {
        auto* cube = mesh.getCubes()[index];
        for (const auto* vertex : cube->lineVerts) {
            REQUIRE(vertex->values[Vertex::Phase] == fitted[index].x);
            REQUIRE(vertex->values[Vertex::Amp] == fitted[index].y);
            REQUIRE(vertex->values[Vertex::Curve] == fitted[index].shp);
            REQUIRE(vertex->getNumOwners() == 1);
            REQUIRE(vertex->isOwnedBy(cube));
        }
    }
    const auto afterCubes = mesh.getCubes();
    const auto afterVertices = mesh.getVerts();
    const auto afterValues = values(mesh);
    REQUIRE_FALSE(command->apply(mesh, context));
    REQUIRE(replacement->canUndo(mesh));
    REQUIRE(replacement->undo(mesh));
    REQUIRE(mesh.getCubes() == beforeCubes);
    REQUIRE(mesh.getVerts() == beforeVertices);
    REQUIRE(values(mesh) == beforeValues);
    REQUIRE(replacement->canRedo(mesh));
    REQUIRE(replacement->redo(mesh));
    REQUIRE(mesh.getCubes() == afterCubes);
    REQUIRE(mesh.getVerts() == afterVertices);
    REQUIRE(values(mesh) == afterValues);
    requireNoCopies(replayDiagnostics);
}
