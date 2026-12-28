#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/VertCube.h>
#include <Curve/Mesh/VertexCoordinateChange.h>

TEST_CASE("Sparse coordinate inverses compose ordered aliases and reject a conflicting endpoint atomically",
          "[coordinate-change][vertex-value][inverse]") {
    Vertex first(0.25f, 0.5f);
    Vertex second(0.75f, 0.125f);
    VertCube owner;
    first.addOwner(&owner);
    second.addOwner(&owner);
    const auto before = MeshOperationDiagnostics::counts();
    VertexCoordinateChange change;
    VertexCoordinateChange::Counts work;
    const VertexValueBatch initial {{
        { &first, { Vertex::Phase, 0.25f, 0.375f } },
        { &first, { Vertex::Phase, 0.375f, 0.5f } },
        { &first, { Vertex::Amp, 0.5f, 0.625f } },
        { &second, { Vertex::Curve, 0.f, 1.f } },
        { &second, { Vertex::Amp, 0.125f, 0.25f } }
    }};
    REQUIRE(initial.apply());
    REQUIRE(change.adoptApplied(initial, &work));
    const VertexValueBatch movement {{
        { &first, { Vertex::Phase, 0.5f, 0.625f } },
        { &first, { Vertex::Amp, 0.625f, 0.75f } },
        { &second, { Vertex::Amp, 0.25f, 0.375f } }
    }};
    REQUIRE(movement.apply());
    REQUIRE(change.adoptApplied(movement, &work));
    REQUIRE(change.pointCount() == 2);
    REQUIRE(change.entries()[0].vertex == &first);
    REQUIRE(change.entries()[1].vertex == &second);
    REQUIRE(work.preparations == 2);
    REQUIRE(work.writes == 8);
    REQUIRE(change.apply(VertexValueBatch::Direction::Inverse, &work));
    REQUIRE(first.values[Vertex::Phase] == 0.25f);
    REQUIRE(first.values[Vertex::Amp] == 0.5f);
    REQUIRE(second.values[Vertex::Amp] == 0.125f);
    REQUIRE(second.values[Vertex::Curve] == 0.f);
    REQUIRE(change.apply(VertexValueBatch::Direction::Forward, &work));
    const auto writes = work.writes;
    second.values[Vertex::Amp] = 0.875f;
    REQUIRE_FALSE(change.apply(VertexValueBatch::Direction::Inverse, &work));
    REQUIRE(first.values[Vertex::Phase] == 0.625f);
    REQUIRE(first.values[Vertex::Amp] == 0.75f);
    REQUIRE(second.values[Vertex::Curve] == 1.f);
    REQUIRE(second.values[Vertex::Amp] == 0.875f);
    REQUIRE(work.writes == writes);
    REQUIRE(first.owners.size() == 1);
    REQUIRE(second.owners.size() == 1);
    REQUIRE(first.owners[0] == &owner);
    REQUIRE(second.owners[0] == &owner);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.vertexCopies == before.vertexCopies);
    REQUIRE(after.ownerEntriesCopied == before.ownerEntriesCopied);
    REQUIRE(after.deepMeshCopies == before.deepMeshCopies);
    REQUIRE(after.jsonWrites == before.jsonWrites);
    REQUIRE(after.xmlWrites == before.xmlWrites);
}

TEST_CASE("Coordinate history field masks retain secondary Curve writes without making Curve-only C1 rows",
          "[coordinate-change][vertex-value][inverse]") {
    Vertex vertex(0.25f, 0.5f);
    VertexCoordinateChange change;
    const VertexValueBatch curve {{ { &vertex, { Vertex::Curve, 0.f, 1.f } } }};
    REQUIRE(curve.apply());
    REQUIRE(change.adoptApplied(curve));
    constexpr auto coordinates = (1u << (Vertex::Blue + 1)) - 1;
    REQUIRE(change.changed());
    REQUIRE_FALSE(change.changed(coordinates));
    const VertexValueBatch coordinate {{ { &vertex, { Vertex::Amp, 0.5f, 0.75f } } }};
    REQUIRE(coordinate.apply());
    REQUIRE(change.adoptApplied(coordinate));
    REQUIRE(change.changed(coordinates));
    REQUIRE(change.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(vertex.values[Vertex::Curve] == 0.f);
    REQUIRE(vertex.values[Vertex::Amp] == 0.5f);
    REQUIRE(change.apply(VertexValueBatch::Direction::Forward));
    REQUIRE(vertex.values[Vertex::Curve] == 1.f);
    REQUIRE(vertex.values[Vertex::Amp] == 0.75f);
}
