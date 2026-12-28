#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Algo/Resampling.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Curve/GuideCurveResources.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Curve/Mesh/Vertex.h>
#include <Curve/Rasterization/Rasterizer/FXRasterizer.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/Panels/Panel.h>
#include <UI/Panels/Texture.h>

#include "Support/CycleTestHarness.h"
#include "../GuideCurveGraphicSource.h"
#include "../KeyboardInputHandler.h"
#include "../../UI/VertexPanels/GuideCurvePanel.h"
#include "../../Util/CycleEnums.h"

namespace {

constexpr int group = LayerGroups::GroupGuideCurve;
using Values = std::array<float, Vertex::numElements>;

struct SelectionTextureAccess : Panel {
    static auto member() { return &SelectionTextureAccess::grabTex; }
};

juce::MouseEvent pointer(juce::Component& component, juce::Point<int> position,
                         juce::Point<int> pressed, bool down, bool dragged, int extraModifiers = 0) {
    const int buttons = (down ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::noModifiers)
            | extraModifiers;
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), juce::ModifierKeys(buttons),
             1.f, 0.f, 0.f, 0.f, 0.f, &component, &component, juce::Time(1), pressed.toFloat(),
             juce::Time(1), 1, dragged };
}

struct GraphFx final : Updateable::Listener {
    void preUpdateHook(int type) override {
        if (type == Update) {
            ++updates;
        } else if (type == ReduceDetail) {
            ++reductions;
        } else if (type == RestoreDetail) {
            ++restores;
        }
    }

    std::size_t updates {};
    std::size_t reductions {};
    std::size_t restores {};
};

struct Counts {
    std::uint64_t authored {};
    std::uint64_t singles {};
    std::uint64_t fills {};
    std::uint64_t bakes {};
    std::size_t graphUpdates {};
    std::size_t reductions {};
    std::size_t restores {};
    MeshOperationDiagnostics::Counts mesh;
};

struct Fixture {
    explicit Fixture(bool realtime) :
            repo    (harness.getRepo())
        ,   panel   (repo.get<GuideCurvePanel>("GuideCurvePanel"))
        ,   graphic (repo.get<GuideCurveGraphicSource>("GuideCurveGraphicSource"))
        ,   runtime (repo.get<GuideCurveRuntime>("GuideCurveRuntime"))
        ,   watcher (repo.get<EditWatcher>("EditWatcher"))
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   updater (repo.get<Updater>("Updater")) {
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(
                    juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(group, 0);
            panel.layerChanged();
            panel.rasterizeAllTables();
        }
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
        settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
        settings.getGlobalSetting(AppSettings::SnapMode) = 0;
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
        updater.setThrottling(false, 0);
        watcher.reset();
        canvas = panel.Panel::getComponent();
        REQUIRE(canvas != nullptr);
        canvas->setSize(600, 260);
        REQUIRE(library.getCurrentMesh(group)->getNumVerts() == 6);
        panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        auto& grabTexture = panel.*SelectionTextureAccess::member();
        previousGrabTexture = grabTexture;
        if (previousGrabTexture == nullptr) {
            // The headless harness has no GL texture initialization. Selection
            // layout still needs the original handle's numeric rectangle.
            grabTexture = &selectionHandle;
        }
        graphic.rasterizer().addListener(&graphFx);
    }

    ~Fixture() {
        auto& grabTexture = panel.*SelectionTextureAccess::member();
        if (grabTexture == &selectionHandle) {
            grabTexture = previousGrabTexture;
        }
    }

    Counts counts() const {
        return { graphic.counts().authoredUpdates, graphic.counts().singleTables,
                 runtime.preparationCount(), runtime.waveformPreparationCount(),
                 graphFx.updates, graphFx.reductions, graphFx.restores,
                 MeshOperationDiagnostics::counts() };
    }

    // The listener must outlive the repository-owned rasterizer: Updateable's
    // original listener API has no removal operation.
    GraphFx graphFx;
    Texture selectionHandle;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    GuideCurvePanel& panel;
    GuideCurveGraphicSource& graphic;
    GuideCurveRuntime& runtime;
    EditWatcher& watcher;
    MeshLibrary& library;
    Updater& updater;
    juce::Component* canvas {};
    Texture* previousGrabTexture {};
};

std::vector<Values> values(const Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

void requireValues(const Mesh& mesh, const std::vector<Values>& expected) {
    REQUIRE(mesh.getVerts().size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
            CAPTURE(index, dimension);
            REQUIRE(mesh.getVerts()[index]->values[dimension] == expected[index][dimension]);
        }
    }
}

void requireOriginalFx(Fixture& fixture, Mesh& mesh) {
    FXRasterizer original(nullptr, "OriginalGuidePointTraceFx");
    original.setMesh(&mesh);
    original.performUpdate(Update);
    const auto expected = original.snapshotView();
    const auto actual = fixture.graphic.preparedCurrent();
    REQUIRE(actual.status == (expected.isSampleable() ? GuideCurveGraphicSource::Status::Ready
                                                     : GuideCurveGraphicSource::Status::Empty));
    REQUIRE(actual.snapshot.waveX().size() == expected.waveX().size());
    REQUIRE(actual.snapshot.waveY().size() == expected.waveY().size());
    for (int index = 0; index < expected.waveY().size(); ++index) {
        if (actual.snapshot.waveX()[index] != expected.waveX()[index]
                || actual.snapshot.waveY()[index] != expected.waveY()[index]) {
            CAPTURE(index, actual.snapshot.waveX()[index], expected.waveX()[index],
                    actual.snapshot.waveY()[index], expected.waveY()[index]);
            FAIL("Original pointer interaction did not publish its exact selected FX curve");
        }
    }
}

bool tableMatchesOriginal(Fixture& fixture, Mesh& mesh, int index) {
    GuideCurveResources original;
    original.ensureCount(fixture.runtime.size());
    original.setBuffers();
    original.parameters(index) = fixture.runtime.parameters(index);
    original.prepareTable(index, &mesh, GuideCurveResources::Preparation::Single);
    const GuideCurveProvider::ScopedAccess access(&fixture.runtime);
    const auto actual = fixture.runtime.getTable(index);
    const auto expected = original.getTable(index);
    return actual.size() == expected.size() && actual.normDiffL2(expected) == 0.f;
}

void trace(const char* phase, bool realtime, Fixture& fixture, const Counts& baseline) {
    auto* mesh = fixture.library.getCurrentMesh(group);
    const bool tableMatches = tableMatchesOriginal(fixture, *mesh, fixture.library.getCurrentIndex(group));
    const auto now = fixture.counts();
    std::cout << "GuidePointTrace realtime=" << realtime << " phase=" << phase
              << " authored=" << now.authored - baseline.authored
              << " graphFx=" << now.graphUpdates - baseline.graphUpdates
              << " reduce=" << now.reductions - baseline.reductions
              << " restore=" << now.restores - baseline.restores
              << " single=" << now.singles - baseline.singles
              << " fills=" << now.fills - baseline.fills
              << " runtimeBakes=" << now.bakes - baseline.bakes
              << " vertexCopies=" << now.mesh.vertexCopies - baseline.mesh.vertexCopies
              << " tableMatches=" << tableMatches
              << '\n';
}

