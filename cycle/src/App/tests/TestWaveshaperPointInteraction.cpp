#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/AppConstants.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/CurveReshapeStrategy.h>
#include <Inter/InteractorListener.h>
#include <Inter/UndoableActions.h>
#include <Util/CommonEnums.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/CycleTestHarness.h"
#include "Support/OriginalSurfaceAuthoring.h"
#include "../CycleEffectsDocument.h"
#include "../CycleMeshLibraryConfig.h"
#include "../CycleMorphDocument.h"
#include "../CycleTour.h"
#include "../Directories.h"
#include "../KeyboardInputHandler.h"
#include "../MeshPresetCatalog.h"
#include "../../Audio/Effects/Delay.h"
#include "../../Audio/Effects/WaveShaper.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Effects/WaveshaperUI.h"
#include "../../UI/Panels/Morphing/MorphPanel.h"
#include "../../UI/Panels/MainPanel.h"
#include "../../UI/VertexPanels/Spectrum3D.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../UI/VisualDsp.h"
#include "../../UI/Widgets/Controls/MeshSelector.h"
#include "../../Updating/VisualDspUpdater.h"
#include "../../Util/CycleEnums.h"

namespace {

using Values = std::array<float, Vertex::numElements>;
constexpr int group = LayerGroups::GroupWaveshaper;

struct InteractionAccess : Interactor {
    static auto morph() { return &InteractionAccess::getModPosition; }
    static auto undoer() { return &InteractionAccess::vertexTransformUndoer; }
};

void receipt(const juce::String& name, const juce::var& facts,
             const char* originalEnvironment = "CYCLE_WAVESHAPER_POINTS_ORIGINAL_DIR",
             const char* evidenceEnvironment = "CYCLE_WAVESHAPER_POINTS_EVIDENCE_DIR") {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable(originalEnvironment, {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable(evidenceEnvironment, {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalWaveshaperPoints " << name << " bytes=" << bytes << '\n';
}

juce::var numbers(Buffer<float> values) {
    juce::Array<juce::var> result;
    for (int index = 0; index < values.size(); ++index) {
        result.add(values[index]);
    }
    return result;
}

std::vector<Values> vertexValues(const Mesh& mesh) {
    std::vector<Values> result(mesh.getVerts().size());
    for (std::size_t index = 0; index < result.size(); ++index) {
        std::memcpy(result[index].data(), mesh.getVerts()[index]->values, sizeof(Values));
    }
    return result;
}

std::vector<float> transferValues(Waveshaper& effect) {
    ScopedAlloc<float> values(Waveshaper::tableResolution);
    values.ramp();
    for (int index = 0; index < values.size(); ++index) {
        effect.linInterpTable(values[index]);
    }
    return { values.get(), values.get() + values.size() };
}

juce::var morph(const MorphPosition& position) {
    juce::Array<juce::var> values;
    for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        values.add(juce::Array<juce::var> { position[axis].getCurrentValue(),
                position[axis].getTargetValue(), position.depthAt(axis) });
    }
    return values;
}

struct Hook final : Updateable::Listener {
    void preUpdateHook(int type) override {
        if (type == Update) {
            ++calls[0];
        } else if (type == ReduceDetail) {
            ++calls[1];
        } else if (type == RestoreDetail) {
            ++calls[2];
        }
    }
    std::array<std::uint64_t, 3> calls {};
};

struct Fixture {
    Fixture(bool realtime, bool enabled) :
            repo    (harness.getRepo())
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   panel   (repo.get<WaveshaperUI>("WaveshaperUI"))
        ,   effect  (repo.get<Waveshaper>("Waveshaper"))
        ,   watch   (repo.get<EditWatcher>("EditWatcher"))
        ,   previousModifiers (juce::ModifierKeys::currentModifiers) {
        CycleMeshLibraryConfig::configure(library);
        repo.get<Document>("Document").registerSavable(&repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
        {
            CycleTestSupport::ScopedPresetLoadSuppression suppression(repo);
            REQUIRE(repo.get<Document>("Document").open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
            library.setCurrentIndex(group, 0);
            auto& settings = repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
            settings.getGlobalSetting(AppSettings::SelectWithRight) = 0;
            settings.getGlobalSetting(AppSettings::SnapMode) = 0;
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 0;
            settings.getGlobalSetting(AppSettings::PointSizeScale) = ScaleSizes::ScaleSmall;
            canvas = panel.Panel::getComponent();
            REQUIRE(canvas != nullptr);
            canvas->setSize(600, 260);
            repo.get<Waveform3D>("Waveform3D").Panel::getComponent()->setSize(64, 260);
            repo.get<Spectrum3D>("Spectrum3D").Panel::getComponent()->setSize(64, 260);
        }
        repo.get<Updater>("Updater").setThrottling(false, 0);
        auto& main = repo.get<MainPanel>("MainPanel");
        main.setPrimaryDimension(Vertex::Red, true);
        main.setPrimaryDimension(Vertex::Time, true);
        REQUIRE(repo.get<VisualDsp>("VisualDsp").getEnvelopeResolution()
                == repo.get<Waveform3D>("Waveform3D").getWindowWidthPixels());
        panel.setEffectEnabled(enabled);
        panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(effect.isEnabled() == enabled);
        REQUIRE(mesh().getNumVerts() >= 4);
        REQUIRE(mesh().getCubes().empty());
        panel.setMeshAndUpdate(&mesh());
        panel.clearSelectedAndCurrent();
        panel.resetFinalSelection();
        panel.updateVertexSizes();
        panel.performUpdate(Update);
        REQUIRE(panel.depthVerts.empty());
        previousRenderer = panel.getPanelRenderer();
        panel.setPanelRenderer(&recorder);
        resources = std::make_unique<OriginalSurfaceAuthoring::Resources>(panel, recorder);
        effect.rasterizerUpdates().addListener(&work[0]);
        auto& dsp = repo.get<VisualDspUpdater>("VisualDspUpdater");
        const std::array<Updateable*, 4> stages { dsp.getTimeProcessor(), dsp.getEnvProcessor(),
                                                dsp.getFFTProcessor(), dsp.getFXProcessor() };
        for (std::size_t index = 0; index < stages.size(); ++index) {
            stages[index]->addListener(&work[index + 1]);
        }
        juce::ModifierKeys::currentModifiers = {};
        watch.reset();
    }

    ~Fixture() {
        panel.setPanelRenderer(previousRenderer);
        resources.reset();
        juce::ModifierKeys::currentModifiers = previousModifiers;
    }

    Mesh& mesh() { return *library.getCurrentMesh(group); }
    int id(Vertex* vertex, bool requireLive = true) {
        if (vertex == nullptr) {
            return -1;
        }
        const auto& vertices = mesh().getVerts();
        const auto found = std::find(vertices.begin(), vertices.end(), vertex);
        if (requireLive) {
            REQUIRE(found != vertices.end());
        }
        return found == vertices.end() ? -2 : int(found - vertices.begin());
    }
    juce::Point<int> pixel(Vertex* vertex) const {
        return { juce::roundToInt(panel.sx(vertex->values[Vertex::Phase])),
                 juce::roundToInt(panel.sy(vertex->values[Vertex::Amp])) };
    }
    juce::MouseEvent pointer(juce::Point<int> position, juce::Point<int> pressed,
                             bool down, bool dragged = false, int keys = 0,
                             int buttons = juce::ModifierKeys::leftButtonModifier) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(keys);
        return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
                 juce::ModifierKeys(keys | (down ? buttons : 0)),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), pressed.toFloat(),
                 juce::Time(1), 1, dragged };
    }
    void hover(juce::Point<int> position, int keys = 0) {
        lastHover = position;
        panel.mouseMove(pointer(position, position, false, false, keys));
    }
    void click(Vertex* vertex, int keys = 0) {
        const auto position = pixel(vertex);
        bool found {};
        for (const int offset : { 0, 12, -12, 24, -24 }) {
            hover(position.translated(0, offset), keys);
            if (panel.state.currentVertex == vertex && panel.state.values[PanelState::HighlitCorner] < 0) {
                found = true;
                break;
            }
        }
        REQUIRE(found);
        REQUIRE(panel.isCurrentVertexHit(position));
        panel.mouseDown(pointer(position, position, true, false, keys));
        REQUIRE(panel.state.actionState == PanelState::ClickSelecting);
        panel.mouseUp(pointer(position, position, false, false, keys));
        panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    void invoke(int command) {
        const juce::ApplicationCommandTarget::InvocationInfo invocation(command);
        REQUIRE(repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager().invoke(invocation, false));
    }
    ResponsiveUndoableAction& action() {
        juce::Array<const juce::UndoableAction*> actions;
        watch.getUndoManager().getActionsInCurrentTransaction(actions);
        REQUIRE(actions.size() == 1);
        const auto* result = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
        REQUIRE(result != nullptr);
        return *const_cast<ResponsiveUndoableAction*>(result);
    }

    // Registered Updateable observers outlive the repository; direct performUpdate
    // calls are instead observed through the actual FX and transfer products.
    OriginalSurfaceAuthoring::Recorder recorder;
    std::array<Hook, 5> work;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    MeshLibrary& library;
    WaveshaperUI& panel;
    Waveshaper& effect;
    EditWatcher& watch;
    juce::Component* canvas {};
    PanelRenderer* previousRenderer {};
    std::unique_ptr<OriginalSurfaceAuthoring::Resources> resources;
    juce::ModifierKeys previousModifiers;
    juce::Point<int> lastHover;
};

juce::var capture(Fixture& fixture, const char* phase, juce::Point<int> position, int keys = 0,
                  bool requireLive = true) {
    const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    auto& input = fixture.panel;
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("phase", phase);
    result->setProperty("event", juce::Array<juce::var> { position.x, position.y, keys });
    result->setProperty("lastHover", juce::Array<juce::var> { fixture.lastHover.x, fixture.lastHover.y });
    result->setProperty("enabled", fixture.effect.isEnabled());
    result->setProperty("realtime", fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime));
    result->setProperty("current", fixture.id(input.state.currentVertex, requireLive));
    REQUIRE(input.state.currentCube == nullptr);
    result->setProperty("indices", juce::Array<juce::var> { input.state.currentIcpt, input.state.currentFreeVert,
            input.state.values[PanelState::CurrentCurve], input.state.values[PanelState::HighlitCorner] });
    result->setProperty("pointer", juce::Array<juce::var> { input.state.currentMouse.x, input.state.currentMouse.y,
            input.state.lastMouse.x, input.state.lastMouse.y });
    result->setProperty("action", int(input.state.actionState));
    result->setProperty("pendingTransform", (input.*InteractionAccess::undoer()).isPending());
    result->setProperty("ownerMorph", morph(fixture.repo.get<MorphPanel>("MorphPanel").getMorphPosition()));
    result->setProperty("interactionMorph", morph((input.*InteractionAccess::morph())(true)));
    result->setProperty("pan", fixture.repo.get<CycleMorphDocument>("CycleMorphDocument").pan());
    const auto& zoom = input.panel->getZoomPanel()->rect;
    result->setProperty("zoom", juce::Array<juce::var> { zoom.x, zoom.y, zoom.w, zoom.h });
    const auto bounds = input.panel->getViewportBounds();
    result->setProperty("bounds", juce::Array<juce::var> { bounds.width, bounds.height, bounds.paddingLeft,
            bounds.paddingRight, bounds.verticalPadding });
    juce::Array<juce::var> selected, vertices, owners, frames, flags, mouseFlags;
    for (auto* vertex : input.getSelected()) {
        selected.add(fixture.id(vertex, requireLive));
    }
    for (auto* vertex : fixture.mesh().getVerts()) {
        juce::Array<juce::var> values;
        for (const auto value : vertex->values) {
            values.add(value);
        }
        REQUIRE(vertex->owners.isEmpty());
        vertices.add(values);
        owners.add(int(vertex->owners.size()));
    }
    for (const auto* values : { &input.state.singleXY, &input.state.singleHorz,
                              &input.state.singleAll, &input.state.selectedFrame }) {
        juce::Array<juce::var> array;
        for (const auto& frame : *values) {
            array.add(juce::Array<juce::var> { fixture.id(frame.vert, requireLive), frame.origin.x, frame.origin.y,
                    frame.lastValid.x, frame.lastValid.y });
        }
        frames.add(array);
    }
    for (const bool value : input.state.flags) {
        flags.add(value);
    }
    for (const bool value : input.state.mouseFlags) {
        mouseFlags.add(value);
    }
    result->setProperty("vertices", vertices);
    result->setProperty("ownerCounts", owners);
    result->setProperty("cubeCount", int(fixture.mesh().getCubes().size()));
    result->setProperty("viewableCount", int(input.depthVerts.size()));
    result->setProperty("selected", selected);
    result->setProperty("frames", frames);
    result->setProperty("flags", flags);
    result->setProperty("mouseFlags", mouseFlags);
    juce::Array<juce::var> rectangles, corners;
    for (const auto& rectangle : { input.selection, input.finalSelection }) {
        rectangles.add(juce::Array<juce::var> { rectangle.getX(), rectangle.getY(), rectangle.getWidth(), rectangle.getHeight() });
    }
    for (const auto& point : input.selectionCorners) {
        corners.add(juce::Array<juce::var> { point.x, point.y });
    }
    result->setProperty("rectangles", rectangles);
    result->setProperty("corners", corners);
    const auto raw = fixture.effect.renderProduct();
    juce::Array<juce::var> intercepts;
    for (const auto& point : raw.intercepts()) {
        REQUIRE(point.cube == nullptr);
        intercepts.add(juce::Array<juce::var> { point.x, point.y, point.shp });
    }
    result->setProperty("intercepts", intercepts);
    result->setProperty("waveX", numbers(raw.waveX()));
    result->setProperty("waveY", numbers(raw.waveY()));
    result->setProperty("sampleable", raw.isSampleable());
    result->setProperty("padding", raw.paddingSize());
    result->setProperty("curveCount", int(raw.curves().size()));
    const auto table = transferValues(fixture.effect);
    result->setProperty("transfer", numbers({ const_cast<float*>(table.data()), int(table.size()) }));
    fixture.recorder.commands.clear();
    input.drawInterceptLines();
    input.drawInterceptsAndHighlightClosest();
    input.drawViewableVerts();
    input.highlightSelectedVerts();
    juce::Array<juce::var> paint;
    for (const auto& command : fixture.recorder.commands) {
        juce::Array<juce::var> points;
        for (const auto& point : command.positions) {
            points.add(juce::Array<juce::var> { point.x, point.y });
        }
        paint.add(juce::Array<juce::var> { int(command.kind), command.scale, command.width, command.pointSize,
                juce::Array<juce::var> { command.first.v[0], command.first.v[1], command.first.v[2], command.first.v[3] }, points });
    }
    result->setProperty("paint", paint);
    juce::Array<juce::var> work;
    for (const auto& hook : fixture.work) {
        work.add(juce::Array<juce::var> { juce::int64(hook.calls[0]), juce::int64(hook.calls[1]), juce::int64(hook.calls[2]) });
    }
    result->setProperty("hooks", work);
    const auto copies = MeshOperationDiagnostics::counts();
    result->setProperty("meshWork", juce::Array<juce::var> { juce::int64(copies.vertexCopies),
            juce::int64(copies.ownerEntriesCopied), juce::int64(copies.deepMeshCopies),
            juce::int64(copies.jsonWrites), juce::int64(copies.xmlWrites) });
    result->setProperty("guidePreparations", juce::int64(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount()));
    result->setProperty("guideWaveforms", juce::int64(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount()));
    result->setProperty("dirty", fixture.watch.getHaveEdited());
    result->setProperty("canUndo", fixture.watch.getUndoManager().canUndo());
    result->setProperty("canRedo", fixture.watch.getUndoManager().canRedo());
    result->setProperty("undo", fixture.watch.getUndoManager().getUndoDescription());
    result->setProperty("redo", fixture.watch.getUndoManager().getRedoDescription());
    return juce::var(result.get());
}

std::pair<Vertex*, Vertex*> interiorPoints(Fixture& fixture) {
    std::vector<Vertex*> interior;
    for (auto* vertex : fixture.mesh().getVerts()) {
        if (vertex->values[Vertex::Phase] > 0.1f && vertex->values[Vertex::Phase] < 0.88f
                && vertex->values[Vertex::Amp] > 0.1f && vertex->values[Vertex::Amp] < 0.88f) {
            interior.push_back(vertex);
        }
    }
    REQUIRE(interior.size() >= 2);
    return { interior.front(), interior.back() };
}

void stroke(Fixture& fixture, juce::Array<juce::var>& phases, juce::Point<int> start) {
    const auto before = vertexValues(fixture.mesh());
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    const auto guideWaveforms = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
    fixture.panel.mouseDown(fixture.pointer(start, start, true));
    REQUIRE(fixture.panel.state.actionState == PanelState::ClickSelecting);
    phases.add(capture(fixture, "down", start));
    for (const auto delta : { juce::Point<int>(12, -10), juce::Point<int>(25, -18) }) {
        const auto position = start + delta;
        fixture.panel.mouseDrag(fixture.pointer(position, start, true, true));
        REQUIRE(fixture.panel.state.actionState == PanelState::DraggingVertex);
        phases.add(capture(fixture, delta.x == 12 ? "move1-sync" : "move2-sync", position));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(capture(fixture, delta.x == 12 ? "move1-ui" : "move2-ui", position));
        const auto now = MeshOperationDiagnostics::counts();
        REQUIRE(now.deepMeshCopies == copies.deepMeshCopies);
        REQUIRE(now.jsonWrites == copies.jsonWrites);
        REQUIRE(now.xmlWrites == copies.xmlWrites);
        REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
        REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == guideWaveforms);
    }
    REQUIRE(vertexValues(fixture.mesh()) != before);
    const auto moved = vertexValues(fixture.mesh());
    const juce::Point<int> release(-17, 291);
    fixture.panel.mouseUp(fixture.pointer(release, start, false, true));
    REQUIRE(vertexValues(fixture.mesh()) == moved);
    REQUIRE(fixture.watch.getUndoManager().canUndo());
    phases.add(capture(fixture, "release-sync", release));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    phases.add(capture(fixture, "release-ui", release));
    fixture.action().handleUpdateNowIfNeeded();
    phases.add(capture(fixture, "release-action", release));
}


juce::var membershipCapture(Fixture& fixture, const juce::String& phase,
                            juce::Point<int> position, int buttons = 0) {
    auto result = capture(fixture, phase.toRawUTF8(), position, 0, false);
    auto* facts = result.getDynamicObject();
    facts->setProperty("heldButtons", buttons);
    const auto alias = [&](Vertex* vertex) {
        const int index = fixture.id(vertex, false);
        return index == -1 ? "null" : index == -2 ? "foreign" : "live";
    };
    juce::Array<juce::var> selected, frames, actions, undo, redo;
    for (auto* vertex : fixture.panel.getSelected()) {
        selected.add(alias(vertex));
    }
    for (const auto* pack : { &fixture.panel.state.singleXY, &fixture.panel.state.singleHorz,
                             &fixture.panel.state.singleAll, &fixture.panel.state.selectedFrame }) {
        juce::Array<juce::var> values;
        for (const auto& frame : *pack) {
            values.add(alias(frame.vert));
        }
        frames.add(values);
    }
    facts->setProperty("aliases", juce::Array<juce::var> { alias(fixture.panel.state.currentVertex), selected, frames });
    auto& manager = fixture.watch.getUndoManager();
    juce::Array<const juce::UndoableAction*> transaction;
    manager.getActionsInCurrentTransaction(transaction);
    for (const auto* action : transaction) {
        const auto* named = dynamic_cast<const NamedUndoableAction*>(action);
        const auto* responsive = dynamic_cast<const ResponsiveUndoableAction*>(action);
        REQUIRE(named != nullptr);
        actions.add(juce::Array<juce::var> { const_cast<NamedUndoableAction*>(named)->getDescription(),
                responsive != nullptr, responsive != nullptr && responsive->isUpdatePending() });
    }
    for (const auto& name : manager.getUndoDescriptions()) {
        undo.add(name);
    }
    for (const auto& name : manager.getRedoDescriptions()) {
        redo.add(name);
    }
    facts->setProperty("transactionActions", actions);
    facts->setProperty("undoDescriptions", undo);
    facts->setProperty("redoDescriptions", redo);
    facts->setProperty("untrackedDirtyWhenNoUndo", manager.canUndo() ? juce::var() : juce::var(fixture.watch.getHaveEdited()));
    std::cout << "OriginalWaveshaperMembershipPhase " << phase << " vertices=" << fixture.mesh().getNumVerts() << std::endl;
    return result;
}

void membershipDrain(Fixture& fixture, juce::Array<juce::var>& phases, const juce::String& phase,
                     juce::Point<int> position, ResponsiveUndoableAction& action, int buttons = 0) {
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    phases.add(membershipCapture(fixture, phase + "-ui", position, buttons));
    action.handleUpdateNowIfNeeded();
    phases.add(membershipCapture(fixture, phase + "-action", position, buttons));
}

juce::Point<int> membershipPixel(Fixture& fixture, float phase, float amplitude) {
    return { juce::roundToInt(fixture.panel.sx(phase)), juce::roundToInt(fixture.panel.sy(amplitude)) };
}

ResponsiveUndoableAction& membershipDown(Fixture& fixture, juce::Array<juce::var>& phases,
                                       const juce::String& phase, juce::Point<int> position, int button) {
    const auto before = fixture.mesh().getVerts();
    fixture.hover(position);
    fixture.panel.mouseDown(fixture.pointer(position, position, true, false, 0, button));
    REQUIRE(fixture.panel.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.mesh().getVerts().size() == before.size() + 1);
    REQUIRE(std::equal(before.begin(), before.end(), fixture.mesh().getVerts().begin()));
    REQUIRE(fixture.mesh().getVerts().back()->values[Vertex::Curve] == 0.f);
    phases.add(membershipCapture(fixture, phase + "-sync", position, button));
    auto& action = fixture.action();
    REQUIRE(action.getDescription() == "Add 1 vertex");
    membershipDrain(fixture, phases, phase, position, action, button);
    return action;
}

void membershipMoves(Fixture& fixture, juce::Array<juce::var>& phases, juce::Point<int> start, int button) {
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    for (const auto delta : { juce::Point<int>(12, -10), juce::Point<int>(25, -18) }) {
        const auto position = start + delta;
        fixture.panel.mouseDrag(fixture.pointer(position, start, true, true, 0, button));
        REQUIRE(fixture.panel.state.actionState == PanelState::DraggingVertex);
        const juce::String phase = delta.x == 12 ? "move1" : "move2";
        phases.add(membershipCapture(fixture, phase + "-sync", position, button));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(membershipCapture(fixture, phase + "-ui", position, button));
        const auto now = MeshOperationDiagnostics::counts();
        REQUIRE(now.deepMeshCopies == copies.deepMeshCopies);
        REQUIRE(now.jsonWrites == copies.jsonWrites);
        REQUIRE(now.xmlWrites == copies.xmlWrites);
        REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    }
}

void membershipReplay(Fixture& fixture, juce::Array<juce::var>& phases, const juce::String& phase,
                      int command, juce::Point<int> position, ResponsiveUndoableAction* action) {
    fixture.invoke(command);
    phases.add(membershipCapture(fixture, phase + "-sync", position));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    if (action != nullptr) {
        action->handleUpdateNowIfNeeded();
    } else {
        // The held erase committed an older coordinate row. UndoManager exposes
        // only its current transaction, so dispatch that row's actual callback.
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    }
    phases.add(membershipCapture(fixture, phase + "-action", position));
}

void membershipReceipt(Fixture& fixture, juce::Array<juce::var>& phases, const char* name, bool selectWithRight) {
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalWaveshaperMembership.v1");
    result->setProperty("selectWithRight", selectWithRight);
    result->setProperty("phases", phases);
    const auto file = juce::String(name) + (fixture.effect.isEnabled() ? "-enabled-rt0" : "-disabled-rt1") + ".json";
    receipt(file, juce::var(result.get()), "CYCLE_WAVESHAPER_MEMBERSHIP_ORIGINAL_DIR",
            "CYCLE_WAVESHAPER_MEMBERSHIP_EVIDENCE_DIR");
}

}

TEST_CASE("Original Waveshaper points render and edit the real enabled effect with a stable coordinate inverse",
          "[cycle][original-waveshaper-points][drag]") {
    ColdBootstrapProof::PrivateHome home;
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime, true);
        auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(knob != nullptr);
        const double initialDelay = knob->getValue();
        parameters.sliderDragStarted(knob);
        knob->setValue(0.31, juce::sendNotificationSync);
        knob->setValue(0.73, juce::sendNotificationSync);
        parameters.sliderDragEnded(knob);
        auto* vertex = interiorPoints(fixture).first;
        const auto start = fixture.pixel(vertex);
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("schema", "OriginalWaveshaperPoints.v1");
        juce::Array<juce::var> phases;
        phases.add(capture(fixture, "before", start));
        fixture.panel.mouseEnter(fixture.pointer(start, start, false));
        fixture.hover(start);
        REQUIRE(fixture.panel.state.currentVertex == vertex);
        const auto before = vertexValues(fixture.mesh());
        const auto beforeTable = transferValues(fixture.effect);
        phases.add(capture(fixture, "hover", start));
        stroke(fixture, phases, start);
        const auto after = vertexValues(fixture.mesh());
        const auto afterTable = transferValues(fixture.effect);
        REQUIRE(afterTable != beforeTable);
        auto& action = fixture.action();
        fixture.invoke(KeyboardInputHandler::CommandUndo);
        REQUIRE(vertexValues(fixture.mesh()) == before);
        REQUIRE(transferValues(fixture.effect) == beforeTable);
        phases.add(capture(fixture, "undo-sync", start));
        action.handleUpdateNowIfNeeded();
        REQUIRE(transferValues(fixture.effect) == beforeTable);
        phases.add(capture(fixture, "undo-action", start));
        fixture.invoke(KeyboardInputHandler::CommandUndo);
        REQUIRE(knob->getValue() == initialDelay);
        phases.add(capture(fixture, "delay-undone", start));
        fixture.invoke(KeyboardInputHandler::CommandRedo);
        REQUIRE(knob->getValue() == 0.73);
        fixture.invoke(KeyboardInputHandler::CommandRedo);
        REQUIRE(vertexValues(fixture.mesh()) == after);
        REQUIRE(transferValues(fixture.effect) == afterTable);
        phases.add(capture(fixture, "redo-sync", start));
        action.handleUpdateNowIfNeeded();
        REQUIRE(transferValues(fixture.effect) == afterTable);
        phases.add(capture(fixture, "redo-action", start));
        result->setProperty("phases", phases);
        receipt(juce::String("waveshaper-enabled-rt") + juce::String(int(realtime)) + ".json", juce::var(result.get()));
    }
}

