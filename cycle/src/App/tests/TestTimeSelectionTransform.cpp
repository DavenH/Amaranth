#include <algorithm>
#include <array>
#include <cstring>
#include <iostream>
#include <set>
#include <unordered_set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>
#include <UI/VisualDsp.h>

#include "Support/CycleTestHarness.h"
#include "Support/OriginalTimeSelectionTransform.h"
#include "../CycleMeshLibraryConfig.h"
#include "../CycleMorphDocument.h"
#include "../GraphicProductsSource.h"
#include "../KeyboardInputHandler.h"
#include "../TimeGraphicSource.h"
#include "../../Curve/Rasterization/Rasterizer/GraphicRasterizer.h"
#include "../../Inter/WaveformInter2D.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"
#include "../../UI/VertexPanels/Waveform2D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/Widgets/HSlider.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"
#include "../CycleTour.h"

namespace {

constexpr int group = LayerGroups::GroupTime;
using Values = std::array<float, Vertex::numElements>;

struct TextureAccess : Panel {
    static auto member() { return &TextureAccess::grabTex; }
};

struct MorphAccess : Interactor {
    static auto member() { return &MorphAccess::getModPosition; }
};

// Explicit-instantiation access reads the actual collider cache without changing
// production visibility or substituting a validator in this original trace.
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

template struct PrivateRead<SelectedLines, &CollisionDetector::selectedLines>;
template struct PrivateRead<ComparisonCount, &CollisionDetector::numMeshCubes>;

juce::MouseEvent pointer(juce::Component& component, juce::Point<int> position,
                         juce::Point<int> pressed, int buttons, int modifiers = 0, bool dragged = false) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
             juce::ModifierKeys(buttons | modifiers), 1.f, 0.f, 0.f, 0.f, 0.f, &component, &component,
             juce::Time(1), pressed.toFloat(), juce::Time(1), 1, dragged };
}

struct Updates final : Updateable::Listener {
    void preUpdateHook(int type) override {
        updates += type == Update;
        reductions += type == ReduceDetail;
        restores += type == RestoreDetail;
    }
    std::size_t updates {};
    std::size_t reductions {};
    std::size_t restores {};
};

