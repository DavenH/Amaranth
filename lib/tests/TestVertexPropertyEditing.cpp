#include <algorithm>
#include <array>
#include <cstring>
#include <limits>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "Curve/Mesh/CollisionDetector.h"
#include "Curve/Mesh/Mesh.h"
#include "Curve/Mesh/MeshOperationDiagnostics.h"
#include "Curve/Mesh/VertCube.h"
#include "Inter/MeshSelectionGeometry.h"
#include "Inter/PanelState.h"
#include "Inter/VertexPropertyEditing.h"
#include "Obj/MorphPosition.h"

namespace {

using Editing = VertexPropertyEditing;
using Values = Editing::Values;

Editing::Applicability applicability(int mask = 63) {
    Editing::Applicability result;
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        result[dimension] = (mask & (1 << dimension)) != 0;
    }
    return result;
}

// Frozen updateSliderValues arithmetic: ordered float products/additions and one
// subtraction for Phase > 1, not a normalized/wrapped mesh average.
Values originalSummary(const std::vector<Vertex*>& selected, bool wrapsPhase) {
    Values result {};
    if (selected.empty()) {
        return result;
    }
    float inverseSize = 1 / float(selected.size());
    for (auto* vertex : selected) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            if (dimension == Vertex::Phase && wrapsPhase) {
                float x = vertex->values[dimension];
                if (x > 1) {
                    x -= 1;
                }
                result[dimension] += x * inverseSize;
            } else {
                result[dimension] += vertex->values[dimension] * inverseSize;
            }
        }
    }
    return result;
}

struct ExpectedWrite {
    Vertex* vertex;
    float before;
    float after;
};

using Snapshot = std::vector<Values>;

Snapshot snapshot(const Mesh& mesh) {
    Snapshot result(mesh.getVerts().size());
    for (size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(float) * Vertex::numElements);
    }
    return result;
}

void requireMesh(const Mesh& mesh, const Snapshot& expected) {
    REQUIRE(mesh.getVerts().size() == expected.size());
    for (size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        REQUIRE(std::memcmp(mesh.getVerts()[index]->values, expected[index].data(), sizeof(float) * Vertex::numElements) == 0);
    }
}

// Independent finite callback arithmetic, including aliases and narrowing BEFORE
// clamping. Expected state is test-owned scalar storage, never a copied Mesh/Vertex.
std::vector<ExpectedWrite> originalOffset(
        const Mesh& mesh, Snapshot& values, const std::vector<VertexFrame>& targets,
        int dimension, double requested, float previous, juce::Range<float> limits) {
    std::vector<ExpectedWrite> writes;
    for (const auto& frame : targets) {
        const size_t index = (size_t) std::distance(mesh.getVerts().begin(),
                std::find(mesh.getVerts().begin(), mesh.getVerts().end(), frame.vert));
        float& value = values[index][dimension];
        const float before = value;
        value += requested - previous;
        if (value < limits.getStart()) {
            value = limits.getStart();
        } else if (value > limits.getEnd()) {
            value = limits.getEnd();
        }
        writes.push_back({ frame.vert, before, value });
    }
    return writes;
}

void requirePacket(const Editing::WritePacket& packet, int dimension, const std::vector<ExpectedWrite>& expected) {
    REQUIRE(packet.writes.size() == expected.size());
    for (size_t index = 0; index < expected.size(); ++index) {
        const auto& write = packet.writes[index];
        REQUIRE(write.vertex == expected[index].vertex);
        REQUIRE(write.delta.dimension == dimension);
        REQUIRE(std::memcmp(&write.delta.before, &expected[index].before, sizeof(float)) == 0);
        REQUIRE(std::memcmp(&write.delta.after, &expected[index].after, sizeof(float)) == 0);
    }
}

struct Fixture {
    Fixture() :
            mesh("VertexPropertyEditing")
        ,   collision(nullptr, CollisionDetector::Time) {
        fixed = addLine(0.25f, 0.75f);
        moving = addLine(0.85f, 1.95f);
    }

    ~Fixture() {
        mesh.destroy();
    }