TEST_CASE("Original disabled Waveshaper retains Shift and cached-hover selection while editing its own FX source",
          "[cycle][original-waveshaper-points][cached-selection]") {
    ColdBootstrapProof::PrivateHome home;
    for (const bool realtime : { false, true }) {
        Fixture fixture(realtime, false);
        const auto vertices = interiorPoints(fixture);
        const auto first = fixture.pixel(vertices.first);
        const auto second = fixture.pixel(vertices.second);
        fixture.panel.mouseEnter(fixture.pointer(first, first, false));
        fixture.click(vertices.first);
        fixture.click(vertices.second, juce::ModifierKeys::shiftModifier);
        REQUIRE(fixture.panel.getSelected().size() == 2);
        juce::Array<juce::var> phases;
        phases.add(capture(fixture, "shift-added", second, juce::ModifierKeys::shiftModifier));
        fixture.click(vertices.second, juce::ModifierKeys::shiftModifier);
        REQUIRE(fixture.panel.getSelected().size() == 1);
        phases.add(capture(fixture, "shift-removed", second, juce::ModifierKeys::shiftModifier));
        bool found {};
        juce::Point<int> hover;
        for (const int offset : { 12, -12, 24, -24, 40, -40 }) {
            hover = first.translated(0, offset);
            fixture.hover(hover);
            if (fixture.panel.state.currentVertex == vertices.first
                    && !fixture.panel.state.mouseFlags[PanelState::WithinReshapeThresh]
                    && fixture.panel.state.values[PanelState::HighlitCorner] < 0) {
                found = true;
                break;
            }
        }
        REQUIRE(found);
        phases.add(capture(fixture, "cached-hover", hover));
        const auto table = transferValues(fixture.effect);
        stroke(fixture, phases, second);
        REQUIRE(transferValues(fixture.effect) == table);
        auto& action = fixture.action();
        fixture.invoke(KeyboardInputHandler::CommandUndo);
        phases.add(capture(fixture, "undo-sync", second));
        action.handleUpdateNowIfNeeded();
        phases.add(capture(fixture, "undo-action", second));
        fixture.invoke(KeyboardInputHandler::CommandRedo);
        action.handleUpdateNowIfNeeded();
        phases.add(capture(fixture, "redo-action", second));
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("schema", "OriginalWaveshaperPoints.v1");
        result->setProperty("phases", phases);
        receipt(juce::String("waveshaper-disabled-cached-rt") + juce::String(int(realtime)) + ".json", juce::var(result.get()));
    }
}


