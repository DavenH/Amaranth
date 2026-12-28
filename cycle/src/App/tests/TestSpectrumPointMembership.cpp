#include <algorithm>
#include <array>
#include <cstring>
#include <set>
#include <unordered_map>
#include <vector>

#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MorphPositioner.h>

#include "Support/OriginalSpectrumTrace.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/Panels/MainPanel.h"

namespace {

namespace Trace = OriginalSpectrumTrace;
constexpr auto originalEnvironment = "CYCLE_SPECTRUM_MEMBERSHIP_ORIGINAL_DIR";
constexpr auto evidenceEnvironment = "CYCLE_SPECTRUM_MEMBERSHIP_EVIDENCE_DIR";
constexpr int left = juce::ModifierKeys::leftButtonModifier;
constexpr int right = juce::ModifierKeys::rightButtonModifier;

struct InputAccess : Interactor {
    static auto morph() { return &InputAccess::getModPosition; }
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
};

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct Untracked {
    using Type = bool EditWatcher::*;
    friend Type member(Untracked);
};

struct CollisionSelection {
    using Type = std::set<VertCube*> CollisionDetector::*;
    friend Type member(CollisionSelection);
};

struct CollisionComparisons {
    using Type = int CollisionDetector::*;
    friend Type member(CollisionComparisons);
};

template struct PrivateRead<Untracked, &EditWatcher::editedWithoutUndo>;
template struct PrivateRead<CollisionSelection, &CollisionDetector::selectedLines>;
template struct PrivateRead<CollisionComparisons, &CollisionDetector::numMeshCubes>;

struct Fixture : Trace::Fixture {
    Fixture(bool magnitude, bool realtime, Trace::Updates& opposite) : texture(panel) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
        for (const int setting : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
            settings.getGlobalSetting(setting) = magnitude;
        }
        for (const int group : { LayerGroups::GroupTime, LayerGroups::GroupSpect, LayerGroups::GroupPhase }) {
            repo.get<MeshLibrary>("MeshLibrary").setCurrentIndex(group, 0);
        }
        for (const char* name : { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer" }) {
            repo.get<GraphicRasterizer>(name).setNoiseSeed(713);
        }
        repo.get<MainPanel>("MainPanel").setPrimaryDimension(Vertex::Time, true);
        REQUIRE(repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels() == 58);
        mode(magnitude);
        settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
        interactor.resetFinalSelection();
        Trace::settleSelection(*this);
        interactor.getOppositeInteractor()->Updateable::addListener(&opposite);
        repo.get<KeyboardInputHandler>("KeyboardInputHandler").setFocusedInteractor(&interactor, true);
        watch().reset();
        remember();
    }

    Mesh& mesh() { return *interactor.getMesh(); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    bool pending() { return (interactor.*InputAccess::transform()).isPending(); }

    void remember() {
        for (const auto* vertex : mesh().getVerts()) {
            vertices.emplace(vertex, int(vertices.size()));
        }
        for (const auto* cube : mesh().getCubes()) {
            cubes.emplace(cube, int(cubes.size()));
        }
    }

    template<class Element>
    int identity(const std::unordered_map<const Element*, int>& ledger, const Element* value) const {
        if (value == nullptr) {
            return -1;
        }
        const auto found = ledger.find(value);
        REQUIRE(found != ledger.end());
        return found->second;
    }

    juce::MouseEvent pointer(juce::Point<int> pixel, juce::Point<int> start, int flags = 0) {
        const juce::ModifierKeys modifiers(flags);
        juce::ModifierKeys::currentModifiers = modifiers;
        return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), start.toFloat(),
                 juce::Time(1), 1, pixel != start };
    }

