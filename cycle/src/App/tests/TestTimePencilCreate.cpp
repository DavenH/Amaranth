#include <algorithm>
#include <cstring>
#include <memory>
#include <vector>

#include <Algo/AutoModeller.h>
#include <Inter/InteractorListener.h>

#include "Support/OriginalTimePointFixture.h"

namespace {

using OriginalTimePoint::Values;
using OriginalTimePoint::actions;
using OriginalTimePoint::drain;
using OriginalTimePoint::values;

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct Modeller {
    using Type = std::unique_ptr<AutoModeller> Interactor2D::*;
    friend Type member(Modeller);
};

struct FittedPoints {
    using Type = std::vector<Intercept> AutoModeller::*;
    friend Type member(FittedPoints);
};

struct FitterRandom {
    using Type = juce::Random AutoModeller::*;
    friend Type member(FitterRandom);
};

template struct PrivateRead<Modeller, &Interactor2D::pencilModeller>;
template struct PrivateRead<FittedPoints, &AutoModeller::points>;
template struct PrivateRead<FitterRandom, &AutoModeller::random>;

struct InteractionAccess : Interactor {
    static auto transform() { return &InteractionAccess::vertexTransformUndoer; }
};

struct Fixture : OriginalTimePoint::Fixture, InteractorListener {
    explicit Fixture(bool realtime) : OriginalTimePoint::Fixture(realtime) {
        repo.get<Settings>("Settings").getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
        input.*member(Modeller()) = std::make_unique<AutoModeller>(713);
        input.addListener(this);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
        captureBefore();
    }

    ~Fixture() override {
        input.removeListener(this);
    }

    void captureBefore() {
        remember();
        originalVertices = mesh().getVerts();
        originalCubes = mesh().getCubes();
        originalValues = values(mesh());
        preparedBefore = input.rasterizerSnapshot();
        removed.clear();
        removalCalls = 0;
        samePreparedAtRemoval = false;
    }

    juce::MouseEvent event(juce::Point<int> at, juce::Point<int> start, bool down) {
        const int buttons = down ? juce::ModifierKeys::rightButtonModifier : 0;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(buttons);
        return { juce::Desktop::getInstance().getMainMouseSource(), at.toFloat(), juce::ModifierKeys(buttons),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), start.toFloat(), juce::Time(1), 1,
                 down && at != start };
    }

    AutoModeller& fitter() { return *(input.*member(Modeller())); }
    const std::vector<Intercept>& fitted() { return fitter().*member(FittedPoints()); }
    juce::int64 fitterSeed() { return (fitter().*member(FitterRandom())).getSeed(); }
    bool pending() { return (input.*InteractionAccess::transform()).isPending(); }

    void cubesRemoved(const std::vector<VertCube*>& cubes) override {
        ++removalCalls;
        removed = cubes;
        const auto current = input.rasterizerSnapshot();
        samePreparedAtRemoval = &current.intercepts() == &preparedBefore.intercepts();
        for (auto* cube : cubes) {
            REQUIRE(std::find(mesh().getCubes().begin(), mesh().getCubes().end(), cube) != mesh().getCubes().end());
        }
        std::cout << "TimePencilCreateRemoval cubes=" << cubes.size() << " live=" << mesh().getNumCubes()
                  << " oldIntercepts=" << current.intercepts().size() << " fitted=" << fitted().size() << '\n';
    }

    std::vector<Vertex*> originalVertices;
    std::vector<VertCube*> originalCubes;
    std::vector<Values> originalValues;
    Rasterization::SnapshotView preparedBefore;
    std::vector<VertCube*> removed;
    int removalCalls {};
    bool samePreparedAtRemoval {};
};

void writeIntercepts(Fixture& fixture, juce::MemoryOutputStream& bytes, const std::vector<Intercept>& intercepts) {
    bytes.writeInt(int(intercepts.size()));
    for (const auto& point : intercepts) {
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
        bytes.writeFloat(point.shp);
        bytes.writeInt(fixture.cubeId(point.cube));
    }
}