TEST_CASE("Original Waveshaper Selector creation retains separate movement membership and Delay inverses",
          "[cycle][original-waveshaper-membership][create][history]") {
    ColdBootstrapProof::PrivateHome home;
    for (const bool enabled : { true, false }) {
        const bool realtime = !enabled;
        const bool selectWithRight = !enabled;
        Fixture fixture(realtime, enabled);
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = selectWithRight;
        const int button = selectWithRight ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::rightButtonModifier;
        auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(knob != nullptr);
        const double delay = knob->getValue();
        parameters.sliderDragStarted(knob);
        knob->setValue(0.31, juce::sendNotificationSync);
        knob->setValue(0.73, juce::sendNotificationSync);
        parameters.sliderDragEnded(knob);
        auto& delayAction = fixture.action();
        const auto before = vertexValues(fixture.mesh());
        const auto beforePointers = fixture.mesh().getVerts();
        const auto beforeTable = transferValues(fixture.effect);
        const auto start = membershipPixel(fixture, 0.47f, 0.65f);
        fixture.panel.mouseEnter(fixture.pointer(start, start, false));
        juce::Array<juce::var> phases;
        phases.add(membershipCapture(fixture, "before", start));
        auto& member = membershipDown(fixture, phases, "down", start, button);
        const auto inserted = vertexValues(fixture.mesh());
        const auto insertedPointers = fixture.mesh().getVerts();
        const auto insertedTable = transferValues(fixture.effect);
        membershipMoves(fixture, phases, start, button);
        const auto moved = vertexValues(fixture.mesh());
        REQUIRE(moved != inserted);
        const juce::Point<int> release(-17, 291);
        fixture.panel.mouseUp(fixture.pointer(release, start, false, true));
        REQUIRE(vertexValues(fixture.mesh()) == moved);
        phases.add(membershipCapture(fixture, "release-sync", release));
        auto& coordinate = fixture.action();
        REQUIRE(coordinate.getDescription() == "Transform Vertices");
        membershipDrain(fixture, phases, "release", release, coordinate);
        const auto movedTable = transferValues(fixture.effect);
        if (!enabled) {
            REQUIRE(insertedTable == beforeTable);
            REQUIRE(movedTable == beforeTable);
        }
        membershipReplay(fixture, phases, "undo-coordinate", KeyboardInputHandler::CommandUndo, start, &coordinate);
        REQUIRE(vertexValues(fixture.mesh()) == inserted);
        REQUIRE(fixture.mesh().getVerts() == insertedPointers);
        REQUIRE(transferValues(fixture.effect) == insertedTable);
        membershipReplay(fixture, phases, "undo-membership", KeyboardInputHandler::CommandUndo, start, &member);
        REQUIRE(vertexValues(fixture.mesh()) == before);
        REQUIRE(fixture.mesh().getVerts() == beforePointers);
        REQUIRE(transferValues(fixture.effect) == beforeTable);
        membershipReplay(fixture, phases, "undo-delay", KeyboardInputHandler::CommandUndo, start, &delayAction);
        REQUIRE(knob->getValue() == delay);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        membershipReplay(fixture, phases, "redo-delay", KeyboardInputHandler::CommandRedo, start, &delayAction);
        REQUIRE(knob->getValue() == 0.73);
        membershipReplay(fixture, phases, "redo-membership", KeyboardInputHandler::CommandRedo, start, &member);
        REQUIRE(vertexValues(fixture.mesh()) == inserted);
        REQUIRE(fixture.mesh().getVerts() == insertedPointers);
        membershipReplay(fixture, phases, "redo-coordinate", KeyboardInputHandler::CommandRedo, start, &coordinate);
        REQUIRE(vertexValues(fixture.mesh()) == moved);
        REQUIRE(transferValues(fixture.effect) == movedTable);
        membershipReceipt(fixture, phases, "waveshaper-create", selectWithRight);
    }
}

