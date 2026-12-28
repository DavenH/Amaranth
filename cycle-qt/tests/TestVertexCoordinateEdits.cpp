#include <memory>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>
#include <Util/ScopedFunction.h>

#include "../src/domain/AmplitudeEdits.h"
#include "../src/domain/VertexCoordinateEdits.h"

TEST_CASE("A two-coordinate gesture replays as one checked inverse without partially restoring a conflicting vertex",
          "[cycle-qt][coordinate-history]") {
    using CycleQt::SessionHistory;
    using CycleQt::VertexCoordinateEdits;
    Vertex point(0.25f, 0.5f);
    SessionHistory history;
    VertexCoordinateEdits edits(history);
    const VertexCoordinateEdits::Target target { [&] { return &point; }, 0, 0 };

    REQUIRE(edits.begin(target, { Vertex::Phase, Vertex::Amp }));
    REQUIRE(edits.update({ { Vertex::Phase, 0.25f, 0.375f }, { Vertex::Amp, 0.5f, 0.625f } }));
    REQUIRE(edits.update({ { Vertex::Phase, 0.375f, 0.5f }, { Vertex::Amp, 0.625f, 0.75f } }));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 1);
    REQUIRE(history.modified());
    REQUIRE(history.undo());
    REQUIRE(point.values[Vertex::Phase] == 0.25f);
    REQUIRE(point.values[Vertex::Amp] == 0.5f);
    REQUIRE_FALSE(history.modified());
    REQUIRE_FALSE(history.canUndo());
    REQUIRE(history.redo());
    REQUIRE(point.values[Vertex::Phase] == 0.5f);
    REQUIRE(point.values[Vertex::Amp] == 0.75f);

    // An external edit conflicts with one coordinate. Neither dimension may
    // change when the captured inverse can no longer apply atomically.
    point.values[Vertex::Amp] = 0.875f;
    const auto work = edits.operationCounts();
    REQUIRE_FALSE(history.undo());
    REQUIRE(point.values[Vertex::Phase] == 0.5f);
    REQUIRE(point.values[Vertex::Amp] == 0.875f);
    REQUIRE(edits.operationCounts().writes == work.writes);
    REQUIRE(history.modified());
}