void evidence(Fixture& fixture, const juce::String& phase) {
    INFO(phase);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    // Range replacement changes durable vector positions. The following
    // identity ledger records original-point normalization independently.
    OriginalTimePoint::writeState(fixture, bytes, {});
    bytes.writeInt64(fixture.fitterSeed());
    bytes.writeInt(fixture.input.state.actionState);
    bytes.writeBool(fixture.pending());
    for (const bool flag : fixture.input.state.flags) {
        bytes.writeBool(flag);
    }
    for (const bool flag : fixture.input.state.mouseFlags) {
        bytes.writeBool(flag);
    }
    bytes.writeFloat(fixture.input.state.lastMouse.x);
    bytes.writeFloat(fixture.input.state.lastMouse.y);
    bytes.writeInt(int(fixture.input.pencilPath.size()));
    for (const auto& point : fixture.input.pencilPath) {
        bytes.writeFloat(point.x);
        bytes.writeFloat(point.y);
    }
    writeIntercepts(fixture, bytes, fixture.fitted());
    writeIntercepts(fixture, bytes, fixture.preparedBefore.intercepts());
    const auto current = fixture.input.rasterizerSnapshot();
    writeIntercepts(fixture, bytes, current.intercepts());
    bytes.writeInt(fixture.removalCalls);
    bytes.writeBool(fixture.samePreparedAtRemoval);
    bytes.writeInt(int(fixture.removed.size()));
    for (auto* cube : fixture.removed) {
        bytes.writeInt(fixture.cubeId(cube));
    }
    int normalized = 0;
    bytes.writeInt(int(fixture.originalVertices.size()));
    for (std::size_t index = 0; index < fixture.originalVertices.size(); ++index) {
        const auto* vertex = fixture.originalVertices[index];
        bytes.writeInt(fixture.vertexId(vertex));
        bytes.writeBool(std::find(fixture.mesh().getVerts().begin(), fixture.mesh().getVerts().end(), vertex)
                != fixture.mesh().getVerts().end());
        normalized += vertex->values[Vertex::Phase] != fixture.originalValues[index][Vertex::Phase];
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            bytes.writeFloat(fixture.originalValues[index][dimension]);
            bytes.writeFloat(vertex->values[dimension]);
        }
        bytes.writeInt(vertex->owners.size());
        for (auto* cube : vertex->owners) {
            bytes.writeInt(fixture.cubeId(cube));
        }
    }
    for (const auto& rectangle : { fixture.input.selection, fixture.input.finalSelection }) {
        for (const int value : { rectangle.getX(), rectangle.getY(), rectangle.getWidth(), rectangle.getHeight() }) {
            bytes.writeInt(value);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_PENCIL_CREATE_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock previous;
        REQUIRE(juce::File(original).getChildFile(phase + ".bin").loadFileAsData(previous));
        REQUIRE(previous.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(previous.getData(), bytes.getData(), previous.getSize()) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_PENCIL_CREATE_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File folder(output);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(phase + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "TimePencilCreateTrace " << phase << " cubes=" << fixture.mesh().getNumCubes()
              << " vertices=" << fixture.mesh().getNumVerts() << " fitted=" << fixture.fitted().size()
              << " removed=" << fixture.removed.size() << " normalized=" << normalized
              << " path=" << fixture.input.pencilPath.size() << " raw=" << fixture.work[0].updates
              << " canonical=" << fixture.work[1].updates << " reduce=" << fixture.work[0].reductions
              << " restore=" << fixture.work[0].restores << " dirty=" << fixture.watch.getHaveEdited() << '\n';
}

void stroke(Fixture& fixture, const juce::String& prefix, juce::Point<int> start,
            juce::Point<int> first, juce::Point<int> last) {
    const auto copies = MeshOperationDiagnostics::counts();
    const auto fills = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    const auto bakes = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
    evidence(fixture, prefix + "-before");
    fixture.input.mouseMove(fixture.event(start, start, false));
    fixture.input.mouseDown(fixture.event(start, start, true));
    REQUIRE(fixture.input.state.actionState == PanelState::PaintingCreate);
    REQUIRE_FALSE(fixture.pending());
    REQUIRE(values(fixture.mesh()) == fixture.originalValues);
    evidence(fixture, prefix + "-down");
    int move = 0;
    for (const auto point : { first, last }) {
        fixture.input.mouseDrag(fixture.event(point, start, true));
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(values(fixture.mesh()) == fixture.originalValues);
        REQUIRE(fixture.mesh().getVerts() == fixture.originalVertices);
        REQUIRE(fixture.mesh().getCubes() == fixture.originalCubes);
        REQUIRE(fixture.fitted().empty());
        REQUIRE(fixture.fitterSeed() == 713);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.work[0].updates == 0);
        REQUIRE(fixture.work[1].updates == 0);
        evidence(fixture, prefix + "-move" + juce::String(++move));
    }
    const auto endpoint = fixture.input.state.currentMouse;
    fixture.input.mouseUp(fixture.event(last.translated(21, 19), start, false));
    REQUIRE(fixture.input.state.currentMouse.x == endpoint.x);
    REQUIRE(fixture.input.state.currentMouse.y == endpoint.y);
    REQUIRE(fixture.input.pencilPath.empty());
    REQUIRE(fixture.fitted().size() >= 2);
    REQUIRE(fixture.removalCalls == 1);
    REQUIRE(fixture.samePreparedAtRemoval);
    const auto recorded = actions(fixture);
    REQUIRE(recorded.size() == 2);
    REQUIRE(dynamic_cast<UpdateVertexVectorAction*>(recorded[0]) != nullptr);
    REQUIRE(dynamic_cast<UpdateCubeVectorAction*>(recorded[1]) != nullptr);
    const auto fittedVertices = fixture.mesh().getVerts();
    const auto fittedCubes = fixture.mesh().getCubes();
    const auto fittedValues = values(fixture.mesh());
    std::vector<VertCube*> appended;
    for (auto* cube : fittedCubes) {
        if (std::find(fixture.originalCubes.begin(), fixture.originalCubes.end(), cube) == fixture.originalCubes.end()) {
            appended.push_back(cube);
        }
    }
    REQUIRE(appended.size() == fixture.fitted().size());
    REQUIRE(std::equal(appended.begin(), appended.end(), fittedCubes.end() - appended.size()));
    for (std::size_t index = 0; index < appended.size(); ++index) {
        for (auto* vertex : appended[index]->lineVerts) {
            REQUIRE(vertex->values[Vertex::Curve] == fixture.fitted()[index].shp);
        }
    }
    evidence(fixture, prefix + "-release-sync");
    fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
    evidence(fixture, prefix + "-release-ui");
    drain(fixture, recorded);
    evidence(fixture, prefix + "-release-actions");
    std::vector<Values> restored;
    for (int replay = 1; replay <= 2; ++replay) {
        fixture.watch.undo();
        drain(fixture, recorded, true);
        REQUIRE(fixture.mesh().getVerts() == fixture.originalVertices);
        REQUIRE(fixture.mesh().getCubes() == fixture.originalCubes);
        if (replay == 1) {
            restored = values(fixture.mesh());
        } else {
            REQUIRE(values(fixture.mesh()) == restored);
        }
        evidence(fixture, prefix + "-undo" + juce::String(replay));
        fixture.watch.redo();
        drain(fixture, recorded);
        REQUIRE(fixture.mesh().getVerts() == fittedVertices);
        REQUIRE(fixture.mesh().getCubes() == fittedCubes);
        REQUIRE(values(fixture.mesh()) == fittedValues);
        evidence(fixture, prefix + "-redo" + juce::String(replay));
    }
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == fills);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == bakes);
    REQUIRE(MeshOperationDiagnostics::counts().deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(MeshOperationDiagnostics::counts().jsonWrites == copies.jsonWrites);
    REQUIRE(MeshOperationDiagnostics::counts().xmlWrites == copies.xmlWrites);
}

}

