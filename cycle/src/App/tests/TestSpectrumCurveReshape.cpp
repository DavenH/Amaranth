#include <algorithm>
#include <array>
#include <cstring>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Inter/CurveReshapeStrategy.h>
#include <Inter/MorphPositioner.h>
#include <Inter/PointListInteraction.h>

#include "Support/OriginalSpectrumTrace.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../Updating/DynamicDetailUpdater.h"

namespace {

namespace Trace = OriginalSpectrumTrace;
constexpr auto originalEnvironment = "CYCLE_SPECTRUM_RESHAPE_ORIGINAL_DIR";
constexpr auto evidenceEnvironment = "CYCLE_SPECTRUM_RESHAPE_EVIDENCE_DIR";

struct InteractionAccess : Interactor {
    using Corner = Vertex* (Interactor::*)(VertCube*, const Vertex2&);
    static auto morph() { return &InteractionAccess::getModPosition; }
    static Corner corner() { return &InteractionAccess::findLinesClosestVertex; }
};

struct Fixture : Trace::Fixture {
    Fixture(bool magnitude, bool realtime, Trace::Updates& opposite, int links) :
            texture (panel) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
        settings.getGlobalSetting(AppSettings::LinkYellow) = (links & 1) != 0;
        settings.getGlobalSetting(AppSettings::LinkRed) = (links & 2) != 0;
        settings.getGlobalSetting(AppSettings::LinkBlue) = (links & 4) != 0;
        auto& library = repo.get<MeshLibrary>("MeshLibrary");
        for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            library.setCurrentIndex(group, 0);
        }
        for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
            repo.get<GraphicRasterizer>(name).setNoiseSeed(713);
        }
        repo.get<MainPanel>("MainPanel").setPrimaryDimension(Vertex::Time, true);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
        mode(magnitude);
        interactor.resetFinalSelection();
        Trace::settleSelection(*this);
        interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
        repo.get<EditWatcher>("EditWatcher").reset();
    }

    Mesh& mesh() { return *interactor.getMesh(); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    Trace::SelectionTexture texture;
};

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> pixel, juce::Point<int> start,
                         bool held, int keys) {
    const juce::ModifierKeys modifiers(keys | (held ? juce::ModifierKeys::leftButtonModifier : 0));
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, held && pixel != start };
}

struct Probe {
    juce::Point<int> hovered;
    juce::Point<int> pressed;
};

std::optional<CurveReshapeStrategy::Frame> currentFrame(Fixture& fixture, Vertex* vertex) {
    if (vertex == nullptr) {
        return std::nullopt;
    }
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    return CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(),
            fixture.interactor.state.currentIcpt, snapshot.paddingSize(),
            vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]);
}

Probe probe(Fixture& fixture, bool command) {
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    const auto x = snapshot.waveX();
    const auto y = snapshot.waveY();
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    for (int index = 1; index < x.size() - 1; index += 3) {
        if (x[index] < 0.03f || x[index] > 0.95f) {
            continue;
        }
        const auto hovered = Trace::selectionPixel(fixture, x[index], y[index]).translated(0, command ? 24 : 0);
        fixture.interactor.mouseMove(pointer(fixture, hovered, hovered, false, keys));
        const auto& state = fixture.interactor.state;
        if (state.currentVertex == nullptr || state.currentCube == nullptr
                || state.values[PanelState::HighlitCorner] >= 0 || fixture.interactor.isCurrentVertexHit(hovered)
                || (!command && !state.mouseFlags[PanelState::WithinReshapeThresh])) {
            continue;
        }
        const auto pressed = hovered.translated(13, 0);
        fixture.interactor.mouseMove(pointer(fixture, pressed, pressed, false, keys));
        const bool available = fixture.interactor.state.currentCube != nullptr
                && currentFrame(fixture, fixture.interactor.state.currentVertex).has_value();
        fixture.interactor.mouseMove(pointer(fixture, hovered, hovered, false, keys));
        const auto& cached = fixture.interactor.state;
        const auto action = PointListInteraction::selectorAction({ true, false, false,
                { command, false, false }, false, false, cached.values[PanelState::HighlitCorner] >= 0,
                bool(cached.mouseFlags[PanelState::WithinReshapeThresh]), fixture.interactor.isCurrentVertexHit(pressed),
                fixture.interactor.finalSelection.contains(pressed) });
        if (available && cached.currentVertex != nullptr && cached.currentCube != nullptr
                && action == PointListInteraction::SelectorAction::Reshape) {
            return { hovered, pressed };
        }
    }
    FAIL("The actual prepared Spectrum must expose a valid non-point Curve reshape entry");
    return {};
}