TEST_CASE("A checked coordinate group composes two moves cancels net zero and replays one atomic action",
          "[cycle-qt][coordinate-history][batch]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    Vertex first(0.125f, 0.25f);
    Vertex second(0.5f, 0.75f);
    CycleQt::SessionHistory history;
    Edits edits(history);
    const std::vector<Edits::Binding> bindings {
        { { [&] { return &first; }, 2, 0 }, { Vertex::Phase, Vertex::Amp } },
        { { [&] { return &second; }, 2, 1 }, { Vertex::Phase, Vertex::Amp } }
    };
    const Edits::Movement move1 {
        { { Vertex::Phase, 0.125f, 0.25f }, { Vertex::Amp, 0.25f, 0.375f } },
        { { Vertex::Phase, 0.5f, 0.625f }, { Vertex::Amp, 0.75f, 0.875f } }
    };
    const Edits::Movement move2 {
        { { Vertex::Phase, 0.25f, 0.375f }, { Vertex::Amp, 0.375f, 0.5f } },
        { { Vertex::Phase, 0.625f, 0.75f }, { Vertex::Amp, 0.875f, 1.f } }
    };
    REQUIRE(edits.beginBatch(bindings));
    REQUIRE(edits.updateBatch(move1));
    const auto firstMove = edits.operationCounts();
    second.values[Vertex::Amp] = 0.9375f;
    REQUIRE_FALSE(edits.updateBatch(move2));
    REQUIRE(first.values[Vertex::Phase] == 0.25f);
    REQUIRE(first.values[Vertex::Amp] == 0.375f);
    REQUIRE(second.values[Vertex::Phase] == 0.625f);
    REQUIRE(second.values[Vertex::Amp] == 0.9375f);
    REQUIRE(edits.operationCounts().writes == firstMove.writes);
    second.values[Vertex::Amp] = 0.875f;
    REQUIRE(edits.updateBatch(move2));
    REQUIRE(edits.cancel());
    REQUIRE(first.values[Vertex::Phase] == 0.125f);
    REQUIRE(first.values[Vertex::Amp] == 0.25f);
    REQUIRE(second.values[Vertex::Phase] == 0.5f);
    REQUIRE(second.values[Vertex::Amp] == 0.75f);
    REQUIRE_FALSE(history.modified());
    REQUIRE_FALSE(history.canUndo());

    REQUIRE(edits.beginBatch(bindings));
    REQUIRE(edits.updateBatch(move1));
    REQUIRE(edits.updateBatch({
        { { Vertex::Phase, 0.25f, 0.125f }, { Vertex::Amp, 0.375f, 0.25f } },
        { { Vertex::Phase, 0.625f, 0.5f }, { Vertex::Amp, 0.875f, 0.75f } }
    }));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 0);
    REQUIRE_FALSE(history.modified());

    REQUIRE(edits.beginBatch(bindings));
    REQUIRE(edits.updateBatch(move1));
    REQUIRE(edits.updateBatch(move2));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 1);
    REQUIRE(history.undo());
    REQUIRE(first.values[Vertex::Phase] == 0.125f);
    REQUIRE(first.values[Vertex::Amp] == 0.25f);
    REQUIRE(second.values[Vertex::Phase] == 0.5f);
    REQUIRE(second.values[Vertex::Amp] == 0.75f);
    const auto replayed = edits.takeReplayedTarget();
    REQUIRE(replayed.has_value());
    REQUIRE(replayed->layer == 2);
    REQUIRE(replayed->resolve() == &first);
    REQUIRE_FALSE(edits.takeReplayedTarget().has_value());
    REQUIRE(history.redo());
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE(first.values[Vertex::Amp] == 0.5f);
    REQUIRE(second.values[Vertex::Phase] == 0.75f);
    REQUIRE(second.values[Vertex::Amp] == 1.f);
    second.values[Vertex::Amp] = 0.875f;
    const auto beforeConflict = edits.operationCounts();
    REQUIRE_FALSE(history.undo());
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE(first.values[Vertex::Amp] == 0.5f);
    REQUIRE(second.values[Vertex::Phase] == 0.75f);
    REQUIRE(second.values[Vertex::Amp] == 0.875f);
    REQUIRE(edits.operationCounts().writes == beforeConflict.writes);
    REQUIRE(history.modified());
}

TEST_CASE("A retired coordinate-group member consumes the whole obsolete action and preserves scalar history",
          "[cycle-qt][coordinate-history][batch][target-lifetime]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    Vertex first(0.125f, 0.25f);
    auto second = std::make_unique<Vertex>(0.5f, 0.75f);
    Vertex unrelated(0.f, 0.5f);
    CycleQt::SessionHistory history;
    CycleQt::AmplitudeEdits amplitude(history);
    Edits edits(history);
    REQUIRE(amplitude.begin({ [&] { return &unrelated; }, 4, 0 }));
    REQUIRE(amplitude.update(0.75f));
    REQUIRE(amplitude.commit());
    const MeshLibrary::LayerTarget captured { 11, 29, 2, 2 };
    const Edits::Binding firstBinding { { [&] { return &first; }, 2, 0, true, captured },
                                        { Vertex::Phase, Vertex::Amp } };
    REQUIRE_FALSE(edits.beginBatch({ firstBinding, firstBinding }));
    REQUIRE(history.canUndo());
    REQUIRE(edits.beginBatch({ firstBinding,
        { { [&] { return second.get(); }, 2, 1, true, captured }, { Vertex::Phase, Vertex::Amp } }
    }));
    REQUIRE(edits.updateBatch({
        { { Vertex::Phase, 0.125f, 0.25f }, { Vertex::Amp, 0.25f, 0.375f } },
        { { Vertex::Phase, 0.5f, 0.625f }, { Vertex::Amp, 0.75f, 0.875f } }
    }));
    REQUIRE(edits.updateBatch({
        { { Vertex::Phase, 0.25f, 0.375f }, { Vertex::Amp, 0.375f, 0.5f } },
        { { Vertex::Phase, 0.625f, 0.75f }, { Vertex::Amp, 0.875f, 1.f } }
    }));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 2);
    const auto beforeRetirement = edits.operationCounts();
    second.reset();
    REQUIRE(history.undo());
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE(first.values[Vertex::Amp] == 0.5f);
    REQUIRE(edits.operationCounts().writes == beforeRetirement.writes);
    REQUIRE_FALSE(edits.takeReplayedTarget().has_value());
    REQUIRE(history.canUndo());
    REQUIRE(history.undo());
    REQUIRE(unrelated.values[Vertex::Amp] == 0.5f);
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE(first.values[Vertex::Amp] == 0.5f);
}