    VertCube* addLine(float lowPhase, float highPhase) {
        auto* cube = new VertCube(&mesh);
        cube->initVerts(MorphPosition(0.f, 0.f, 0.f));
        for (int index = 0; index < (int) VertCube::numVerts; ++index) {
            const bool highTime = index >= 4;
            cube->lineVerts[index]->values[Vertex::Phase] = highTime ? highPhase : lowPhase;
            cube->lineVerts[index]->values[Vertex::Amp] = highTime ? 0.93f : 0.1f;
            cube->lineVerts[index]->values[Vertex::Curve] = index * 0.125f;
        }
        mesh.addCube(cube);
        return cube;
    }

    std::vector<VertexFrame> targets(const std::vector<Vertex*>& selected, int mask = 7) {
        const Dimensions dims(Vertex::Phase, Vertex::Amp, Vertex::Time, Vertex::Red, Vertex::Blue);
        const MeshSelectionGeometry::Links links { (mask & 4) != 0, (mask & 2) != 0, (mask & 1) != 0 };
        std::vector<VertexFrame> result;
        for (auto* start : selected) {
            for (auto* vertex : MeshSelectionGeometry::linkedTargets(moving, start, dims, links)) {
                result.emplace_back(vertex, Vertex2());
            }
        }
        return result;
    }

    Mesh mesh;
    CollisionDetector collision;
    VertCube* fixed {};
    VertCube* moving {};
};

}

TEST_CASE("Vertex property summaries preserve original six float values phase adjustment and selection order",
          "[vertex-property-editing][summary][legacy-parity]") {
    Fixture fixture;
    auto& vertices = fixture.mesh.getVerts();
    const float phases[] { -0.f, 0.137f, 1.f, 1.0000001f, 1.9999f, 2.75f, 0.9f, 1.2f };
    for (int index = 0; index < 8; ++index) {
        fixture.moving->lineVerts[index]->values[Vertex::Phase] = phases[index];
    }
    const std::vector<Vertex*> selections[] {
        {}, { vertices[8] }, { vertices[13] }, { vertices[8], vertices[12] },
        { vertices[15], vertices[8], vertices[11] },
        { vertices[8], vertices[9], vertices[9], vertices[15], vertices[10], vertices[12], vertices[11] }
    };
    const auto before = snapshot(fixture.mesh);
    Editing editing;
    for (const bool wrapsPhase : { false, true }) {
        for (int mask = 0; mask < 64; ++mask) {
            for (const auto& selected : selections) {
                CAPTURE(wrapsPhase, mask, selected.size());
                const auto flags = applicability(mask);
                const auto summary = editing.summarize(selected, flags, wrapsPhase);
                const auto expected = originalSummary(selected, wrapsPhase);
                REQUIRE(std::memcmp(summary.values.data(), expected.data(), sizeof(float) * Vertex::numElements) == 0);
                REQUIRE(summary.applicable == flags);
                REQUIRE(summary.empty == selected.empty());
                REQUIRE(summary.firstVertex == (selected.empty() ? nullptr : selected.front()));
            }
        }
    }
    requireMesh(fixture.mesh, before);
}