    void key(int code) {
        auto& keyboard = repo.get<KeyboardInputHandler>("KeyboardInputHandler");
        keyboard.setFocusedInteractor(&interactor, true);
        juce::ModifierKeys::currentModifiers = {};
        const juce::KeyPress key(code, juce::ModifierKeys(), 0);
        auto& manager = keyboard.getCommandManager();
        REQUIRE(manager.getKeyMappings()->findCommandForKeyPress(key) == KeyboardInputHandler::CommandEraseSelected);
        juce::ApplicationCommandTarget::InvocationInfo invocation(KeyboardInputHandler::CommandEraseSelected);
        invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
        invocation.originatingComponent = canvas;
        invocation.keyPress = key;
        invocation.isKeyDown = true;
        REQUIRE(manager.invoke(invocation, false));
    }

    Trace::SelectionTexture texture;
    std::unordered_map<const Vertex*, int> vertices;
    std::unordered_map<const VertCube*, int> cubes;
};

std::vector<ResponsiveUndoableAction*> actions(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> recorded;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(recorded);
    std::vector<ResponsiveUndoableAction*> result;
    for (const auto* item : recorded) {
        auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(item));
        REQUIRE(action != nullptr);
        result.push_back(action);
    }
    return result;
}

void drain(Fixture& fixture, const std::vector<ResponsiveUndoableAction*>& recorded, bool reverse = false) {
    Trace::settleSelection(fixture);
    if (reverse) {
        for (auto action = recorded.rbegin(); action != recorded.rend(); ++action) {
            (*action)->handleUpdateNowIfNeeded();
        }
    } else {
        for (auto* action : recorded) {
            action->handleUpdateNowIfNeeded();
        }
    }
    Trace::settleSelection(fixture);
}