ResponsiveUndoableAction& recordedAction(EditWatcher& watcher) {
    juce::Array<const juce::UndoableAction*> actions;
    watcher.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* action = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(action != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(action);
}

void selectGroup(Fixture& fixture) {
    fixture.panel.deselectAll();
    for (int index : { 0, 4, 5 }) {
        const auto* vertex = fixture.library.getCurrentMesh(group)->getVerts()[index];
        const juce::Point<int> position(juce::roundToInt(fixture.panel.sx(vertex->values[Vertex::Phase])),
                                       juce::roundToInt(fixture.panel.sy(0.f)));
        const int modifiers = index == 0 ? 0 : juce::ModifierKeys::shiftModifier;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(modifiers);
        fixture.panel.mouseMove(pointer(*fixture.canvas, position, position, false, false, modifiers));
        fixture.panel.mouseDown(pointer(*fixture.canvas, position, position, true, false, modifiers));
        REQUIRE(fixture.panel.state.actionState == PanelState::ClickSelecting);
        fixture.panel.mouseUp(pointer(*fixture.canvas, position, position, false, false, modifiers));
    }
    REQUIRE(fixture.panel.getSelected().size() == 3);
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    fixture.watcher.reset();
}

std::vector<Values> cornerValues(Fixture& fixture, const std::vector<Values>& before,
        const juce::Rectangle<int>& box, const std::vector<Vertex2>& pivots,
        const Vertex2& start, juce::Point<int> position, int handle, bool centred) {
    const auto& zoom = fixture.panel.getZoomPanel()->rect;
    float dx = juce::jlimit(0.f, 1.f, fixture.panel.invertScaleX(position.x)) - start.x;
    float dy = fixture.panel.invertScaleY(position.y) - start.y;
    float scale = 1.f;
    float pivot {};
    if (handle != PanelState::MoveHandle) {
        dx /= zoom.w;
        dy /= zoom.h;
    }
    if (handle == 0 || handle == 2) {
        const float width = fixture.panel.invertScaleXNoZoom(box.getWidth());
        scale = handle == 0 ? 1.f - dx / width : 1.f + dx / width;
        pivot = pivots[centred ? PanelState::CentrePivot
                              : (handle == 0 ? PanelState::RightPivot : PanelState::LeftPivot)].x;
    } else if (handle == 1 || handle == 3) {
        const float height = fixture.panel.invertScaleYNoZoom(box.getHeight()) - 1.f;
        scale = handle == 1 ? 1.f + dy / height : 1.f - dy / height;
        pivot = pivots[centred ? PanelState::CentrePivot
                              : (handle == 1 ? PanelState::TopPivot : PanelState::BottomPivot)].y;
        if (fabsf(scale) < 0.001f) {
            scale = scale < 0.f ? -0.001f : 0.001f;
        }
    }
    auto result = before;
    for (int index : { 0, 4, 5 }) {
        auto& value = result[index];
        if (handle == PanelState::MoveHandle) {
            value[Vertex::Phase] = juce::jlimit(0.f, 1.f, before[index][Vertex::Phase] + dx);
            value[Vertex::Amp] = juce::jlimit(0.f, 1.f, before[index][Vertex::Amp] + dy);
        } else if (handle == 0 || handle == 2) {
            value[Vertex::Phase] = juce::jlimit(0.f, 1.f, (before[index][Vertex::Phase] - pivot) * scale + pivot);
        } else {
            value[Vertex::Amp] = juce::jlimit(0.f, 1.f, (before[index][Vertex::Amp] - pivot) * scale + pivot);
        }
    }
    return result;
}

}

TEST_CASE("Original Guide point drag preserves two live moves release and target-pinned undo redo",
          "[cycle][guide-point-interaction][original-trace]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        auto* mesh = fixture.library.getCurrentMesh(group);
        const auto before = values(*mesh);
        constexpr int selected = 5;
        auto expected = before;
        const juce::Point<int> start(juce::roundToInt(fixture.panel.sx(before[selected][Vertex::Phase])),
                                     juce::roundToInt(fixture.panel.sy(before[selected][Vertex::Amp])));
        const auto first = start.translated(24, -18);
        const auto second = start.translated(43, -29);
        const auto baseline = fixture.counts();
        fixture.panel.mouseEnter(pointer(*fixture.canvas, start, start, false, false));
        fixture.panel.mouseMove(pointer(*fixture.canvas, start, start, false, false));
        REQUIRE(fixture.panel.state.currentVertex == mesh->getVerts()[selected]);
        trace("hover", realtime, fixture, baseline);
        fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false));
        REQUIRE(fixture.library.getSelectedByType(group) == std::vector<Vertex*> { mesh->getVerts()[selected] });
        requireValues(*mesh, before);
        REQUIRE(fixture.counts().singles == baseline.singles);
        trace("press", realtime, fixture, baseline);

        auto previous = start;
        for (const auto position : { first, second }) {
            const auto phase = expected[selected][Vertex::Phase]
                    + (fixture.panel.invertScaleX(position.x) - fixture.panel.invertScaleX(previous.x));
            const auto amplitude = expected[selected][Vertex::Amp]
                    + (fixture.panel.invertScaleY(position.y) - fixture.panel.invertScaleY(previous.y));
            expected[selected][Vertex::Phase] = phase;
            expected[selected][Vertex::Amp] = amplitude;
            const auto work = fixture.counts();
            fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true));
            requireValues(*mesh, expected);
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            REQUIRE(fixture.counts().singles == work.singles + 1);
            REQUIRE(fixture.counts().fills == work.fills + 1);
            REQUIRE(fixture.counts().bakes == baseline.bakes);
            REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
            REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
            REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
            trace(position == first ? "move1-sync" : "move2-sync", realtime, fixture, baseline);
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            trace(position == first ? "move1-ui" : "move2-ui", realtime, fixture, baseline);
            previous = position;
        }
        const auto beforeRelease = fixture.counts();
        fixture.panel.mouseUp(pointer(*fixture.canvas, second, start, false, true));
        requireValues(*mesh, expected);
        REQUIRE(fixture.counts().singles == beforeRelease.singles + 1);
        REQUIRE(fixture.watcher.getUndoManager().canUndo());
        auto& action = recordedAction(fixture.watcher);
        trace("release-sync", realtime, fixture, baseline);
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        trace("release-ui", realtime, fixture, baseline);
        REQUIRE(fixture.counts().singles == baseline.singles + 3);
        action.handleUpdateNowIfNeeded();
        requireOriginalFx(fixture, *mesh);
        REQUIRE(fixture.counts().singles == baseline.singles + 3);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        trace("release-async", realtime, fixture, baseline);

        fixture.watcher.undo();
        requireValues(*mesh, before);
        REQUIRE(fixture.counts().singles == baseline.singles + 4);
        REQUIRE(fixture.counts().fills == baseline.fills + 4);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        trace("undo-sync", realtime, fixture, baseline);
        action.handleUpdateNowIfNeeded();
        requireOriginalFx(fixture, *mesh);
        REQUIRE(fixture.counts().singles == baseline.singles + 4);
        trace("undo-async", realtime, fixture, baseline);
        fixture.watcher.redo();
        requireValues(*mesh, expected);
        REQUIRE(fixture.counts().singles == baseline.singles + 5);
        REQUIRE(fixture.counts().fills == baseline.fills + 5);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        action.handleUpdateNowIfNeeded();
        requireOriginalFx(fixture, *mesh);
        REQUIRE(fixture.counts().singles == baseline.singles + 5);
        trace("redo-async", realtime, fixture, baseline);

        fixture.library.setCurrentIndex(group, 1);
        fixture.panel.layerChanged();
        auto* successor = fixture.library.getCurrentMesh(group);
        const auto successorBefore = values(*successor);
        const auto noncurrent = fixture.counts();
        fixture.watcher.undo();
        requireValues(*mesh, before);
        requireValues(*successor, successorBefore);
        REQUIRE(fixture.counts().singles == noncurrent.singles);
        REQUIRE(fixture.counts().fills == noncurrent.fills + 1);
        REQUIRE(fixture.counts().bakes == noncurrent.bakes + 1);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(tableMatchesOriginal(fixture, *successor, 1));
        action.handleUpdateNowIfNeeded();
        REQUIRE(fixture.library.getCurrentIndex(group) == 1);
        requireOriginalFx(fixture, *successor);
        trace("undo-after-selection", realtime, fixture, baseline);
    }
}

TEST_CASE("Guide no-hover fallback establishes its already-selected point frame before two moves and undo",
          "[cycle][guide-point-interaction][no-hover]") {
    Fixture fixture(false);
    auto* mesh = fixture.library.getCurrentMesh(group);
    const auto before = values(*mesh);
    auto expected = before;
    auto* selected = mesh->getVerts()[5];
    fixture.library.getSelectedByType(group).push_back(selected);
    REQUIRE(fixture.panel.state.currentVertex == nullptr);
    const juce::Point<int> start(juce::roundToInt(fixture.panel.sx(before[5][Vertex::Phase])),
                                 juce::roundToInt(fixture.panel.sy(before[5][Vertex::Amp])));
    const auto baseline = fixture.counts();
    fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false));
    REQUIRE(fixture.library.getSelectedByType(group) == std::vector<Vertex*> { selected });
    REQUIRE(fixture.panel.state.singleXY.size() == 1);
    REQUIRE(fixture.panel.state.singleXY.front().vert == selected);
    REQUIRE(fixture.counts().singles == baseline.singles);
    auto previous = start;
    for (const auto position : { start.translated(24, -18), start.translated(43, -29) }) {
        expected[5][Vertex::Phase] += fixture.panel.invertScaleX(position.x) - fixture.panel.invertScaleX(previous.x);
        expected[5][Vertex::Amp] += fixture.panel.invertScaleY(position.y) - fixture.panel.invertScaleY(previous.y);
        const auto work = fixture.counts();
        fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true));
        requireValues(*mesh, expected);
        requireOriginalFx(fixture, *mesh);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == work.singles + 1);
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        previous = position;
    }
    fixture.panel.mouseUp(pointer(*fixture.canvas, previous, start, false, true));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    auto& action = recordedAction(fixture.watcher);
    action.handleUpdateNowIfNeeded();
    requireValues(*mesh, expected);
    REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
    REQUIRE(fixture.counts().singles == baseline.singles + 3);
    fixture.watcher.undo();
    action.handleUpdateNowIfNeeded();
    requireValues(*mesh, before);
    requireOriginalFx(fixture, *mesh);
    REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
    REQUIRE(fixture.counts().singles == baseline.singles + 4);
    REQUIRE(fixture.counts().bakes == baseline.bakes);
    REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
    REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
    REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
}

