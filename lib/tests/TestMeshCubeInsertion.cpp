#include <algorithm>
#include <array>
#include <memory>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Intercept.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/MeshCubeInsertion.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Inter/MeshVertexMovement.h>

namespace {

struct OwningMesh : Mesh {
    ~OwningMesh() override { destroy(); }
};

VertCube* append(OwningMesh& mesh, float phase, float amplitude) {
    auto* cube = new VertCube(&mesh);
    MeshCubeConstruction::initialisePoint(*cube, { 0.f, 0.f, 0.f }, phase, amplitude);
    mesh.addCube(cube);
    return cube;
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
        for (int index = 0; index < int(VertCube::numVerts); ++index) {
            auto* vertex = cube->getVertex(index);
            REQUIRE(std::find(mesh.getVerts().begin(), mesh.getVerts().end(), vertex) != mesh.getVerts().end());
            REQUIRE(vertex->isOwnedBy(cube));
        }
    }
}

}

TEST_CASE("A cube insertion owns only its nine objects and replays their exact stable identities",
          "[mesh][cube-insertion][history]") {
    OwningMesh mesh;
    auto* first = append(mesh, 0.125f, 0.25f);
    auto* last = append(mesh, 0.75f, 0.5f);
    const auto originalVertices = mesh.getVerts();
    const auto originalCubes = mesh.getCubes();
    auto added = MeshCubeInsertion::allocate();
    auto* identity = added.cube.get();
    MeshCubeConstruction::initialisePoint(*identity, { 0.f, 0.f, 0.f }, 0.5f, 0.75f);
    const auto sorted = MeshCubeConstruction::insertionIndex(mesh, *identity, { 0.5f, 0.5f, 0.5f }, Vertex::Phase);
    REQUIRE(sorted == 1);
    const auto before = MeshOperationDiagnostics::counts();
    auto insertion = MeshCubeInsertion::insert(mesh, std::move(added), sorted);
    REQUIRE(insertion);
    REQUIRE(insertion->isApplied(mesh));
    REQUIRE(mesh.getCubes() == std::vector<VertCube*> { first, identity, last });
    REQUIRE(mesh.getVerts().size() == originalVertices.size() + VertCube::numVerts);
    std::array<Vertex*, VertCube::numVerts> identities;
    for (std::size_t index = 0; index < identities.size(); ++index) {
        identities[index] = identity->getVertex(int(index));
        REQUIRE(insertion->vertices()[index].index == originalVertices.size() + index);
        REQUIRE(insertion->vertices()[index].vertex == identities[index]);
        REQUIRE(mesh.getVerts()[originalVertices.size() + index] == identities[index]);
    }
    requireOwned(mesh);

    // A later coordinate action is undone independently before membership.
    const auto coordinate = VertexValueEdit::prepareAbsolute(*identities[3], Vertex::Amp, 0.875f, { 0.f, 1.f });
    REQUIRE(coordinate);
    REQUIRE(VertexValueEdit::apply(*identities[3], *coordinate));
    REQUIRE(VertexValueEdit::apply(*identities[3], coordinate->inverse()));
    REQUIRE(insertion->undo(mesh));
    REQUIRE_FALSE(insertion->applied());
    REQUIRE_FALSE(insertion->undo(mesh));
    REQUIRE(mesh.getVerts() == originalVertices);
    REQUIRE(mesh.getCubes() == originalCubes);
    for (auto* vertex : identities) {
        REQUIRE(vertex->isOwnedBy(identity));
    }
    REQUIRE(insertion->canRedo(mesh));
    REQUIRE(insertion->redo(mesh));
    REQUIRE_FALSE(insertion->redo(mesh));
    REQUIRE(VertexValueEdit::apply(*identities[3], *coordinate));
    REQUIRE(identity->getVertex(3) == identities[3]);
    REQUIRE(identities[3]->values[Vertex::Amp] == 0.875f);
    REQUIRE(insertion->isApplied(mesh));
    requireOwned(mesh);
    requireNoCopies(before);

    SECTION("Dropping applied history leaves the objects with the mesh") {
        insertion.reset();
        REQUIRE(mesh.getCubes()[1] == identity);
        requireOwned(mesh);
    }
    SECTION("Dropping redo history destroys only the detached addition") {
        REQUIRE(VertexValueEdit::apply(*identities[3], coordinate->inverse()));
        REQUIRE(insertion->undo(mesh));
        insertion.reset();
        REQUIRE(mesh.getVerts() == originalVertices);
        REQUIRE(mesh.getCubes() == originalCubes);
        requireOwned(mesh);
    }
    SECTION("Source destruction can precede applied history destruction") {
        mesh.destroy();
        insertion.reset();
        REQUIRE(mesh.getVerts().empty());
        REQUIRE(mesh.getCubes().empty());
    }
}