std::vector<ResponsiveUndoableAction*> seedDelay(Fixture& fixture) {
    auto& controls = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* slider = controls.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(slider != nullptr);
    controls.sliderDragStarted(slider);
    slider->setValue(slider->getValue() < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    controls.sliderValueChanged(slider);
    controls.sliderDragEnded(slider);
    controls.handleUpdateNowIfNeeded();
    const auto result = actions(fixture);
    REQUIRE(result.size() == 1);
    drain(fixture, result);
    return result;
}

void point(juce::MemoryOutputStream& bytes, Vertex2 value) {
    bytes.writeFloat(value.x);
    bytes.writeFloat(value.y);
}

template<class Element>
void reference(juce::MemoryOutputStream& bytes, const std::vector<Element*>& storage, const Element* value) {
    const auto found = std::find(storage.begin(), storage.end(), value);
    const int state = value == nullptr ? 0 : found != storage.end() ? 1 : 2;
    bytes.writeInt(state);
    bytes.writeInt(state == 1 ? int(found - storage.begin()) : -1);
}

struct Evidence {
    Evidence(Fixture& fixture, Trace::Updates& opposite) :
            fixture  (fixture)
        ,   opposite (opposite)
        ,   baseline (fixture.counts())
        ,   observer (fixture) {
    }

    void record(const juce::String& name, int event, const juce::MouseEvent& physical, bool full = true) {
        if (full) {
            Trace::selectionEvidence(fixture, observer, opposite, baseline, name, event,
                    physical.getPosition(), physical.mods.getRawFlags(), -1, 0, originalEnvironment, evidenceEnvironment);
        }
        fixture.remember();
        auto& input = fixture.interactor;
        juce::MemoryOutputStream bytes;
        bytes.writeInt(1);
        for (const int value : { event, physical.x, physical.y, physical.mods.getRawFlags(),
                int(input.state.actionState), input.layerType,
                fixture.repo.get<MeshLibrary>("MeshLibrary").getCurrentIndex(input.layerType) }) {
            bytes.writeInt(value);
        }
        for (const auto value : { input.state.currentMouse, input.state.lastMouse, input.state.start }) {
            point(bytes, value);
        }
        for (const bool value : input.state.flags) {
            bytes.writeInt(value);
        }
        for (const bool value : input.state.mouseFlags) {
            bytes.writeInt(value);
        }
        bytes.writeInt(fixture.pending());
        bytes.writeInt(fixture.watch().*member(Untracked {}));
        for (const auto rectangle : { input.selection, input.finalSelection }) {
            for (const int value : { rectangle.getX(), rectangle.getY(), rectangle.getWidth(), rectangle.getHeight() }) {
                bytes.writeInt(value);
            }
        }
        for (const auto* points : { &input.selectionCorners, &input.state.cornersStart, &input.state.pivots }) {
            bytes.writeInt(int(points->size()));
            for (const auto value : *points) {
                point(bytes, value);
            }
        }
        reference(bytes, fixture.mesh().getVerts(), input.state.currentVertex);
        reference(bytes, fixture.mesh().getCubes(), input.state.currentCube);
        for (const auto* frames : { &input.state.singleXY, &input.state.singleHorz,
                                   &input.state.singleAll, &input.state.selectedFrame }) {
            bytes.writeInt(int(frames->size()));
            for (const auto& frame : *frames) {
                bytes.writeInt(fixture.identity(fixture.vertices, frame.vert));
                point(bytes, frame.origin);
                point(bytes, frame.lastValid);
            }
        }
        bytes.writeInt(fixture.mesh().getNumVerts());
        for (const auto* vertex : fixture.mesh().getVerts()) {
            bytes.writeInt(fixture.identity(fixture.vertices, vertex));
            for (const float value : vertex->values) {
                bytes.writeFloat(value);
            }
            bytes.writeInt(vertex->owners.size());
            for (const auto* owner : vertex->owners) {
                bytes.writeInt(fixture.identity(fixture.cubes, owner));
            }
        }
        bytes.writeInt(fixture.mesh().getNumCubes());
        for (const auto* cube : fixture.mesh().getCubes()) {
            bytes.writeInt(fixture.identity(fixture.cubes, cube));
        }
        const auto queued = actions(fixture);
        bytes.writeInt(int(queued.size()));
        for (auto* action : queued) {
            bytes.writeString(action->getDescription());
            bytes.writeInt(action->isUpdatePending());
        }
        const auto owner = fixture.repo.getMorphPosition().getMorphPosition();
        const auto interaction = (input.*InputAccess::morph())(true);
        const auto graphical = fixture.repo.get<GraphicRasterizer>(input.layerType == LayerGroups::GroupSpect
                ? "SpectRasterizer" : "PhaseRasterizer").getMorphPosition();
        for (const auto* morph : { &owner, &interaction, &graphical }) {
            for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
                bytes.writeFloat((*morph)[dimension].getCurrentValue());
                bytes.writeFloat((*morph)[dimension].getTargetValue());
                bytes.writeFloat(morph->depthAt(dimension));
            }
        }
        const auto raw = input.rasterizerSnapshot();
        bytes.writeInt(int(raw.intercepts().size()));
        for (const auto& intercept : raw.intercepts()) {
            bytes.writeInt(fixture.identity(fixture.cubes, intercept.cube));
            for (const float value : { intercept.x, intercept.y, intercept.shp, intercept.adjustedX }) {
                bytes.writeFloat(value);
            }
            for (const bool flag : { intercept.padBefore, intercept.padAfter, intercept.isWrapped }) {
                bytes.writeInt(flag);
            }
        }
        for (const auto values : { raw.waveX(), raw.waveY() }) {
            bytes.writeInt(values.size());
            for (int sample = 0; sample < values.size(); ++sample) {
                bytes.writeFloat(values[sample]);
            }
        }
        auto& collision = input.getCollisionDetector();
        std::vector<int> collisionIds;
        for (const auto* cube : collision.*member(CollisionSelection {})) {
            collisionIds.push_back(fixture.identity(fixture.cubes, cube));
        }
        std::sort(collisionIds.begin(), collisionIds.end());
        bytes.writeInt(int(collisionIds.size()));
        for (const int value : collisionIds) {
            bytes.writeInt(value);
        }
        bytes.writeInt(collision.*member(CollisionComparisons {}));
        auto* other = input.getOppositeInteractor();
        reference(bytes, fixture.mesh().getVerts(), other->state.currentVertex);
        reference(bytes, fixture.mesh().getCubes(), other->state.currentCube);
        const auto availability = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
        for (const bool value : { availability.time, availability.magnitude, availability.phase }) {
            bytes.writeInt(value);
        }
        {
            auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
            const juce::ScopedLock lock(visual.getCalculationLock());
            const auto& columns = visual.getFreqColumns();
            REQUIRE_FALSE(columns.empty());
            const int index = SpectrumGraphicSource::displayedColumnIndex(
                    fixture.repo.get<PlaybackPanel>("PlaybackPanel").getProgress(), columns.size());
            bytes.writeInt(index);
            const auto& column = columns[std::size_t(index)];
            bytes.writeInt(column.size());
            bytes.writeFloat(column.x);
            bytes.writeFloat(column.averagePower);
            bytes.writeInt(column.latency);
            bytes.writeInt(column.midiKey);
            for (int sample = 0; sample < column.size(); ++sample) {
                bytes.writeFloat(column[sample]);
            }
        }
        const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
        if (original.isNotEmpty()) {
            juce::MemoryBlock expected;
            REQUIRE(juce::File(original).getChildFile(name + ".membership.bin").loadFileAsData(expected));
            REQUIRE(expected.getSize() == bytes.getDataSize());
            REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
        }
        const auto directory = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
        if (directory.isNotEmpty()) {
            const auto file = juce::File(directory).getChildFile(name + ".membership.bin");
            REQUIRE(file.getParentDirectory().createDirectory().wasOk());
            REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
        }
        std::cout << "SpectrumMembership " << name << " full=" << full
                  << " vertices=" << fixture.mesh().getNumVerts() << " cubes=" << fixture.mesh().getNumCubes()
                  << " selected=" << input.getSelected().size() << " pending=" << fixture.pending() << '\n';
    }

    void preparations(const juce::String& name, const std::vector<ResponsiveUndoableAction*>& queued,
                      const juce::MouseEvent& physical, bool reverse = false) {
        REQUIRE(queued.size() == 2);
        for (const int index : { reverse ? 1 : 0, reverse ? 0 : 1 }) {
            queued[std::size_t(index)]->handleUpdateNowIfNeeded();
            Trace::settleSelection(fixture);
            record(name + (index == 0 ? "-vertex" : "-cube"), 4, physical);
        }
    }

    void repaired(const juce::String& name, const juce::MouseEvent& physical) {
        record(name + "-ui", 4, physical, false);
        const auto vertices = fixture.mesh().getVerts();
        const auto cubes = fixture.mesh().getCubes();
        const auto values = Trace::selectionValues(fixture);
        const auto raw = fixture.interactor.rasterizerSnapshot();
        const auto hover = fixture.pointer(physical.getPosition(), physical.mouseDownPosition.toInt());
        fixture.interactor.mouseMove(hover);
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        REQUIRE(Trace::selectionValues(fixture) == values);
        const auto after = fixture.interactor.rasterizerSnapshot();
        REQUIRE(&after.intercepts() == &raw.intercepts());
        record(name + "-hover", 1, hover);
    }

    Fixture& fixture;
    Trace::Updates& opposite;
    std::array<std::uint64_t, 13> baseline;
    Trace::SelectionObserver observer;
};