TEST_CASE("Original Guide Shift selection keeps peers selected while a vertex drag moves only its current point",
          "[cycle][guide-point-interaction][original-selection]") {
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    auto* mesh = fixture.library.getCurrentMesh(group);
    const auto before = values(*mesh);
    const auto pixel = [&](int index) {
        return juce::Point<int>(juce::roundToInt(fixture.panel.sx(before[index][Vertex::Phase])),
                               juce::roundToInt(fixture.panel.sy(before[index][Vertex::Amp])));
    };
    const auto select = [&](int index, bool shift, bool release) {
        const auto position = pixel(index);
        const int modifiers = shift ? juce::ModifierKeys::shiftModifier : 0;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(modifiers);
        fixture.panel.mouseMove(pointer(*fixture.canvas, position, position, false, false, modifiers));
        fixture.panel.mouseDown(pointer(*fixture.canvas, position, position, true, false, modifiers));
        if (release) {
            fixture.panel.mouseUp(pointer(*fixture.canvas, position, position, false, false, modifiers));
        }
    };
    select(4, false, true);
    select(5, true, false);
    REQUIRE(fixture.library.getSelectedByType(group)
            == std::vector<Vertex*> { mesh->getVerts()[4], mesh->getVerts()[5] });
    REQUIRE(fixture.panel.state.singleXY.size() == 1);
    REQUIRE(fixture.panel.state.singleXY.front().vert == mesh->getVerts()[5]);
    const auto start = pixel(5);
    const auto end = start.translated(24, -18);
    juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
    const auto baseline = fixture.counts();
    fixture.panel.mouseDrag(pointer(*fixture.canvas, end, start, true, true));
    auto expected = before;
    expected[5][Vertex::Phase] += fixture.panel.invertScaleX(end.x) - fixture.panel.invertScaleX(start.x);
    expected[5][Vertex::Amp] += fixture.panel.invertScaleY(end.y) - fixture.panel.invertScaleY(start.y);
    requireValues(*mesh, expected);
    REQUIRE(fixture.library.getSelectedByType(group).size() == 2);
    REQUIRE(fixture.counts().singles == baseline.singles + 1);
    trace("shift-current-drag", false, fixture, baseline);
    fixture.panel.mouseUp(pointer(*fixture.canvas, end, start, false, true));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    recordedAction(fixture.watcher).handleUpdateNowIfNeeded();
    fixture.watcher.undo();
    requireValues(*mesh, before);
}

TEST_CASE("Original Guide outward amplitude clamping refreshes without adding an unchanged vertex action",
          "[cycle][guide-point-interaction][original-clamp]") {
    Fixture fixture(false);
    auto* mesh = fixture.library.getCurrentMesh(group);
    mesh->getVerts()[5]->values[Vertex::Amp] = 1.f;
    fixture.graphic.prepareSelectedTable();
    const auto before = values(*mesh);
    const juce::Point<int> start(juce::roundToInt(fixture.panel.sx(before[5][Vertex::Phase])),
                                 juce::roundToInt(fixture.panel.sy(1.f)));
    const auto outward = start.translated(0, -25);
    fixture.panel.mouseMove(pointer(*fixture.canvas, start, start, false, false));
    fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false));
    REQUIRE(fixture.panel.state.currentVertex == mesh->getVerts()[5]);
    const auto baseline = fixture.counts();
    fixture.panel.mouseDrag(pointer(*fixture.canvas, outward, start, true, true));
    requireValues(*mesh, before);
    REQUIRE(fixture.counts().singles == baseline.singles + 1);
    trace("clamp-move-sync", false, fixture, baseline);
    fixture.panel.mouseUp(pointer(*fixture.canvas, outward, start, false, true));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    requireValues(*mesh, before);
    REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
    REQUIRE(fixture.counts().singles == baseline.singles + 2);
    trace("clamp-release-ui", false, fixture, baseline);
}