TEST_CASE("Cube membership owns the original phase normalization inverse atomically",
          "[mesh][cube-insertion][normalization]") {
    OwningMesh mesh;
    auto* original = append(mesh, 1.25f, 0.25f);
    const auto vertices = mesh.getVerts();
    const auto cubes = mesh.getCubes();
    auto added = MeshCubeInsertion::allocate();
    MeshCubeConstruction::initialisePoint(*added.cube, { 0.f, 0.f, 0.f }, 0.75f, 0.625f);
    auto normalization = MeshVertexMovement::normalizeLinePhases(mesh, true);
    REQUIRE(normalization.writes.size() == VertCube::numVerts);
    for (auto* vertex : vertices) {
        REQUIRE(vertex->values[Vertex::Phase] == 0.25f);
    }
    auto insertion = MeshCubeInsertion::insert(mesh, std::move(added), 1, std::move(normalization));
    REQUIRE(insertion);
    REQUIRE(original == mesh.getCubes().front());
    const auto diagnostics = MeshOperationDiagnostics::counts();

    SECTION("Rejection restores original fields and membership before releasing the candidate") {
        REQUIRE(insertion->undo(mesh));
        REQUIRE(mesh.getVerts() == vertices);
        REQUIRE(mesh.getCubes() == cubes);
        for (auto* vertex : vertices) {
            REQUIRE(vertex->values[Vertex::Phase] == 1.25f);
        }
        REQUIRE(insertion->redo(mesh));
        for (auto* vertex : vertices) {
            REQUIRE(vertex->values[Vertex::Phase] == 0.25f);
        }
        REQUIRE(insertion->undo(mesh));
        insertion.reset();
        REQUIRE(mesh.getVerts() == vertices);
        requireOwned(mesh);
    }
    SECTION("A conflicting field rejects the complete inverse without detaching anything") {
        vertices[2]->values[Vertex::Phase] = 0.375f;
        REQUIRE_FALSE(insertion->undo(mesh));
        REQUIRE(insertion->isApplied(mesh));
        for (std::size_t index = 0; index < vertices.size(); ++index) {
            REQUIRE(vertices[index]->values[Vertex::Phase] == (index == 2 ? 0.375f : 0.25f));
        }
        vertices[2]->values[Vertex::Phase] = 0.25f;
        REQUIRE(insertion->undo(mesh));
        REQUIRE(mesh.getVerts() == vertices);
        REQUIRE(mesh.getCubes() == cubes);
        for (auto* vertex : vertices) {
            REQUIRE(vertex->values[Vertex::Phase] == 1.25f);
        }
    }
    requireNoCopies(diagnostics);
}

