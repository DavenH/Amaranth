#include "Support/OriginalTimePointFixture.h"

namespace {

using OriginalTimePoint::Fixture;
using OriginalTimePoint::Values;
using OriginalTimePoint::actions;
using OriginalTimePoint::drain;
using OriginalTimePoint::values;

void evidence(Fixture& fixture, const juce::String& name, const std::vector<Values>& before) {
    INFO(name);
    juce::MemoryOutputStream bytes;
    const int normalized = OriginalTimePoint::writeState(fixture, bytes, before);
    const auto& vertices = fixture.mesh().getVerts();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_CREATE_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock previous;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(previous));
        REQUIRE(previous.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
    }
    std::cout << "TimeCreateTrace " << name << " verts=" << vertices.size() << " cubes=" << fixture.mesh().getNumCubes()
              << " current=" << fixture.vertexId(fixture.input.state.currentVertex) << " normalized=" << normalized
              << " raw=" << fixture.work[0].updates << " canonical=" << fixture.work[1].updates
              << " reduce=" << fixture.work[0].reductions << " restore=" << fixture.work[0].restores
              << " vertexCopies=" << copies.vertexCopies << " dirty=" << fixture.watch.getHaveEdited()
              << " undo=" << fixture.watch.getUndoManager().canUndo() << '\n';
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_CREATE_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File folder(output);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
}

}

TEST_CASE("Original Time right creation owns an eight-corner line then a separate two-move history action",
          "[cycle][original-time-create][history]") {
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        const auto before = values(fixture.mesh());
        const auto oldVertices = fixture.mesh().getVerts();
        const auto oldCubes = fixture.mesh().getCubes();
        const auto start = fixture.pixel(0.47f, 0.65f);
        const auto prefix = "create-rt" + juce::String(int(realtime));
        evidence(fixture, prefix + "-before", before);
        fixture.input.mouseMove(fixture.pointer(start, start, false));
        fixture.input.mouseDown(fixture.pointer(start, start, true));
        REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
        REQUIRE(fixture.mesh().getVerts().size() == oldVertices.size() + VertCube::numVerts);
        REQUIRE(fixture.mesh().getCubes().size() == oldCubes.size() + 1);
        auto membership = actions(fixture);
        REQUIRE(membership.size() == 2);
        evidence(fixture, prefix + "-down-sync", before);
        drain(fixture, membership);
        evidence(fixture, prefix + "-down-actions", before);
        const auto inserted = values(fixture.mesh());
        const auto insertedVertices = fixture.mesh().getVerts();
        const auto insertedCubes = fixture.mesh().getCubes();
        for (int move = 1; move <= 2; ++move) {
            fixture.input.mouseDrag(fixture.pointer(start.translated(7 * move, -5 * move), start, true));
            evidence(fixture, prefix + "-move" + juce::String(move) + "-sync", before);
            fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
            evidence(fixture, prefix + "-move" + juce::String(move) + "-ui", before);
        }
        const auto edited = values(fixture.mesh());
        REQUIRE(edited != inserted);
        fixture.input.mouseUp(fixture.pointer(start.translated(14, -10), start, false));
        auto transformed = actions(fixture);
        REQUIRE(transformed.size() == 1);
        evidence(fixture, prefix + "-release-sync", before);
        drain(fixture, transformed);
        evidence(fixture, prefix + "-release-actions", before);
        fixture.watch.undo();
        drain(fixture, transformed);
        REQUIRE(values(fixture.mesh()) == inserted);
        evidence(fixture, prefix + "-undo-transform", before);
        fixture.watch.undo();
        drain(fixture, membership, true);
        REQUIRE(fixture.mesh().getVerts() == oldVertices);
        REQUIRE(fixture.mesh().getCubes() == oldCubes);
        REQUIRE(values(fixture.mesh()) == before);
        evidence(fixture, prefix + "-undo-create", before);
        fixture.watch.redo();
        drain(fixture, membership);
        REQUIRE(fixture.mesh().getVerts() == insertedVertices);
        REQUIRE(fixture.mesh().getCubes() == insertedCubes);
        REQUIRE(values(fixture.mesh()) == inserted);
        evidence(fixture, prefix + "-redo-create", before);
        fixture.watch.redo();
        drain(fixture, transformed);
        REQUIRE(values(fixture.mesh()) == edited);
        evidence(fixture, prefix + "-redo-transform", before);
    }
}