TEST_CASE("Original Guide creation and deletion retain separate actions and recover zero one and two points",
          "[cycle][guide-point-interaction][original-membership]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
                juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        auto* mesh = fixture.library.getCurrentMesh(group);
        const auto before = values(*mesh);
        const auto baseline = fixture.counts();
        const auto requireSingleWork = [&](std::uint64_t count) {
            REQUIRE(fixture.counts().singles == baseline.singles + count);
            REQUIRE(fixture.counts().authored == baseline.authored + count);
            REQUIRE(fixture.counts().fills == baseline.fills + count);
            REQUIRE(fixture.counts().bakes == baseline.bakes);
        };
        const auto pixel = [&](float phase, float amplitude) {
            return juce::Point<int>(juce::roundToInt(fixture.panel.sx(phase)),
                                   juce::roundToInt(fixture.panel.sy(amplitude)));
        };
        const auto createEvent = [&](juce::Point<int> position, juce::Point<int> pressed,
                                     bool down, bool dragged) {
            return pointer(*fixture.canvas, position, pressed, false, dragged,
                    down ? juce::ModifierKeys::rightButtonModifier : 0);
        };
        const auto phase = [&](const char* name) {
            trace(name, realtime, fixture, baseline);
            const auto attached = [&](Vertex* vertex) {
                return vertex == nullptr || std::find(mesh->getVerts().begin(), mesh->getVerts().end(), vertex)
                        != mesh->getVerts().end();
            };
            std::cout << "GuideMembershipTrace realtime=" << realtime << " phase=" << name
                      << " vertices=" << mesh->getNumVerts()
                      << " selected=" << fixture.panel.getSelected().size()
                      << " selectedAttached=" << std::all_of(fixture.panel.getSelected().begin(),
                              fixture.panel.getSelected().end(), attached)
                      << " currentAttached=" << attached(fixture.panel.state.currentVertex) << '\n';
        };
        const auto drain = [&](const char* name, ResponsiveUndoableAction& action) {
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            phase(name);
            action.handleUpdateNowIfNeeded();
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        };

        const auto start = pixel(0.47f, 0.65f);
        fixture.panel.mouseDown(createEvent(start, start, true, false));
        REQUIRE(mesh->getNumVerts() == before.size() + 1);
        auto* created = mesh->getVerts().back();
        auto inserted = before;
        Values initial {};
        initial[Vertex::Phase] = fixture.panel.invertScaleX(start.x);
        initial[Vertex::Amp] = fixture.panel.invertScaleY(start.y);
        inserted.push_back(initial);
        requireValues(*mesh, inserted);
        REQUIRE(fixture.panel.state.currentVertex == created);
        REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { created });
        auto& insertionAction = recordedAction(fixture.watcher);
        requireSingleWork(1);
        phase("create-press-sync");
        drain("create-press-ui", insertionAction);
        requireSingleWork(2);
        phase("create-press-action");

        auto dragged = inserted;
        auto previous = start;
        for (const auto position : { start.translated(17, -14), start.translated(36, -25) }) {
            dragged.back()[Vertex::Phase] += fixture.panel.invertScaleX(position.x)
                    - fixture.panel.invertScaleX(previous.x);
            dragged.back()[Vertex::Amp] += fixture.panel.invertScaleY(position.y)
                    - fixture.panel.invertScaleY(previous.y);
            fixture.panel.mouseDrag(createEvent(position, start, true, true));
            requireValues(*mesh, dragged);
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            requireSingleWork(position == start.translated(17, -14) ? 3 : 4);
            phase(position == start.translated(17, -14) ? "create-move1-sync" : "create-move2-sync");
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            phase(position == start.translated(17, -14) ? "create-move1-ui" : "create-move2-ui");
            previous = position;
        }
        fixture.panel.mouseUp(createEvent(previous, start, false, true));
        requireValues(*mesh, dragged);
        requireSingleWork(5);
        REQUIRE(fixture.panel.state.currentVertex == created);
        REQUIRE(fixture.panel.state.singleXY.size() == 1);
        REQUIRE(fixture.panel.state.singleXY.front().vert == created);
        auto& transformAction = recordedAction(fixture.watcher);
        REQUIRE(&transformAction != &insertionAction);
        phase("create-release-sync");
        drain("create-release-ui", transformAction);
        phase("create-release-action");

        fixture.watcher.undo();
        requireValues(*mesh, inserted);
        requireSingleWork(6);
        phase("create-undo-transform-sync");
        drain("create-undo-transform-ui", transformAction);
        phase("create-undo-transform-action");
        fixture.watcher.undo();
        requireValues(*mesh, before);
        requireSingleWork(7);
        REQUIRE(fixture.panel.getSelected().empty());
        REQUIRE(fixture.panel.state.currentVertex == nullptr);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
        phase("create-undo-insert-sync");
        drain("create-undo-insert-ui", insertionAction);
        phase("create-undo-insert-action");
        fixture.watcher.redo();
        requireValues(*mesh, inserted);
        requireSingleWork(8);
        REQUIRE(mesh->getVerts().back() == created);
        phase("create-redo-insert-sync");
        drain("create-redo-insert-ui", insertionAction);
        phase("create-redo-insert-action");
        fixture.watcher.redo();
        requireValues(*mesh, dragged);
        requireSingleWork(9);
        phase("create-redo-transform-sync");
        drain("create-redo-transform-ui", transformAction);
        phase("create-redo-transform-action");

        const auto select = [&](int index, bool shift) {
            const auto position = pixel(mesh->getVerts()[index]->values[Vertex::Phase],
                                        mesh->getVerts()[index]->values[Vertex::Amp]);
            const int modifiers = shift ? juce::ModifierKeys::shiftModifier : 0;
            juce::ModifierKeys::currentModifiers = juce::ModifierKeys(modifiers);
            fixture.panel.mouseMove(pointer(*fixture.canvas, position, position, false, false, modifiers));
            fixture.panel.mouseDown(pointer(*fixture.canvas, position, position, true, false, modifiers));
            fixture.panel.mouseUp(pointer(*fixture.canvas, position, position, false, false, modifiers));
        };
        select(4, false);
        select(5, true);
        REQUIRE(fixture.panel.getSelected()
                == std::vector<Vertex*> { mesh->getVerts()[4], mesh->getVerts()[5] });
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
        keyboard.setFocusedInteractor(&fixture.panel, false);
        const auto erase = [&] {
            REQUIRE(keyboard.perform(juce::ApplicationCommandTarget::InvocationInfo(
                    KeyboardInputHandler::CommandEraseSelected)));
        };
        auto survivors = dragged;
        survivors.erase(survivors.begin() + 5);
        survivors.erase(survivors.begin() + 4);
        erase();
        requireValues(*mesh, survivors);
        requireSingleWork(10);
        REQUIRE(fixture.panel.getSelected().empty());
        REQUIRE(fixture.panel.state.currentVertex == nullptr);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        auto& erasePairAction = recordedAction(fixture.watcher);
        phase("delete-pair-sync");
        drain("delete-pair-ui", erasePairAction);
        phase("delete-pair-action");

        const juce::Point<int> boxStart(-1, -1);
        const juce::Point<int> boxEnd(fixture.canvas->getWidth() + 1, fixture.canvas->getHeight() + 1);
        constexpr int boxModifiers = juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::shiftModifier;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(juce::ModifierKeys::shiftModifier);
        fixture.panel.mouseDown(pointer(*fixture.canvas, boxStart, boxStart, false, false, boxModifiers));
        fixture.panel.mouseDrag(pointer(*fixture.canvas, boxEnd, boxStart, false, true, boxModifiers));
        fixture.panel.mouseUp(pointer(*fixture.canvas, boxEnd, boxStart, false, true,
                                      juce::ModifierKeys::shiftModifier));
        REQUIRE(fixture.panel.getSelected() == mesh->getVerts());
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
        erase();
        REQUIRE(mesh->getVerts().empty());
        requireSingleWork(11);
        REQUIRE(fixture.panel.getSelected().empty());
        auto& eraseAllAction = recordedAction(fixture.watcher);
        phase("delete-all-sync");
        drain("delete-all-ui", eraseAllAction);
        phase("delete-all-action");

        std::vector<ResponsiveUndoableAction*> recoveryActions;
        for (const auto position : { pixel(0.3f, 0.4f), pixel(0.72f, 0.61f) }) {
            fixture.panel.mouseDown(createEvent(position, position, true, false));
            recoveryActions.push_back(&recordedAction(fixture.watcher));
            REQUIRE(mesh->getNumVerts() == recoveryActions.size());
            requireSingleWork(recoveryActions.size() == 1 ? 12 : 15);
            phase(recoveryActions.size() == 1 ? "recover-one-press" : "recover-two-press");
            fixture.panel.mouseUp(createEvent(position, position, false, false));
            requireSingleWork(recoveryActions.size() == 1 ? 13 : 16);
            phase(recoveryActions.size() == 1 ? "recover-one-release" : "recover-two-release");
            drain(recoveryActions.size() == 1 ? "recover-one-ui" : "recover-two-ui", *recoveryActions.back());
            requireSingleWork(recoveryActions.size() == 1 ? 14 : 17);
            phase(recoveryActions.size() == 1 ? "recover-one-action" : "recover-two-action");
        }
        for (int index = 1; index >= 0; --index) {
            fixture.watcher.undo();
            REQUIRE(mesh->getNumVerts() == index);
            requireSingleWork(index == 1 ? 18 : 19);
            REQUIRE(fixture.panel.getSelected().empty());
            REQUIRE(fixture.panel.state.currentVertex == nullptr);
            phase(index == 1 ? "recover-undo-two-sync" : "recover-undo-one-sync");
            drain(index == 1 ? "recover-undo-two-ui" : "recover-undo-one-ui", *recoveryActions[index]);
            phase(index == 1 ? "recover-undo-two-action" : "recover-undo-one-action");
        }
        fixture.watcher.undo();
        requireValues(*mesh, survivors);
        requireSingleWork(20);
        drain("delete-all-undo-ui", eraseAllAction);
        phase("delete-all-undo-action");
        fixture.watcher.undo();
        requireValues(*mesh, dragged);
        requireSingleWork(21);
        drain("delete-pair-undo-ui", erasePairAction);
        phase("delete-pair-undo-action");
        REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
        REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
        REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
        REQUIRE(fixture.counts().graphUpdates == baseline.graphUpdates + (realtime ? 20 : 17));
        REQUIRE(fixture.counts().reductions == baseline.reductions + (realtime ? 1 : 0));
        REQUIRE(fixture.counts().restores == baseline.restores + 3);

        fixture.watcher.redo();
        erasePairAction.handleUpdateNowIfNeeded();
        requireValues(*mesh, survivors);
        fixture.library.setCurrentIndex(group, 1);
        fixture.panel.layerChanged();
        auto* successor = fixture.library.getCurrentMesh(group);
        const auto successorBefore = values(*successor);
        const auto noncurrent = fixture.counts();
        fixture.watcher.undo();
        requireValues(*mesh, dragged);
        requireValues(*successor, successorBefore);
        REQUIRE(fixture.counts().singles == noncurrent.singles);
        REQUIRE(fixture.counts().fills == noncurrent.fills + 1);
        REQUIRE(fixture.counts().bakes == noncurrent.bakes + 1);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        erasePairAction.handleUpdateNowIfNeeded();
        REQUIRE(fixture.library.getCurrentIndex(group) == 1);
        requireOriginalFx(fixture, *successor);
    }
}

TEST_CASE("Guide padded creation prepares an actual zero-distance clamp and keeps two reversible actions",
          "[cycle][guide-point-interaction][padded-creation]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        auto* mesh = fixture.library.getCurrentMesh(group);
        const auto before = values(*mesh);
        const juce::Point<int> start(juce::roundToInt(fixture.panel.sx(0.54f)),
                                     juce::roundToInt(fixture.panel.sy(1.08f)));
        const auto right = juce::ModifierKeys::rightButtonModifier;
        const auto baseline = fixture.counts();
        fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, false, false, right));
        const auto inserted = values(*mesh);
        REQUIRE(inserted.size() == before.size() + 1);
        REQUIRE(inserted.back()[Vertex::Amp] > 1.f);
        REQUIRE(inserted.back()[Vertex::Curve] == 0.f);
        auto& insertionAction = recordedAction(fixture.watcher);
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        insertionAction.handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().singles == baseline.singles + 2);

        fixture.panel.mouseDrag(pointer(*fixture.canvas, start, start, false, true, right));
        auto clamped = inserted;
        clamped.back()[Vertex::Amp] = 1.f;
        requireValues(*mesh, clamped);
        requireOriginalFx(fixture, *mesh);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == baseline.singles + 3);
        fixture.panel.mouseUp(pointer(*fixture.canvas, start, start, false, true));
        auto& transformAction = recordedAction(fixture.watcher);
        REQUIRE(&transformAction != &insertionAction);
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        transformAction.handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().singles == baseline.singles + 4);

        fixture.watcher.undo();
        requireValues(*mesh, inserted);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        transformAction.handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().singles == baseline.singles + 5);
        fixture.watcher.undo();
        requireValues(*mesh, before);
        REQUIRE(fixture.panel.getSelected().empty());
        REQUIRE(fixture.panel.state.currentVertex == nullptr);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        insertionAction.handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().singles == baseline.singles + 6);
        fixture.watcher.redo();
        requireValues(*mesh, inserted);
        insertionAction.handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().singles == baseline.singles + 7);
        fixture.watcher.redo();
        requireValues(*mesh, clamped);
        transformAction.handleUpdateNowIfNeeded();
        requireOriginalFx(fixture, *mesh);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == baseline.singles + 8);
        REQUIRE(fixture.counts().bakes == baseline.bakes);
        REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
        REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
        REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
    }
}