struct Fixture {
    Fixture(bool realtime = false, int links = 7) :
            repo       (harness.getRepo())
        ,   library    (repo.get<MeshLibrary>("MeshLibrary"))
        ,   interactor (repo.get<WaveformInter2D>("WaveformInter2D"))
        ,   panel      (repo.get<Waveform2D>("Waveform2D"))
        ,   rasterizer (repo.get<TimeRasterizer>("TimeRasterizer"))
        ,   watcher    (repo.get<EditWatcher>("EditWatcher")) {
        CycleMeshLibraryConfig::configure(library);
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(group, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
            settings.getGlobalSetting(AppSettings::LinkYellow) = (links & 1) != 0;
            settings.getGlobalSetting(AppSettings::LinkRed) = (links & 2) != 0;
            settings.getGlobalSetting(AppSettings::LinkBlue) = (links & 4) != 0;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            canvas = panel.getComponent();
            REQUIRE(canvas != nullptr);
            canvas->setSize(600, 260);
            auto& surface = repo.get<Waveform3D>("Waveform3D");
            surface.Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
            panel.getZoomPanel()->rect = ZoomRect(0.f, 0.f, 1.f, 1.f);
            repo.get<SynthAudioSource>("SynthAudioSource").getEqualizer().parameters().setEnabled(false);
            rasterizer.setNoiseSeed(713);
            GraphicProductsSource products(repo);
            REQUIRE(products.prepare(surface.getWindowWidthPixels()).status == GraphicProductsSource::Status::Ready);
            REQUIRE(TimeGraphicSource(repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
            interactor.performUpdate(Update);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        interactor.clearSelectedAndCurrent();
        interactor.resetFinalSelection();
        interactor.AsyncUIUpdater::handleUpdateNowIfNeeded();
        auto& texture = panel.*TextureAccess::member();
        oldTexture = texture;
        if (texture == nullptr) {
            texture = &handle;
        }
        rasterizer.addListener(&raw);
        auto& updater = repo.get<VisualDspUpdater>("VisualDspUpdater");
        updater.getTimeProcessor()->addListener(&time);
        watcher.reset();
    }

    ~Fixture() {
        auto& texture = panel.*TextureAccess::member();
        if (texture == &handle) {
            texture = oldTexture;
        }
    }

    Mesh& mesh() { return *library.getCurrentMesh(group); }
    juce::Point<int> pixel(float phase, float amplitude) {
        return { juce::roundToInt(panel.sx(phase)), juce::roundToInt(panel.sy(amplitude)) };
    }
    int index(Vertex* vertex) {
        const auto& vertices = mesh().getVerts();
        const auto found = std::find(vertices.begin(), vertices.end(), vertex);
        return found == vertices.end() ? -1 : int(found - vertices.begin());
    }
    void down(juce::Point<int> point, int keys = 0, int button = juce::ModifierKeys::leftButtonModifier) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(keys);
        interactor.mouseMove(pointer(*canvas, point, point, 0, keys));
        interactor.mouseDown(pointer(*canvas, point, point, button, keys));
    }
    void drag(juce::Point<int> point, juce::Point<int> start, int keys = 0,
              int button = juce::ModifierKeys::leftButtonModifier) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(keys);
        interactor.mouseDrag(pointer(*canvas, point, start, button, keys, true));
    }
    void up(juce::Point<int> point, juce::Point<int> start, int keys = 0) {
        interactor.mouseUp(pointer(*canvas, point, start, 0, keys, true));
    }
    void drain() { interactor.AsyncUIUpdater::handleUpdateNowIfNeeded(); }

    // Updateable listeners have no unsubscribe and must outlive repository teardown.
    Updates raw, time;
    Texture handle;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    MeshLibrary& library;
    WaveformInter2D& interactor;
    Waveform2D& panel;
    TimeRasterizer& rasterizer;
    EditWatcher& watcher;
    juce::Component* canvas {};
    Texture* oldTexture {};
};

std::vector<Values> values(Fixture& fixture) {
    std::vector<Values> result(fixture.mesh().getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), fixture.mesh().getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

// Version 1: all coordinates; logical IDs; ordered selected-frame IDs/origin/last;
// marquee/final rectangles; corners/pivots/grip; raw samples; raw/interaction/graphic
// current+target morph, detail flags and seed; current Time columns.
void evidence(Fixture& fixture, const juce::String& name) {
    juce::MemoryOutputStream bytes;
    bytes.writeInt(1);
    const auto points = values(fixture);
    bytes.writeInt(int(points.size()));
    for (const auto& point : points) {
        for (float value : point) {
            bytes.writeFloat(value);
        }
    }
    const auto& selected = fixture.interactor.getSelected();
    bytes.writeInt(int(selected.size()));
    for (auto* vertex : selected) {
        bytes.writeInt(fixture.index(vertex));
    }
    const auto& frames = fixture.interactor.state.selectedFrame;
    bytes.writeInt(int(frames.size()));
    for (const auto& frame : frames) {
        bytes.writeInt(fixture.index(frame.vert));
        for (float value : { frame.origin.x, frame.origin.y, frame.lastValid.x, frame.lastValid.y }) {
            bytes.writeFloat(value);
        }
    }
    for (const auto bounds : { fixture.interactor.selection, fixture.interactor.finalSelection }) {
        for (int value : { bounds.getX(), bounds.getY(), bounds.getWidth(), bounds.getHeight() }) {
            bytes.writeInt(value);
        }
    }
    for (const auto* corners : { &fixture.interactor.selectionCorners, &fixture.interactor.state.pivots }) {
        bytes.writeInt(int(corners->size()));
        for (const auto& corner : *corners) {
            bytes.writeFloat(corner.x);
            bytes.writeFloat(corner.y);
        }
    }
    const auto grip = (fixture.panel.*TextureAccess::member())->rect;
    for (float value : { grip.getX(), grip.getY(), grip.getWidth(), grip.getHeight() }) {
        bytes.writeFloat(value);
    }
    const auto snapshot = fixture.interactor.rasterizerSnapshot();
    bytes.writeInt(snapshot.waveY().size());
    for (float value : snapshot.waveY()) {
        bytes.writeFloat(value);
    }
    const auto rawMorph = fixture.repo.getMorphPosition().getMorphPosition();
    const auto interactionMorph = (fixture.interactor.*MorphAccess::member())(true);
    const auto& graphicMorph = fixture.rasterizer.getMorphPosition();
    for (int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        for (const auto* morph : { &rawMorph, &interactionMorph, &graphicMorph }) {
            bytes.writeFloat((*morph)[dimension].getCurrentValue());
            bytes.writeFloat((*morph)[dimension].getTargetValue());
        }
    }
    bytes.writeInt(fixture.rasterizer.isDetailReduced());
    auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                         updater.getFFTProcessor(), updater.getFXProcessor() }) {
        auto* detail = dynamic_cast<DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        bytes.writeInt(detail->isDetailReduced());
    }
    bytes.writeInt(fixture.rasterizer.getNoiseSeed());
    auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
    {
        const juce::ScopedLock gate(visual.getCalculationLock());
        const auto& columns = visual.getTimeColumns();
        bytes.writeInt(int(columns.size()));
        for (const auto& column : columns) {
            bytes.writeInt(column.size());
            for (int index = 0; index < column.size(); ++index) {
                bytes.writeFloat(column[index]);
            }
        }
    }
    const auto copies = MeshOperationDiagnostics::counts();
    OriginalTimeSelectionTransform::requirePayload(name, bytes.getData(), bytes.getDataSize());
    std::cout << "TimeSelectionTrace " << name << " selected=" << selected.size() << " frames=" << frames.size()
              << " raw=" << fixture.raw.updates << " reduce=" << fixture.raw.reductions
              << " restore=" << fixture.raw.restores << " canonical=" << fixture.time.updates
              << " detail=" << fixture.rasterizer.isDetailReduced() << " dirty=" << fixture.watcher.getHaveEdited()
              << " undo=" << fixture.watcher.getUndoManager().canUndo() << " vertexCopies=" << copies.vertexCopies
              << " changed=" << fixture.interactor.state.flags[PanelState::DidMeshChange] << '\n';
    const auto directory = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_SELECTION_EVIDENCE_DIR", {});
    if (directory.isNotEmpty()) {
        const juce::File folder(directory);
        REQUIRE(folder.createDirectory().wasOk());
        REQUIRE(folder.getChildFile(name + ".bin").replaceWithData(bytes.getData(), bytes.getDataSize()));
    }
}