TEST_CASE("Original Waveshaper held erase and a real empty curve recover through first and second points",
          "[cycle][original-waveshaper-membership][erase][recovery]") {
    ColdBootstrapProof::PrivateHome home;
    for (const bool enabled : { true, false }) {
        Fixture fixture(!enabled, enabled);
        auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(knob != nullptr);
        const double delay = knob->getValue();
        parameters.sliderDragStarted(knob);
        knob->setValue(0.31, juce::sendNotificationSync);
        knob->setValue(0.73, juce::sendNotificationSync);
        parameters.sliderDragEnded(knob);
        auto& delayAction = fixture.action();
        const auto before = vertexValues(fixture.mesh());
        const auto pointers = fixture.mesh().getVerts();
        auto* selected = interiorPoints(fixture).first;
        const auto start = fixture.pixel(selected);
        fixture.panel.mouseEnter(fixture.pointer(start, start, false));
        fixture.hover(start);
        fixture.panel.mouseDown(fixture.pointer(start, start, true));
        REQUIRE(fixture.panel.state.actionState == PanelState::ClickSelecting);
        juce::Array<juce::var> phases;
        phases.add(membershipCapture(fixture, "held-down", start, juce::ModifierKeys::leftButtonModifier));
        membershipMoves(fixture, phases, start, juce::ModifierKeys::leftButtonModifier);
        const auto moved = vertexValues(fixture.mesh());
        REQUIRE(moved != before);
        REQUIRE((fixture.panel.*InteractionAccess::undoer()).isPending());
        auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
        REQUIRE(keyboard.getCurrentInteractor() == &fixture.panel);
        const juce::KeyPress key(enabled ? juce::KeyPress::deleteKey : juce::KeyPress::backspaceKey);
        REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(key)
                == KeyboardInputHandler::CommandEraseSelected);
        juce::ApplicationCommandTarget::InvocationInfo invocation(KeyboardInputHandler::CommandEraseSelected);
        invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
        invocation.originatingComponent = fixture.canvas;
        invocation.keyPress = key;
        invocation.isKeyDown = true;
        REQUIRE(keyboard.getCommandManager().invoke(invocation, false));
        REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
        REQUIRE(fixture.mesh().getNumVerts() == int(before.size()) - 1);
        phases.add(membershipCapture(fixture, "erase-sync", start));
        auto& erased = fixture.action();
        membershipDrain(fixture, phases, "erase", start, erased);
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        phases.add(membershipCapture(fixture, "held-coordinate-action", start));
        const auto deleted = vertexValues(fixture.mesh());
        const auto history = fixture.watch.getUndoManager().getUndoDescriptions();
        REQUIRE(history.size() == 3);
        const juce::Point<int> late(-17, 291);
        fixture.panel.mouseUp(fixture.pointer(late, start, false, true));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(vertexValues(fixture.mesh()) == deleted);
        REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
        phases.add(membershipCapture(fixture, "late-up", late));
        membershipReplay(fixture, phases, "undo-erase", KeyboardInputHandler::CommandUndo, start, &erased);
        REQUIRE(vertexValues(fixture.mesh()) == moved);
        REQUIRE(fixture.mesh().getVerts() == pointers);
        membershipReplay(fixture, phases, "undo-coordinate", KeyboardInputHandler::CommandUndo, start, nullptr);
        REQUIRE(vertexValues(fixture.mesh()) == before);
        membershipReplay(fixture, phases, "undo-delay", KeyboardInputHandler::CommandUndo, start, &delayAction);
        REQUIRE(knob->getValue() == delay);
        REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
        REQUIRE(fixture.watch.getHaveEdited());
        membershipReplay(fixture, phases, "redo-delay", KeyboardInputHandler::CommandRedo, start, &delayAction);
        membershipReplay(fixture, phases, "redo-coordinate", KeyboardInputHandler::CommandRedo, start, nullptr);
        REQUIRE(vertexValues(fixture.mesh()) == moved);
        membershipReplay(fixture, phases, "redo-erase", KeyboardInputHandler::CommandRedo, start, &erased);
        REQUIRE(vertexValues(fixture.mesh()) == deleted);

        const juce::Point<int> boxStart(0, 0);
        const juce::Point<int> boxEnd(fixture.canvas->getWidth() + 1, fixture.canvas->getHeight() + 1);
        constexpr int shift = juce::ModifierKeys::shiftModifier;
        constexpr int right = juce::ModifierKeys::rightButtonModifier;
        fixture.hover(boxStart, shift);
        fixture.panel.mouseDown(fixture.pointer(boxStart, boxStart, true, false, shift, right));
        REQUIRE(fixture.panel.state.actionState == PanelState::BoxSelecting);
        fixture.panel.mouseDrag(fixture.pointer(boxEnd, boxStart, true, true, shift, right));
        fixture.panel.mouseUp(fixture.pointer(boxEnd, boxStart, false, true));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.panel.getSelected().size() == fixture.mesh().getVerts().size());
        phases.add(membershipCapture(fixture, "all-selected", boxEnd));
        fixture.invoke(KeyboardInputHandler::CommandEraseSelected);
        REQUIRE(fixture.mesh().getVerts().empty());
        phases.add(membershipCapture(fixture, "empty-sync", boxEnd));
        auto& eraseAll = fixture.action();
        membershipDrain(fixture, phases, "empty", boxEnd, eraseAll);
        const auto emptyHistory = fixture.watch.getUndoManager().getUndoDescriptions();
        const juce::ApplicationCommandTarget::InvocationInfo emptyErase(KeyboardInputHandler::CommandEraseSelected);
        REQUIRE_FALSE(keyboard.getCommandManager().invoke(emptyErase, false));
        REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == emptyHistory);
        phases.add(membershipCapture(fixture, "erase-empty-noop", boxEnd));

        const auto first = membershipPixel(fixture, 0.23f, 0.32f);
        auto& firstAction = membershipDown(fixture, phases, "first-point-down", first,
                juce::ModifierKeys::rightButtonModifier);
        fixture.panel.mouseUp(fixture.pointer(late, first, false));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.mesh().getNumVerts() == 1);
        const auto firstValues = vertexValues(fixture.mesh());
        phases.add(membershipCapture(fixture, "first-point-up", late));
        const auto second = membershipPixel(fixture, 0.73f, 0.68f);
        auto& secondAction = membershipDown(fixture, phases, "second-point-down", second,
                juce::ModifierKeys::rightButtonModifier);
        fixture.panel.mouseUp(fixture.pointer(late, second, false));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(fixture.mesh().getNumVerts() == 2);
        const auto recovered = vertexValues(fixture.mesh());
        phases.add(membershipCapture(fixture, "second-point-up", late));
        membershipReplay(fixture, phases, "undo-second", KeyboardInputHandler::CommandUndo, second, &secondAction);
        REQUIRE(vertexValues(fixture.mesh()) == firstValues);
        membershipReplay(fixture, phases, "undo-first", KeyboardInputHandler::CommandUndo, first, &firstAction);
        REQUIRE(fixture.mesh().getVerts().empty());
        membershipReplay(fixture, phases, "undo-empty", KeyboardInputHandler::CommandUndo, first, &eraseAll);
        REQUIRE(vertexValues(fixture.mesh()) == deleted);
        membershipReplay(fixture, phases, "redo-empty", KeyboardInputHandler::CommandRedo, first, &eraseAll);
        REQUIRE(fixture.mesh().getVerts().empty());
        membershipReplay(fixture, phases, "redo-first", KeyboardInputHandler::CommandRedo, first, &firstAction);
        membershipReplay(fixture, phases, "redo-second", KeyboardInputHandler::CommandRedo, second, &secondAction);
        REQUIRE(vertexValues(fixture.mesh()) == recovered);
        membershipReceipt(fixture, phases, "waveshaper-erase-recovery", false);
    }
}


namespace {

struct CurveObserver final : InteractorListener {
    explicit CurveObserver(Fixture& fixture) : fixture(fixture) {
        fixture.panel.addListener(this);
    }
    ~CurveObserver() override {
        fixture.panel.removeListener(this);
    }
    void selectionChanged(Mesh* mesh, const std::vector<VertexFrame>& frames) override {
        REQUIRE(mesh == &fixture.mesh());
        append(0, frames);
    }
    void focusGained(Interactor* input) override {
        REQUIRE(input == &fixture.panel);
        append(1, {});
    }
    void append(int kind, const std::vector<VertexFrame>& frames) {
        juce::Array<juce::var> selected, values;
        for (auto* vertex : fixture.panel.getSelected()) {
            selected.add(fixture.id(vertex));
        }
        for (const auto& frame : frames) {
            values.add(juce::Array<juce::var> { fixture.id(frame.vert), frame.origin.x, frame.origin.y,
                    frame.lastValid.x, frame.lastValid.y });
        }
        const auto* current = fixture.panel.state.currentVertex;
        calls.add(juce::Array<juce::var> { kind, fixture.id(fixture.panel.state.currentVertex),
                current != nullptr ? current->values[Vertex::Curve] : -1.f, selected, values });
    }
    Fixture& fixture;
    juce::Array<juce::var> calls;
};

std::optional<CurveReshapeStrategy::Frame> observedCurveFrame(Fixture& fixture) {
    const auto* vertex = fixture.panel.state.currentVertex;
    if (vertex == nullptr) {
        return std::nullopt;
    }
    const auto snapshot = fixture.effect.renderProduct();
    return CurveReshapeStrategy::frame(snapshot.curves(), snapshot.intercepts(),
            fixture.panel.state.currentIcpt, snapshot.paddingSize(),
            vertex->values[Vertex::Phase], vertex->values[Vertex::Amp]);
}

juce::Point<int> curveProbe(Fixture& fixture, bool command, bool clamp) {
    const auto snapshot = fixture.effect.renderProduct();
    const auto x = snapshot.waveX();
    const auto y = snapshot.waveY();
    const auto padding = fixture.repo.get<AppConstants>("AppConstants").getRealAppConstant(Constants::WaveshaperPadding);
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    for (int index = 1; index < x.size() - 1; index += 3) {
        const juce::Point<int> onCurve(juce::roundToInt(fixture.panel.sx(x[index])),
                                       juce::roundToInt(fixture.panel.sy(y[index])));
        for (const int offset : { 0, 24, -24, 40, -40 }) {
            if ((offset != 0) != command) {
                continue;
            }
            const auto pixel = onCurve.translated(0, offset);
            if (!fixture.canvas->getLocalBounds().reduced(1).contains(pixel)) {
                continue;
            }
            fixture.hover(pixel, keys);
            auto* vertex = fixture.panel.state.currentVertex;
            const bool near = fixture.panel.state.mouseFlags[PanelState::WithinReshapeThresh];
            if (vertex != nullptr && fixture.panel.state.values[PanelState::HighlitCorner] < 0
                    && vertex->values[Vertex::Phase] >= padding && vertex->values[Vertex::Phase] <= 1.0 - padding
                    && !fixture.panel.isCurrentVertexHit(pixel) && near != command
                    && observedCurveFrame(fixture).has_value()
                    && (!clamp || vertex->values[Vertex::Curve] == 0.f || vertex->values[Vertex::Curve] == 1.f)) {
                return pixel;
            }
        }
    }
    FAIL("The real Waveshaper must expose a valid non-point near/Command Curve entry");
    return {};
}

juce::var curveCapture(Fixture& fixture, const CurveObserver& observer, const juce::String& phase,
                        juce::Point<int> position, int keys) {
    auto result = capture(fixture, phase.toRawUTF8(), position, keys);
    auto* facts = result.getDynamicObject();
    // These are phase-current observations, not a consumed pre-event frame receipt.
    const auto frame = observedCurveFrame(fixture);
    facts->setProperty("observedFrame", frame ? juce::var(juce::Array<juce::var> {
            frame->curveIndex, frame->controlY, frame->scaleY }) : juce::var());
    facts->setProperty("observedDragScale", fixture.panel.Interactor::getDragMovementScale(nullptr));
    facts->setProperty("callbacks", observer.calls);
    facts->setProperty("untrackedDirty", !fixture.watch.getUndoManager().canUndo() && fixture.watch.getHaveEdited());
    return result;
}

void curveStroke(Fixture& fixture, CurveObserver& observer, juce::Array<juce::var>& phases,
                 bool command, const juce::String& prefix, bool clamp = false) {
    const int keys = command ? juce::ModifierKeys::commandModifier : 0;
    const auto start = curveProbe(fixture, command, clamp);
    const auto before = vertexValues(fixture.mesh());
    const auto beforeTable = transferValues(fixture.effect);
    const auto copies = MeshOperationDiagnostics::counts();
    const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
    juce::Array<const juce::UndoableAction*> prior;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(prior);
    phases.add(curveCapture(fixture, observer, prefix + "-hover", start, keys));
    fixture.panel.mouseDown(fixture.pointer(start, start, true, false, keys));
    REQUIRE(fixture.panel.state.actionState == PanelState::ReshapingCurve);
    REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
    auto* written = fixture.panel.state.currentVertex;
    REQUIRE(written != nullptr);
    const auto frame = observedCurveFrame(fixture);
    REQUIRE(frame.has_value());
    const int increasing = fixture.panel.state.start.y < frame->controlY ? -1 : 1;
    const bool increase = clamp ? written->values[Vertex::Curve] == 1.f : written->values[Vertex::Curve] < 0.5f;
    const int direction = increase ? increasing : -increasing;
    REQUIRE(vertexValues(fixture.mesh()) == before);
    phases.add(curveCapture(fixture, observer, prefix + "-down", start, keys));
    int update {};
    for (const int distance : { 2, 5 }) {
        const auto position = start.translated(0, direction * distance);
        fixture.panel.mouseDrag(fixture.pointer(position, start, true, true, keys));
        REQUIRE(fixture.panel.state.actionState == PanelState::ReshapingCurve);
        REQUIRE(fixture.panel.state.currentVertex == written);
        REQUIRE(fixture.panel.getSelected() == std::vector<Vertex*> { written });
        REQUIRE(fixture.panel.state.flags[PanelState::LoweredRes]);
        REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
        const auto after = vertexValues(fixture.mesh());
        for (std::size_t index = 0; index < after.size(); ++index) {
            for (const int dimension : { Vertex::Time, Vertex::Phase, Vertex::Amp, Vertex::Red, Vertex::Blue }) {
                REQUIRE(after[index][dimension] == before[index][dimension]);
            }
        }
        if (clamp) {
            REQUIRE(after == before);
            REQUIRE_FALSE(fixture.panel.state.flags[PanelState::DidIncrementalMeshChange]);
        }
        const auto phase = prefix + "-move" + juce::String(++update);
        phases.add(curveCapture(fixture, observer, phase + "-sync", position, keys));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(curveCapture(fixture, observer, phase + "-ui", position, keys));
    }
    const auto shaped = vertexValues(fixture.mesh());
    if (!clamp) {
        REQUIRE(shaped != before);
    }
    const juce::Point<int> release(-17, 291);
    fixture.panel.mouseUp(fixture.pointer(release, start, false, true, keys));
    REQUIRE(vertexValues(fixture.mesh()) == shaped);
    phases.add(curveCapture(fixture, observer, prefix + "-release-sync", release, keys));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    phases.add(curveCapture(fixture, observer, prefix + "-release-ui", release, keys));
    juce::Array<const juce::UndoableAction*> after;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(after);
    REQUIRE(after == prior);
    REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
    if (!fixture.effect.isEnabled() || clamp) {
        REQUIRE(transferValues(fixture.effect) == beforeTable);
    } else {
        REQUIRE(transferValues(fixture.effect) != beforeTable);
    }
    const auto completed = MeshOperationDiagnostics::counts();
    REQUIRE(completed.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(completed.jsonWrites == copies.jsonWrites);
    REQUIRE(completed.xmlWrites == copies.xmlWrites);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
}

void curveScenario(bool command, bool enabled) {
    Fixture fixture(!enabled, enabled);
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double delay = knob->getValue();
    parameters.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    parameters.sliderDragEnded(knob);
    auto& action = fixture.action();
    action.handleUpdateNowIfNeeded();
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    CurveObserver observer(fixture);
    const juce::Point<int> entered(fixture.canvas->getWidth() / 2, fixture.canvas->getHeight() / 2);
    fixture.panel.mouseEnter(fixture.pointer(entered, entered, false));
    juce::Array<juce::var> phases;
    if (!enabled) {
        curveStroke(fixture, observer, phases, command, "outward-clamp", true);
    }
    curveStroke(fixture, observer, phases, command, "reshape");
    const auto shaped = vertexValues(fixture.mesh());
    const auto table = transferValues(fixture.effect);
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == delay);
    REQUIRE(vertexValues(fixture.mesh()) == shaped);
    phases.add(curveCapture(fixture, observer, "delay-undo-sync", entered, 0));
    action.handleUpdateNowIfNeeded();
    phases.add(curveCapture(fixture, observer, "delay-undo-action", entered, 0));
    REQUIRE(transferValues(fixture.effect) == table);
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(vertexValues(fixture.mesh()) == shaped);
    phases.add(curveCapture(fixture, observer, "delay-redo-sync", entered, 0));
    action.handleUpdateNowIfNeeded();
    phases.add(curveCapture(fixture, observer, "delay-redo-action", entered, 0));
    REQUIRE(transferValues(fixture.effect) == table);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalWaveshaperReshape.v1");
    result->setProperty("command", command);
    result->setProperty("phases", phases);
    receipt(enabled ? "waveshaper-near-enabled-rt0.json" : "waveshaper-command-disabled-rt1.json",
            juce::var(result.get()), "CYCLE_WAVESHAPER_RESHAPE_ORIGINAL_DIR", "CYCLE_WAVESHAPER_RESHAPE_EVIDENCE_DIR");
}

}