TEST_CASE("Guide deletion finishes a held transform before detaching its point and safely releases capture",
          "[cycle][guide-point-interaction][held-deletion]") {
    for (bool realtime : { false, true }) {
        CAPTURE(realtime);
        Fixture fixture(realtime);
        auto* mesh = fixture.library.getCurrentMesh(group);
        const auto before = values(*mesh);
        const juce::Point<int> start(juce::roundToInt(fixture.panel.sx(before[5][Vertex::Phase])),
                                     juce::roundToInt(fixture.panel.sy(before[5][Vertex::Amp])));
        fixture.panel.mouseMove(pointer(*fixture.canvas, start, start, false, false));
        fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false));
        const auto baseline = fixture.counts();
        const auto moved = start.translated(35, -26);
        for (const auto position : { start.translated(19, -14), moved }) {
            fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true));
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        }
        REQUIRE(fixture.counts().reductions == baseline.reductions + (realtime ? 1 : 0));
        REQUIRE(fixture.counts().singles == baseline.singles + 2);
        const auto dragged = values(*mesh);
        REQUIRE(dragged != before);
        fixture.panel.eraseSelected();
        auto erased = dragged;
        erased.erase(erased.begin() + 5);
        requireValues(*mesh, erased);
        REQUIRE(fixture.panel.getSelected().empty());
        REQUIRE(fixture.panel.state.currentVertex == nullptr);
        REQUIRE(fixture.panel.state.singleXY.empty());
        auto& eraseAction = recordedAction(fixture.watcher);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == baseline.singles + 3);
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().restores == baseline.restores + 1);
        const auto afterErase = fixture.counts();
        fixture.panel.mouseUp(pointer(*fixture.canvas, moved, start, false, true));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.counts().singles == afterErase.singles);
        REQUIRE(fixture.counts().restores == afterErase.restores);
        eraseAction.handleUpdateNowIfNeeded();
        fixture.watcher.undo();
        requireValues(*mesh, dragged);
        eraseAction.handleUpdateNowIfNeeded();
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == baseline.singles + 4);
        fixture.watcher.undo();
        requireValues(*mesh, before);
        requireOriginalFx(fixture, *mesh);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == baseline.singles + 5);
    }
}

TEST_CASE("Original Guide reshape maps live curve scale and retains its no-undo pointer lifecycle",
          "[cycle][guide-point-interaction][original-reshape]") {
    for (bool realtime : { false, true }) {
        for (bool command : { false, true }) {
            CAPTURE(realtime, command);
            Fixture fixture(realtime);
            const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
                    juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
            auto* mesh = fixture.library.getCurrentMesh(group);
            const auto before = values(*mesh);
            auto expected = before;
            auto* target = mesh->getVerts()[5];
            const auto prepared = fixture.graphic.preparedCurrent();
            const auto& intercepts = prepared.snapshot.intercepts();
            const auto found = std::find_if(intercepts.begin(), intercepts.end(), [&](const auto& intercept) {
                return intercept.x == target->values[Vertex::Phase];
            });
            REQUIRE(found != intercepts.end());
            REQUIRE(std::next(found) != intercepts.end());
            const float probeX = found->x + (std::next(found)->x - found->x) / 3.f;
            auto waveX = prepared.snapshot.waveX();
            auto waveY = prepared.snapshot.waveY();
            const auto* wave = std::lower_bound(waveX.begin(), waveX.end(), probeX);
            REQUIRE(wave != waveX.end());
            const int waveIndex = static_cast<int>(wave - waveX.begin());
            const juce::Point<int> start(juce::roundToInt(fixture.panel.sx(*wave)),
                                         juce::roundToInt(fixture.panel.sy(waveY[waveIndex]))
                                                 + (command ? 24 : 0));
            const int modifiers = command ? juce::ModifierKeys::commandModifier : 0;
            juce::ModifierKeys::currentModifiers = juce::ModifierKeys(modifiers);
            const auto baseline = fixture.counts();
            fixture.panel.mouseMove(pointer(*fixture.canvas, start, start, false, false, modifiers));
            REQUIRE(fixture.panel.state.currentVertex == target);
            REQUIRE_FALSE(fixture.panel.isCurrentVertexHit(start));
            if (!command) {
                REQUIRE(fixture.panel.state.mouseFlags[PanelState::WithinReshapeThresh]);
            }
            fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false, modifiers));
            REQUIRE(fixture.panel.state.actionState == PanelState::ReshapingCurve);
            REQUIRE(fixture.panel.state.currentVertex == target);
            REQUIRE(fixture.panel.state.currentIcpt >= 0);
            REQUIRE(fixture.panel.getSelected().empty());
            requireValues(*mesh, before);
            REQUIRE(fixture.counts().singles == baseline.singles);
            REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
            trace(command ? "reshape-command-press" : "reshape-near-press", realtime, fixture, baseline);

            const float startY = fixture.panel.invertScaleY(start.y);
            const float controlY = intercepts[static_cast<std::size_t>(fixture.panel.state.currentIcpt)].y;
            const float direction = startY < controlY ? 1.f : -1.f;
            const float desiredSign = before[5][Vertex::Curve] < 0.5f ? 1.f : -1.f;
            const int pixelDirection = desiredSign * direction > 0.f ? -1 : 1;
            auto previous = start;
            int movement = 0;
            auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
            keyboard.setFocusedInteractor(&fixture.panel, false);
            for (const auto position : { start.translated(0, pixelDirection * 3),
                                         start.translated(0, pixelDirection * 7) }) {
                const auto current = fixture.graphic.preparedCurrent();
                const int interceptIndex = fixture.panel.state.currentIcpt;
                const int curveIndex = interceptIndex + current.snapshot.paddingSize();
                REQUIRE(curveIndex >= 0);
                REQUIRE(curveIndex < current.snapshot.curves().size());
                const auto& curve = current.snapshot.curves()[static_cast<std::size_t>(curveIndex)];
                const float liveControlY = current.snapshot.intercepts()[static_cast<std::size_t>(interceptIndex)].y;
                const float toward = startY < liveControlY ? 1.f : -1.f;
                const float delta = (fixture.panel.invertScaleY(position.y) - fixture.panel.invertScaleY(previous.y))
                        * toward / (sqrtf(fixture.panel.getZoomPanel()->rect.h) * (0.1f + curve.tp.scaleY));
                const float sharpness = juce::jlimit(0.f, 1.f, expected[5][Vertex::Curve] + delta);
                REQUIRE(sharpness != expected[5][Vertex::Curve]);
                expected[5][Vertex::Curve] = sharpness;
                std::cout << "GuideReshapeTarget realtime=" << realtime << " command=" << command
                          << " movement=" << movement + 1 << " vertexIndex=5 interceptIndex=" << interceptIndex
                          << " curveIndex=" << curveIndex << " controlY=" << liveControlY
                          << " scaleY=" << curve.tp.scaleY << " delta=" << delta
                          << " sharpness=" << sharpness << '\n';
                fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true, modifiers));
                ++movement;
                requireValues(*mesh, expected);
                REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { target });
                requireOriginalFx(fixture, *mesh);
                REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
                REQUIRE(fixture.counts().singles == baseline.singles + movement);
                REQUIRE(fixture.counts().fills == baseline.fills + movement);
                REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
                trace(movement == 1 ? "reshape-move1-sync" : "reshape-move2-sync", realtime, fixture, baseline);
                fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
                trace(movement == 1 ? "reshape-move1-ui" : "reshape-move2-ui", realtime, fixture, baseline);
                if (command && movement == 1) {
                    const auto beforeEscape = fixture.counts();
                    REQUIRE(keyboard.perform(juce::ApplicationCommandTarget::InvocationInfo(
                            KeyboardInputHandler::CommandEscape)));
                    requireValues(*mesh, expected);
                    REQUIRE(fixture.panel.getSelected().empty());
                    REQUIRE(fixture.panel.state.currentVertex == target);
                    REQUIRE(fixture.panel.state.actionState == PanelState::ReshapingCurve);
                    REQUIRE(fixture.counts().singles == beforeEscape.singles);
                    trace("reshape-escape-keeps-active-action", realtime, fixture, baseline);
                }
                previous = position;
            }
            if (command) {
                const auto beforeExit = fixture.counts();
                fixture.panel.mouseExit(pointer(*fixture.canvas, previous, start, true, true, modifiers));
                requireValues(*mesh, expected);
                REQUIRE(fixture.panel.state.actionState == PanelState::ReshapingCurve);
                REQUIRE(fixture.counts().singles == beforeExit.singles);
                trace("reshape-exit-before-release", realtime, fixture, baseline);
            }
            fixture.panel.mouseUp(pointer(*fixture.canvas, previous, start, false, true, modifiers));
            requireValues(*mesh, expected);
            REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { target });
            REQUIRE(fixture.panel.state.currentVertex == target);
            REQUIRE(fixture.counts().singles == baseline.singles + 3);
            trace("reshape-release-sync", realtime, fixture, baseline);
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            REQUIRE(fixture.counts().restores == baseline.restores + 1);
            REQUIRE(fixture.counts().graphUpdates == baseline.graphUpdates + (realtime ? 3 : 1));
            REQUIRE(fixture.counts().bakes == baseline.bakes);
            REQUIRE(fixture.counts().mesh.vertexCopies == baseline.mesh.vertexCopies);
            REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
            REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
            REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
            REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
            juce::Array<const juce::UndoableAction*> actions;
            fixture.watcher.getUndoManager().getActionsInCurrentTransaction(actions);
            REQUIRE(actions.isEmpty());
            std::cout << "GuideReshapeHistory realtime=" << realtime << " command=" << command
                      << " canUndo=" << fixture.watcher.getUndoManager().canUndo()
                      << " modified=" << fixture.watcher.getHaveEdited() << '\n';
            trace("reshape-release-ui-no-action", realtime, fixture, baseline);
        }
    }
}