ResponsiveUndoableAction& action(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watcher.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* result = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(result != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(result);
}

void colliderState(Fixture& fixture, const juce::String& phase) {
    auto& collider = fixture.interactor.getCollisionDetector();
    const auto& selected = collider.*member(SelectedLines {});
    std::cout << "TimeSelectionCollider " << phase << " selected=" << selected.size()
              << " comparisons=" << collider.*member(ComparisonCount {}) << " selectedCubeIds=";
    for (auto* cube : selected) {
        const auto& cubes = fixture.mesh().getCubes();
        std::cout << std::find(cubes.begin(), cubes.end(), cube) - cubes.begin() << ',';
    }
    std::cout << '\n';
}

void selectGroup(Fixture& fixture) {
    fixture.interactor.deselectAll();
    std::vector<juce::Point<int>> hits;
    std::vector<VertCube*> cubes;
    for (int index = 0; index <= 32; ++index) {
        const auto pixel = fixture.pixel(float(index) / 32.f, 0.03f);
        fixture.interactor.mouseMove(pointer(*fixture.canvas, pixel, pixel, 0));
        auto* cube = fixture.interactor.state.currentCube;
        if (cube != nullptr && fixture.interactor.state.currentVertex != nullptr
                && !fixture.interactor.state.mouseFlags[PanelState::WithinReshapeThresh]
                && std::find(cubes.begin(), cubes.end(), cube) == cubes.end()) {
            cubes.push_back(cube);
            hits.push_back(pixel);
        }
    }
    REQUIRE(hits.size() >= 3);
    for (std::size_t index : { std::size_t(0), hits.size() / 2, hits.size() - 1 }) {
        const int keys = fixture.interactor.getSelected().empty() ? 0 : juce::ModifierKeys::shiftModifier;
        fixture.down(hits[index], keys);
        REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
        fixture.up(hits[index], hits[index], keys);
    }
    REQUIRE(fixture.interactor.getSelected().size() == 3);
    REQUIRE(fixture.interactor.selectionCorners.size() == 4);
    fixture.drain();
    fixture.watcher.reset();
}

juce::Point<int> handle(Fixture& fixture, int edge) {
    const auto& corners = fixture.interactor.selectionCorners;
    REQUIRE(corners.size() == 4);
    if (edge == 4) {
        return fixture.interactor.finalSelection.getCentre();
    }
    const auto centre = (corners[edge] + corners[(edge + 1) % 4]) * 0.5f;
    return { juce::roundToInt(centre.x), juce::roundToInt(centre.y) };
}

}