std::vector<ResponsiveUndoableAction*> create(Fixture& fixture, Evidence& evidence,
        const juce::String& name, juce::Point<int> start, bool moves) {
    const auto oldVertices = fixture.mesh().getVerts();
    const auto oldCubes = fixture.mesh().getCubes();
    fixture.interactor.mouseMove(fixture.pointer(start, start));
    evidence.record(name + "-before", 1, fixture.pointer(start, start));
    const auto down = fixture.pointer(start, start, right);
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.mesh().getVerts().size() == oldVertices.size() + VertCube::numVerts);
    REQUIRE(fixture.mesh().getCubes().size() == oldCubes.size() + 1);
    const auto membership = actions(fixture);
    REQUIRE(membership.size() == 2);
    evidence.record(name + "-down-sync", 2, down);
    evidence.preparations(name + "-down", membership, down);
    const auto inserted = Trace::selectionValues(fixture);
    if (moves) {
        for (int move = 1; move <= 2; ++move) {
            const auto event = fixture.pointer(start.translated(move * 7, move * -5), start, right);
            fixture.interactor.mouseDrag(event);
            evidence.record(name + "-move" + juce::String(move) + "-sync", 9, event);
            Trace::settleSelection(fixture);
            evidence.record(name + "-move" + juce::String(move) + "-ui", 4, event);
        }
        REQUIRE(Trace::selectionValues(fixture) != inserted);
    }
    const auto endpoint = fixture.interactor.state.currentMouse;
    const auto up = fixture.pointer(start.translated(80, 39), start);
    fixture.interactor.mouseUp(up);
    REQUIRE(fixture.interactor.state.currentMouse == endpoint);
    evidence.record(name + "-release-sync", 3, up);
    drain(fixture, actions(fixture));
    evidence.record(name + "-release-actions", 4, up);
    return membership;
}