TEST_CASE("Original Guide marquee selection accumulates across shrinking boxes and removes with Command",
          "[cycle][guide-point-interaction][original-box-selection]") {
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    auto* mesh = fixture.library.getCurrentMesh(group);
    const auto before = values(*mesh);
    const auto pixel = [&](float x, float y) {
        return juce::Point<int>(juce::roundToInt(fixture.panel.sx(x)), juce::roundToInt(fixture.panel.sy(y)));
    };
    const auto start = pixel(0.17f, 0.65f);
    const auto expanded = pixel(0.34f, 0.15f);
    const auto shrunk = pixel(0.24f, 0.4f);
    const int selectionModifiers = juce::ModifierKeys::rightButtonModifier | juce::ModifierKeys::shiftModifier;
    const auto baseline = fixture.counts();
    juce::ModifierKeys::currentModifiers = juce::ModifierKeys(selectionModifiers);
    fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, false, false, selectionModifiers));
    REQUIRE(fixture.panel.state.actionState == PanelState::BoxSelecting);
    REQUIRE(fixture.panel.getSelected().empty());
    fixture.panel.mouseDrag(pointer(*fixture.canvas, expanded, start, false, true, selectionModifiers));
    REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { mesh->getVerts()[4], mesh->getVerts()[5] });
    REQUIRE(fixture.panel.selection == juce::Rectangle<int>(start.x, start.y,
            expanded.x - start.x, expanded.y - start.y));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    trace("box-expanded", false, fixture, baseline);
    fixture.panel.mouseDrag(pointer(*fixture.canvas, shrunk, start, false, true, selectionModifiers));
    REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { mesh->getVerts()[4], mesh->getVerts()[5] });
    REQUIRE(fixture.panel.selection == juce::Rectangle<int>(start.x, start.y,
            shrunk.x - start.x, shrunk.y - start.y));
    const int removingModifiers = selectionModifiers | juce::ModifierKeys::commandModifier;
    juce::ModifierKeys::currentModifiers = juce::ModifierKeys(removingModifiers);
    fixture.panel.mouseDrag(pointer(*fixture.canvas, shrunk, start, false, true, removingModifiers));
    REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { mesh->getVerts()[5] });
    fixture.panel.mouseUp(pointer(*fixture.canvas, shrunk, start, false, true,
            juce::ModifierKeys::shiftModifier | juce::ModifierKeys::commandModifier));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    requireValues(*mesh, before);
    requireOriginalFx(fixture, *mesh);
    REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
    REQUIRE(fixture.panel.selection.isEmpty());
    REQUIRE(fixture.counts().singles == baseline.singles);
    REQUIRE(fixture.counts().fills == baseline.fills);
    REQUIRE(fixture.counts().graphUpdates == baseline.graphUpdates);
    REQUIRE(fixture.counts().bakes == baseline.bakes);
    REQUIRE(fixture.counts().mesh.vertexCopies == baseline.mesh.vertexCopies);
    REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
    REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
    REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
    REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
    REQUIRE_FALSE(fixture.watcher.getHaveEdited());
    trace("box-shrunk-command-remove-release", false, fixture, baseline);
}

TEST_CASE("Original Guide selection handles transform captured origins with exact history and unchanged-write intent",
          "[cycle][guide-point-interaction][original-selection-transform]") {
    enum class Motion { Changed, Zero, NetZero, Clamped };
    struct Case {
        int handle;
        bool centred;
        Motion motion;
    };
    const Case cases[] {
        { 0, false, Motion::Changed }, { 1, false, Motion::Changed },
        { 2, false, Motion::Changed }, { 3, false, Motion::Changed }, { 4, false, Motion::Changed },
        { 0, true, Motion::Changed }, { 1, true, Motion::Changed },
        { 2, true, Motion::Changed }, { 3, true, Motion::Changed },
        { 4, false, Motion::Zero }, { 4, false, Motion::NetZero }, { 4, false, Motion::Clamped }
    };
    for (bool realtime : { false, true }) {
        Fixture fixture(realtime);
        const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
                juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        auto* mesh = fixture.library.getCurrentMesh(group);
        const auto before = values(*mesh);
        for (const auto& test : cases) {
            CAPTURE(realtime, test.handle, test.centred, static_cast<int>(test.motion));
            selectGroup(fixture);
            requireValues(*mesh, before);
            const auto box = fixture.panel.finalSelection;
            const auto& corners = fixture.panel.selectionCorners;
            REQUIRE(corners.size() == 4);
            const auto centre = test.handle == 4
                    ? Vertex2(float(box.getCentreX()), float(box.getCentreY()))
                    : (corners[test.handle] + corners[(test.handle + 1) % 4]) * 0.5f;
            const juce::Point<int> start(juce::roundToInt(centre.x), juce::roundToInt(centre.y));
            const int modifiers = test.centred ? juce::ModifierKeys::commandModifier : 0;
            juce::ModifierKeys::currentModifiers = juce::ModifierKeys(modifiers);
            fixture.panel.mouseMove(pointer(*fixture.canvas, start, start, false, false, modifiers));
            REQUIRE(fixture.panel.state.values[PanelState::HighlitCorner] == test.handle);
            const auto baseline = fixture.counts();
            fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false, modifiers));
            REQUIRE(fixture.panel.state.actionState == PanelState::DraggingCorner);
            REQUIRE(fixture.panel.state.selectedFrame.size() == 3);
            const auto origins = fixture.panel.state.pivots;
            const auto startWorld = fixture.panel.state.start;
            float meanX {};
            float meanY {};
            for (int index : { 0, 4, 5 }) {
                meanX += before[index][Vertex::Phase];
                meanY += before[index][Vertex::Amp];
            }
            REQUIRE(origins[PanelState::CentrePivot].x == meanX * (1.f / 3.f));
            REQUIRE(origins[PanelState::CentrePivot].y == meanY * (1.f / 3.f));
            REQUIRE(fixture.counts().singles == baseline.singles);
            std::array<juce::Point<int>, 2> positions { start.translated(13, -9), start.translated(26, -18) };
            if (test.motion == Motion::Zero) {
                positions = { start, start };
            } else if (test.motion == Motion::NetZero) {
                positions[1] = start;
            } else if (test.motion == Motion::Clamped) {
                positions = { start.translated(900, 600), start.translated(1000, 700) };
            }
            auto expected = before;
            auto previous = before;
            int moves {};
            for (const auto position : positions) {
                expected = cornerValues(fixture, before, box, origins, startWorld,
                        position, test.handle, test.centred);
                fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true, modifiers));
                requireValues(*mesh, expected);
                requireOriginalFx(fixture, *mesh);
                REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
                REQUIRE(fixture.counts().singles == baseline.singles + ++moves);
                if (test.motion == Motion::Clamped && moves == 2) {
                    REQUIRE(expected == previous);
                }
                previous = expected;
                fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            }
            fixture.panel.mouseUp(pointer(*fixture.canvas, positions.back(), start, false, true, modifiers));
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            requireValues(*mesh, expected);
            REQUIRE(fixture.counts().singles == baseline.singles + 3);
            REQUIRE(fixture.counts().bakes == baseline.bakes);
            REQUIRE(fixture.counts().mesh.deepMeshCopies == baseline.mesh.deepMeshCopies);
            REQUIRE(fixture.counts().mesh.jsonWrites == baseline.mesh.jsonWrites);
            REQUIRE(fixture.counts().mesh.xmlWrites == baseline.mesh.xmlWrites);
            std::cout << "GuideSelectionTransform realtime=" << realtime << " handle=" << test.handle
                      << " centred=" << test.centred << " motion=" << static_cast<int>(test.motion) << '\n';
            trace("selection-handle-release", realtime, fixture, baseline);
            if (test.motion == Motion::Zero || test.motion == Motion::NetZero) {
                requireValues(*mesh, before);
                REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
                REQUIRE_FALSE(fixture.watcher.getHaveEdited());
                continue;
            }
            REQUIRE(fixture.watcher.getUndoManager().canUndo());
            auto& action = recordedAction(fixture.watcher);
            action.handleUpdateNowIfNeeded();
            trace("selection-handle-action-async", realtime, fixture, baseline);
            fixture.watcher.undo();
            action.handleUpdateNowIfNeeded();
            requireValues(*mesh, before);
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            fixture.watcher.redo();
            action.handleUpdateNowIfNeeded();
            requireValues(*mesh, expected);
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            fixture.watcher.undo();
            action.handleUpdateNowIfNeeded();
            requireValues(*mesh, before);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            trace("selection-handle-undo-redo-undo", realtime, fixture, baseline);
        }
    }
}