TEST_CASE("Original Time hidden marquee keeps cumulative intercept order and clears through actual right input",
          "[cycle][original-time-group][marquee]") {
    Fixture fixture;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    const auto before = values(fixture);
    const auto raw = fixture.raw.updates;
    const auto canonical = fixture.time.updates;
    const auto start = fixture.pixel(0.01f, 0.99f);
    const int shift = juce::ModifierKeys::shiftModifier;
    fixture.down(start, shift, juce::ModifierKeys::rightButtonModifier);
    REQUIRE(fixture.interactor.state.actionState == PanelState::BoxSelecting);
    evidence(fixture, "marquee-down");
    fixture.drag(fixture.pixel(0.98f, 0.01f), start, shift, juce::ModifierKeys::rightButtonModifier);
    const auto expanded = fixture.interactor.getSelected();
    REQUIRE(expanded.size() >= 3);
    std::vector<Vertex*> expected;
    const auto morph = (fixture.interactor.*MorphAccess::member())(true);
    const auto prepared = fixture.interactor.rasterizerSnapshot();
    for (const auto& intercept : prepared.intercepts()) {
        const auto pixel = fixture.pixel(intercept.x, intercept.y);
        if (intercept.cube != nullptr && fixture.interactor.selection.contains(pixel)) {
            auto* vertex = intercept.cube->findClosestVertex(morph);
            if (std::find(expected.begin(), expected.end(), vertex) == expected.end()) {
                expected.push_back(vertex);
            }
        }
    }
    REQUIRE(expanded == expected);
    evidence(fixture, "marquee-expand");
    fixture.drag(fixture.pixel(0.3f, 0.7f), start, shift, juce::ModifierKeys::rightButtonModifier);
    REQUIRE(fixture.interactor.getSelected() == expanded);
    evidence(fixture, "marquee-shrink");
    fixture.up(fixture.pixel(0.3f, 0.7f), start, shift);
    fixture.drain();
    REQUIRE(values(fixture) == before);
    REQUIRE(fixture.raw.updates == raw);
    REQUIRE(fixture.time.updates == canonical);
    REQUIRE_FALSE(fixture.watcher.getHaveEdited());
    evidence(fixture, "marquee-release");
    fixture.down(start, shift | juce::ModifierKeys::commandModifier, juce::ModifierKeys::rightButtonModifier);
    fixture.drag(fixture.pixel(0.98f, 0.01f), start, shift | juce::ModifierKeys::commandModifier,
                 juce::ModifierKeys::rightButtonModifier);
    REQUIRE(fixture.interactor.getSelected().empty());
    fixture.up(start, start, shift);
    evidence(fixture, "marquee-remove");
    selectGroup(fixture);
    const auto centre = handle(fixture, 4);
    fixture.down(centre, 0, juce::ModifierKeys::rightButtonModifier);
    REQUIRE(fixture.interactor.getSelected().empty());
    REQUIRE(fixture.interactor.selectionCorners.empty());
    REQUIRE_FALSE(fixture.watcher.getHaveEdited());
    evidence(fixture, "marquee-right-clear");
}