TEST_CASE("Insertion retirement observes the exact live delta only after inverse admission succeeds",
          "[mesh][cube-insertion][mesh-before-detaching]") {
    OwningMesh mesh;
    auto* original = append(mesh, 1.25f, 0.5f);
    auto added = MeshCubeInsertion::allocate();
    auto* inserted = added.cube.get();
    MeshCubeConstruction::initialisePoint(*inserted, { 0.f, 0.f, 0.f }, 0.75f, 0.625f);
    auto normalization = MeshVertexMovement::normalizeLinePhases(mesh, true);
    auto insertion = MeshCubeInsertion::insert(mesh, std::move(added), 1, std::move(normalization));
    REQUIRE(insertion);
    const auto presentVertices = mesh.getVerts();
    const auto presentCubes = mesh.getCubes();
    std::size_t calls {};
    std::vector<VertCube*> detachedCubes;
    std::vector<Vertex*> detachedVertices;
    std::vector<VertCube*> observedCubes;
    std::vector<Vertex*> observedVertices;
    float restoredPhase {};
    const MeshBeforeDetaching beforeDetaching = [&](const auto& cubes, const auto& vertices) {
        ++calls;
        detachedCubes = cubes;
        detachedVertices = vertices;
        observedCubes = mesh.getCubes();
        observedVertices = mesh.getVerts();
        restoredPhase = original->getVertex(0)->values[Vertex::Phase];
    };
    original->getVertex(2)->values[Vertex::Phase] = 0.375f;
    REQUIRE_FALSE(insertion->undo(mesh, beforeDetaching));
    REQUIRE(calls == 0);
    REQUIRE(mesh.getVerts() == presentVertices);
    REQUIRE(mesh.getCubes() == presentCubes);
    original->getVertex(2)->values[Vertex::Phase] = 0.25f;
    REQUIRE(insertion->undo(mesh, beforeDetaching));
    REQUIRE(calls == 1);
    REQUIRE(detachedCubes == std::vector<VertCube*> { inserted });
    REQUIRE(detachedVertices == std::vector<Vertex*>(inserted->lineVerts, inserted->lineVerts + VertCube::numVerts));
    REQUIRE(observedCubes == presentCubes);
    REQUIRE(observedVertices == presentVertices);
    REQUIRE(restoredPhase == 1.25f);
    REQUIRE(mesh.getCubes() == std::vector<VertCube*> { original });
    REQUIRE_FALSE(insertion->undo(mesh, beforeDetaching));
    REQUIRE(calls == 1);
    REQUIRE(insertion->redo(mesh));
    REQUIRE(calls == 1);
    REQUIRE(insertion->undo(mesh, beforeDetaching));
    REQUIRE(calls == 2);
}

TEST_CASE("Point construction preserves dispatch span and default cube metadata",
          "[mesh][cube-insertion][construction]") {
    OwningMesh mesh;
    auto* first = append(mesh, 0.25f, 0.125f);
    auto* last = append(mesh, 0.75f, 0.875f);
    first->guideCurveChans[Vertex::Amp] = 3;
    first->guideCurveGains[Vertex::Amp] = 0.875f;
    const MorphPosition morph(0.5f, 0.5f, 0.5f);
    MorphPosition box(0.125f, 0.25f, 0.5f);
    box.timeDepth = 0.5f;
    box.redDepth = 0.25f;
    box.blueDepth = 0.125f;
    const std::vector<Intercept> intercepts { { 0.25f, 0.125f, first }, { 0.75f, 0.875f, last } };
    auto added = MeshCubeInsertion::allocate();
    const VertCube defaults;
    VertCube::ReductionData reduction {};
    std::size_t count = 2;
    float phase = 0.5f;
    bool is3D = false;
    SECTION("An empty outer view dispatches to the initial point recipe") { count = 0; }
    SECTION("A single outer intercept copies the first cube before spanning") { count = 1; }
    SECTION("Multiple outer intercepts interpolate from this view") {}
    SECTION("The original left extrapolation takes precedence over wrapping") { phase = 0.125f; }
    SECTION("Three dimensional span retains the caller's final reduction result") { is3D = true; }
    REQUIRE(MeshCubeConstruction::point(*added.cube, {
            mesh, intercepts, count, morph, box, phase, 0.625f, 0.375f, Vertex::Amp, true, is3D }, reduction));
    for (int index = 0; index < int(VertCube::numVerts); ++index) {
        const auto* vertex = added.cube->getVertex(index);
        REQUIRE(vertex->values[Vertex::Time] == (index >= 4 ? 0.625f : 0.125f));
        REQUIRE(vertex->values[Vertex::Red] == (index / 2 % 2 ? 0.5f : 0.25f));
        REQUIRE(vertex->values[Vertex::Blue] == (index % 2 ? 0.625f : 0.5f));
        REQUIRE(vertex->values[Vertex::Phase] == phase);
        REQUIRE(vertex->values[Vertex::Amp] == 0.625f);
        REQUIRE(vertex->values[Vertex::Curve] == 0.375f);
        REQUIRE(vertex->isOwnedBy(added.cube.get()));
    }
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        REQUIRE(added.cube->guideCurveChans[dimension] == defaults.guideCurveChans[dimension]);
        REQUIRE(added.cube->guideCurveGains[dimension] == defaults.guideCurveGains[dimension]);
    }
    if (is3D) {
        VertCube::ReductionData expected {};
        added.cube->getFinalIntercept(expected, { box.timeEnd(), box.redEnd(), box.blueEnd() });
        // Non-global upper limits retain the original half-open slice rule.
        REQUIRE_FALSE(reduction.pointOverlaps);
        REQUIRE(reduction.pointOverlaps == expected.pointOverlaps);
        REQUIRE(reduction.lineOverlaps == expected.lineOverlaps);
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            REQUIRE(reduction.v.values[dimension] == expected.v.values[dimension]);
        }
    }
}