TEST_CASE("Coordinate-group history touches only its captured points as unrelated mesh and history grow",
          "[cycle-qt][coordinate-history][batch][complexity]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    std::optional<Edits::Counts> simple;
    std::optional<std::size_t> simpleLookups;
    for (int unrelatedCount : { 0, 4096 }) {
        CAPTURE(unrelatedCount);
        Mesh mesh;
        ScopedLambda cleanup([] {}, [&] { mesh.destroy(); });
        mesh.addVertex(new Vertex(0.125f, 0.25f));
        mesh.addVertex(new Vertex(0.5f, 0.75f));
        for (int index = 0; index < unrelatedCount; ++index) {
            mesh.addVertex(new Vertex(0.5f, 0.5f));
        }
        Vertex historyPoint(0.f, 0.5f);
        CycleQt::SessionHistory history;
        CycleQt::AmplitudeEdits amplitude(history);
        Edits edits(history);
        for (int index = 0; index < (unrelatedCount == 0 ? 0 : 64); ++index) {
            REQUIRE(amplitude.begin({ [&] { return &historyPoint; }, 4, 0 }));
            REQUIRE(amplitude.update(index % 2 == 0 ? 0.75f : 0.25f));
            REQUIRE(amplitude.commit());
        }
        const auto entries = history.operationCounts().entries;
        std::size_t lookups {};
        std::vector<Edits::Binding> bindings;
        for (int index = 0; index < 2; ++index) {
            auto* expected = mesh.getVerts()[static_cast<std::size_t>(index)];
            bindings.push_back({ { [&, expected, index]() -> Vertex* {
                ++lookups;
                return mesh.getVerts()[static_cast<std::size_t>(index)] == expected ? expected : nullptr;
            }, 2, index }, { Vertex::Phase, Vertex::Amp } });
        }
        const auto domain = MeshOperationDiagnostics::counts();
        REQUIRE(edits.beginBatch(std::move(bindings)));
        REQUIRE(edits.updateBatch({
            { { Vertex::Phase, 0.125f, 0.25f }, { Vertex::Amp, 0.25f, 0.375f } },
            { { Vertex::Phase, 0.5f, 0.625f }, { Vertex::Amp, 0.75f, 0.875f } }
        }));
        REQUIRE(edits.updateBatch({
            { { Vertex::Phase, 0.25f, 0.375f }, { Vertex::Amp, 0.375f, 0.5f } },
            { { Vertex::Phase, 0.625f, 0.75f }, { Vertex::Amp, 0.875f, 1.f } }
        }));
        REQUIRE(edits.commit());
        REQUIRE(history.operationCounts().entries == entries + 1);
        REQUIRE(history.undo());
        REQUIRE(history.redo());
        REQUIRE(mesh.getVerts()[0]->values[Vertex::Phase] == 0.375f);
        REQUIRE(mesh.getVerts()[0]->values[Vertex::Amp] == 0.5f);
        REQUIRE(mesh.getVerts()[1]->values[Vertex::Phase] == 0.75f);
        REQUIRE(mesh.getVerts()[1]->values[Vertex::Amp] == 1.f);
        REQUIRE(edits.operationCounts().preparations == 2);
        REQUIRE(edits.operationCounts().writes == 16);
        if (!simple) {
            simple = edits.operationCounts();
            simpleLookups = lookups;
        } else {
            REQUIRE(edits.operationCounts().preparations == simple->preparations);
            REQUIRE(edits.operationCounts().writes == simple->writes);
            REQUIRE(lookups == *simpleLookups);
        }
        const auto after = MeshOperationDiagnostics::counts();
        REQUIRE(after.deepMeshCopies == domain.deepMeshCopies);
        REQUIRE(after.vertexCopies == domain.vertexCopies);
        REQUIRE(after.ownerEntriesCopied == domain.ownerEntriesCopied);
        REQUIRE(after.jsonWrites == domain.jsonWrites);
        REQUIRE(after.xmlWrites == domain.xmlWrites);
    }
}