TEST_CASE("Original Guide Alt move queries limits after writing the proposal with a retained one-point box",
          "[cycle][guide-point-interaction][original-proposed-limits]") {
    Fixture fixture(false);
    const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    selectGroup(fixture);
    juce::ModifierKeys::currentModifiers = juce::ModifierKeys();
    auto* mesh = fixture.library.getCurrentMesh(group);
    const auto oldBox = fixture.panel.finalSelection;
    const auto oldCorners = fixture.panel.selectionCorners;
    const juce::Point<int> creation(juce::roundToInt(fixture.panel.sx(0.47f)),
                                    juce::roundToInt(fixture.panel.sy(0.65f)));
    fixture.panel.mouseMove(pointer(*fixture.canvas, creation, creation, false, false));
    fixture.panel.mouseDown(pointer(*fixture.canvas, creation, creation, false, false,
            juce::ModifierKeys::rightButtonModifier));
    REQUIRE(fixture.panel.state.actionState == PanelState::CreatingVertex);
    fixture.panel.mouseUp(pointer(*fixture.canvas, creation, creation, false, false));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    recordedAction(fixture.watcher).handleUpdateNowIfNeeded();
    REQUIRE(mesh->getNumVerts() == 7);
    auto* created = mesh->getVerts().back();
    REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { created });
    REQUIRE(fixture.panel.finalSelection == oldBox);
    REQUIRE(fixture.panel.selectionCorners == oldCorners);
    const auto inserted = values(*mesh);
    const auto baseline = fixture.counts();
    const juce::Point<int> start(oldBox.getCentreX(), oldBox.getCentreY());
    constexpr int modifiers = juce::ModifierKeys::altModifier;
    juce::ModifierKeys::currentModifiers = juce::ModifierKeys(modifiers);
    fixture.panel.mouseMove(pointer(*fixture.canvas, start, start, false, false, modifiers));
    REQUIRE(fixture.panel.state.values[PanelState::HighlitCorner] == PanelState::MoveHandle);
    fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false, modifiers));
    REQUIRE(fixture.panel.state.actionState == PanelState::DraggingCorner);
    REQUIRE(fixture.panel.state.selectedFrame.size() == 1);
    const float startPhase = fixture.panel.state.start.x;
    auto expected = inserted;
    int moves {};
    const auto last = start.translated(304, 0);
    for (const auto position : { start.translated(280, 0), last }) {
        const auto previous = fixture.graphic.preparedCurrent();
        const float proposed = inserted.back()[Vertex::Phase]
                + (juce::jlimit(0.f, 1.f, fixture.panel.invertScaleX(position.x)) - startPhase);
        for (const auto& intercept : previous.snapshot.intercepts()) {
            REQUIRE(fabsf(intercept.x - proposed) >= 0.0001f);
        }
        REQUIRE(proposed > inserted[2][Vertex::Phase]);
        expected.back()[Vertex::Phase] = juce::jlimit(0.f, 1.f, proposed);
        fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true, modifiers));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        requireValues(*mesh, expected);
        requireOriginalFx(fixture, *mesh);
        REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
        REQUIRE(fixture.counts().singles == baseline.singles + ++moves);
    }
    fixture.panel.mouseUp(pointer(*fixture.canvas, last, start, false, true, modifiers));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    auto& action = recordedAction(fixture.watcher);
    action.handleUpdateNowIfNeeded();
    REQUIRE(fixture.counts().singles == baseline.singles + 3);
    fixture.watcher.undo();
    action.handleUpdateNowIfNeeded();
    requireValues(*mesh, inserted);
    requireOriginalFx(fixture, *mesh);
    REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
    fixture.watcher.redo();
    action.handleUpdateNowIfNeeded();
    REQUIRE(mesh->getVerts().back() == created);
    requireValues(*mesh, expected);
    requireOriginalFx(fixture, *mesh);
    REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
    REQUIRE(fixture.counts().singles == baseline.singles + 5);
    trace("retained-one-point-alt-proposed-phase", false, fixture, baseline);
}