int cubeIndex(Fixture& fixture, VertCube* cube) {
    if (cube == nullptr) {
        return -1;
    }
    const auto& cubes = fixture.mesh().getCubes();
    const auto found = std::find(cubes.begin(), cubes.end(), cube);
    REQUIRE(found != cubes.end());
    return int(found - cubes.begin());
}

void point(juce::MemoryOutputStream& bytes, Vertex2 value) {
    bytes.writeFloat(value.x);
    bytes.writeFloat(value.y);
}

enum class StorageObservation { Null = 0, CurrentMesh = 1, ForeignCache = 2 };

template<class Element>
void cachedReference(juce::MemoryOutputStream& bytes,
                     const std::vector<Element*>& storage, const Element* value) {
    const auto found = std::find(storage.begin(), storage.end(), value);
    const auto observation = value == nullptr ? StorageObservation::Null
            : found != storage.end() ? StorageObservation::CurrentMesh : StorageObservation::ForeignCache;
    bytes.writeInt(int(observation));
    bytes.writeInt(observation == StorageObservation::CurrentMesh ? int(found - storage.begin()) : -1);
}

void frames(juce::MemoryOutputStream& bytes, Fixture& fixture,
            const std::vector<VertexFrame>& values, bool oppositeCache = false) {
    bytes.writeInt(int(values.size()));
    for (const auto& value : values) {
        if (oppositeCache) {
            cachedReference(bytes, fixture.mesh().getVerts(), value.vert);
        } else {
            bytes.writeInt(Trace::storageIndex(fixture.mesh(), value.vert));
        }
        point(bytes, value.origin);
        point(bytes, value.lastValid);
    }
}