TEST_CASE("Original enabled Waveshaper near Curve reshape retains source paint and prior Delay history",
          "[cycle][original-waveshaper-reshape][near][history]") {
    ColdBootstrapProof::PrivateHome home;
    curveScenario(false, true);
}

TEST_CASE("Original disabled Waveshaper Command Curve reshape distinguishes a valid clamp from a write",
          "[cycle][original-waveshaper-reshape][command][clamp]") {
    ColdBootstrapProof::PrivateHome home;
    curveScenario(true, false);
}


namespace {

juce::var groupPoints(const std::vector<Vertex2>& points) {
    juce::Array<juce::var> result;
    for (const auto point : points) {
        result.add(juce::Array<juce::var> { point.x, point.y });
    }
    return result;
}

struct GroupObserver final : InteractorListener {
    explicit GroupObserver(Fixture& fixture) :
            fixture (fixture)
        ,   frames  (fixture) {
        fixture.panel.addListener(this);
    }
    ~GroupObserver() override {
        fixture.panel.removeListener(this);
    }
    void selectionChanged(Mesh* mesh, const std::vector<VertexFrame>&) override {
        REQUIRE(mesh == &fixture.mesh());
        append(0);
    }
    void focusGained(Interactor* input) override {
        REQUIRE(input == &fixture.panel);
        append(1);
    }
    void append(int kind) {
        const auto box = fixture.panel.finalSelection;
        boxes.add(juce::Array<juce::var> { kind,
                juce::Array<juce::var> { box.getX(), box.getY(), box.getWidth(), box.getHeight() },
                groupPoints(fixture.panel.selectionCorners) });
    }
    Fixture& fixture;
    CurveObserver frames;
    juce::Array<juce::var> boxes;
};

juce::var groupCapture(Fixture& fixture, const GroupObserver& observer, const juce::String& phase,
                        juce::Point<int> position, int keys, int buttons = 0) {
    auto result = capture(fixture, phase.toRawUTF8(), position, keys);
    auto* facts = result.getDynamicObject();
    auto& settings = fixture.repo.get<Settings>("Settings");
    facts->setProperty("heldButtons", buttons);
    facts->setProperty("settings", juce::Array<juce::var> {
            settings.getGlobalSettingValue(AppSettings::SelectWithRight),
            settings.getGlobalSettingValue(AppSettings::SnapMode),
            settings.getGlobalSettingValue(AppSettings::CollisionDetection) });
    facts->setProperty("cornersStart", groupPoints(fixture.panel.state.cornersStart));
    facts->setProperty("pivots", groupPoints(fixture.panel.state.pivots));
    facts->setProperty("callbacks", observer.frames.calls);
    facts->setProperty("boxCallbacks", observer.boxes);
    return result;
}

void groupBox(Fixture& fixture, GroupObserver& observer, juce::Array<juce::var>& phases,
              const juce::String& prefix, juce::Point<int> start,
              const std::array<juce::Point<int>, 2>& moves, bool removing, std::size_t expected) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    const int button = settings.getGlobalSettingValue(AppSettings::SelectWithRight) == 1
            ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::rightButtonModifier;
    const int keys = juce::ModifierKeys::shiftModifier | (removing ? juce::ModifierKeys::commandModifier : 0);
    const auto before = vertexValues(fixture.mesh());
    const auto table = transferValues(fixture.effect);
    fixture.hover(start, keys);
    fixture.panel.mouseDown(fixture.pointer(start, start, true, false, keys, button));
    REQUIRE(fixture.panel.state.actionState == PanelState::BoxSelecting);
    phases.add(groupCapture(fixture, observer, prefix + "-down", start, keys, button));
    int update {};
    for (const auto position : moves) {
        fixture.panel.mouseDrag(fixture.pointer(position, start, true, true, keys, button));
        REQUIRE(fixture.panel.state.actionState == PanelState::BoxSelecting);
        REQUIRE(fixture.panel.getSelected().size() == expected);
        const auto name = prefix + "-move" + juce::String(++update);
        phases.add(groupCapture(fixture, observer, name + "-sync", position, keys, button));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(groupCapture(fixture, observer, name + "-ui", position, keys, button));
    }
    const juce::Point<int> release(-17, 291);
    fixture.panel.mouseUp(fixture.pointer(release, start, false, true, keys));
    phases.add(groupCapture(fixture, observer, prefix + "-release-sync", release, keys));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    phases.add(groupCapture(fixture, observer, prefix + "-release-ui", release, keys));
    REQUIRE(vertexValues(fixture.mesh()) == before);
    REQUIRE(transferValues(fixture.effect) == table);
    REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
}

juce::Point<int> groupHandlePixel(Fixture& fixture, int edge) {
    const auto& corners = fixture.panel.selectionCorners;
    REQUIRE(corners.size() == 4);
    if (edge == PanelState::MoveHandle) {
        return fixture.panel.finalSelection.getCentre();
    }
    const auto middle = (corners[std::size_t(edge)] + corners[std::size_t((edge + 1) % 4)]) * 0.5f;
    return { juce::roundToInt(middle.x), juce::roundToInt(middle.y) };
}

ResponsiveUndoableAction& groupHandle(Fixture& fixture, GroupObserver& observer, juce::Array<juce::var>& phases,
                                      int edge, bool centred, bool clamp) {
    const std::array<juce::Point<int>, 5> ordinary {
        juce::Point<int>(8, 0), juce::Point<int>(0, -8), juce::Point<int>(-8, 0),
        juce::Point<int>(0, 8), juce::Point<int>(7, -5)
    };
    const auto start = groupHandlePixel(fixture, edge);
    const int keys = centred ? juce::ModifierKeys::commandModifier : 0;
    const auto prefix = juce::String("handle") + juce::String(edge);
    const auto before = vertexValues(fixture.mesh());
    fixture.hover(start, keys);
    REQUIRE(fixture.panel.state.values[PanelState::HighlitCorner] == edge);
    phases.add(groupCapture(fixture, observer, prefix + "-hover", start, keys));
    fixture.panel.mouseDown(fixture.pointer(start, start, true, false, keys));
    REQUIRE(fixture.panel.state.actionState == PanelState::DraggingCorner);
    phases.add(groupCapture(fixture, observer, prefix + "-down", start, keys, juce::ModifierKeys::leftButtonModifier));
    for (int update = 1; update <= 2; ++update) {
        const auto delta = clamp ? juce::Point<int>(0, 60) : ordinary[std::size_t(edge)];
        const auto position = start + delta * update;
        fixture.panel.mouseDrag(fixture.pointer(position, start, true, true, keys));
        REQUIRE(fixture.panel.state.actionState == PanelState::DraggingCorner);
        REQUIRE((fixture.panel.*InteractionAccess::undoer()).isPending());
        const auto name = prefix + "-move" + juce::String(update);
        phases.add(groupCapture(fixture, observer, name + "-sync", position, keys,
                juce::ModifierKeys::leftButtonModifier));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(groupCapture(fixture, observer, name + "-ui", position, keys,
                juce::ModifierKeys::leftButtonModifier));
    }
    const auto moved = vertexValues(fixture.mesh());
    REQUIRE(moved != before);
    for (std::size_t index = 0; index < before.size(); ++index) {
        for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue, Vertex::Curve }) {
            REQUIRE(moved[index][dimension] == before[index][dimension]);
        }
    }
    if (clamp) {
        REQUIRE(std::any_of(fixture.panel.getSelected().begin(), fixture.panel.getSelected().end(), [](auto* vertex) {
            return vertex->values[Vertex::Amp] == 0.f || vertex->values[Vertex::Amp] == 1.f;
        }));
    }
    const juce::Point<int> release(-17, 291);
    fixture.panel.mouseUp(fixture.pointer(release, start, false, true, keys));
    REQUIRE(vertexValues(fixture.mesh()) == moved);
    phases.add(groupCapture(fixture, observer, prefix + "-release-sync", release, keys));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    phases.add(groupCapture(fixture, observer, prefix + "-release-ui", release, keys));
    auto& action = fixture.action();
    REQUIRE(action.getDescription() == "Transform Vertices");
    action.handleUpdateNowIfNeeded();
    phases.add(groupCapture(fixture, observer, prefix + "-release-action", release, keys));
    REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
    return action;
}

