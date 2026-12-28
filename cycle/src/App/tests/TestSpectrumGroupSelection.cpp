#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <set>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Voices/SynthesizerVoice.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/MorphPositioner.h>

#include "Support/OriginalSpectrumTrace.h"
#include "../CycleMorphDocument.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../Updating/DynamicDetailUpdater.h"

namespace {

namespace Trace = OriginalSpectrumTrace;
constexpr auto originalEnvironment = "CYCLE_SPECTRUM_GROUP_ORIGINAL_DIR";
constexpr auto evidenceEnvironment = "CYCLE_SPECTRUM_GROUP_EVIDENCE_DIR";

struct InputAccess : Interactor {
    static auto morph() { return &InputAccess::getModPosition; }
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
};

struct PanelAccess : Panel {
    static auto texture() { return &PanelAccess::grabTex; }
};

template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct SelectedLines {
    using Type = std::set<VertCube*> CollisionDetector::*;
    friend Type member(SelectedLines);
};

struct ComparisonCount {
    using Type = int CollisionDetector::*;
    friend Type member(ComparisonCount);
};

struct VoiceFlags {
    using Type = SynthFlag SynthesizerVoice::*;
    friend Type member(VoiceFlags);
};

template struct PrivateRead<SelectedLines, &CollisionDetector::selectedLines>;
template struct PrivateRead<ComparisonCount, &CollisionDetector::numMeshCubes>;
template struct PrivateRead<VoiceFlags, &SynthesizerVoice::flags>;

struct Fixture : Trace::Fixture {
    Fixture(bool magnitude, bool realtime, int links, bool selectRight, Trace::Updates& opposite) :
            texture (panel) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::SelectWithRight) = selectRight;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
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
        watch().reset();
    }

    Mesh& mesh() { return *interactor.getMesh(); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    int marqueeButton() const {
        return repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::SelectWithRight) == 1
                ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::rightButtonModifier;
    }
    Trace::SelectionTexture texture;
};

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> pixel, juce::Point<int> start, int flags) {
    const juce::ModifierKeys modifiers(flags);
    juce::ModifierKeys::currentModifiers = modifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), pixel.toFloat(), modifiers,
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1), start.toFloat(),
             juce::Time(1), 1, pixel != start };
}

void point(juce::MemoryOutputStream& bytes, Vertex2 value) {
    bytes.writeFloat(value.x);
    bytes.writeFloat(value.y);
}

void rectangle(juce::MemoryOutputStream& bytes, juce::Rectangle<int> value) {
    for (const int field : { value.getX(), value.getY(), value.getWidth(), value.getHeight() }) {
        bytes.writeInt(field);
    }
}