TEST_CASE("Original Time five selection handles preserve linked frame order and two-update history phases",
          "[cycle][original-time-group][handles]") {
    for (bool realtime : { false, true }) {
        for (int links : { 0, 7 }) {
            Fixture fixture(realtime, links);
            const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
                    juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
            for (int edge = 0; edge < 5; ++edge) {
                CAPTURE(realtime, links, edge);
                selectGroup(fixture);
                if (links == 7 && edge == 4) {
                    auto& morph = fixture.repo.get<CycleMorphDocument>("CycleMorphDocument");
                    const auto* selected = fixture.interactor.getSelected().front();
                    REQUIRE(morph.setValue(Vertex::Blue, selected->values[Vertex::Blue] < 0.5f ? 0.95 : 0.05));
                    GraphicProductsSource products(fixture.repo);
                    const auto width = fixture.repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels();
                    REQUIRE(products.prepare(width).status == GraphicProductsSource::Status::Ready);
                    REQUIRE(TimeGraphicSource(fixture.repo).prepareCrossSection().status == TimeGraphicSource::Status::Ready);
                    fixture.interactor.performUpdate(Update);
                    const auto pixel = fixture.pixel(selected->values[Vertex::Phase], 0.03f);
                    fixture.down(pixel, juce::ModifierKeys::shiftModifier);
                    REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
                    fixture.up(pixel, pixel, juce::ModifierKeys::shiftModifier);
                    REQUIRE(fixture.interactor.getSelected().size() == 4);
                    fixture.drain();
                    fixture.watcher.reset();
                }
                const auto original = values(fixture);
                const auto start = handle(fixture, edge);
                const int keys = edge == 2 ? juce::ModifierKeys::commandModifier : 0;
                const auto name = "handle-" + juce::String(edge) + "-links" + juce::String(links)
                        + "-rt" + juce::String(int(realtime));
                fixture.down(start, keys);
                REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
                REQUIRE(fixture.interactor.state.selectedFrame.size()
                        == fixture.interactor.getSelected().size() * (links == 0 ? 1 : 8));
                std::vector<Vertex*> expectedFrames;
                for (auto* vertex : fixture.interactor.getSelected()) {
                    const auto linked = fixture.interactor.getVerticesToMove(fixture.interactor.getClosestLine(vertex), vertex);
                    expectedFrames.insert(expectedFrames.end(), linked.begin(), linked.end());
                }
                for (std::size_t index = 0; index < expectedFrames.size(); ++index) {
                    REQUIRE(fixture.interactor.state.selectedFrame[index].vert == expectedFrames[index]);
                }
                if (links == 7 && edge == 4) {
                    const std::unordered_set<Vertex*> unique(expectedFrames.begin(), expectedFrames.end());
                    REQUIRE(unique.size() < expectedFrames.size());
                }
                evidence(fixture, name + "-down");
                for (int move = 1; move <= 2; ++move) {
                    fixture.drag(start.translated(7 * move, -5 * move), start, keys);
                    evidence(fixture, name + "-move" + juce::String(move) + "-sync");
                    fixture.drain();
                    evidence(fixture, name + "-move" + juce::String(move) + "-ui");
                }
                const auto edited = values(fixture);
                REQUIRE(edited != original);
                fixture.up(start.translated(14, -10), start, keys);
                evidence(fixture, name + "-release-sync");
                fixture.drain();
                auto& recorded = action(fixture);
                recorded.handleUpdateNowIfNeeded();
                REQUIRE(fixture.watcher.getUndoManager().canUndo());
                evidence(fixture, name + "-release-ui");
                fixture.watcher.undo();
                recorded.handleUpdateNowIfNeeded();
                REQUIRE(values(fixture) == original);
                evidence(fixture, name + "-undo");
                fixture.watcher.redo();
                recorded.handleUpdateNowIfNeeded();
                REQUIRE(values(fixture) == edited);
                evidence(fixture, name + "-redo");
                fixture.watcher.undo();
                recorded.handleUpdateNowIfNeeded();
                REQUIRE(values(fixture) == original);
            }
            if (realtime && links == 0) {
                selectGroup(fixture);
                const auto before = values(fixture);
                const auto start = handle(fixture, 4);
                fixture.down(start);
                REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
                fixture.drag(start.translated(12, -6), start);
                fixture.drain();
                const auto accepted = values(fixture);
                REQUIRE(accepted != before);
                evidence(fixture, "escape-move1");
                auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
                keyboard.setFocusedInteractor(&fixture.interactor, true);
                const auto raw = fixture.raw.updates;
                const auto canonical = fixture.time.updates;
                REQUIRE(keyboard.perform(juce::ApplicationCommandTarget::InvocationInfo(
                        KeyboardInputHandler::CommandEscape)));
                REQUIRE(fixture.interactor.getSelected().empty());
                REQUIRE(fixture.interactor.state.selectedFrame.empty());
                REQUIRE(fixture.interactor.selectionCorners.empty());
                REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
                REQUIRE(values(fixture) == accepted);
                REQUIRE(fixture.raw.updates == raw);
                REQUIRE(fixture.time.updates == canonical);
                evidence(fixture, "escape-clear");
                fixture.drag(start.translated(24, -12), start);
                fixture.drain();
                REQUIRE(values(fixture) == accepted);
                evidence(fixture, "escape-move2");
                fixture.interactor.mouseExit(pointer(*fixture.canvas, start.translated(24, -12), start,
                        juce::ModifierKeys::leftButtonModifier, 0, true));
                REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
                REQUIRE(values(fixture) == accepted);
                evidence(fixture, "escape-exit");
                fixture.up(start.translated(24, -12), start);
                fixture.drain();
                auto& recorded = action(fixture);
                recorded.handleUpdateNowIfNeeded();
                evidence(fixture, "escape-release");
                fixture.watcher.undo();
                recorded.handleUpdateNowIfNeeded();
                REQUIRE(values(fixture) == before);
            }
        }
    }
}