void groupReplay(Fixture& fixture, GroupObserver& observer, juce::Array<juce::var>& phases,
                 const juce::String& name, bool forward, ResponsiveUndoableAction& action) {
    fixture.invoke(forward ? KeyboardInputHandler::CommandRedo : KeyboardInputHandler::CommandUndo);
    const juce::Point<int> position(-17, 291);
    phases.add(groupCapture(fixture, observer, name + "-sync", position, 0));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    action.handleUpdateNowIfNeeded();
    phases.add(groupCapture(fixture, observer, name + "-action", position, 0));
}

void groupScenario(bool enabled) {
    Fixture fixture(!enabled, enabled);
    const bool selectRight = !enabled;
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = selectRight;
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double delay = knob->getValue();
    parameters.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    parameters.sliderDragEnded(knob);
    auto& delayAction = fixture.action();
    delayAction.handleUpdateNowIfNeeded();
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    GroupObserver observer(fixture);
    const juce::Point<int> entered(300, 130);
    fixture.panel.mouseEnter(fixture.pointer(entered, entered, false));
    juce::Array<juce::var> phases;
    phases.add(groupCapture(fixture, observer, "before", entered, 0));
    groupBox(fixture, observer, phases, "cumulative", { 0, 0 },
            { juce::Point<int>(601, 261), juce::Point<int>(300, 130) }, false, fixture.mesh().getVerts().size());
    if (enabled) {
        auto* removed = fixture.mesh().getVerts()[1];
        const auto point = fixture.pixel(removed);
        const auto start = point.translated(-10, -10);
        groupBox(fixture, observer, phases, "remove", start,
                { point.translated(10, 10), start.translated(1, 1) }, true, fixture.mesh().getVerts().size() - 1);
        REQUIRE(std::find(fixture.panel.getSelected().begin(), fixture.panel.getSelected().end(), removed)
                == fixture.panel.getSelected().end());
    }
    std::vector<ResponsiveUndoableAction*> actions;
    std::vector<std::vector<Values>> states { vertexValues(fixture.mesh()) };
    std::vector<std::vector<float>> tables { transferValues(fixture.effect) };
    const std::vector<int> handles = enabled ? std::vector<int> { 0, 1, 2, 3, 4 } : std::vector<int> { 1 };
    for (const int handle : handles) {
        actions.push_back(&groupHandle(fixture, observer, phases, handle, !enabled, !enabled));
        states.push_back(vertexValues(fixture.mesh()));
        tables.push_back(transferValues(fixture.effect));
    }
    for (std::size_t index = actions.size(); index > 0; --index) {
        groupReplay(fixture, observer, phases, "undo" + juce::String(handles[index - 1]), false, *actions[index - 1]);
        REQUIRE(vertexValues(fixture.mesh()) == states[index - 1]);
        REQUIRE(transferValues(fixture.effect) == tables[index - 1]);
    }
    groupReplay(fixture, observer, phases, "undo-delay", false, delayAction);
    REQUIRE(knob->getValue() == delay);
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    groupReplay(fixture, observer, phases, "redo-delay", true, delayAction);
    REQUIRE(knob->getValue() == 0.73);
    for (std::size_t index = 0; index < actions.size(); ++index) {
        groupReplay(fixture, observer, phases, "redo" + juce::String(handles[index]), true, *actions[index]);
        REQUIRE(vertexValues(fixture.mesh()) == states[index + 1]);
        REQUIRE(transferValues(fixture.effect) == tables[index + 1]);
    }
    if (enabled) {
        const auto beforeClear = vertexValues(fixture.mesh());
        const auto inside = fixture.panel.finalSelection.getCentre();
        fixture.hover(inside);
        fixture.panel.mouseDown(fixture.pointer(inside, inside, true, false, 0, juce::ModifierKeys::rightButtonModifier));
        REQUIRE(fixture.panel.state.actionState == PanelState::Idle);
        REQUIRE(fixture.panel.getSelected().empty());
        phases.add(groupCapture(fixture, observer, "clear-down", inside, 0, juce::ModifierKeys::rightButtonModifier));
        const juce::Point<int> release(-17, 291);
        fixture.panel.mouseUp(fixture.pointer(release, inside, false, true));
        phases.add(groupCapture(fixture, observer, "clear-release-sync", release, 0));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(groupCapture(fixture, observer, "clear-release-ui", release, 0));
        REQUIRE(vertexValues(fixture.mesh()) == beforeClear);
    }
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalWaveshaperGroup.v1");
    result->setProperty("selectWithRight", selectRight);
    result->setProperty("phases", phases);
    receipt(enabled ? "waveshaper-group-enabled-rt0.json" : "waveshaper-group-disabled-rt1.json",
            juce::var(result.get()), "CYCLE_WAVESHAPER_GROUP_ORIGINAL_DIR", "CYCLE_WAVESHAPER_GROUP_EVIDENCE_DIR");
}

}

TEST_CASE("Original enabled Waveshaper cumulative boxes and five handles retain full source and inverse history",
          "[cycle][original-waveshaper-group][handles][history]") {
    ColdBootstrapProof::PrivateHome home;
    groupScenario(true);
}

TEST_CASE("Original disabled Waveshaper alternate marquee and centred edge clamp remain editable",
          "[cycle][original-waveshaper-group][centred][clamp]") {
    ColdBootstrapProof::PrivateHome home;
    groupScenario(false);
}