juce::Point<int> hit(Fixture& fixture) {
    const auto raw = fixture.interactor.rasterizerSnapshot();
    std::vector<float> phases { 0.42f };
    for (const auto& intercept : raw.intercepts()) {
        if (intercept.cube != nullptr) {
            phases.push_back(intercept.x);
        }
    }
    for (const float phase : phases) {
        for (const float amplitude : { 0.35f, 0.03f, 0.97f }) {
            const auto pixel = Trace::selectionPixel(fixture, phase, amplitude);
            if (pixel.x < 12 || pixel.x > 588 || pixel.y < 6 || pixel.y > 254) {
                continue;
            }
            fixture.interactor.mouseMove(fixture.pointer(pixel, pixel));
            const auto& state = fixture.interactor.state;
            // Match the actual Selector priority: a hit, or a point admitted
            // away from the curve, must not be intercepted by a grip.
            if (state.currentVertex != nullptr && state.currentCube != nullptr
                    && state.values[PanelState::HighlitCorner] < 0
                    && (!state.mouseFlags[PanelState::WithinReshapeThresh]
                            || fixture.interactor.isCurrentVertexHit(pixel))) {
                return pixel;
            }
        }
    }
    FAIL("A real visible Spectrum cube hit is required");
    return {};
}

}

TEST_CASE("Original Spectrum Selector creation owns membership and a separate two-move inverse after Delay",
          "[cycle][original-spectrum-membership][history]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, {});
    for (const bool magnitude : { true, false }) {
        DYNAMIC_SECTION((magnitude ? "Magnitude" : "Phase")) {
            Trace::Updates opposite;
            Fixture fixture(magnitude, !magnitude, opposite);
            const auto delay = seedDelay(fixture);
            Evidence evidence(fixture, opposite);
            const auto before = Trace::selectionValues(fixture);
            const auto vertices = fixture.mesh().getVerts();
            const auto cubes = fixture.mesh().getCubes();
            const juce::String prefix(magnitude ? "accepted-magnitude-rt0" : "accepted-phase-rt1");
            const auto start = Trace::selectionPixel(fixture, 0.47f, 0.65f);
            const auto membership = create(fixture, evidence, prefix, start, true);
            const auto transformed = actions(fixture);
            REQUIRE(transformed.size() == 1);
            const auto edited = Trace::selectionValues(fixture);
            const auto event = fixture.pointer(start.translated(14, -10), start);
            fixture.watch().undo();
            drain(fixture, transformed);
            evidence.repaired(prefix + "-undo-transform", event);
            const auto inserted = Trace::selectionValues(fixture);
            fixture.watch().undo();
            evidence.record(prefix + "-undo-create-sync", 6, event, false);
            evidence.preparations(prefix + "-undo-create", membership, event, true);
            REQUIRE(fixture.mesh().getVerts() == vertices);
            REQUIRE(fixture.mesh().getCubes() == cubes);
            REQUIRE(Trace::selectionValues(fixture) == before);
            fixture.watch().undo();
            drain(fixture, delay);
            evidence.record(prefix + "-delay-undo", 6, event);
            fixture.watch().redo();
            drain(fixture, delay);
            evidence.record(prefix + "-delay-redo", 7, event);
            fixture.watch().redo();
            evidence.record(prefix + "-redo-create-sync", 7, event, false);
            evidence.preparations(prefix + "-redo-create", membership, event);
            REQUIRE(Trace::selectionValues(fixture) == inserted);
            fixture.watch().redo();
            drain(fixture, transformed);
            REQUIRE(Trace::selectionValues(fixture) == edited);
            evidence.repaired(prefix + "-redo-transform", event);
        }
    }
}