TEST_CASE("Vertex property offsets match original scalar callback rounding for every field and link combination",
          "[vertex-property-editing][legacy-parity][links][packet]") {
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        for (int links = 0; links < 8; ++links) {
            for (const bool wrapsPhase : { false, true }) {
                CAPTURE(dimension, links, wrapsPhase);
                Fixture fixture;
                fixture.collision.setEnabled(false);
                Editing editing;
                const std::vector<Vertex*> selected { fixture.moving->lineVerts[0], fixture.moving->lineVerts[4] };
                const auto targets = fixture.targets(selected, links);
                const auto summary = editing.summarize(selected, applicability(), wrapsPhase);
                float previous = originalSummary(selected, wrapsPhase)[dimension];
                REQUIRE(summary.values[dimension] == previous);
                const juce::Range<float> limits(0.f, dimension == Vertex::Phase ? 1.9999f : 1.f);
                const Editing::Context context { targets, &fixture.mesh, fixture.collision, limits };
                auto expected = snapshot(fixture.mesh);
                const double requests[] { juce::jlimit(0.0, 1.0, previous + 0.123456789),
                                          0.073456789, 1.0, 0.0, 0.537123456789 };
                for (const double requested : requests) {
                    const auto before = expected;
                    const auto writes = originalOffset(fixture.mesh, expected, targets, dimension, requested, previous, limits);
                    const auto result = editing.setValue(dimension, requested, context);
                    REQUIRE(result.accepted());
                    REQUIRE(result.controlValue == requested);
                    REQUIRE(result.refreshSelectedCube ==
                            (dimension == Vertex::Time || dimension == Vertex::Red || dimension == Vertex::Blue));
                    const bool changed = std::any_of(writes.begin(), writes.end(), [](const ExpectedWrite& write) {
                        return write.before != write.after;
                    });
                    REQUIRE(result.changedFields == (changed ? std::uint32_t(1) << dimension : 0));
                    requirePacket(result.packet, dimension, writes);
                    requireMesh(fixture.mesh, expected);
                    REQUIRE(result.packet.apply(Editing::Direction::Inverse));
                    requireMesh(fixture.mesh, before);
                    REQUIRE(result.packet.apply());
                    requireMesh(fixture.mesh, expected);
                    previous = (float) requested;
                }
            }
        }
    }
}

TEST_CASE("Vertex property phase rejection restores aliases exactly and retains the last float baseline",
          "[vertex-property-editing][collision][rollback][legacy-parity]") {
    for (const int selections : { 1, 2 }) {
        Fixture fixture;
        Editing editing;
        std::vector<Vertex*> selected { fixture.moving->lineVerts[4] };
        if (selections == 2) {
            selected.push_back(fixture.moving->lineVerts[0]);
        }
        const auto targets = fixture.targets(selected);
        const auto summary = editing.summarize(selected, applicability(), true);
        float previous = summary.values[Vertex::Phase];
        const Editing::Context context { targets, &fixture.mesh, fixture.collision, { 0.f, 1.9999f } };
        fixture.collision.setCurrentSelection(&fixture.mesh, targets);
        REQUIRE(fixture.collision.validate());
        auto expected = snapshot(fixture.mesh);

        for (int movement = 0; movement < 2; ++movement) {
            CAPTURE(selections, movement, previous);
            const auto rejected = editing.setValue(Vertex::Phase, previous - 0.9 / selections, context);
            REQUIRE(rejected.status == Editing::Status::Collision);
            REQUIRE(rejected.controlValue == (double) previous);
            REQUIRE(rejected.changedFields == 0);
            REQUIRE_FALSE(rejected.refreshSelectedCube);
            REQUIRE(rejected.packet.writes.empty());
            requireMesh(fixture.mesh, expected);
            REQUIRE(fixture.collision.validate());

            const double accepted = previous + 0.0123456789;
            const auto writes = originalOffset(fixture.mesh, expected, targets, Vertex::Phase, accepted, previous, context.limits);
            const auto result = editing.setValue(Vertex::Phase, accepted, context);
            REQUIRE(result.accepted());
            requirePacket(result.packet, Vertex::Phase, writes);
            requireMesh(fixture.mesh, expected);
            REQUIRE(fixture.collision.validate());
            previous = (float) accepted;
            REQUIRE((double) previous != accepted);
        }
    }
}

