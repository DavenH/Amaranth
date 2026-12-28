#include <algorithm>
#include <cstring>

#include "Support/OriginalTimePointFixture.h"

namespace {

using OriginalTimePoint::Values;
using OriginalTimePoint::actions;
using OriginalTimePoint::drain;
using OriginalTimePoint::values;

struct InteractionAccess : Interactor {
    static auto transform() { return &InteractionAccess::vertexTransformUndoer; }
};

struct Fixture : OriginalTimePoint::Fixture {
    explicit Fixture(bool realtime, int links = 7) :
            OriginalTimePoint::Fixture (realtime) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
        settings.getGlobalSetting(AppSettings::LinkYellow) = (links & 1) != 0;
        settings.getGlobalSetting(AppSettings::LinkRed) = (links & 2) != 0;
        settings.getGlobalSetting(AppSettings::LinkBlue) = (links & 4) != 0;
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
    }

    juce::MouseEvent event(juce::Point<int> at, juce::Point<int> start, bool down) {
        const int buttons = down ? juce::ModifierKeys::leftButtonModifier : 0;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(buttons);
        return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys(buttons),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), start.toFloat(), juce::Time(1), 1,
                 down && at != start };
    }

    bool pending() { return (input.*InteractionAccess::transform()).isPending(); }
};

void evidence(Fixture& fixture, const juce::String& name, const std::vector<Values>& before) {
    INFO(name);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    OriginalTimePoint::writeState(fixture, bytes, before);
    bytes.writeInt(fixture.input.state.actionState);
    for (const bool value : fixture.input.state.flags) {
        bytes.writeBool(value);
    }
    for (const bool value : fixture.input.state.mouseFlags) {
        bytes.writeBool(value);
    }
    bytes.writeBool(fixture.pending());
    bytes.writeFloat(fixture.input.state.lastMouse.x);
    bytes.writeFloat(fixture.input.state.lastMouse.y);
    bytes.writeFloat(fixture.input.state.realValues[PanelState::PencilSmooth]);
    bytes.writeInt(int(fixture.input.pencilPath.size()));
    for (const auto& point : fixture.input.pencilPath) {
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
    }
    const auto snapshot = fixture.input.rasterizerSnapshot();
    bytes.writeInt(int(snapshot.intercepts().size()));
    for (const auto& intercept : snapshot.intercepts()) {
        bytes.writeFloat(intercept.x);
        bytes.writeFloat(intercept.y);
        bytes.writeInt(fixture.cubeId(intercept.cube));
    }
    const auto& zoom = fixture.panel.getZoomPanel()->rect;
    for (const float value : { zoom.x, zoom.y, zoom.w, zoom.h }) {
        bytes.writeFloat(value);
    }
    for (const auto& box : { fixture.input.selection, fixture.input.finalSelection }) {
        for (const int value : { box.getX(), box.getY(), box.getWidth(), box.getHeight() }) {
            bytes.writeInt(value);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_PENCIL_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock previous;
        REQUIRE(juce::File(original).getChildFile(name + ".bin").loadFileAsData(previous));
        REQUIRE(previous.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_PENCIL_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File folder(output);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "TimePencilTrace " << name << " path=" << fixture.input.pencilPath.size()
              << " raw=" << fixture.work[0].updates << " canonical=" << fixture.work[1].updates
              << " reduce=" << fixture.work[0].reductions << " restore=" << fixture.work[0].restores
              << " selected=" << fixture.input.getSelected().size() << " pending=" << fixture.pending()
              << " dirty=" << fixture.watch.getHaveEdited()
              << " undo=" << fixture.watch.getUndoManager().canUndo() << '\n';
}

void requireAmplitudeOnly(const std::vector<Values>& before, const std::vector<Values>& after) {
    REQUIRE(after.size() == before.size());
    for (std::size_t index = 0; index < before.size(); ++index) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            if (dimension != Vertex::Amp) {
                REQUIRE(after[index][dimension] == before[index][dimension]);
            }
        }
    }
}

void editStroke(Fixture& fixture, const juce::String& prefix, juce::Point<int> start,
                juce::Point<int> first, juce::Point<int> last) {
    const auto before = values(fixture.mesh());
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    const auto copies = MeshOperationDiagnostics::counts();
    const auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
    const auto fills = guides.preparationCount();
    const auto bakes = guides.waveformPreparationCount();
    evidence(fixture, prefix + "-before", before);
    fixture.input.mouseMove(fixture.event(start, start, false));
    fixture.input.mouseDown(fixture.event(start, start, true));
    REQUIRE(fixture.input.state.actionState == PanelState::PaintingEdit);
    REQUIRE(fixture.pending());
    REQUIRE(fixture.input.pencilPath.empty());
    REQUIRE(values(fixture.mesh()) == before);
    REQUIRE(fixture.work[0].updates == 0);
    REQUIRE(fixture.work[1].updates == 0);
    evidence(fixture, prefix + "-down", before);
    int move = 0;
    for (const auto position : { first, last }) {
        fixture.input.mouseDrag(fixture.event(position, start, true));
        REQUIRE(fixture.input.pencilPath.size() == std::size_t(++move + 1));
        requireAmplitudeOnly(before, values(fixture.mesh()));
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        evidence(fixture, prefix + "-move" + juce::String(move) + "-sync", before);
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        evidence(fixture, prefix + "-move" + juce::String(move) + "-ui", before);
    }
    const auto held = values(fixture.mesh());
    REQUIRE(held != before);
    const auto endpoint = fixture.input.state.currentMouse;
    // The original release appends currentMouse from the final drag, without
    // projecting a new release coordinate.
    fixture.input.mouseUp(fixture.event(last.translated(23, 17), start, false));
    REQUIRE(fixture.input.state.currentMouse.x == endpoint.x);
    REQUIRE(fixture.input.state.currentMouse.y == endpoint.y);
    REQUIRE(fixture.input.pencilPath.empty());
    REQUIRE_FALSE(fixture.pending());
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    const auto after = values(fixture.mesh());
    requireAmplitudeOnly(before, after);
    REQUIRE(after != before);
    const auto recorded = actions(fixture);
    REQUIRE(recorded.size() == 1);
    REQUIRE(fixture.watch.getHaveEdited());
    evidence(fixture, prefix + "-release-sync", before);
    fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    evidence(fixture, prefix + "-release-ui", before);
    drain(fixture, recorded);
    evidence(fixture, prefix + "-release-action", before);
    fixture.watch.undo();
    drain(fixture, recorded);
    REQUIRE(values(fixture.mesh()) == before);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    evidence(fixture, prefix + "-undo", before);
    fixture.watch.redo();
    drain(fixture, recorded);
    REQUIRE(values(fixture.mesh()) == after);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    REQUIRE(guides.preparationCount() == fills);
    REQUIRE(guides.waveformPreparationCount() == bakes);
    REQUIRE(MeshOperationDiagnostics::counts().deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(MeshOperationDiagnostics::counts().jsonWrites == copies.jsonWrites);
    REQUIRE(MeshOperationDiagnostics::counts().xmlWrites == copies.xmlWrites);
    evidence(fixture, prefix + "-redo", before);
}

}

TEST_CASE("Original hidden Time Pencil edits linked corners with one two-move history action",
          "[cycle][original-time-pencil][original-time-pencil-edit]") {
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                                juce::ModifierKeys());
        editStroke(fixture, "edit-rt" + juce::String(int(realtime)),
                fixture.pixel(0.1f, 0.2f), fixture.pixel(0.55f, 0.8f), fixture.pixel(0.95f, 0.4f));
    }
}