TEST_CASE("Applied coordinate packets compose alias refinement and newly normalized targets into one inverse",
          "[cycle-qt][coordinate-history][applied-packet]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    Vertex first(0.125f, 0.25f);
    Vertex second(1.25f, 0.75f);
    CycleQt::SessionHistory history;
    Edits edits(history);
    const auto domain = MeshOperationDiagnostics::counts();
    std::size_t captures = 0;
    const auto capture = [&](Vertex* point) -> Edits::Target {
        ++captures;
        if (point == &first) {
            return { [&] { return &first; }, 2, 0 };
        }
        if (point == &second) {
            return { [&] { return &second; }, 2, 1 };
        }
        return {};
    };
    REQUIRE(edits.begin({ [&] { return &first; }, 2, 0 }, { Vertex::Phase }));
    REQUIRE(edits.update({ { Vertex::Phase, 0.125f, 0.25f } }));
    VertexValueBatch applied;
    applied.writes = {
        { &first, { Vertex::Phase, 0.25f, 1.25f } },
        { &first, { Vertex::Amp, 0.25f, 0.5f } },
        { &first, { Vertex::Phase, 1.25f, 1.125f } },
        { &second, { Vertex::Phase, 1.25f, 0.25f } },
        { &first, { Vertex::Phase, 1.125f, 0.125f } },
        { &second, { Vertex::Phase, 0.25f, 0.5f } },
        { &second, { Vertex::Phase, 0.5f, 0.25f } }
    };
    REQUIRE(applied.apply());
    REQUIRE(edits.adoptApplied(applied, capture));
    REQUIRE(captures == 1);
    VertexValueBatch successor;
    successor.writes = {
        { &first, { Vertex::Amp, 0.5f, 0.625f } },
        { &second, { Vertex::Phase, 0.25f, 0.375f } },
        { &first, { Vertex::Amp, 0.625f, 0.75f } }
    };
    REQUIRE(successor.apply());
    REQUIRE(edits.adoptApplied(successor, capture));
    REQUIRE(captures == 1);
    REQUIRE(edits.operationCounts().preparations == 3);
    REQUIRE(edits.operationCounts().writes == 11);
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 1);
    REQUIRE(history.undo());
    REQUIRE(first.values[Vertex::Phase] == 0.125f);
    REQUIRE(first.values[Vertex::Amp] == 0.25f);
    REQUIRE(second.values[Vertex::Phase] == 1.25f);
    REQUIRE_FALSE(history.modified());
    REQUIRE(history.redo());
    REQUIRE(first.values[Vertex::Phase] == 0.125f);
    REQUIRE(first.values[Vertex::Amp] == 0.75f);
    REQUIRE(second.values[Vertex::Phase] == 0.375f);
    REQUIRE(edits.operationCounts().writes == 15);

    history.clear();
    const auto entries = history.operationCounts().entries;
    REQUIRE(edits.beginBatch({}));
    REQUIRE(edits.adoptApplied({}, {}));
    VertexValueBatch netZero;
    netZero.writes = {
        { &first, { Vertex::Amp, 0.75f, 0.875f } },
        { &first, { Vertex::Amp, 0.875f, 0.75f } }
    };
    REQUIRE(netZero.apply());
    REQUIRE(edits.adoptApplied(netZero, capture));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == entries);
    REQUIRE_FALSE(history.modified());
    REQUIRE_FALSE(history.canUndo());
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == domain.deepMeshCopies);
    REQUIRE(after.vertexCopies == domain.vertexCopies);
    REQUIRE(after.ownerEntriesCopied == domain.ownerEntriesCopied);
    REQUIRE(after.jsonWrites == domain.jsonWrites);
    REQUIRE(after.xmlWrites == domain.xmlWrites);
}