TEST_CASE("Vertex property invalid second targets restore the finite prefix without advancing the baseline",
          "[vertex-property-editing][validation][rollback]") {
    for (const float invalid : { std::numeric_limits<float>::quiet_NaN(),
            std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity() }) {
        Fixture fixture;
        fixture.collision.setEnabled(false);
        auto* first = fixture.moving->lineVerts[0];
        auto* second = fixture.moving->lineVerts[1];
        first->values[Vertex::Amp] = 0.937f;
        second->values[Vertex::Amp] = 0.137f;
        const std::vector<Vertex*> selected { first, second };
        const auto targets = fixture.targets(selected, 0);
        Editing editing;
        const auto summary = editing.summarize(selected, applicability(), true);
        const float previous = summary.values[Vertex::Amp];
        const Editing::Context context { targets, &fixture.mesh, fixture.collision, { 0.f, 1.f } };
        second->values[Vertex::Amp] = invalid;
        const auto invalidState = snapshot(fixture.mesh);
        const auto rejected = editing.setValue(Vertex::Amp, previous + 0.45, context);
        REQUIRE(rejected.status == Editing::Status::InvalidValue);
        REQUIRE(rejected.controlValue == (double) previous);
        REQUIRE(rejected.packet.writes.empty());
        REQUIRE(rejected.changedFields == 0);
        requireMesh(fixture.mesh, invalidState);

        second->values[Vertex::Amp] = 0.137f;
        auto expected = snapshot(fixture.mesh);
        const auto writes = originalOffset(fixture.mesh, expected, targets, Vertex::Amp, previous + 0.45, previous, context.limits);
        const auto accepted = editing.setValue(Vertex::Amp, previous + 0.45, context);
        REQUIRE(accepted.accepted());
        requirePacket(accepted.packet, Vertex::Amp, writes);
        requireMesh(fixture.mesh, expected);
    }
}

TEST_CASE("Vertex property applicability and invalid input preserve authored state and relative continuation",
          "[vertex-property-editing][applicability][validation]") {
    Fixture fixture;
    fixture.collision.setEnabled(false);
    const std::vector<Vertex*> selected { fixture.moving->lineVerts[0] };
    const auto targets = fixture.targets(selected, 0);
    for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
        Editing editing;
        const auto summary = editing.summarize(selected, applicability(0), true);
        const float previous = summary.values[dimension];
        const auto before = snapshot(fixture.mesh);
        const auto limits = juce::Range<float>(0.f, dimension == Vertex::Phase ? 1.9999f : 1.f);
        Editing::Context context { targets, &fixture.mesh, fixture.collision, limits, false };
        const auto disabled = editing.setValue(dimension, 0.7, context);
        REQUIRE(disabled.status == Editing::Status::NotApplicable);
        REQUIRE(disabled.controlValue == 0.7);
        REQUIRE(disabled.packet.writes.empty());
        requireMesh(fixture.mesh, before);

        context.applicable = true;
        for (const double invalid : { std::numeric_limits<double>::quiet_NaN(),
                std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity() }) {
            const auto rejected = editing.setValue(dimension, invalid, context);
            REQUIRE(rejected.status == Editing::Status::InvalidValue);
            REQUIRE(rejected.controlValue == (double) previous);
            requireMesh(fixture.mesh, before);
        }
        const auto empty = editing.summarize({}, applicability(), true);
        REQUIRE(empty.empty);
        REQUIRE(empty.values == Values {});
        context.limits = { std::numeric_limits<float>::quiet_NaN(), 1.f };
        const auto rejected = editing.setValue(dimension, 0.7, context);
        REQUIRE(rejected.status == Editing::Status::InvalidValue);
        REQUIRE(rejected.controlValue == (double) previous);
        requireMesh(fixture.mesh, before);
        context.limits = limits;
        auto expected = before;
        originalOffset(fixture.mesh, expected, targets, dimension, 0.7, previous, limits);
        REQUIRE(editing.setValue(dimension, 0.7, context).accepted());
        requireMesh(fixture.mesh, expected);
    }
}