TEST_CASE("Original hidden Time Pencil preserves reversed and repeated-X segment behavior",
          "[cycle][original-time-pencil][original-time-pencil-edit]") {
    SECTION("Unlinked reversed stroke") {
        Fixture fixture(true, 0);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                                juce::ModifierKeys());
        editStroke(fixture, "reverse-unlinked", fixture.pixel(0.95f, 0.4f),
                fixture.pixel(0.5f, 0.7f), fixture.pixel(0.05f, 0.2f));
    }
    SECTION("A vertical stroke between prepared intercepts is a true no-op") {
        Fixture fixture(true);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                                juce::ModifierKeys());
        const auto snapshot = fixture.input.rasterizerSnapshot();
        int x = 120;
        while (std::any_of(snapshot.intercepts().begin(), snapshot.intercepts().end(), [&](const Intercept& intercept) {
            return intercept.x == fixture.panel.invertScaleX(x);
        })) {
            REQUIRE(++x < fixture.canvas->getWidth());
        }
        const auto start = juce::Point<int>(x, 210);
        const auto before = values(fixture.mesh());
        fixture.input.mouseDown(fixture.event(start, start, true));
        REQUIRE(fixture.input.state.actionState == PanelState::PaintingEdit);
        evidence(fixture, "vertical-down", before);
        for (const int y : { 130, 40 }) {
            fixture.input.mouseDrag(fixture.event({ x, y }, start, true));
            fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
            REQUIRE(values(fixture.mesh()) == before);
            evidence(fixture, "vertical-move" + juce::String(y), before);
        }
        fixture.input.mouseUp(fixture.event({ x, 10 }, start, false));
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(values(fixture.mesh()) == before);
        REQUIRE_FALSE(fixture.pending());
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.work[0].updates == 0);
        REQUIRE(fixture.work[1].updates == 0);
        evidence(fixture, "vertical-release", before);
    }
}