namespace {

juce::var pencilPaint(Fixture& fixture) {
    fixture.recorder.commands.clear();
    fixture.panel.Panel::drawPencilPath();
    juce::Array<juce::var> paint;
    for (const auto& command : fixture.recorder.commands) {
        juce::Array<juce::var> points;
        for (const auto& point : command.positions) {
            points.add(juce::Array<juce::var> { point.x, point.y });
        }
        paint.add(juce::Array<juce::var> { int(command.kind), command.scale, command.width, command.pointSize,
                juce::Array<juce::var> { command.first.v[0], command.first.v[1], command.first.v[2], command.first.v[3] }, points });
    }
    return juce::var(paint);
}

juce::var pencilCallbackSource(Fixture& fixture, int kind) {
    const juce::ScopedLock audio(fixture.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("kind", kind);
    result->setProperty("current", fixture.id(fixture.panel.state.currentVertex));
    result->setProperty("path", groupPoints(fixture.panel.pencilPath));
    result->setProperty("indices", juce::Array<juce::var> { fixture.panel.state.currentIcpt,
            fixture.panel.state.currentFreeVert, fixture.panel.state.values[PanelState::CurrentCurve],
            fixture.panel.state.values[PanelState::HighlitCorner] });
    juce::Array<juce::var> vertices, intercepts;
    for (const auto& point : vertexValues(fixture.mesh())) {
        juce::Array<juce::var> values;
        for (const auto value : point) {
            values.add(value);
        }
        vertices.add(values);
    }
    const auto raw = fixture.effect.renderProduct();
    for (const auto& point : raw.intercepts()) {
        intercepts.add(juce::Array<juce::var> { point.x, point.y, point.shp });
    }
    result->setProperty("vertices", vertices);
    result->setProperty("intercepts", intercepts);
    result->setProperty("waveX", numbers(raw.waveX()));
    result->setProperty("waveY", numbers(raw.waveY()));
    result->setProperty("sampleable", raw.isSampleable());
    result->setProperty("padding", raw.paddingSize());
    result->setProperty("curveCount", int(raw.curves().size()));
    const auto table = transferValues(fixture.effect);
    result->setProperty("transfer", numbers({ const_cast<float*>(table.data()), int(table.size()) }));
    result->setProperty("pencilPaint", pencilPaint(fixture));
    return juce::var(result.get());
}

struct PencilObserver final : InteractorListener {
    explicit PencilObserver(Fixture& fixture) :
            fixture (fixture)
        ,   frames  (fixture) {
        fixture.panel.addListener(this);
    }
    ~PencilObserver() override {
        fixture.panel.removeListener(this);
    }
    void selectionChanged(Mesh* mesh, const std::vector<VertexFrame>&) override {
        REQUIRE(mesh == &fixture.mesh());
        publications.add(pencilCallbackSource(fixture, 0));
    }
    void focusGained(Interactor* input) override {
        REQUIRE(input == &fixture.panel);
        publications.add(pencilCallbackSource(fixture, 1));
    }
    Fixture& fixture;
    CurveObserver frames;
    juce::Array<juce::var> publications;
};

juce::var pencilCapture(Fixture& fixture, const PencilObserver& observer, const juce::String& phase,
                         juce::Point<int> position, int buttons = 0) {
    auto result = capture(fixture, phase.toRawUTF8(), position);
    auto* facts = result.getDynamicObject();
    auto& settings = fixture.repo.get<Settings>("Settings");
    facts->setProperty("heldButtons", buttons);
    facts->setProperty("tool", settings.getGlobalSettingValue(AppSettings::Tool));
    facts->setProperty("selectWithRight", settings.getGlobalSettingValue(AppSettings::SelectWithRight));
    facts->setProperty("smoothing", fixture.panel.state.realValues[PanelState::PencilSmooth]);
    facts->setProperty("path", groupPoints(fixture.panel.pencilPath));
    facts->setProperty("callbacks", observer.frames.calls);
    facts->setProperty("sourceCallbacks", observer.publications);
    facts->setProperty("pencilPaint", pencilPaint(fixture));
    return result;
}

void pencilReplay(Fixture& fixture, PencilObserver& observer, juce::Array<juce::var>& phases,
                  const juce::String& name, bool forward, ResponsiveUndoableAction& action) {
    fixture.invoke(forward ? KeyboardInputHandler::CommandRedo : KeyboardInputHandler::CommandUndo);
    const juce::Point<int> position(-17, 291);
    phases.add(pencilCapture(fixture, observer, name + "-sync", position));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    action.handleUpdateNowIfNeeded();
    phases.add(pencilCapture(fixture, observer, name + "-action", position));
}

void pencilScenario(bool create) {
    const bool enabled = !create;
    Fixture fixture(create, enabled);
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::Tool) = Tools::Pencil;
    settings.getGlobalSetting(AppSettings::SelectWithRight) = create;
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double delay = knob->getValue();
    parameters.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    parameters.sliderDragEnded(knob);
    auto& delayAction = fixture.action();
    delayAction.handleUpdateNowIfNeeded();
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    const auto before = vertexValues(fixture.mesh());
    const auto originalStorage = fixture.mesh().getVerts();
    const auto tableBefore = transferValues(fixture.effect);
    PencilObserver observer(fixture);
    const juce::Point<int> start = create ? juce::Point<int>(42, 130) : juce::Point<int>(50, 220);
    const std::array<juce::Point<int>, 2> moves = create
            ? std::array<juce::Point<int>, 2> { juce::Point<int>(300, 130), juce::Point<int>(557, 130) }
            : std::array<juce::Point<int>, 2> { juce::Point<int>(575, 200), juce::Point<int>(600, 120) };
    constexpr int button = juce::ModifierKeys::leftButtonModifier;
    fixture.panel.mouseEnter(fixture.pointer(start, start, false));
    juce::Array<juce::var> phases;
    phases.add(pencilCapture(fixture, observer, "before", start));
    fixture.hover(start);
    phases.add(pencilCapture(fixture, observer, "hover", start));
    fixture.panel.mouseDown(fixture.pointer(start, start, true, false, 0, button));
    const auto action = create ? PanelState::PaintingCreate : PanelState::PaintingEdit;
    REQUIRE(fixture.panel.state.actionState == action);
    REQUIRE(fixture.panel.pencilPath.empty());
    const auto startWorld = fixture.panel.state.currentMouse;
    phases.add(pencilCapture(fixture, observer, "down", start, button));
    int update {};
    for (const auto position : moves) {
        fixture.panel.mouseDrag(fixture.pointer(position, start, true, true, 0, button));
        REQUIRE(fixture.panel.state.actionState == action);
        REQUIRE(fixture.panel.pencilPath.size() == std::size_t(update + 2));
        if (create) {
            REQUIRE(vertexValues(fixture.mesh()) == before);
            REQUIRE(transferValues(fixture.effect) == tableBefore);
            REQUIRE(fixture.mesh().getVerts() == originalStorage);
        }
        const auto name = juce::String("move") + juce::String(++update);
        phases.add(pencilCapture(fixture, observer, name + "-sync", position, button));
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        phases.add(pencilCapture(fixture, observer, name + "-ui", position, button));
    }
    const auto raw = fixture.panel.state.currentMouse;
    REQUIRE(fixture.panel.pencilPath.back() != raw);
    const juce::Point<int> release(-17, 291);
    fixture.panel.mouseUp(fixture.pointer(release, start, false, true));
    REQUIRE(fixture.panel.pencilPath.empty());
    REQUIRE(fixture.panel.state.currentMouse == raw);
    phases.add(pencilCapture(fixture, observer, "release-sync", release));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    phases.add(pencilCapture(fixture, observer, "release-ui", release));
    auto& pencilAction = fixture.action();
    REQUIRE(pencilAction.getDescription() == (create ? "Pencil Draw" : "Transform Vertices"));
    pencilAction.handleUpdateNowIfNeeded();
    phases.add(pencilCapture(fixture, observer, "release-action", release));
    const auto changed = vertexValues(fixture.mesh());
    const auto tableChanged = transferValues(fixture.effect);
    REQUIRE(changed != before);
    REQUIRE_FALSE((fixture.panel.*InteractionAccess::undoer()).isPending());
    std::size_t fittedCount {};
    if (create) {
        std::vector<Vertex*> fitted;
        for (auto* vertex : fixture.mesh().getVerts()) {
            if (std::find(originalStorage.begin(), originalStorage.end(), vertex) == originalStorage.end()) {
                fitted.push_back(vertex);
            }
        }
        // This assertion observes the real physical release result. A different
        // fit rejects the proposed bounded no-interior-RNG recipe unchanged.
        fittedCount = fitted.size();
        REQUIRE(fittedCount == 2);
        REQUIRE(fitted.front()->values[Vertex::Phase] == startWorld.x);
        REQUIRE(startWorld.x < originalStorage[1]->values[Vertex::Phase]);
        REQUIRE(fitted.back()->values[Vertex::Phase] < 0.875f);
        REQUIRE(fitted.front()->values[Vertex::Amp] == 0.5f);
        REQUIRE(fitted.back()->values[Vertex::Amp] == 0.5f);
        REQUIRE(fixture.panel.state.currentVertex == fitted.back());
        REQUIRE(fixture.mesh().getNumVerts() == int(originalStorage.size()) + 1);
        REQUIRE(std::find(fixture.mesh().getVerts().begin(), fixture.mesh().getVerts().end(), originalStorage[1])
                == fixture.mesh().getVerts().end());
        REQUIRE(std::find(fixture.mesh().getVerts().begin(), fixture.mesh().getVerts().end(), originalStorage[2])
                != fixture.mesh().getVerts().end());
        REQUIRE(tableChanged == tableBefore);
    } else {
        REQUIRE(fixture.mesh().getVerts() == originalStorage);
        REQUIRE(fixture.mesh().getVerts().back()->values[Vertex::Amp] == raw.y);
        REQUIRE(tableChanged != tableBefore);
        for (std::size_t index = 0; index < before.size(); ++index) {
            for (const int dimension : { Vertex::Time, Vertex::Phase, Vertex::Red, Vertex::Blue, Vertex::Curve }) {
                REQUIRE(changed[index][dimension] == before[index][dimension]);
            }
        }
    }
    pencilReplay(fixture, observer, phases, "undo", false, pencilAction);
    REQUIRE(vertexValues(fixture.mesh()) == before);
    REQUIRE(fixture.mesh().getVerts() == originalStorage);
    REQUIRE(transferValues(fixture.effect) == tableBefore);
    pencilReplay(fixture, observer, phases, "undo-delay", false, delayAction);
    REQUIRE(knob->getValue() == delay);
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    pencilReplay(fixture, observer, phases, "redo-delay", true, delayAction);
    REQUIRE(knob->getValue() == 0.73);
    pencilReplay(fixture, observer, phases, "redo", true, pencilAction);
    REQUIRE(vertexValues(fixture.mesh()) == changed);
    REQUIRE(transferValues(fixture.effect) == tableChanged);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalWaveshaperPencil.v1");
    result->setProperty("create", create);
    result->setProperty("fittedCount", juce::int64(fittedCount));
    result->setProperty("fitterProof", create ? "Observed horizontal two-endpoint fit; no interior RNG iteration"
                                             : "No fitter used for Edit");
    result->setProperty("phases", phases);
    receipt(create ? "waveshaper-pencil-create-disabled-rt1.json" : "waveshaper-pencil-edit-enabled-rt0.json",
            juce::var(result.get()), "CYCLE_WAVESHAPER_PENCIL_ORIGINAL_DIR", "CYCLE_WAVESHAPER_PENCIL_EVIDENCE_DIR");
}

}

TEST_CASE("Original enabled Waveshaper Pencil Edit preserves smoothed movement raw endpoint and inverse history",
          "[cycle][original-waveshaper-pencil][edit][history]") {
    ColdBootstrapProof::PrivateHome home;
    pencilScenario(false);
}

TEST_CASE("Original disabled Waveshaper horizontal Pencil Create preserves two-point replacement and transfer",
          "[cycle][original-waveshaper-pencil][create][history]") {
    ColdBootstrapProof::PrivateHome home;
    pencilScenario(true);
}


namespace {

juce::var chooserVertices(const Mesh& mesh) {
    juce::Array<juce::var> result;
    for (const auto& point : vertexValues(mesh)) {
        juce::Array<juce::var> values;
        for (const float value : point) {
            values.add(value);
        }
        result.add(values);
    }
    return result;
}

juce::var chooserFacts(Fixture& fixture, const juce::String& name) {
    auto result = capture(fixture, name.toRawUTF8(), {}, 0, false);
    auto* facts = result.getDynamicObject();
    auto* durable = &fixture.mesh();
    auto* effective = fixture.library.getEffectiveMesh(group);
    REQUIRE(effective != nullptr);
    facts->setProperty("effectiveVertices", chooserVertices(*effective));
    facts->setProperty("effectiveIsDurable", effective == durable);
    facts->setProperty("boundToDurable", fixture.effect.usesMesh(durable));
    facts->setProperty("boundToEffective", fixture.effect.usesMesh(effective));
    facts->setProperty("canPasteClient", fixture.panel.canPasteMesh(fixture.library));
    facts->setProperty("clipboardStatus", int(fixture.library.clipboardState(group).status));
    facts->setProperty("canPasteOtherGroup", fixture.library.canPasteTo(LayerGroups::GroupTime));
    juce::Array<juce::var> undo, redo;
    for (const auto& description : fixture.watch.getUndoManager().getUndoDescriptions()) {
        undo.add(description);
    }
    for (const auto& description : fixture.watch.getUndoManager().getRedoDescriptions()) {
        redo.add(description);
    }
    facts->setProperty("undoDescriptions", undo);
    facts->setProperty("redoDescriptions", redo);
    return result;
}

struct ChooserObserver final : InteractorListener, MeshLibrary::Listener {
    explicit ChooserObserver(Fixture& fixture) : fixture(fixture) {
        fixture.panel.addListener(this);
        subscription = fixture.library.subscribe(*this);
    }
    ~ChooserObserver() override {
        subscription.reset();
        fixture.panel.removeListener(this);
    }
    void selectionChanged(Mesh* mesh, const std::vector<VertexFrame>&) override {
        REQUIRE(mesh == &fixture.mesh());
        append(0, -1);
    }
    void focusGained(Interactor* input) override {
        REQUIRE(input == &fixture.panel);
        append(1, -1);
    }
    void effectiveMeshChanged(int owner, Mesh* mesh, MeshLibrary::ChangeCause cause) override {
        if (owner == group) {
            REQUIRE(mesh == fixture.library.getEffectiveMesh(group));
            append(2, int(cause));
        }
    }
    void append(int kind, int cause) {
        auto row = chooserFacts(fixture, operation);
        row.getDynamicObject()->setProperty("kind", kind);
        row.getDynamicObject()->setProperty("cause", cause);
        calls.add(std::move(row));
    }
    Fixture& fixture;
    juce::String operation { "setup" };
    juce::Array<juce::var> calls;
    std::unique_ptr<MeshLibrary::ListenerSubscription> subscription;
};

struct ChooserFixture {
    explicit ChooserFixture(Fixture& fixture) :
            fixture  (fixture)
        ,   observer (fixture) {
        selector = dynamic_cast<MeshSelector<Mesh>*>(fixture.panel.getComponent(CycleTour::TargWaveshaperSlct));
        REQUIRE(selector != nullptr);
        catalog.open(meshPresetCatalogRoots(fixture.repo.get<Directories>("Directories"), "waveshaper"), "mesh", true);
        REQUIRE(entry("soft-knee") > 0);
        REQUIRE(entry("teeth") > 0);
        selector->prepareForPopup();
    }
    ~ChooserFixture() {
        // The old client does not retire catalog aliases itself. End every live
        // preview while its actual selector/catalog and source services still live.
        fixture.panel.previewMeshEnded(nullptr);
    }
    int entry(const juce::String& label) const {
        for (const auto& row : catalog.entries()) {
            if (row.label == label) {
                return row.id;
            }
        }
        return 0;
    }
    void record(const juce::String& name) {
        auto row = chooserFacts(fixture, name);
        row.getDynamicObject()->setProperty("callbackCount", observer.calls.size());
        phases.add(std::move(row));
    }
    void settle(const juce::String& name) {
        observer.operation = name + "-ui";
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        record(name + "-ui");
    }
    void preview(const juce::String& name, const juce::String& label) {
        observer.operation = name;
        selector->mouseOverItem(entry(label));
        REQUIRE(fixture.library.getEffectiveMesh(group) != &fixture.mesh());
        record(name);
    }
    void revert(const juce::String& name) {
        observer.operation = name;
        selector->revert();
        REQUIRE(fixture.library.getEffectiveMesh(group) == &fixture.mesh());
        REQUIRE(fixture.effect.usesMesh(&fixture.mesh()));
        record(name);
    }
    void command(const juce::String& name, int id) {
        observer.operation = name;
        selector->itemWasSelected(id);
        record(name);
        settle(name);
    }
    void accept(const juce::String& name, const juce::String& label) {
        command(name, entry(label));
    }
    void savePreview() {
        observer.operation = "save-preview";
        SaveItem<Mesh> form(&fixture.repo, "waveshaper", "mesh", selector);
        form.setFolder("chooser-gate");
        juce::Button* button = nullptr;
        for (auto* child : form.getChildren()) {
            if (auto* label = dynamic_cast<juce::Label*>(child); label != nullptr && label->getName() == "Save editor") {
                label->setText("saved-durable", juce::dontSendNotification);
            }
            if (auto* candidate = dynamic_cast<juce::Button*>(child)) {
                button = candidate;
            }
        }
        REQUIRE(button != nullptr);
        form.buttonClicked(button);
        record("save-preview");
        const auto base = fixture.repo.get<Directories>("Directories").getUserMeshDir() + "waveshaper/";
        const auto location = MeshPresetSaveFile::locate(base, "chooser-gate", "saved-durable", "mesh");
        REQUIRE(location.file.existsAsFile());
        MeshPresetCatalog<Mesh> saved;
        saved.open({ location.directory.getFullPathName() + juce::File::getSeparatorString(), {}, {} }, "mesh", true);
        REQUIRE(saved.entries().size() == 1);
        const auto restored = saved.readSelection(saved.entries().front().id);
        REQUIRE(restored != nullptr);
        REQUIRE(vertexValues(*restored) == vertexValues(fixture.mesh()));
        REQUIRE(vertexValues(*restored) != vertexValues(*fixture.library.getEffectiveMesh(group)));
        savedVertices = chooserVertices(*restored);
    }
    void write(const juce::String& file) {
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("schema", "WaveshaperChooserPostExtraction.v1");
        result->setProperty("phases", phases);
        result->setProperty("sourceCallbacks", observer.calls);
        result->setProperty("savedVertices", savedVertices);
        result->setProperty("corrections", juce::Array<juce::var> {
                "Paste availability requires a compatible Ready clipboard.",
                "Typed accept consumes preview and owns the freshly decoded incoming mesh.",
                "Destructive input aliases retire quietly before write; selection notification keeps its original source phase."
        });
        receipt(file, juce::var(result.get()), "CYCLE_WAVESHAPER_CHOOSER_POST_ORIGINAL_DIR", "CYCLE_WAVESHAPER_CHOOSER_POST_EVIDENCE_DIR");
    }