TEST_CASE("Vertex property write packets preserve aliases and atomically reject stale forward or inverse writes",
          "[vertex-property-editing][packet][validation]") {
    Fixture fixture;
    fixture.collision.setEnabled(false);
    auto* first = fixture.moving->lineVerts[0];
    auto* second = fixture.moving->lineVerts[1];
    const std::vector<Vertex*> selected { first, second };
    const std::vector<VertexFrame> targets { { first, {} }, { second, {} }, { first, {} } };
    Editing editing;
    const auto summary = editing.summarize(selected, applicability(), true);
    const Editing::Context context { targets, &fixture.mesh, fixture.collision, { 0.f, 1.f } };
    const auto before = snapshot(fixture.mesh);
    const auto result = editing.setValue(Vertex::Amp, summary.values[Vertex::Amp] + 0.2, context);
    REQUIRE(result.accepted());
    REQUIRE(result.packet.writes.size() == 3);
    REQUIRE(result.packet.writes[0].vertex == result.packet.writes[2].vertex);
    const auto after = snapshot(fixture.mesh);

    second->values[Vertex::Amp] = 0.123f;
    const auto staleInverse = snapshot(fixture.mesh);
    REQUIRE_FALSE(result.packet.apply(Editing::Direction::Inverse));
    requireMesh(fixture.mesh, staleInverse);
    second->values[Vertex::Amp] = after[9][Vertex::Amp];
    REQUIRE(result.packet.apply(Editing::Direction::Inverse));
    requireMesh(fixture.mesh, before);

    second->values[Vertex::Amp] = 0.321f;
    const auto staleForward = snapshot(fixture.mesh);
    REQUIRE_FALSE(result.packet.apply());
    requireMesh(fixture.mesh, staleForward);
    second->values[Vertex::Amp] = before[9][Vertex::Amp];
    REQUIRE(result.packet.apply());
    requireMesh(fixture.mesh, after);
}

TEST_CASE("Vertex property feedback retains the original single selected vertex and single cube gate",
          "[vertex-property-editing][feedback]") {
    Fixture fixture;
    auto* vertex = fixture.moving->lineVerts[0];
    const auto single = Editing::selectedCube({ vertex }, { fixture.moving });
    REQUIRE(single.vertex == vertex);
    REQUIRE(single.cube == fixture.moving);
    const Editing::CubeFeedback cleared[] {
        Editing::selectedCube({}, { fixture.moving }),
        Editing::selectedCube({ vertex }, {}),
        Editing::selectedCube({ vertex, vertex }, { fixture.moving }),
        Editing::selectedCube({ vertex }, { fixture.fixed, fixture.moving })
    };
    for (const auto& feedback : cleared) {
        REQUIRE(feedback.vertex == nullptr);
        REQUIRE(feedback.cube == nullptr);
    }
}

TEST_CASE("Vertex property editing and packets copy only scalar writes as unrelated mesh data grows",
          "[vertex-property-editing][complexity]") {
    if (!MeshOperationDiagnostics::enabled()) {
        SKIP("Enable AMARANTH_ENABLE_MESH_DIAGNOSTICS for deterministic copy/serialization proof");
    }
    const auto* messageManager = juce::MessageManager::getInstanceWithoutCreating();
    for (const int unrelated : { 0, 1024 }) {
        Fixture fixture;
        fixture.collision.setEnabled(false);
        for (int index = 0; index < unrelated; ++index) {
            fixture.mesh.addVertex(new Vertex());
        }
        auto* vertex = fixture.moving->lineVerts[0];
        const std::vector<Vertex*> selected { vertex };
        const std::vector<VertexFrame> targets { { vertex, {} }, { vertex, {} } };
        Editing editing;
        const Editing::Context context { targets, &fixture.mesh, fixture.collision, { 0.f, 1.f } };
        MeshOperationDiagnostics::reset();
        editing.summarize(selected, applicability(), true);
        for (const double value : { 0.23, 0.87, 0.17 }) {
            const auto result = editing.setValue(Vertex::Amp, value, context);
            REQUIRE(result.accepted());
            REQUIRE(result.packet.writes.size() == targets.size());
            REQUIRE(result.packet.apply(Editing::Direction::Inverse));
            REQUIRE(result.packet.apply());
        }
        const auto counts = MeshOperationDiagnostics::counts();
        CAPTURE(unrelated);
        REQUIRE(counts.deepMeshCopies == 0);
        REQUIRE(counts.vertexCopies == 0);
        REQUIRE(counts.ownerEntriesCopied == 0);
        REQUIRE(counts.jsonWrites == 0);
        REQUIRE(counts.xmlWrites == 0);
        REQUIRE(juce::MessageManager::getInstanceWithoutCreating() == messageManager);
    }
}