TEST_CASE("Rejected applied packet adoption leaves the captured gesture intact for caller rollback",
          "[cycle-qt][coordinate-history][applied-packet][atomicity]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    Vertex first(0.125f, 0.25f);
    Vertex second(0.5f, 0.75f);
    CycleQt::SessionHistory history;
    Edits edits(history);
    REQUIRE(edits.begin({ [&] { return &first; }, 2, 0 }, { Vertex::Phase }));
    REQUIRE(edits.update({ { Vertex::Phase, 0.125f, 0.25f } }));
    VertexValueBatch applied;
    applied.writes = {
        { &first, { Vertex::Phase, 0.25f, 0.375f } },
        { &second, { Vertex::Amp, 0.75f, 0.875f } }
    };
    REQUIRE(applied.apply());
    auto proposed = applied;
    int layer = 2;
    bool skipRetired = false;
    Vertex* checked = &second;
    float livePhase = 0.375f;
    SECTION("Different layer") { layer = 3; }
    SECTION("Different retired-replay policy") { skipRetired = true; }
    SECTION("Different checked point identity") { checked = &first; }
    SECTION("Discontinuous alias packet") {
        proposed.writes.insert(proposed.writes.begin() + 1, { &first, { Vertex::Phase, 0.5f, 0.625f } });
    }
    SECTION("Unrecorded current final value") {
        livePhase = 0.5f;
        first.values[Vertex::Phase] = livePhase;
    }
    const auto work = edits.operationCounts();
    std::size_t captures = 0;
    REQUIRE_FALSE(edits.adoptApplied(proposed, [&](Vertex* point) -> Edits::Target {
        ++captures;
        REQUIRE(point == &second);
        return { [&] { return checked; }, layer, 1, skipRetired };
    }));
    REQUIRE(captures <= 1);
    REQUIRE(edits.active());
    REQUIRE(edits.operationCounts().preparations == work.preparations);
    REQUIRE(edits.operationCounts().writes == work.writes);
    REQUIRE(first.values[Vertex::Phase] == livePhase);
    REQUIRE(second.values[Vertex::Amp] == 0.875f);
    first.values[Vertex::Phase] = 0.375f;
    REQUIRE(applied.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(edits.cancel());
    REQUIRE(first.values[Vertex::Phase] == 0.125f);
    REQUIRE(second.values[Vertex::Amp] == 0.75f);
    REQUIRE_FALSE(history.modified());
    REQUIRE_FALSE(history.canUndo());
}

TEST_CASE("Retired normalized endpoints consume only the obsolete applied action and retain unrelated scalar history",
          "[cycle-qt][coordinate-history][applied-packet][target-lifetime]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    Vertex first(0.125f, 0.25f);
    auto second = std::make_unique<Vertex>(1.25f, 0.75f);
    Vertex unrelated(0.f, 0.5f);
    CycleQt::SessionHistory history;
    CycleQt::AmplitudeEdits amplitude(history);
    Edits edits(history);
    REQUIRE(amplitude.begin({ [&] { return &unrelated; }, 4, 0 }));
    REQUIRE(amplitude.update(0.75f));
    REQUIRE(amplitude.commit());
    REQUIRE(edits.beginBatch({}));
    VertexValueBatch applied;
    applied.writes = {
        { &first, { Vertex::Phase, 0.125f, 0.375f } },
        { second.get(), { Vertex::Phase, 1.25f, 0.25f } }
    };
    REQUIRE(applied.apply());
    auto* expected = second.get();
    REQUIRE(edits.adoptApplied(applied, [&](Vertex* point) -> Edits::Target {
        if (point == &first) {
            return { [&] { return &first; }, 2, 0, true };
        }
        return { [&, expected] { return second.get() == expected ? expected : nullptr; }, 2, 1, true };
    }));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 2);
    const auto writes = edits.operationCounts().writes;
    second.reset();
    REQUIRE(history.undo());
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE(edits.operationCounts().writes == writes);
    REQUIRE_FALSE(edits.takeReplayedTarget());
    REQUIRE(history.undo());
    REQUIRE(unrelated.values[Vertex::Amp] == 0.5f);
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE_FALSE(history.canUndo());
}