TEST_CASE("Original Time group pressure records fresh versus preceding point and scalar collider state",
          "[cycle][original-time-group][collision]") {
    for (int warmup : { 0, 1, 2 }) {
        Fixture fixture(true, 0);
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
                juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        selectGroup(fixture);
        colliderState(fixture, "before-warmup" + juce::String(warmup));
        if (warmup == 1) {
            const auto* vertex = fixture.interactor.getSelected().front();
            const auto start = fixture.pixel(vertex->values[Vertex::Phase], 0.03f);
            fixture.down(start);
            REQUIRE(fixture.interactor.state.actionState == PanelState::ClickSelecting);
            fixture.drag(start.translated(1, 0), start);
            fixture.up(start.translated(1, 0), start);
            fixture.drain();
            REQUIRE(fixture.watcher.getUndoManager().canUndo());
            auto& recorded = action(fixture);
            recorded.handleUpdateNowIfNeeded();
            fixture.watcher.undo();
            recorded.handleUpdateNowIfNeeded();
            selectGroup(fixture);
        } else if (warmup == 2) {
            auto& properties = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
            properties.focusGained(&fixture.interactor);
            auto* slider = dynamic_cast<juce::Slider*>(properties.getComponent(CycleTour::TargAmpSlider));
            REQUIRE(slider != nullptr);
            const double original = slider->getValue();
            slider->setValue(original < 0.99 ? original + 0.001 : original - 0.001, juce::sendNotificationSync);
            slider->setValue(original, juce::sendNotificationSync);
            fixture.drain();
        }
        const auto start = handle(fixture, 4);
        const auto name = "pressure-warmup" + juce::String(warmup);
        colliderState(fixture, name + "-ready");
        fixture.down(start);
        REQUIRE(fixture.interactor.state.actionState == PanelState::DraggingCorner);
        evidence(fixture, name + "-down");
        for (int move = 1; move <= 2; ++move) {
            const auto before = values(fixture);
            fixture.drag(start.translated(240 * move, 14 * move), start);
            colliderState(fixture, name + "-move" + juce::String(move));
            std::cout << "TimeSelectionPressure warmup=" << warmup << " move=" << move
                      << " retained=" << (values(fixture) == before) << '\n';
            fixture.drain();
            evidence(fixture, name + "-move" + juce::String(move));
        }
        fixture.up(start.translated(480, 28), start);
        fixture.drain();
        evidence(fixture, name + "-release");
    }
}