TEST_CASE("Original Guide Pencil edits the last smoothed segment and retains affected history",
          "[cycle][guide-point-interaction][original-pencil][original-pencil-edit]") {
    for (bool realtime : { false, true }) {
        for (int direction : { 1, -1, 0, 2 }) {
            CAPTURE(realtime, direction);
            Fixture fixture(realtime);
            const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
                    juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
            auto* mesh = fixture.library.getCurrentMesh(group);
            const auto before = values(*mesh);
            const auto pointers = mesh->getVerts();
            auto expected = before;
            const auto pixel = [&](float phase, float amplitude) {
                return juce::Point<int>(juce::roundToInt(fixture.panel.sx(phase)),
                                       juce::roundToInt(fixture.panel.sy(amplitude)));
            };
            const auto world = [&](juce::Point<int> position) {
                return Vertex2(juce::jlimit(0.f, 1.f, fixture.panel.invertScaleX(position.x)),
                               fixture.panel.invertScaleY(position.y));
            };
            const auto start = direction == 2 ? pixel(0.6f, 0.5f) : direction > 0 ? pixel(0.1f, 0.2f)
                    : direction < 0 ? pixel(0.95f, 0.4f) : pixel(0.2f, 0.2f);
            const auto first = direction == 2 ? pixel(0.95f, 0.4f) : direction > 0 ? pixel(0.25f, 0.8f)
                    : direction < 0 ? pixel(0.7f, 0.7f) : pixel(0.2f, 0.6f);
            const auto last = direction == 2 ? pixel(1.f, 0.8f) : direction > 0 ? pixel(0.95f, 0.4f)
                    : direction < 0 ? pixel(0.05f, 0.2f) : pixel(0.2f, 0.9f);
            const auto baseline = fixture.counts();
            fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, true, false));
            REQUIRE(fixture.panel.state.actionState == PanelState::PaintingEdit);
            requireValues(*mesh, before);
            REQUIRE(fixture.counts().singles == baseline.singles);
            trace("pencil-edit-press", realtime, fixture, baseline);

            std::vector<Vertex2> path;
            const auto applyLastSegment = [&] {
                auto left = path[path.size() - 2];
                auto right = path.back();
                if (left.x > right.x) {
                    std::swap(left, right);
                }
                if (left.x == right.x) {
                    return;
                }
                for (auto& point : expected) {
                    const float phase = point[Vertex::Phase];
                    if (phase >= left.x && phase <= right.x) {
                        point[Vertex::Amp] = juce::jlimit(0.f, 1.f,
                                Resampling::lerp(left.x, left.y, right.x, right.y, phase));
                    }
                }
            };
            for (const auto position : { first, last }) {
                if (path.empty()) {
                    path.push_back(world(start));
                    path.push_back(world(position));
                } else {
                    path.push_back(path.back() + (world(position) - path.back()) * 0.2f);
                }
                applyLastSegment();
                const auto work = fixture.counts();
                fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, true, true));
                requireValues(*mesh, expected);
                REQUIRE(mesh->getVerts() == pointers);
                requireOriginalFx(fixture, *mesh);
                fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
                if (direction == 2) {
                    REQUIRE(fixture.counts().singles == baseline.singles + 1);
                }
                if ((direction < 0 || direction == 2) && path.size() == 3) {
                    // Active refresh clears DidMeshChange to LoweredRes, which
                    // Pencil never sets. Earlier writes remain in history but
                    // do not make a later missed movement/release prepare.
                    REQUIRE_FALSE(fixture.panel.state.flags[PanelState::DidMeshChange]);
                    REQUIRE(fixture.counts().singles == work.singles);
                    REQUIRE(fixture.counts().authored == work.authored);
                    REQUIRE(fixture.counts().fills == work.fills);
                    REQUIRE(fixture.counts().graphUpdates == work.graphUpdates);
                    trace("pencil-hit-then-miss", realtime, fixture, baseline);
                }
                trace(path.size() == 2 ? "pencil-edit-first" : "pencil-edit-second", realtime, fixture, baseline);
            }
            path.push_back(world(last));
            applyLastSegment();
            fixture.panel.mouseUp(pointer(*fixture.canvas, last, start, false, true));
            requireValues(*mesh, expected);
            REQUIRE(mesh->getVerts() == pointers);
            requireOriginalFx(fixture, *mesh);
            trace("pencil-edit-release-sync", realtime, fixture, baseline);
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            trace("pencil-edit-release-ui", realtime, fixture, baseline);
            if (direction == 2) {
                // Only the first .6 -> .95 segment hits. The smoothed movement
                // and raw release segment miss; neither repeats the first hit.
                REQUIRE(fixture.counts().singles == baseline.singles + 1);
                REQUIRE(fixture.counts().authored == baseline.authored + 1);
                REQUIRE(fixture.counts().fills == baseline.fills + 1);
                REQUIRE(fixture.counts().restores == baseline.restores);
            }
            if (direction == 0) {
                requireValues(*mesh, before);
                REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
                REQUIRE_FALSE(fixture.watcher.getHaveEdited());
                REQUIRE(fixture.counts().singles == baseline.singles);
            } else {
                REQUIRE(fixture.watcher.getUndoManager().canUndo());
                REQUIRE(fixture.watcher.getHaveEdited());
                auto& action = recordedAction(fixture.watcher);
                action.handleUpdateNowIfNeeded();
                REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
                trace("pencil-edit-release-action", realtime, fixture, baseline);
                fixture.watcher.undo();
                action.handleUpdateNowIfNeeded();
                requireValues(*mesh, before);
                REQUIRE(mesh->getVerts() == pointers);
                requireOriginalFx(fixture, *mesh);
                REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
                trace("pencil-edit-undo", realtime, fixture, baseline);
                fixture.watcher.redo();
                action.handleUpdateNowIfNeeded();
                requireValues(*mesh, expected);
                REQUIRE(mesh->getVerts() == pointers);
                requireOriginalFx(fixture, *mesh);
                REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
                trace("pencil-edit-redo", realtime, fixture, baseline);
            }
            REQUIRE(fixture.counts().reductions == baseline.reductions);
            REQUIRE(fixture.counts().bakes == baseline.bakes);
        }
    }
}

TEST_CASE("Original Guide Pencil creates one fitted range replacement and replays owning points",
          "[cycle][guide-point-interaction][original-pencil][original-pencil-create]") {
    for (bool realtime : { false, true }) {
        for (int direction : { 1, -1, 0 }) {
            CAPTURE(realtime, direction);
            Fixture fixture(realtime);
            const juce::ScopedValueSetter<juce::ModifierKeys> globalModifiers(
                    juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
            auto* mesh = fixture.library.getCurrentMesh(group);
            const auto before = values(*mesh);
            const auto pointers = mesh->getVerts();
            const auto pixel = [&](float phase, float amplitude) {
                return juce::Point<int>(juce::roundToInt(fixture.panel.sx(phase)),
                                       juce::roundToInt(fixture.panel.sy(amplitude)));
            };
            const auto start = direction > 0 ? pixel(0.1f, 0.2f)
                    : direction < 0 ? pixel(0.95f, 0.4f) : pixel(0.2f, 0.2f);
            const auto first = direction > 0 ? pixel(0.25f, 0.8f)
                    : direction < 0 ? pixel(0.7f, 0.7f) : pixel(0.2f, 0.6f);
            const auto last = direction > 0 ? pixel(0.95f, 0.4f)
                    : direction < 0 ? pixel(0.05f, 0.2f) : pixel(0.2f, 0.9f);
            const auto baseline = fixture.counts();
            const int right = juce::ModifierKeys::rightButtonModifier;
            fixture.panel.mouseDown(pointer(*fixture.canvas, start, start, false, false, right));
            REQUIRE(fixture.panel.state.actionState == PanelState::PaintingCreate);
            requireValues(*mesh, before);
            trace("pencil-create-press", realtime, fixture, baseline);
            for (const auto position : { first, last }) {
                fixture.panel.mouseDrag(pointer(*fixture.canvas, position, start, false, true, right));
                fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
                requireValues(*mesh, before);
                REQUIRE(mesh->getVerts() == pointers);
                REQUIRE(fixture.counts().singles == baseline.singles);
                REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
                trace(position == first ? "pencil-create-first" : "pencil-create-second", realtime, fixture, baseline);
            }
            fixture.panel.mouseUp(pointer(*fixture.canvas, last, start, false, true));
            const auto fitted = values(*mesh);
            const auto fittedPointers = mesh->getVerts();
            trace("pencil-create-release-sync", realtime, fixture, baseline);
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            if (direction == 0) {
                REQUIRE_FALSE(fixture.watcher.getUndoManager().canUndo());
            }
            if (!fixture.watcher.getUndoManager().canUndo()) {
                REQUIRE(direction == 0);
                requireValues(*mesh, before);
                REQUIRE(mesh->getVerts() == pointers);
                REQUIRE_FALSE(fixture.watcher.getHaveEdited());
                REQUIRE(fixture.counts().singles == baseline.singles);
                REQUIRE(fixture.counts().authored == baseline.authored);
                REQUIRE(fixture.counts().fills == baseline.fills);
                REQUIRE(fixture.counts().graphUpdates == baseline.graphUpdates);
                continue;
            }
            REQUIRE(fixture.watcher.getHaveEdited());
            auto& action = recordedAction(fixture.watcher);
            action.handleUpdateNowIfNeeded();
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            std::vector<Vertex*> appended;
            for (auto* point : fittedPointers) {
                if (std::find(pointers.begin(), pointers.end(), point) == pointers.end()) {
                    appended.push_back(point);
                }
            }
            REQUIRE(appended.size() >= 2);
            REQUIRE(std::equal(appended.begin(), appended.end(), fittedPointers.end() - appended.size()));
            for (const auto* point : appended) {
                REQUIRE(point->values[Vertex::Time] == 0.f);
                REQUIRE(point->values[Vertex::Red] == 0.f);
                REQUIRE(point->values[Vertex::Blue] == 0.f);
            }
            trace("pencil-create-release-action", realtime, fixture, baseline);
            fixture.watcher.undo();
            action.handleUpdateNowIfNeeded();
            requireValues(*mesh, before);
            REQUIRE(mesh->getVerts() == pointers);
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            trace("pencil-create-undo", realtime, fixture, baseline);
            fixture.watcher.redo();
            action.handleUpdateNowIfNeeded();
            requireValues(*mesh, fitted);
            REQUIRE(mesh->getVerts() == fittedPointers);
            requireOriginalFx(fixture, *mesh);
            REQUIRE(tableMatchesOriginal(fixture, *mesh, 0));
            trace("pencil-create-redo", realtime, fixture, baseline);
            REQUIRE(fixture.counts().reductions == baseline.reductions);
            REQUIRE(fixture.counts().bakes == baseline.bakes);
        }
    }
}
