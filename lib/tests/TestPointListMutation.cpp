#include <algorithm>
#include <array>
#include <cstring>
#include <memory>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/PointListMutation.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Mesh/VertexValueEdit.h>

namespace {

using Values = std::array<float, Vertex::numElements>;

struct OwningMesh : Mesh {
    ~OwningMesh() override { destroy(); }
};

void fill(OwningMesh& mesh, int count = 6) {
    for (int index = 0; index < count; ++index) {
        auto vertex = std::make_unique<Vertex>(0.8f - float(index % 6) * 0.1f, float(index % 5) * 0.2f);
        vertex->values[Vertex::Curve] = float(index % 3) * 0.25f;
        mesh.addVertex(vertex.release());
    }
}

std::vector<Values> values(const Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

void requireValues(const Mesh& mesh, const std::vector<Values>& expected) {
    REQUIRE(mesh.getVerts().size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            CAPTURE(index, dimension);
            REQUIRE(mesh.getVerts()[index]->values[dimension] == expected[index][dimension]);
        }
    }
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

TEST_CASE("Point insertion and coordinate actions compose exact separate undo redo without reordering",
          "[mesh][point-list-mutation][history]") {
    OwningMesh mesh;
    fill(mesh);
    const auto before = values(mesh);
    const auto original = mesh.getVerts();
    const auto diagnostics = MeshOperationDiagnostics::counts();
    auto vertex = std::make_unique<Vertex>(0.15f, 1.2f);
    vertex->values[Vertex::Curve] = 0.f;
    auto* identity = vertex.get();
    auto insertion = PointListMutation::prepareAppend(mesh, std::move(vertex));
    REQUIRE(insertion);
    REQUIRE(insertion->kind() == PointListMutation::Kind::Append);
    REQUIRE(insertion->affected().size() == 1);
    REQUIRE(insertion->affected().front().index == static_cast<int>(original.size()));
    REQUIRE(insertion->affected().front().vertex == identity);
    REQUIRE_FALSE(insertion->applied());
    REQUIRE_FALSE(insertion->isApplied(mesh));
    requireValues(mesh, before);
    REQUIRE(insertion->redo(mesh));
    REQUIRE(insertion->isApplied(mesh));
    REQUIRE_FALSE(insertion->redo(mesh));
    REQUIRE(mesh.getVerts().back() == identity);
    REQUIRE(std::equal(original.begin(), original.end(), mesh.getVerts().begin()));
    REQUIRE(identity->values[Vertex::Amp] == 1.2f);
    REQUIRE(identity->values[Vertex::Time] == 0.f);
    REQUIRE(identity->values[Vertex::Red] == 0.f);
    REQUIRE(identity->values[Vertex::Blue] == 0.f);
    REQUIRE(identity->values[Vertex::Curve] == 0.f);
    const auto phase = VertexValueEdit::prepareAbsolute(*identity, Vertex::Phase, 0.21f, { 0.f, 1.f });
    const auto amplitude = VertexValueEdit::prepareAbsolute(*identity, Vertex::Amp, 0.7f, { 0.f, 1.f });
    REQUIRE(phase);
    REQUIRE(amplitude);
    REQUIRE(VertexValueEdit::apply(*identity, *phase));
    REQUIRE(VertexValueEdit::apply(*identity, *amplitude));
    const auto edited = values(mesh);
    REQUIRE(VertexValueEdit::apply(*identity, amplitude->inverse()));
    REQUIRE(VertexValueEdit::apply(*identity, phase->inverse()));
    REQUIRE(insertion->undo(mesh));
    REQUIRE_FALSE(insertion->isApplied(mesh));
    REQUIRE_FALSE(insertion->undo(mesh));
    REQUIRE(mesh.getVerts() == original);
    requireValues(mesh, before);
    REQUIRE(identity->values[Vertex::Amp] == 1.2f);
    REQUIRE(insertion->redo(mesh));
    REQUIRE(mesh.getVerts().back() == identity);
    REQUIRE(VertexValueEdit::apply(*identity, *phase));
    REQUIRE(VertexValueEdit::apply(*identity, *amplitude));
    requireValues(mesh, edited);
    REQUIRE(insertion->isApplied(mesh));
    insertion.reset();
    requireValues(mesh, edited);
    REQUIRE(mesh.getVerts().back() == identity);
    requireNoCopies(diagnostics);
}

TEST_CASE("Point deletion preserves original removeVert ordering and restores affected identities",
          "[mesh][point-list-mutation][erase]") {
    std::vector<int> selectedIndices { 4, 1, 5 };
    SECTION("Noncontiguous points follow durable order rather than selection order") {}
    SECTION("A single survivor remains valid") { selectedIndices = { 5, 3, 0, 4, 1 }; }
    SECTION("Deleting every point restores the complete original order") { selectedIndices = { 5, 4, 3, 2, 1, 0 }; }
    OwningMesh mesh;
    OwningMesh original;
    fill(mesh);
    fill(original);
    const auto before = values(mesh);
    const auto pointers = mesh.getVerts();
    const auto originalPointers = original.getVerts();
    std::vector<Vertex*> selected;
    std::vector<std::unique_ptr<Vertex>> originalDetached;
    auto survivors = pointers;
    for (int index : selectedIndices) {
        selected.push_back(pointers[index]);
        REQUIRE(original.removeVert(originalPointers[index]));
        originalDetached.emplace_back(originalPointers[index]);
        survivors.erase(std::find(survivors.begin(), survivors.end(), pointers[index]));
    }
    const auto diagnostics = MeshOperationDiagnostics::counts();
    auto deletion = PointListMutation::prepareErase(mesh, selected);
    REQUIRE(deletion);
    REQUIRE(deletion->kind() == PointListMutation::Kind::Erase);
    REQUIRE(deletion->affected().size() == selected.size());
    int previous = -1;
    for (const auto& entry : deletion->affected()) {
        REQUIRE(entry.index > previous);
        REQUIRE(entry.vertex == pointers[entry.index]);
        previous = entry.index;
    }
    requireValues(mesh, before);
    REQUIRE(deletion->redo(mesh));
    REQUIRE(deletion->isApplied(mesh));
    REQUIRE(mesh.getVerts() == survivors);
    requireValues(mesh, values(original));
    REQUIRE(deletion->undo(mesh));
    REQUIRE_FALSE(deletion->applied());
    REQUIRE(mesh.getVerts() == pointers);
    requireValues(mesh, before);
    REQUIRE(deletion->redo(mesh));
    REQUIRE(mesh.getVerts() == survivors);
    REQUIRE(deletion->undo(mesh));
    deletion.reset();
    REQUIRE(mesh.getVerts() == pointers);
    requireValues(mesh, before);
    requireNoCopies(diagnostics);
}

TEST_CASE("Point mutation rejects conflicts atomically and admits only affected ownerless points",
          "[mesh][point-list-mutation][admission]") {
    OwningMesh mesh;
    fill(mesh);
    const auto pointers = mesh.getVerts();
    Vertex absent;
    REQUIRE_FALSE(PointListMutation::prepareErase(mesh, {}));
    REQUIRE_FALSE(PointListMutation::prepareErase(mesh, { pointers[1], pointers[1] }));
    REQUIRE_FALSE(PointListMutation::prepareErase(mesh, { &absent }));
    REQUIRE_FALSE(PointListMutation::prepareErase(mesh, { nullptr }));
    REQUIRE_FALSE(PointListMutation::prepareAppend(mesh, {}));
    auto deletion = PointListMutation::prepareErase(mesh, { pointers[3], pointers[1] });
    REQUIRE(deletion);
    std::swap(mesh.getVerts()[1], mesh.getVerts()[2]);
    const auto conflict = mesh.getVerts();
    REQUIRE_FALSE(deletion->redo(mesh));
    REQUIRE(mesh.getVerts() == conflict);
    REQUIRE_FALSE(deletion->applied());
    std::swap(mesh.getVerts()[1], mesh.getVerts()[2]);
    REQUIRE(deletion->redo(mesh));
    auto* unrelated = new Vertex(0.3f, 0.6f);
    mesh.addVertex(unrelated);
    const auto changedCount = mesh.getVerts();
    REQUIRE_FALSE(deletion->isApplied(mesh));
    REQUIRE_FALSE(deletion->undo(mesh));
    REQUIRE(mesh.getVerts() == changedCount);
    mesh.getVerts().pop_back();
    delete unrelated;
    REQUIRE(deletion->undo(mesh));
    VertCube owner;
    pointers[1]->addOwner(&owner);
    REQUIRE_FALSE(PointListMutation::prepareErase(mesh, { pointers[1] }));
    REQUIRE_FALSE(deletion->redo(mesh));
    auto insertion = PointListMutation::prepareAppend(mesh, std::make_unique<Vertex>(0.2f, 0.4f));
    REQUIRE(insertion);
    REQUIRE(insertion->redo(mesh));
    REQUIRE(insertion->undo(mesh));
    pointers[1]->removeOwner(&owner);
    REQUIRE(mesh.getVerts() == pointers);
    OwningMesh topology;
    topology.addCube(new VertCube(&topology));
    REQUIRE_FALSE(PointListMutation::prepareAppend(topology, std::make_unique<Vertex>()));
    REQUIRE_FALSE(PointListMutation::prepareErase(topology, { topology.getVerts().front() }));
}

TEST_CASE("Point deltas retain detached ownership independently of the mesh and unrelated point count",
          "[mesh][point-list-mutation][ownership][complexity]") {
    for (int unrelated : { 0, 2048 }) {
        CAPTURE(unrelated);
        std::optional<PointListMutation> detachedInsertion;
        std::optional<PointListMutation> detachedDeletion;
        Vertex* inserted {};
        Vertex* erased {};
        {
            OwningMesh mesh;
            fill(mesh, unrelated + 2);
            erased = mesh.getVerts()[1];
            const auto diagnostics = MeshOperationDiagnostics::counts();
            detachedInsertion = PointListMutation::prepareAppend(mesh, std::make_unique<Vertex>(0.13f, 0.71f));
            REQUIRE(detachedInsertion);
            inserted = detachedInsertion->affected().front().vertex;
            REQUIRE(detachedInsertion->affected().size() == 1);
            REQUIRE(detachedInsertion->redo(mesh));
            REQUIRE(detachedInsertion->undo(mesh));
            detachedDeletion = PointListMutation::prepareErase(mesh, { erased });
            REQUIRE(detachedDeletion);
            REQUIRE(detachedDeletion->affected().size() == 1);
            REQUIRE(detachedDeletion->redo(mesh));
            requireNoCopies(diagnostics);
        }
        REQUIRE(inserted->values[Vertex::Phase] == 0.13f);
        REQUIRE(inserted->values[Vertex::Amp] == 0.71f);
        REQUIRE(erased->values[Vertex::Phase] == 0.7f);
        REQUIRE(erased->values[Vertex::Amp] == 0.2f);
        detachedInsertion.reset();
        detachedDeletion.reset();
    }
}

TEST_CASE("Pencil replacement retains half-open boundaries and replays one owning ordered point delta",
          "[mesh][point-list-mutation][replace-range][history]") {
    OwningMesh mesh;
    fill(mesh);
    const std::array<float, 6> phases { 0.8f, 0.5f, 0.25f, 0.75f, 0.5f, 0.1f };
    for (std::size_t index = 0; index < phases.size(); ++index) {
        mesh.getVerts()[index]->values[Vertex::Phase] = phases[index];
    }
    const auto original = mesh.getVerts();
    auto originalValues = values(mesh);
    std::vector<std::unique_ptr<Vertex>> fitted;
    for (const auto& point : std::array<Values, 3> {
            Values { 0.f, 0.68f, 0.8f, 0.f, 0.f, 0.25f },
            Values { 0.f, 0.3f, 0.2f, 0.f, 0.f, 0.9f },
            Values { 0.f, 0.53f, 0.6f, 0.f, 0.f, 0.1f } }) {
        auto vertex = std::make_unique<Vertex>();
        std::memcpy(vertex->values, point.data(), sizeof(Values));
        fitted.push_back(std::move(vertex));
    }
    const std::vector<Vertex*> added { fitted[0].get(), fitted[1].get(), fitted[2].get() };
    const std::vector<Vertex*> expected { original[0], original[3], original[5], added[0], added[1], added[2] };
    const auto diagnostics = MeshOperationDiagnostics::counts();
    auto replacement = PointListMutation::prepareReplaceRange(mesh, 0.25f, 0.75f, std::move(fitted));
    REQUIRE(replacement);
    REQUIRE(replacement->kind() == PointListMutation::Kind::ReplaceRange);
    REQUIRE(replacement->affected().size() == 3);
    REQUIRE(replacement->affected()[0].index == 1);
    REQUIRE(replacement->affected()[1].index == 2);
    REQUIRE(replacement->affected()[2].index == 4);
    for (std::size_t index = 0; index < added.size(); ++index) {
        REQUIRE(replacement->inserted()[index].index == static_cast<int>(3 + index));
        REQUIRE(replacement->inserted()[index].vertex == added[index]);
    }
    REQUIRE(mesh.getVerts() == original);
    requireValues(mesh, originalValues);
    REQUIRE(replacement->redo(mesh));
    REQUIRE(mesh.getVerts() == expected);
    REQUIRE(mesh.getVerts()[1]->values[Vertex::Phase] == 0.75f);
    REQUIRE(added[0]->values[Vertex::Curve] == 0.25f);
    REQUIRE(added[1]->values[Vertex::Curve] == 0.9f);
    REQUIRE(added[2]->values[Vertex::Curve] == 0.1f);
    const auto unrelated = VertexValueEdit::prepareAbsolute(*original[0], Vertex::Amp, 0.91f, { 0.f, 1.f });
    REQUIRE(unrelated);
    REQUIRE(VertexValueEdit::apply(*original[0], *unrelated));
    originalValues[0][Vertex::Amp] = 0.91f;
    const auto fittedValues = values(mesh);
    for (int replay = 0; replay < 2; ++replay) {
        REQUIRE(replacement->canUndo(mesh));
        REQUIRE(replacement->undo(mesh));
        REQUIRE(mesh.getVerts() == original);
        requireValues(mesh, originalValues);
        REQUIRE(replacement->canRedo(mesh));
        REQUIRE(replacement->redo(mesh));
        REQUIRE(mesh.getVerts() == expected);
        requireValues(mesh, fittedValues);
    }
    REQUIRE(replacement->undo(mesh));
    REQUIRE(VertexValueEdit::apply(*original[0], unrelated->inverse()));
    REQUIRE(VertexValueEdit::apply(*original[0], *unrelated));
    requireValues(mesh, originalValues);
    requireNoCopies(diagnostics);
}

TEST_CASE("Pencil replacement rejects conflicts before writes and owns only absent points across storage retirement",
          "[mesh][point-list-mutation][replace-range][ownership][admission]") {
    auto fitted = [] {
        std::vector<std::unique_ptr<Vertex>> points;
        points.push_back(std::make_unique<Vertex>(0.32f, 0.4f));
        points.push_back(std::make_unique<Vertex>(0.63f, 0.7f));
        return points;
    };
    OwningMesh mesh;
    fill(mesh);
    const auto original = mesh.getVerts();
    const auto before = values(mesh);
    REQUIRE_FALSE(PointListMutation::prepareReplaceRange(mesh, 0.3f, 0.3f, fitted()));
    REQUIRE_FALSE(PointListMutation::prepareReplaceRange(mesh, 0.7f, 0.3f, fitted()));
    REQUIRE_FALSE(PointListMutation::prepareReplaceRange(mesh, 0.3f, 0.7f, {}));
    REQUIRE(mesh.getVerts() == original);
    requireValues(mesh, before);
    auto replacement = PointListMutation::prepareReplaceRange(mesh, 0.35f, 0.75f, fitted());
    REQUIRE(replacement);
    std::swap(mesh.getVerts()[1], mesh.getVerts()[0]);
    const auto conflict = mesh.getVerts();
    REQUIRE_FALSE(replacement->canRedo(mesh));
    REQUIRE_FALSE(replacement->redo(mesh));
    REQUIRE(mesh.getVerts() == conflict);
    std::swap(mesh.getVerts()[1], mesh.getVerts()[0]);
    REQUIRE(replacement->redo(mesh));
    const auto applied = mesh.getVerts();
    std::swap(mesh.getVerts().back(), mesh.getVerts().front());
    const auto inverseConflict = mesh.getVerts();
    REQUIRE_FALSE(replacement->canUndo(mesh));
    REQUIRE_FALSE(replacement->undo(mesh));
    REQUIRE(mesh.getVerts() == inverseConflict);
    std::swap(mesh.getVerts().back(), mesh.getVerts().front());
    REQUIRE(mesh.getVerts() == applied);
    REQUIRE(replacement->undo(mesh));
    REQUIRE(mesh.getVerts() == original);

    SECTION("No original point in the interval preserves the original append-only pencil outcome") {
        auto appendOnly = PointListMutation::prepareReplaceRange(mesh, 0.9f, 0.95f, fitted());
        REQUIRE(appendOnly);
        REQUIRE(appendOnly->affected().empty());
        REQUIRE(appendOnly->redo(mesh));
        REQUIRE(mesh.getVerts().size() == original.size() + 2);
        REQUIRE(std::equal(original.begin(), original.end(), mesh.getVerts().begin()));
        REQUIRE(appendOnly->undo(mesh));
        REQUIRE(mesh.getVerts() == original);
    }
    SECTION("A packet can outlive its original storage without adopting a same-sized replacement mesh") {
        std::optional<PointListMutation> retired;
        Vertex* detached {};
        std::size_t appliedCount {};
        {
            OwningMesh old;
            fill(old);
            retired = PointListMutation::prepareReplaceRange(old, 0.35f, 0.75f, fitted());
            REQUIRE(retired);
            detached = retired->affected().front().vertex;
            REQUIRE(retired->redo(old));
            appliedCount = old.getVerts().size();
        }
        REQUIRE(detached->values[Vertex::Phase] == 0.7f);
        OwningMesh successor;
        fill(successor, static_cast<int>(appliedCount));
        const auto successorPointers = successor.getVerts();
        const auto successorValues = values(successor);
        REQUIRE_FALSE(retired->canUndo(successor));
        REQUIRE_FALSE(retired->undo(successor));
        REQUIRE(successor.getVerts() == successorPointers);
        requireValues(successor, successorValues);
        retired.reset();
    }
}