TEST_CASE("Original Time Pencil Create fits one ordered replacement and replays its two history roles",
          "[cycle][original-time-pencil-create][history]") {
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                                juce::ModifierKeys());
        stroke(fixture, "create-rt" + juce::String(int(realtime)), fixture.pixel(0.1f, 0.2f),
                fixture.pixel(0.55f, 0.8f), fixture.pixel(0.95f, 0.4f));
    }
}

TEST_CASE("Original Time Pencil Create retains reversed and zero-span fitter behavior",
          "[cycle][original-time-pencil-create]") {
    SECTION("Reversed stroke") {
        Fixture fixture(true);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                                juce::ModifierKeys());
        stroke(fixture, "create-reverse", fixture.pixel(0.95f, 0.4f),
                fixture.pixel(0.5f, 0.7f), fixture.pixel(0.05f, 0.2f));
    }
    SECTION("A vertical path leaves the real fitter and document unchanged") {
        Fixture fixture(true);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                                juce::ModifierKeys());
        const auto start = fixture.pixel(0.2f, 0.2f);
        fixture.input.mouseDown(fixture.event(start, start, true));
        evidence(fixture, "create-vertical-down");
        for (const int y : { 130, 40 }) {
            fixture.input.mouseDrag(fixture.event({ start.x, y }, start, true));
            fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
            evidence(fixture, "create-vertical-move" + juce::String(y));
        }
        fixture.input.mouseUp(fixture.event({ start.x, 10 }, start, false));
        fixture.input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.mesh().getVerts() == fixture.originalVertices);
        REQUIRE(fixture.mesh().getCubes() == fixture.originalCubes);
        REQUIRE(values(fixture.mesh()) == fixture.originalValues);
        REQUIRE(fixture.fitted().empty());
        REQUIRE(fixture.fitterSeed() == 713);
        REQUIRE(fixture.removalCalls == 0);
        REQUIRE_FALSE(fixture.watch.getHaveEdited());
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.work[0].updates == 0);
        REQUIRE(fixture.work[1].updates == 0);
        evidence(fixture, "create-vertical-release");
    }
}