void points(juce::MemoryOutputStream& bytes, const std::vector<Vertex2>& values) {
    bytes.writeInt(int(values.size()));
    for (const auto value : values) {
        point(bytes, value);
    }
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

int cubeIndex(Fixture& fixture, const VertCube* cube) {
    const auto& cubes = fixture.mesh().getCubes();
    const auto found = std::find(cubes.begin(), cubes.end(), cube);
    REQUIRE(found != cubes.end());
    return int(found - cubes.begin());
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

struct BoxCallback {
    int kind {};
    juce::Rectangle<int> bounds;
    std::vector<Vertex2> corners;
};

struct BoxObserver final : InteractorListener {
    explicit BoxObserver(Interactor& input) : input(input) { input.addListener(this); }
    ~BoxObserver() override { input.removeListener(this); }
    void selectionChanged(Mesh*, const std::vector<VertexFrame>&) override { capture(1); }
    void focusGained(Interactor*) override { capture(2); }
    void capture(int kind) { callbacks.push_back({ kind, input.finalSelection, input.selectionCorners }); }
    Interactor& input;
    std::vector<BoxCallback> callbacks;
};

void evidence(Fixture& fixture, Trace::SelectionObserver& observer, const BoxObserver& boxes,
              const Trace::Updates& opposite, const std::array<std::uint64_t, 13>& baseline,
              const juce::String& name, int event, const juce::MouseEvent& inputEvent) {
    Trace::selectionEvidence(fixture, observer, opposite, baseline, name, event, inputEvent.getPosition(),
            inputEvent.mods.getRawFlags(), -1, 0, originalEnvironment, evidenceEnvironment);
    auto& input = fixture.interactor;
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    for (const auto* values : { &input.state.singleXY, &input.state.singleHorz,
                              &input.state.singleAll, &input.state.selectedFrame }) {
        frames(bytes, fixture, *values);
    }
    for (const auto value : { input.state.currentMouse, input.state.lastMouse, input.state.start }) {
        point(bytes, value);
    }
    rectangle(bytes, input.selection);
    rectangle(bytes, input.finalSelection);
    points(bytes, input.selectionCorners);
    points(bytes, input.state.cornersStart);
    points(bytes, input.state.pivots);
    const auto* texture = fixture.panel.*PanelAccess::texture();
    REQUIRE(texture != nullptr);
    for (const float value : { texture->rect.getX(), texture->rect.getY(),
                              texture->rect.getWidth(), texture->rect.getHeight() }) {
        bytes.writeFloat(value);
    }
    for (const bool value : input.state.flags) {
        bytes.writeInt(value);
    }
    for (const bool value : input.state.mouseFlags) {
        bytes.writeInt(value);
    }
    bytes.writeInt((input.*InputAccess::transform()).isPending());
    const auto raw = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interaction = (input.*InputAccess::morph())(true);
    auto& rasterizer = fixture.repo.get<GraphicRasterizer>(input.layerType == LayerGroups::GroupSpect
            ? "SpectRasterizer" : "PhaseRasterizer");
    const auto graphical = rasterizer.getMorphPosition();
    for (const auto* morph : { &raw, &interaction, &graphical }) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
            bytes.writeFloat(morph->depthAt(dimension));
        }
    }
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (const auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                             updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    bytes.writeInt(rasterizer.getRequest().lowResCurves);
    bytes.writeInt(input.rasterizerSnapshot().wrapsVertices());
    bytes.writeInt(input.isCurrentMeshActive());
    bytes.writeInt(fixture.panel.getLayerScratchChannel());
    for (const int dimension : { Vertex::Phase, Vertex::Amp }) {
        bytes.writeFloat(input.vertexLimits[dimension].getStart());
        bytes.writeFloat(input.vertexLimits[dimension].getEnd());
    }
    const auto& collider = input.getCollisionDetector();
    std::vector<int> colliderIds;
    for (auto* cube : collider.*member(SelectedLines {})) {
        colliderIds.push_back(cubeIndex(fixture, cube));
    }
    std::sort(colliderIds.begin(), colliderIds.end());
    bytes.writeInt(int(colliderIds.size()));
    for (const int id : colliderIds) {
        bytes.writeInt(id);
    }
    bytes.writeInt(collider.*member(ComparisonCount {}));
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(actions);
    bytes.writeInt(actions.size());
    for (const auto* action : actions) {
        auto* responsive = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(action));
        bytes.writeString(responsive != nullptr ? responsive->getDescription() : juce::String());
        bytes.writeInt(responsive != nullptr && responsive->isUpdatePending());
    }
    auto* other = input.getOppositeInteractor();
    cachedReference(bytes, fixture.mesh().getVerts(), other->state.currentVertex);
    cachedReference(bytes, fixture.mesh().getCubes(), other->state.currentCube);
    point(bytes, other->state.currentMouse);
    for (const auto* values : { &other->state.singleXY, &other->state.singleHorz,
                              &other->state.singleAll, &other->state.selectedFrame }) {
        frames(bytes, fixture, *values, true);
    }
    REQUIRE(boxes.callbacks.size() == observer.callbacks.size());
    bytes.writeInt(int(boxes.callbacks.size()));
    for (const auto& callback : boxes.callbacks) {
        bytes.writeInt(callback.kind);
        rectangle(bytes, callback.bounds);
        points(bytes, callback.corners);
    }
    // The unchanged authored writer owns raw/paint. Only the actual displayed
    // frequency column is added here; this does not claim all-grid DSP parity.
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
    const auto availability = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").availability();
    for (const bool value : { availability.time, availability.magnitude, availability.phase }) {
        bytes.writeInt(value);
    }
    const auto& synth = fixture.repo.get<SynthAudioSource>("SynthAudioSource").synth;
    bytes.writeInt(synth.getNumVoices());
    for (int index = 0; index < synth.getNumVoices(); ++index) {
        const auto* voice = dynamic_cast<const SynthesizerVoice*>(synth.getVoice(index));
        REQUIRE(voice != nullptr);
        const auto& flags = voice->*member(VoiceFlags {});
        for (const bool value : { flags.haveTime, flags.haveFilter, flags.haveFFTPhase, flags.playing }) {
            bytes.writeInt(value);
        }
    }
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name + ".group.bin").loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes.getDataSize());
        REQUIRE(std::memcmp(expected.getData(), bytes.getData(), expected.getSize()) == 0);
    }
    const auto directory = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (directory.isNotEmpty()) {
        const auto file = juce::File(directory).getChildFile(name + ".group.bin");
        REQUIRE(file.getParentDirectory().createDirectory().wasOk());
        REQUIRE(file.replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
    std::cout << "SpectrumGroup " << name << " selected=" << input.getSelected().size()
              << " frames=" << input.state.selectedFrame.size() << " callbacks=" << observer.callbacks.size()
              << " collider=" << colliderIds.size() << " comparisons=" << collider.*member(ComparisonCount {})
              << " intent=" << input.state.flags[PanelState::DidIncrementalMeshChange]
              << " pending=" << (input.*InputAccess::transform()).isPending() << '\n';
}

ResponsiveUndoableAction& currentAction(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch().getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* action = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(action != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(action);
}

void drain(Fixture& fixture, ResponsiveUndoableAction* action = nullptr) {
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    Trace::settleSelection(fixture);
    if (action != nullptr) {
        action->handleUpdateNowIfNeeded();
        Trace::settleSelection(fixture);
    }
}

ResponsiveUndoableAction& seedDelay(Fixture& fixture) {
    auto& controls = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* slider = controls.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(slider != nullptr);
    controls.sliderDragStarted(slider);
    slider->setValue(slider->getValue() < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    controls.sliderValueChanged(slider);
    controls.sliderDragEnded(slider);
    controls.handleUpdateNowIfNeeded();
    auto& recorded = currentAction(fixture);
    drain(fixture, &recorded);
    return recorded;
}

juce::Point<int> handle(Fixture& fixture, int edge) {
    const auto& corners = fixture.interactor.selectionCorners;
    REQUIRE(corners.size() == 4);
    if (edge == PanelState::MoveHandle) {
        return fixture.interactor.finalSelection.getCentre();
    }
    const auto centre = (corners[std::size_t(edge)] + corners[std::size_t((edge + 1) % 4)]) * 0.5f;
    return { juce::roundToInt(centre.x), juce::roundToInt(centre.y) };
}

juce::Point<int> ordinaryHit(Fixture& fixture, float phase, VertCube* expected = nullptr) {
    for (const float amplitude : { 0.03f, 0.97f, 0.35f }) {
        const auto pixel = Trace::selectionPixel(fixture, phase, amplitude);
        fixture.interactor.mouseMove(pointer(fixture, pixel, pixel, 0));
        const auto& state = fixture.interactor.state;
        if (state.currentVertex != nullptr && state.currentCube != nullptr
                && (expected == nullptr || expected == state.currentCube)
                && state.values[PanelState::HighlitCorner] < 0
                && !state.mouseFlags[PanelState::WithinReshapeThresh]) {
            return pixel;
        }
    }
    FAIL("The shipping Spectrum needs an ordinary point route outside the cached box and reshape band");
    return {};
}

struct Capture {
    Fixture& fixture;
    Trace::Updates& opposite;
    Trace::SelectionObserver observer;
    BoxObserver boxes;
    std::array<std::uint64_t, 13> baseline;

    Capture(Fixture& fixture, Trace::Updates& opposite) :
            fixture  (fixture)
        ,   opposite (opposite)
        ,   observer (fixture)
        ,   boxes    (fixture.interactor)
        ,   baseline (fixture.counts()) {
    }
    void record(const juce::String& name, int event, const juce::MouseEvent& input) {
        evidence(fixture, observer, boxes, opposite, baseline, name, event, input);
    }
};

void selectGroup(Capture& capture, const juce::String& prefix) {
    auto& fixture = capture.fixture;
    const juce::Point<int> start(0, 0), end(601, 261);
    const int keys = fixture.marqueeButton() | juce::ModifierKeys::shiftModifier;
    const auto down = pointer(fixture, start, start, keys);
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::BoxSelecting);
    capture.record(prefix + "-select-down", 2, down);
    const auto move = pointer(fixture, end, start, keys);
    fixture.interactor.mouseDrag(move);
    REQUIRE(fixture.interactor.getSelected().size() >= 2);
    capture.record(prefix + "-select-move", 9, move);
    const auto up = pointer(fixture, end, start, 0);
    fixture.interactor.mouseUp(up);
    capture.record(prefix + "-select-up", 3, up);
    drain(fixture);
    REQUIRE(fixture.interactor.selectionCorners.size() == 4);
    REQUIRE_FALSE(fixture.interactor.state.selectedFrame.empty());
    capture.record(prefix + "-select-ui", 4, up);
}

void warmCollider(Capture& capture, int kind, const juce::String& prefix) {
    if (kind == 0) {
        return;
    }
    auto& fixture = capture.fixture;
    const auto start = ordinaryHit(fixture, 0.42f);
    const auto before = Trace::selectionValues(fixture);
    const auto down = pointer(fixture, start, start, juce::ModifierKeys::leftButtonModifier);
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
    if (kind == 1) {
        const float inward = fixture.interactor.state.currentVertex->values[Vertex::Amp] < 0.5f ? -1.f : 1.f;
        for (int update = 1; update <= 2; ++update) {
            const auto move = pointer(fixture, start.translated(0, juce::roundToInt(inward * 2 * update)), start,
                    juce::ModifierKeys::leftButtonModifier);
            fixture.interactor.mouseDrag(move);
            drain(fixture);
        }
        fixture.interactor.mouseUp(pointer(fixture, start, start, 0));
        auto& action = currentAction(fixture);
        drain(fixture, &action);
        REQUIRE(Trace::selectionValues(fixture) != before);
        fixture.watch().undo();
        REQUIRE(Trace::selectionValues(fixture) == before);
        drain(fixture, &action);
    } else {
        fixture.interactor.mouseUp(pointer(fixture, start, start, 0));
        auto& panel = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
        auto* slider = dynamic_cast<juce::Slider*>(panel.getComponent(CycleTour::TargCrvSlider));
        REQUIRE(slider != nullptr);
        REQUIRE(slider->isEnabled());
        const double previous = slider->getValue();
        panel.sliderDragStarted(slider);
        for (const double value : { 0.23, 0.67, previous }) {
            slider->setValue(value, juce::sendNotificationSync);
            drain(fixture);
        }
        panel.sliderDragEnded(slider);
        drain(fixture);
    }
    REQUIRE_FALSE((fixture.interactor.getCollisionDetector().*member(SelectedLines {})).empty());
    capture.record(prefix + "-warm-ui", 10, pointer(fixture, start, start, 0));
    // Clear is an actual inside-box route. Establish that box through marquee;
    // this does not call collider setup or replace its point/scalar-warmed cache.
    selectGroup(capture, prefix + "-warm");
    const auto clearPosition = handle(fixture, PanelState::MoveHandle);
    const auto clear = pointer(fixture, clearPosition, clearPosition,
            juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::commandModifier);
    fixture.interactor.mouseDown(clear);
    REQUIRE(fixture.interactor.state.actionState == PanelState::Idle);
    REQUIRE(fixture.interactor.getSelected().empty());
    REQUIRE(fixture.interactor.state.selectedFrame.empty());
    capture.record(prefix + "-warm-clear-down", 2, clear);
    const auto up = pointer(fixture, clearPosition, clearPosition, 0);
    fixture.interactor.mouseUp(up);
    capture.record(prefix + "-warm-clear-up", 3, up);
    drain(fixture);
    capture.record(prefix + "-warm-clear-ui", 4, up);
    fixture.watch().reset();
}

void addAlias(Capture& capture, const juce::String& prefix) {
    auto& fixture = capture.fixture;
    auto* original = fixture.interactor.getSelected().front();
    auto* cube = fixture.interactor.getClosestLine(original);
    REQUIRE(cube != nullptr);
    auto& morph = fixture.repo.get<CycleMorphDocument>("CycleMorphDocument");
    REQUIRE(morph.setValue(Vertex::Blue, original->values[Vertex::Blue] < 0.5f ? 0.95 : 0.05));
    REQUIRE(fixture.products.prepare(58).status == GraphicProductsSource::Status::Ready);
    REQUIRE(SpectrumGraphicSource(fixture.repo).prepareCrossSection().status == SpectrumGraphicSource::Status::Ready);
    fixture.interactor.performUpdate(Update);
    const auto hit = ordinaryHit(fixture, original->values[Vertex::Phase], cube);
    REQUIRE(fixture.interactor.state.currentVertex != original);
    const auto down = pointer(fixture, hit, hit,
            juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::shiftModifier);
    const auto count = fixture.interactor.getSelected().size();
    fixture.interactor.mouseDown(down);
    REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
    REQUIRE(fixture.interactor.getSelected().size() == count + 1);
    fixture.interactor.mouseUp(pointer(fixture, hit, hit, 0));
    drain(fixture);
    std::unordered_set<Vertex*> unique;
    for (const auto& frame : fixture.interactor.state.selectedFrame) {
        unique.insert(frame.vert);
    }
    REQUIRE(unique.size() < fixture.interactor.state.selectedFrame.size());
    capture.record(prefix + "-alias-ui", 10, pointer(fixture, hit, hit, 0));
}

}

TEST_CASE("Original Spectrum marquee and Clear preserve cumulative selection and literal button completion",
          "[cycle][original-spectrum-group][marquee]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool magnitude : { true, false }) {
        for (const bool right : { false, true }) {
            CAPTURE(magnitude, right);
            Trace::Updates opposite;
            Fixture fixture(magnitude, false, 7, right, opposite);
            Capture capture(fixture, opposite);
            const auto prefix = juce::String(magnitude ? "magnitude" : "phase") + "-marquee-right" + juce::String(int(right));
            const auto original = Trace::selectionValues(fixture);
            const juce::Point<int> start(0, 0), expanded(601, 261), shrunk(100, 70);
            const int keys = fixture.marqueeButton() | juce::ModifierKeys::shiftModifier;
            const auto hover = pointer(fixture, start, start, 0);
            fixture.interactor.mouseMove(hover);
            capture.record(prefix + "-before", 1, hover);
            const auto down = pointer(fixture, start, start, keys);
            fixture.interactor.mouseDown(down);
            REQUIRE(fixture.interactor.state.actionState == PanelState::BoxSelecting);
            capture.record(prefix + "-down", 2, down);
            const auto notifications = capture.observer.callbacks.size();
            std::vector<Vertex*> selected;
            for (int update = 1; update <= 3; ++update) {
                const auto position = update == 2 ? shrunk : expanded;
                const auto move = pointer(fixture, position, start,
                        keys | (update == 3 ? juce::ModifierKeys::commandModifier : 0));
                fixture.interactor.mouseDrag(move);
                if (update == 1) {
                    selected = fixture.interactor.getSelected();
                    REQUIRE(selected.size() >= 2);
                } else if (update == 2) {
                    REQUIRE(fixture.interactor.getSelected() == selected);
                } else {
                    REQUIRE(fixture.interactor.getSelected().empty());
                }
                const auto phase = prefix + "-move" + juce::String(update);
                capture.record(phase + "-sync", 9, move);
                drain(fixture);
                REQUIRE(capture.observer.callbacks.size() == notifications);
                capture.record(phase + "-ui", 4, move);
            }
            const auto up = pointer(fixture, shrunk, start, 0);
            fixture.interactor.mouseUp(up);
            capture.record(prefix + "-release", 3, up);
            drain(fixture);
            capture.record(prefix + "-release-ui", 4, up);
            selectGroup(capture, prefix);
            REQUIRE(Trace::selectionValues(fixture) == original);
            REQUIRE_FALSE(fixture.watch().getHaveEdited());
            REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
            for (std::size_t index = 0; index < 7; ++index) {
                REQUIRE(fixture.counts()[index] == capture.baseline[index]);
            }
            const auto centre = handle(fixture, PanelState::MoveHandle);
            fixture.interactor.mouseMove(pointer(fixture, centre, centre, 0));
            const auto clear = pointer(fixture, centre, centre,
                    juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::commandModifier);
            fixture.interactor.mouseDown(clear);
            REQUIRE(fixture.interactor.state.actionState == PanelState::Idle);
            REQUIRE(fixture.interactor.getSelected().empty());
            REQUIRE(fixture.interactor.state.selectedFrame.empty());
            REQUIRE(fixture.interactor.selectionCorners.empty());
            capture.record(prefix + "-clear-down", 2, clear);
            for (int update = 1; update <= 2; ++update) {
                const auto move = pointer(fixture, centre.translated(3 * update, -2 * update), centre,
                        juce::ModifierKeys::rightButtonModifier);
                fixture.interactor.mouseDrag(move);
                REQUIRE(fixture.interactor.state.actionState == (right ? PanelState::DraggingVertex : PanelState::Idle));
                capture.record(prefix + "-clear-move" + juce::String(update), 9, move);
                drain(fixture);
            }
            const auto release = pointer(fixture, centre.translated(50, 20), centre, 0);
            fixture.interactor.mouseUp(release);
            const auto edited = Trace::selectionValues(fixture);
            ResponsiveUndoableAction* transform = right ? &currentAction(fixture) : nullptr;
            drain(fixture, transform);
            capture.record(prefix + "-clear-release-ui", 4, release);
            if (right) {
                REQUIRE(edited != original);
                fixture.watch().undo();
                REQUIRE(Trace::selectionValues(fixture) == original);
                drain(fixture, transform);
                capture.record(prefix + "-clear-undo-ui", 6, release);
                fixture.watch().redo();
                REQUIRE(Trace::selectionValues(fixture) == edited);
                drain(fixture, transform);
                capture.record(prefix + "-clear-redo-ui", 7, release);
            } else {
                REQUIRE(edited == original);
                REQUIRE_FALSE(fixture.watch().getHaveEdited());
                REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
            }
        }
    }
}