void evidence(Fixture& fixture, Trace::SelectionObserver& observer, const Trace::Updates& opposite,
              const std::array<std::uint64_t, 13>& baseline, Vertex* written, VertCube* cube,
              const juce::String& name, int event, juce::Point<int> pixel, int modifiers) {
    Trace::selectionEvidence(fixture, observer, opposite, baseline, name, event, pixel, modifiers, -1, 0,
            originalEnvironment, evidenceEnvironment);
    auto& input = fixture.interactor;
    // These are phase-current observations after the event/optional UI drain,
    // not a receipt of the frame or scale consumed before that event's refresh.
    const auto frame = currentFrame(fixture, written);
    auto* near = cube != nullptr ? (input.*InteractionAccess::corner())(cube, input.state.currentMouse) : nullptr;
    const auto targets = input.getVerticesToMove(cube, written);
    juce::MemoryOutputStream bytes;
    bytes.writeInt(2);
    for (const int value : { pixel.x, pixel.y, modifiers, Trace::storageIndex(fixture.mesh(), written),
                            cubeIndex(fixture, cube), Trace::storageIndex(fixture.mesh(), near) }) {
        bytes.writeInt(value);
    }
    bytes.writeInt(targets.size());
    for (auto* target : targets) {
        bytes.writeInt(Trace::storageIndex(fixture.mesh(), target));
    }
    bytes.writeInt(frame.has_value());
    if (frame) {
        bytes.writeInt(frame->curveIndex);
        bytes.writeFloat(frame->controlY);
        bytes.writeFloat(frame->scaleY);
    }
    bytes.writeFloat(input.getDragMovementScale(cube));
    for (const auto value : { input.state.currentMouse, input.state.lastMouse, input.state.start }) {
        point(bytes, value);
    }
    for (const auto* values : { &input.state.singleXY, &input.state.singleHorz,
                              &input.state.singleAll, &input.state.selectedFrame }) {
        frames(bytes, fixture, *values);
    }
    const auto raw = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (input.*InteractionAccess::morph())(true);
    // Interactor::getMorphPosition aliases owner morph. Read the actual selected
    // graphical rasterizer for the distinct third role in this new sidecar.
    const auto graphic = fixture.repo.get<GraphicRasterizer>(input.layerType == LayerGroups::GroupSpect
            ? "SpectRasterizer" : "PhaseRasterizer").getMorphPosition();
    for (const auto* morph : { &raw, &interaction, &graphic }) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
            bytes.writeFloat(morph->depthAt(dimension));
        }
    }
    for (const int flag : { PanelState::DidMeshChange, PanelState::DidIncrementalMeshChange,
                            PanelState::LoweredRes, PanelState::SimpleRepaint }) {
        bytes.writeInt(input.state.flags[flag]);
    }
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (const auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                             updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    auto* other = input.getOppositeInteractor();
    // Mode changes can retain opposite-view aliases from the previous domain.
    cachedReference(bytes, fixture.mesh().getVerts(), other->state.currentVertex);
    cachedReference(bytes, fixture.mesh().getCubes(), other->state.currentCube);
    point(bytes, other->state.currentMouse);
    for (const auto* values : { &other->state.singleXY, &other->state.singleHorz,
                              &other->state.singleAll, &other->state.selectedFrame }) {
        frames(bytes, fixture, *values, true);
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".reshape.bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto directory = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (directory.isNotEmpty()) {
        const auto file = juce::File(directory).getChildFile(name + ".reshape.bin");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "SpectrumReshape " << name << " written=" << Trace::storageIndex(fixture.mesh(), written)
              << " cube=" << cubeIndex(fixture, cube) << " near=" << Trace::storageIndex(fixture.mesh(), near)
              << " observedFrame=" << (frame ? frame->curveIndex : -1)
              << " observedScaleY=" << (frame ? frame->scaleY : 0.f)
              << " observedDragScale=" << input.getDragMovementScale(cube)
              << " intent=" << input.state.flags[PanelState::DidIncrementalMeshChange] << '\n';
}

void reshapeTwice(Fixture& fixture, Trace::Updates& opposite, bool command,
                  const juce::String& prefix, bool clamp = false) {
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    const auto selected = probe(fixture, command);
    Trace::SelectionObserver observer(fixture);
    const auto baseline = fixture.counts();
    const auto before = Trace::selectionValues(fixture);
    const auto dirty = fixture.watch().getHaveEdited();
    const auto diagnostics = MeshOperationDiagnostics::counts();
    juce::Array<const juce::UndoableAction*> prior;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(prior);
    evidence(fixture, observer, opposite, baseline, fixture.interactor.state.currentVertex,
            fixture.interactor.state.currentCube, prefix + "-before", 1, selected.hovered, keys);
    fixture.interactor.mouseDown(pointer(fixture, selected.pressed, selected.pressed, true, keys));
    REQUIRE(fixture.interactor.state.actionState == PanelState::ReshapingCurve);
    auto* written = fixture.interactor.state.currentVertex;
    auto* cube = fixture.interactor.state.currentCube;
    REQUIRE(written != nullptr);
    REQUIRE(cube != nullptr);
    const auto frame = currentFrame(fixture, written);
    REQUIRE(frame.has_value());
    const int towardControl = fixture.interactor.state.start.y < frame->controlY ? -1 : 1;
    int direction = written->values[Vertex::Curve] < 0.5f ? towardControl : -towardControl;
    if (clamp) {
        const auto targets = fixture.interactor.getVerticesToMove(cube, written);
        REQUIRE_FALSE(targets.isEmpty());
        for (const auto* vertex : targets) {
            REQUIRE(vertex->values[Vertex::Curve] == 1.f);
        }
        direction = towardControl;
    }
    REQUIRE(Trace::selectionValues(fixture) == before);
    const int heldModifiers = keys | juce::ModifierKeys::leftButtonModifier;
    evidence(fixture, observer, opposite, baseline, written, cube, prefix + "-down", 2, selected.pressed, heldModifiers);
    auto current = selected.pressed;
    int movement {};
    for (const int distance : { 2, 5 }) {
        current = selected.pressed.translated(0, direction * distance);
        fixture.interactor.mouseDrag(pointer(fixture, current, selected.pressed, true, keys));
        REQUIRE(fixture.interactor.state.currentVertex == written);
        REQUIRE(fixture.interactor.state.currentCube == cube);
        REQUIRE(fixture.interactor.getSelected() == std::vector<Vertex*> { written });
        REQUIRE(currentFrame(fixture, written).has_value());
        const auto after = Trace::selectionValues(fixture);
        for (std::size_t index = 0; index < after.size(); ++index) {
            for (const int dimension : { Vertex::Time, Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue }) {
                REQUIRE(after[index][dimension] == before[index][dimension]);
            }
        }
        if (clamp) {
            REQUIRE(after == before);
            REQUIRE_FALSE(fixture.interactor.state.flags[PanelState::DidIncrementalMeshChange]);
        }
        REQUIRE(fixture.interactor.state.flags[PanelState::LoweredRes]);
        const auto phase = prefix + "-move" + juce::String(++movement);
        evidence(fixture, observer, opposite, baseline, written, cube, phase + "-sync", 9, current, heldModifiers);
        Trace::settleSelection(fixture);
        evidence(fixture, observer, opposite, baseline, written, cube, phase + "-ui", 4, current, heldModifiers);
    }
    if (!clamp) {
        REQUIRE(Trace::selectionValues(fixture) != before);
    }
    fixture.interactor.mouseUp(pointer(fixture, current, selected.pressed, false, keys));
    evidence(fixture, observer, opposite, baseline, written, cube, prefix + "-release-sync", 3, current, keys);
    Trace::settleSelection(fixture);
    evidence(fixture, observer, opposite, baseline, written, cube, prefix + "-release-ui", 4, current, keys);
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions == prior);
    REQUIRE(fixture.watch().getHaveEdited() == dirty);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == diagnostics.deepMeshCopies);
    REQUIRE(after.jsonWrites == diagnostics.jsonWrites);
    REQUIRE(after.xmlWrites == diagnostics.xmlWrites);
    const auto completed = fixture.counts();
    REQUIRE(completed[7] == baseline[7]);
    REQUIRE(completed[8] == baseline[8]);
}

}