TEST_CASE("Original single-cube Time Pencil Create probes the retained one-intercept recipe after removal",
          "[cycle][original-time-pencil-create-single][.time-pencil-create-single]") {
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_PENCIL_CREATE_SINGLE", {}) != "1") {
        SKIP("Opt in to the original one-intercept/empty-live-mesh boundary");
    }
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers,
                                                            juce::ModifierKeys());
    auto& library = fixture.repo.get<MeshLibrary>("MeshLibrary");
    REQUIRE(library.addLayer(LayerGroups::GroupTime));
    library.setCurrentIndex(LayerGroups::GroupTime, library.getLayerGroup(LayerGroups::GroupTime).size() - 1);
    TimeGraphicSource(fixture.repo).updateEffectiveBinding();
    fixture.input.performUpdate(Update);
    REQUIRE(fixture.mesh().getCubes().empty());
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
    const auto created = fixture.pixel(0.2f, 0.4f);
    fixture.input.mouseDown(fixture.event(created, created, true));
    const auto recorded = actions(fixture);
    REQUIRE(recorded.size() == 2);
    drain(fixture, recorded);
    fixture.input.mouseUp(fixture.event(created, created, false));
    drain(fixture, recorded);
    REQUIRE(fixture.mesh().getNumCubes() == 1);
    const auto one = fixture.input.rasterizerSnapshot();
    REQUIRE(one.intercepts().size() == 1);
    fixture.watch.reset();
    fixture.captureBefore();
    settings.getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
    const auto start = fixture.pixel(0.1f, 0.2f);
    fixture.input.mouseDown(fixture.event(start, start, true));
    for (const auto point : { fixture.pixel(0.5f, 0.8f), fixture.pixel(0.9f, 0.3f) }) {
        fixture.input.mouseDrag(fixture.event(point, start, true));
    }
    evidence(fixture, "create-single-before-release");
    // Deliberately execute the original recipe. Its assertion/crash, if any,
    // belongs to this isolated evidence run, not the ordinary parity oracle.
    fixture.input.mouseUp(fixture.event(fixture.pixel(0.9f, 0.3f), start, false));
    evidence(fixture, "create-single-release");
}