TEST_CASE("Original Spectrum duplicate collision rejects membership and continues into an existing-point drag",
          "[cycle][original-spectrum-membership][collision][history]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, {});
    Trace::Updates opposite;
    Fixture fixture(true, true, opposite);
    seedDelay(fixture);
    Evidence evidence(fixture, opposite);
    const auto start = Trace::selectionPixel(fixture, 0.47f, 0.65f);
    const auto membership = create(fixture, evidence, "rejected-magnitude-warm", start, false);
    const auto before = Trace::selectionValues(fixture);
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    fixture.interactor.mouseMove(fixture.pointer(start, start));
    evidence.record("rejected-magnitude-before", 1, fixture.pointer(start, start));
    const auto down = fixture.pointer(start, start, right);
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.mesh().getVerts() == vertices);
    REQUIRE(fixture.mesh().getCubes() == cubes);
    REQUIRE(actions(fixture) == membership);
    evidence.record("rejected-magnitude-down", 2, down);
    for (int move = 1; move <= 2; ++move) {
        const auto event = fixture.pointer(start.translated(move * 7, move * -5), start, right);
        fixture.interactor.mouseDrag(event);
        evidence.record("rejected-magnitude-move" + juce::String(move) + "-sync", 9, event);
        Trace::settleSelection(fixture);
        evidence.record("rejected-magnitude-move" + juce::String(move) + "-ui", 4, event);
    }
    const auto edited = Trace::selectionValues(fixture);
    REQUIRE(edited != before);
    const auto up = fixture.pointer(start.translated(80, 39), start);
    fixture.interactor.mouseUp(up);
    const auto transformed = actions(fixture);
    REQUIRE(transformed.size() == 1);
    drain(fixture, transformed);
    evidence.record("rejected-magnitude-release", 3, up);
    fixture.watch().undo();
    drain(fixture, transformed);
    REQUIRE(Trace::selectionValues(fixture) == before);
    evidence.repaired("rejected-magnitude-undo", up);
    fixture.watch().redo();
    drain(fixture, transformed);
    REQUIRE(Trace::selectionValues(fixture) == edited);
    evidence.repaired("rejected-magnitude-redo", up);
}