TEST_CASE("Original Spectrum near and Command Curve reshapes preserve live source frames without undo",
          "[cycle][spectrum-curve-reshape][original-spectrum-reshape]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool magnitude : { true, false }) {
        for (const bool realtime : { false, true }) {
            CAPTURE(magnitude, realtime);
            Trace::Updates opposite;
            const bool command = !magnitude;
            const int links = magnitude ? 7 : 0;
            Fixture fixture(magnitude, realtime, opposite, links);
            const auto prefix = juce::String(magnitude ? "magnitude-near" : "phase-command")
                    + "-rt" + juce::String(int(realtime)) + "-links" + juce::String(links);
            reshapeTwice(fixture, opposite, command, prefix);
            REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
        }
    }
}

TEST_CASE("Original Spectrum Curve attempts distinguish prior history from a valid outward clamp",
          "[cycle][spectrum-curve-reshape][original-spectrum-reshape]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> restoreModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    SECTION("Magnitude Command retains the real previous Delay action") {
        Trace::Updates opposite;
        Fixture fixture(true, true, opposite, 0);
        auto& values = fixture.repo.get<SynthAudioSource>("SynthAudioSource").getDelay().parameters();
        const double previous = values.commandValue(CycDelay::Feedback);
        auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* slider = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(slider != nullptr);
        parameters.sliderDragStarted(slider);
        slider->setValue(previous < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
        parameters.sliderValueChanged(slider);
        parameters.sliderDragEnded(slider);
        parameters.handleUpdateNowIfNeeded();
        juce::Array<const juce::UndoableAction*> actions;
        fixture.watch().getUndoManager().getActionsInCurrentTransaction(actions);
        REQUIRE(actions.size() == 1);
        const auto* recorded = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
        REQUIRE(recorded != nullptr);
        auto& action = *const_cast<ResponsiveUndoableAction*>(recorded);
        action.handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
        const double edited = values.commandValue(CycDelay::Feedback);
        REQUIRE(edited != previous);
        reshapeTwice(fixture, opposite, true, "magnitude-command-prior-rt1-links0");
        const auto shaped = Trace::selectionValues(fixture);
        fixture.watch().undo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        action.handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
        REQUIRE(values.commandValue(CycDelay::Feedback) == previous);
        REQUIRE(Trace::selectionValues(fixture) == shaped);
        fixture.watch().redo();
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        action.handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
        REQUIRE(values.commandValue(CycDelay::Feedback) == edited);
        REQUIRE(Trace::selectionValues(fixture) == shaped);
    }
    SECTION("Natural Phase Curve one receives two outward near-curve requests") {
        Trace::Updates opposite;
        Fixture fixture(false, true, opposite, 7);
        reshapeTwice(fixture, opposite, false, "phase-near-clamp-rt1-links7", true);
        REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
    }
}