    Fixture& fixture;
    ChooserObserver observer;
    MeshPresetCatalog<Mesh> catalog;
    MeshSelector<Mesh>* selector {};
    juce::Array<juce::var> phases;
    juce::var savedVertices;
};

void chooserDelayHistory(Fixture& fixture) {
    auto& parameters = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    parameters.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    parameters.sliderDragEnded(knob);
    fixture.action().handleUpdateNowIfNeeded();
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
}

}

TEST_CASE("Shared C1 Waveshaper chooser preserves durable Copy Save and typed acceptance",
          "[cycle][waveshaper-chooser-post-extraction][enabled][durable]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(false, true);
    ChooserFixture chooser(fixture);
    const auto original = vertexValues(fixture.mesh());
    const auto initialTable = transferValues(fixture.effect);
    chooser.record("before");
    REQUIRE_FALSE(fixture.panel.canPasteMesh(fixture.library));
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    fixture.click(interiorPoints(fixture).first);
    chooser.record("selected");
    chooser.preview("preview-soft", "soft-knee");
    REQUIRE(transferValues(fixture.effect) != initialTable);
    chooser.command("copy-preview", MeshSelector<Mesh>::MeshCopy);
    REQUIRE(vertexValues(fixture.mesh()) == original);
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    chooser.savePreview();
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    chooser.preview("preview-teeth", "teeth");
    chooser.revert("revert");
    REQUIRE(transferValues(fixture.effect) == initialTable);
    chooser.accept("accept-soft", "soft-knee");
    REQUIRE(vertexValues(fixture.mesh()) != original);
    REQUIRE(fixture.watch.getHaveEdited());
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    REQUIRE(fixture.panel.getSelected().empty());
    REQUIRE(fixture.panel.state.currentVertex == nullptr);
    chooser.selector->prepareForPopup();
    chooserDelayHistory(fixture);
    chooser.record("delay-before-paste");
    const auto undo = fixture.watch.getUndoManager().getUndoDescriptions();
    auto& delayAction = fixture.action();
    auto* pasted = &fixture.mesh();
    chooser.command("paste", MeshSelector<Mesh>::MeshPaste);
    REQUIRE(&fixture.mesh() == pasted);
    REQUIRE(vertexValues(fixture.mesh()) == original);
    REQUIRE(transferValues(fixture.effect) == initialTable);
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == undo);
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("delay-undo");
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("delay-redo");
    chooser.selector->prepareForPopup();
    chooser.preview("preview-before-typed-accept", "teeth");
    auto* borrowed = fixture.library.getEffectiveMesh(group);
    chooser.accept("typed-accept-soft", "soft-knee");
    REQUIRE(fixture.library.getEffectiveMesh(group) == &fixture.mesh());
    REQUIRE(&fixture.mesh() != borrowed);
    REQUIRE(fixture.effect.usesMesh(&fixture.mesh()));
    chooser.observer.operation = "typed-explicit-retirement";
    fixture.panel.previewMeshEnded(nullptr);
    chooser.record("typed-explicit-retirement");
    REQUIRE(fixture.library.getEffectiveMesh(group) == &fixture.mesh());
    REQUIRE(fixture.effect.usesMesh(&fixture.mesh()));
    chooser.write("waveshaper-chooser-post-enabled-rt0.json");
}

TEST_CASE("Shared C1 disabled Waveshaper chooser distinguishes binding transfer from in-place Paste Double",
          "[cycle][waveshaper-chooser-post-extraction][disabled][in-place]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(true, false);
    ChooserFixture chooser(fixture);
    const auto original = vertexValues(fixture.mesh());
    const auto initialTable = transferValues(fixture.effect);
    chooser.record("before");
    auto* doubled = &fixture.mesh();
    chooser.command("double", MeshSelector<Mesh>::MeshDouble);
    REQUIRE(&fixture.mesh() == doubled);
    REQUIRE(fixture.mesh().getNumVerts() == int(original.size() * 2));
    REQUIRE(transferValues(fixture.effect) == initialTable);
    REQUIRE_FALSE(fixture.watch.getHaveEdited());
    REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
    const auto doubledValues = vertexValues(fixture.mesh());
    chooser.selector->prepareForPopup();
    chooser.command("copy-double", MeshSelector<Mesh>::MeshCopy);
    chooser.preview("disabled-preview-teeth", "teeth");
    REQUIRE(transferValues(fixture.effect) != initialTable);
    chooser.revert("disabled-revert");
    REQUIRE(transferValues(fixture.effect) != initialTable);
    chooser.accept("disabled-accept-soft", "soft-knee");
    REQUIRE(fixture.watch.getHaveEdited());
    const auto acceptedTable = transferValues(fixture.effect);
    chooser.selector->prepareForPopup();
    chooserDelayHistory(fixture);
    chooser.record("delay-before-paste");
    const auto undo = fixture.watch.getUndoManager().getUndoDescriptions();
    auto& delayAction = fixture.action();
    auto* pasted = &fixture.mesh();
    chooser.command("disabled-paste", MeshSelector<Mesh>::MeshPaste);
    REQUIRE(&fixture.mesh() == pasted);
    REQUIRE(vertexValues(fixture.mesh()) == doubledValues);
    REQUIRE(transferValues(fixture.effect) == acceptedTable);
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == undo);
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("delay-undo");
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("delay-redo");
    chooser.write("waveshaper-chooser-post-disabled-rt1.json");
}

TEST_CASE("Shared C1 selected Waveshaper Double retains live current frames and prior inverse history",
          "[cycle][waveshaper-chooser-post-selected-double][enabled][retained-frames]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture(true, true);
    ChooserFixture chooser(fixture);
    chooserDelayHistory(fixture);
    auto& delayAction = fixture.action();
    chooser.observer.operation = "select";
    fixture.click(interiorPoints(fixture).second);
    auto* current = fixture.panel.state.currentVertex;
    REQUIRE(current != nullptr);
    const auto before = vertexValues(fixture.mesh());
    const auto storage = fixture.mesh().getVerts();
    const auto selected = fixture.panel.getSelected();
    const auto indices = std::array<int, 4> { fixture.panel.state.currentIcpt, fixture.panel.state.currentFreeVert,
            fixture.panel.state.values[PanelState::CurrentCurve], fixture.panel.state.values[PanelState::HighlitCorner] };
    const std::array<std::vector<VertexFrame>, 4> frames {
        fixture.panel.state.singleXY, fixture.panel.state.singleHorz,
        fixture.panel.state.singleAll, fixture.panel.state.selectedFrame
    };
    const auto requireRetained = [&] {
        REQUIRE(fixture.panel.state.currentVertex == current);
        REQUIRE(fixture.panel.getSelected() == selected);
        REQUIRE(fixture.panel.state.currentIcpt == indices[0]);
        REQUIRE(fixture.panel.state.currentFreeVert == indices[1]);
        REQUIRE(fixture.panel.state.values[PanelState::CurrentCurve] == indices[2]);
        REQUIRE(fixture.panel.state.values[PanelState::HighlitCorner] == indices[3]);
        const std::array<const std::vector<VertexFrame>*, 4> actual {
            &fixture.panel.state.singleXY, &fixture.panel.state.singleHorz,
            &fixture.panel.state.singleAll, &fixture.panel.state.selectedFrame
        };
        for (std::size_t pack = 0; pack < frames.size(); ++pack) {
            REQUIRE(actual[pack]->size() == frames[pack].size());
            for (std::size_t index = 0; index < frames[pack].size(); ++index) {
                const auto& lhs = (*actual[pack])[index];
                const auto& rhs = frames[pack][index];
                REQUIRE(lhs.vert == rhs.vert);
                REQUIRE(lhs.origin.x == rhs.origin.x);
                REQUIRE(lhs.origin.y == rhs.origin.y);
                REQUIRE(lhs.lastValid.x == rhs.lastValid.x);
                REQUIRE(lhs.lastValid.y == rhs.lastValid.y);
            }
        }
    };
    chooser.record("before-selected-double");
    const auto callbacks = chooser.observer.calls.size();
    const auto history = fixture.watch.getUndoManager().getUndoDescriptions();
    auto* mesh = &fixture.mesh();
    chooser.command("selected-double", MeshSelector<Mesh>::MeshDouble);
    REQUIRE(&fixture.mesh() == mesh);
    REQUIRE(fixture.mesh().getNumVerts() == int(storage.size() * 2));
    REQUIRE(std::equal(storage.begin(), storage.end(), fixture.mesh().getVerts().begin()));
    REQUIRE(vertexValues(fixture.mesh()) != before);
    REQUIRE(current->values[Vertex::Phase] != before[fixture.id(current)][Vertex::Phase]);
    REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
    REQUIRE(chooser.observer.calls.size() == callbacks);
    requireRetained();
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("selected-double-action");
    requireRetained();
    const auto changed = vertexValues(fixture.mesh());
    const auto changedTable = transferValues(fixture.effect);
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("delay-undo");
    REQUIRE(vertexValues(fixture.mesh()) == changed);
    REQUIRE(transferValues(fixture.effect) == changedTable);
    requireRetained();
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    delayAction.handleUpdateNowIfNeeded();
    chooser.record("delay-redo");
    REQUIRE(vertexValues(fixture.mesh()) == changed);
    REQUIRE(transferValues(fixture.effect) == changedTable);
    requireRetained();
    chooser.write("waveshaper-chooser-post-selected-double-enabled-rt1.json");
}