TEST_CASE("Original Spectrum held Delete retires input and a real empty layer recovers through two cube creations",
          "[cycle][original-spectrum-membership][delete][recovery]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(juce::ModifierKeys::currentModifiers, {});
    Trace::Updates opposite;
    Fixture fixture(false, true, opposite);
    seedDelay(fixture);
    Evidence evidence(fixture, opposite);
    const auto before = Trace::selectionValues(fixture);
    const auto start = hit(fixture);
    const auto down = fixture.pointer(start, start, left);
    fixture.interactor.mouseDown(down);
    evidence.record("delete-phase-held-down", 2, down);
    for (int move = 1; move <= 2; ++move) {
        const auto event = fixture.pointer(start.translated(move * 7, move * -5), start, left);
        fixture.interactor.mouseDrag(event);
        Trace::settleSelection(fixture);
        evidence.record("delete-phase-held-move" + juce::String(move), 9, event);
    }
    REQUIRE(fixture.pending());
    const auto moved = Trace::selectionValues(fixture);
    REQUIRE(moved != before);
    fixture.key(juce::KeyPress::deleteKey);
    REQUIRE_FALSE(fixture.pending());
    const auto removed = actions(fixture);
    REQUIRE(removed.size() == 2);
    const auto up = fixture.pointer(start.translated(80, 39), start);
    evidence.record("delete-phase-sync", 10, up, false);
    evidence.preparations("delete-phase", removed, up);
    const auto deleted = Trace::selectionValues(fixture);
    const auto historyRows = fixture.watch().getUndoManager().getUndoDescriptions().size();
    REQUIRE(historyRows == 3);
    fixture.interactor.mouseUp(up);
    Trace::settleSelection(fixture);
    REQUIRE(Trace::selectionValues(fixture) == deleted);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == historyRows);
    evidence.record("delete-phase-stale-up", 3, up);
    fixture.watch().undo();
    drain(fixture, removed, true);
    REQUIRE(Trace::selectionValues(fixture) == moved);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == historyRows - 1);
    evidence.repaired("delete-phase-undo", up);
    fixture.watch().undo();
    // Undo opens a new transaction, so getActionsInCurrentTransaction cannot
    // retrieve this older coordinate row. Let its actual queued callback run.
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    Trace::settleSelection(fixture);
    REQUIRE(Trace::selectionValues(fixture) == before);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == historyRows - 2);
    evidence.repaired("delete-phase-undo-transform", up);

    auto& group = fixture.repo.get<MeshLibrary>("MeshLibrary").getLayerGroup(LayerGroups::GroupPhase);
    const int layers = group.size();
    fixture.surface.triggerButton(CycleTour::IdBttnAdd);
    REQUIRE(group.size() == layers + 1);
    fixture.surface.selectLayer(group.size() - 1);
    fixture.surface.AsyncUIUpdater::handleUpdateNowIfNeeded();
    Trace::settleSelection(fixture);
    REQUIRE(fixture.mesh().getVerts().empty());
    REQUIRE(fixture.mesh().getCubes().empty());
    evidence.record("recover-phase-empty-layer", 11, up);
    const auto first = create(fixture, evidence, "recover-phase-first",
            Trace::selectionPixel(fixture, 0.2f, 0.3f), false);
    REQUIRE(fixture.mesh().getNumCubes() == 1);
    const auto firstValues = Trace::selectionValues(fixture);
    const auto second = create(fixture, evidence, "recover-phase-second",
            Trace::selectionPixel(fixture, 0.7f, 0.6f), false);
    REQUIRE(fixture.mesh().getNumCubes() == 2);
    const auto recovered = Trace::selectionValues(fixture);
    fixture.watch().undo();
    drain(fixture, second, true);
    REQUIRE(Trace::selectionValues(fixture) == firstValues);
    evidence.repaired("recover-phase-undo-second", up);
    fixture.watch().undo();
    drain(fixture, first, true);
    REQUIRE(fixture.mesh().getVerts().empty());
    evidence.repaired("recover-phase-undo-first", up);
    fixture.watch().redo();
    drain(fixture, first);
    fixture.watch().redo();
    drain(fixture, second);
    REQUIRE(Trace::selectionValues(fixture) == recovered);
    evidence.repaired("recover-phase-redo-both", up);
    const auto selected = hit(fixture);
    fixture.interactor.mouseDown(fixture.pointer(selected, selected, left));
    fixture.interactor.mouseUp(fixture.pointer(selected, selected));
    Trace::settleSelection(fixture);
    REQUIRE_FALSE(fixture.interactor.getSelected().empty());
    fixture.key(juce::KeyPress::backspaceKey);
    const auto erased = actions(fixture);
    REQUIRE(erased.size() == 2);
    evidence.record("recover-phase-backspace-sync", 12, fixture.pointer(selected, selected), false);
    drain(fixture, erased);
    evidence.record("recover-phase-backspace-actions", 4, fixture.pointer(selected, selected));
    REQUIRE(fixture.mesh().getNumCubes() < 2);
}