TEST_CASE("Original Spectrum five handles retain aliases pivots collider state and one transform inverse",
          "[cycle][original-spectrum-group][handles]") {
    struct Route {
        bool magnitude;
        int edge;
        bool realtime;
        int links;
        bool centred;
        int warm;
        const char* variant;
    };
    const std::array<Route, 7> routes {{
        { true, 0, false, 7, false, 0, "ordinary" },
        { true, 1, true, 0, true, 0, "zero-first" },
        { true, 2, false, 7, true, 0, "alias" },
        { false, 3, true, 7, false, 0, "clamped" },
        { false, 4, false, 7, false, 0, "net-zero" },
        { false, 4, true, 0, false, 1, "point-pressure" },
        { true, 4, true, 7, false, 2, "scalar-pressure" }
    }};
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& route : routes) {
        CAPTURE(route.magnitude, route.edge, route.variant);
        Trace::Updates opposite;
        Fixture fixture(route.magnitude, route.realtime, route.links, false, opposite);
        Capture capture(fixture, opposite);
        const auto prefix = juce::String(route.magnitude ? "magnitude" : "phase") + "-handle"
                + juce::String(route.edge) + "-" + route.variant;
        const auto before = pointer(fixture, { 0, 0 }, { 0, 0 }, 0);
        fixture.interactor.mouseMove(before);
        capture.record(prefix + "-before", 1, before);
        warmCollider(capture, route.warm, prefix);
        auto& delay = seedDelay(fixture);
        selectGroup(capture, prefix);
        if (juce::String(route.variant) == "alias") {
            addAlias(capture, prefix);
        }
        const auto original = Trace::selectionValues(fixture);
        const auto start = handle(fixture, route.edge);
        const int key = route.centred ? juce::ModifierKeys::commandModifier : 0;
        const auto hover = pointer(fixture, start, start, key);
        fixture.interactor.mouseMove(hover);
        REQUIRE(fixture.interactor.state.values[PanelState::HighlitCorner] == route.edge);
        capture.record(prefix + "-hover", 1, hover);
        const auto down = pointer(fixture, start, start, key | juce::ModifierKeys::leftButtonModifier);
        fixture.interactor.mouseDown(down);
        REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
        capture.record(prefix + "-down", 2, down);
        const auto notifications = capture.observer.callbacks.size();
        for (int update = 1; update <= 2; ++update) {
            const auto variant = juce::String(route.variant);
            const bool zero = (variant == "zero-first" && update == 1) || (variant == "net-zero" && update == 2);
            const auto position = zero ? start : variant == "clamped" ? start.translated(0, 400 * update)
                    : route.warm != 0 ? start.translated(240 * update, 14 * update)
                                      : start.translated(12 * update, -8 * update);
            const auto move = pointer(fixture, position, start, key | juce::ModifierKeys::leftButtonModifier);
            fixture.interactor.mouseDrag(move);
            REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
            const auto phase = prefix + "-move" + juce::String(update);
            capture.record(phase + "-sync", 9, move);
            drain(fixture);
            REQUIRE(capture.observer.callbacks.size() == notifications);
            capture.record(phase + "-ui", 4, move);
        }
        const auto edited = Trace::selectionValues(fixture);
        const auto up = pointer(fixture, start.translated(75, 30), start, 0);
        fixture.interactor.mouseUp(up);
        capture.record(prefix + "-release-sync", 3, up);
        auto* transform = edited != original ? &currentAction(fixture) : nullptr;
        drain(fixture, transform);
        capture.record(prefix + "-release-ui", 4, up);
        REQUIRE(currentAction(fixture).getDescription() == (transform != nullptr ? "Transform Vertices" : delay.getDescription()));
        if (transform != nullptr) {
            fixture.watch().undo();
            REQUIRE(Trace::selectionValues(fixture) == original);
            capture.record(prefix + "-undo-sync", 6, up);
            drain(fixture, transform);
            capture.record(prefix + "-undo-ui", 4, up);
        }
        fixture.watch().undo();
        drain(fixture, &delay);
        REQUIRE(Trace::selectionValues(fixture) == original);
        capture.record(prefix + "-delay-undo-ui", 6, up);
        fixture.watch().redo();
        drain(fixture, &delay);
        REQUIRE(Trace::selectionValues(fixture) == original);
        capture.record(prefix + "-delay-redo-ui", 7, up);
        if (transform != nullptr) {
            fixture.watch().redo();
            REQUIRE(Trace::selectionValues(fixture) == edited);
            capture.record(prefix + "-redo-sync", 7, up);
            drain(fixture, transform);
            capture.record(prefix + "-redo-ui", 4, up);
        }
    }
}