TEST_CASE("Captured coordinate bindings reject mixed storage before adoption and survive inverse replay",
          "[cycle-qt][coordinate-history][applied-packet][captured-binding]") {
    using Edits = CycleQt::VertexCoordinateEdits;
    Vertex first(0.125f, 0.25f);
    Vertex second(0.5f, 0.75f);
    CycleQt::SessionHistory history;
    Edits edits(history);
    const MeshLibrary::LayerTarget captured { 17, 41, 1, 2 };
    std::optional<MeshLibrary::LayerTarget> firstBinding = captured;
    std::optional<MeshLibrary::LayerTarget> otherBinding = captured;
    SECTION("Different group with the same numeric layer") { otherBinding->group = 2; }
    SECTION("Different storage slot") { ++otherBinding->slot; }
    SECTION("Different document generation") { ++otherBinding->generation; }
    SECTION("Captured action cannot acquire a legacy target") { otherBinding.reset(); }
    SECTION("Legacy action cannot acquire a captured target") { firstBinding.reset(); }
    const Edits::Target firstTarget { [&] { return &first; }, 2, 0, true, firstBinding };
    const Edits::Target otherTarget { [&] { return &second; }, 2, 1, true, otherBinding };
    REQUIRE_FALSE(edits.beginBatch({ { firstTarget, { Vertex::Phase } }, { otherTarget, { Vertex::Amp } } }));
    REQUIRE_FALSE(history.active());
    REQUIRE(edits.begin(firstTarget, { Vertex::Phase }));
    REQUIRE(edits.update({ { Vertex::Phase, 0.125f, 0.25f } }));

    VertexValueBatch applied;
    applied.writes = {
        { &first, { Vertex::Phase, 0.25f, 0.375f } },
        { &second, { Vertex::Amp, 0.75f, 0.875f } }
    };
    REQUIRE(applied.apply());
    const auto work = edits.operationCounts();
    REQUIRE_FALSE(edits.adoptApplied(applied, [&](Vertex* point) {
        REQUIRE(point == &second);
        return otherTarget;
    }));
    REQUIRE(edits.active());
    REQUIRE(edits.operationCounts().writes == work.writes);
    REQUIRE(edits.operationCounts().preparations == work.preparations);
    REQUIRE(first.values[Vertex::Phase] == 0.375f);
    REQUIRE(second.values[Vertex::Amp] == 0.875f);
    REQUIRE(applied.apply(VertexValueBatch::Direction::Inverse));
    REQUIRE(first.values[Vertex::Phase] == 0.25f);
    REQUIRE(second.values[Vertex::Amp] == 0.75f);

    const auto checked = [&](Vertex* point) -> Edits::Target {
        REQUIRE(point == &second);
        return { [&] { return &second; }, 2, 1, true, firstBinding };
    };
    REQUIRE(applied.apply());
    REQUIRE(edits.adoptApplied(applied, checked));
    VertexValueBatch next;
    next.writes = {
        { &first, { Vertex::Phase, 0.375f, 0.5f } },
        { &second, { Vertex::Amp, 0.875f, 1.f } }
    };
    REQUIRE(next.apply());
    REQUIRE(edits.adoptApplied(next, checked));
    REQUIRE(edits.commit());
    REQUIRE(history.operationCounts().entries == 1);
    REQUIRE(history.undo());
    REQUIRE(first.values[Vertex::Phase] == 0.125f);
    REQUIRE(second.values[Vertex::Amp] == 0.75f);
    REQUIRE_FALSE(history.modified());
    const auto replayed = edits.takeReplayedTarget();
    REQUIRE(replayed.has_value());
    REQUIRE(replayed->resolve() == &first);
    REQUIRE(replayed->binding.has_value() == firstBinding.has_value());
    if (firstBinding) {
        REQUIRE(replayed->binding->generation == captured.generation);
        REQUIRE(replayed->binding->slot == captured.slot);
        REQUIRE(replayed->binding->group == captured.group);
        REQUIRE(replayed->binding->layer == captured.layer);
    }
    REQUIRE(history.redo());
    REQUIRE(first.values[Vertex::Phase] == 0.5f);
    REQUIRE(second.values[Vertex::Amp] == 1.f);
}