TEST_CASE("Single-intercept construction retains its removed source without guessing another view",
          "[mesh][cube-insertion][construction][lifetime]") {
    OwningMesh mesh;
    auto retained = MeshCubeInsertion::allocate();
    MorphPosition sourceBox(0.f, 0.f, 0.f);
    sourceBox.timeDepth = 1.f;
    sourceBox.redDepth = 1.f;
    sourceBox.blueDepth = 1.f;
    MeshCubeConstruction::initialisePoint(*retained.cube, sourceBox, 0.25f, 0.125f);
    MeshCubeConstruction::finishPoint(*retained.cube, 0.125f);
    std::vector<Intercept> prepared { { 0.25f, 0.125f, retained.cube.get() } };
    auto added = MeshCubeInsertion::allocate();
    VertCube::ReductionData reduction;
    const MorphPosition morph(0.5f, 0.5f, 0.5f);
    float expectedCurve = 0.125f;
    bool is3D = false;
    bool accepted = true;
    SECTION("The retained prepared cube supplies the first replacement") {}
    SECTION("An existing live first cube keeps original precedence") {
        auto* first = append(mesh, 0.75f, 0.5f);
        MeshCubeConstruction::finishPoint(*first, 0.875f);
        expectedCurve = 0.875f;
    }
    SECTION("The opposite-view count cannot select this-view source implicitly") {
        is3D = true;
        accepted = false;
    }
    SECTION("An unavailable prepared source rejects the detached recipe") {
        prepared.clear();
        accepted = false;
    }
    const auto vertices = mesh.getVerts();
    const auto cubes = mesh.getCubes();
    REQUIRE(MeshCubeConstruction::point(*added.cube, { mesh, prepared, 1, morph, sourceBox,
            0.5f, 0.625f, -1.f, Vertex::Amp, true, is3D }, reduction) == accepted);
    REQUIRE(mesh.getVerts() == vertices);
    REQUIRE(mesh.getCubes() == cubes);
    if (accepted) {
        for (int index = 0; index < int(VertCube::numVerts); ++index) {
            const auto* point = added.cube->getVertex(index);
            REQUIRE(point->values[Vertex::Phase] == 0.5f);
            REQUIRE(point->values[Vertex::Amp] == 0.625f);
            REQUIRE(point->values[Vertex::Curve] == expectedCurve);
        }
    }
}

TEST_CASE("Retiring a cube invalidates only collider caches containing that cube",
          "[mesh][cube-insertion][collision][lifetime]") {
    OwningMesh mesh;
    auto* first = append(mesh, 0.25f, 0.5f);
    auto* second = append(mesh, 0.25f, 0.5f);
    auto unrelated = MeshCubeInsertion::allocate();
    CollisionDetector detector(nullptr, CollisionDetector::Time);
    detector.setCurrentSelection(&mesh, first);
    REQUIRE_FALSE(detector.validate());
    detector.retireCube(unrelated.cube.get());
    REQUIRE_FALSE(detector.validate());
    detector.retireCube(second);
    REQUIRE_FALSE(detector.validate());
    detector.retireCube(first);
    REQUIRE(detector.validate());
}