TEST_CASE("Original Time repeated creation at the same prepared pixel rejects its colliding line",
          "[cycle][original-time-create][collision]") {
    Fixture fixture(true);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto start = fixture.pixel(0.47f, 0.65f);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    auto membership = actions(fixture);
    REQUIRE(membership.size() == 2);
    drain(fixture, membership);
    fixture.input.mouseUp(fixture.pointer(start, start, false));
    drain(fixture, membership);
    fixture.watch.reset();
    const auto before = values(fixture.mesh());
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    evidence(fixture, "reject-before", before);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    evidence(fixture, "reject-down", before);
    fixture.input.mouseUp(fixture.pointer(start, start, false));
    fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    REQUIRE(values(fixture.mesh()) == before);
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    evidence(fixture, "reject-release", before);
}

TEST_CASE("Original rejected Time creation can continue into a two-move drag of its existing point",
          "[cycle][original-time-create][collision][history]") {
    Fixture fixture(true);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto start = fixture.pixel(0.47f, 0.65f);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    const auto membership = actions(fixture);
    REQUIRE(membership.size() == 2);
    drain(fixture, membership);
    fixture.input.mouseUp(fixture.pointer(start, start, false));
    drain(fixture, membership);
    fixture.watch.reset();
    const auto before = values(fixture.mesh());
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    evidence(fixture, "reject-drag-before", before);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    evidence(fixture, "reject-drag-down", before);
    for (int move = 1; move <= 2; ++move) {
        fixture.input.mouseDrag(fixture.pointer(start.translated(7 * move, -5 * move), start, true));
        evidence(fixture, "reject-drag-move" + juce::String(move) + "-sync", before);
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        evidence(fixture, "reject-drag-move" + juce::String(move) + "-ui", before);
    }
    const auto edited = values(fixture.mesh());
    REQUIRE(edited != before);
    fixture.input.mouseUp(fixture.pointer(start.translated(14, -10), start, false));
    const auto transformed = actions(fixture);
    REQUIRE(transformed.size() == 1);
    drain(fixture, transformed);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    evidence(fixture, "reject-drag-release", before);
    fixture.watch.undo();
    drain(fixture, transformed);
    REQUIRE(values(fixture.mesh()) == before);
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    evidence(fixture, "reject-drag-undo", before);
    fixture.watch.redo();
    drain(fixture, transformed);
    REQUIRE(values(fixture.mesh()) == edited);
    evidence(fixture, "reject-drag-redo", before);
}

TEST_CASE("The C1 owning cube action reports an admitted storage conflict without consuming its inverse",
          "[cycle][time-create-history-conflict]") {
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto start = fixture.pixel(0.47f, 0.65f);
    fixture.input.mouseMove(fixture.pointer(start, start, false));
    fixture.input.mouseDown(fixture.pointer(start, start, true));
    const auto membership = actions(fixture);
    REQUIRE(membership.size() == 2);
    drain(fixture, membership);
    fixture.input.mouseUp(fixture.pointer(start, start, false));
    drain(fixture, membership);
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    auto unexpected = std::make_unique<Vertex>();
    fixture.mesh().addVertex(unexpected.get());
    REQUIRE_FALSE(membership[1]->undo());
    REQUIRE_FALSE(membership[1]->isUpdatePending());
    REQUIRE(fixture.mesh().getCubes() == cubes);
    REQUIRE(fixture.mesh().getVerts().back() == unexpected.get());
    fixture.mesh().getVerts().pop_back();
    REQUIRE(membership[1]->undo());
    REQUIRE(membership[0]->undo());
    drain(fixture, membership, true);
    REQUIRE(fixture.mesh().getVerts().size() + VertCube::numVerts == vertices.size());
    REQUIRE(fixture.mesh().getCubes().size() + 1 == cubes.size());
    REQUIRE(membership[0]->perform());
    REQUIRE(membership[1]->perform());
    drain(fixture, membership);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
}
