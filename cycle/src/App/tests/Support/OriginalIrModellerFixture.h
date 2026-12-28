#pragma once

#include <algorithm>
#include <array>
#include <cstdint>
#include <memory>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleEffectsDocument.h>
#include <App/CycleMeshLibraryConfig.h>
#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/KeyboardInputHandler.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/Effects/Delay.h>
#include <Audio/GuideCurveRuntime.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <Inter/UndoableActions.h>
#include <UI/Effects/DelayUI.h>
#include <UI/Effects/IrModellerUI.h>
#include <UI/Panels/MainPanel.h>
#include <UI/VertexPanels/Spectrum3D.h>
#include <UI/VertexPanels/Waveform3D.h>
#include <Updating/VisualDspUpdater.h>
#include <Util/CycleEnums.h>

#include "CycleTestHarness.h"
#include "IrModellerTestSupport.h"
#include "OriginalSurfaceAuthoring.h"

namespace OriginalIrModeller {

using IrModellerTestSupport::floatBytes;
constexpr int group = LayerGroups::GroupIrModeller;
constexpr int blockSize = 128;

// Existing C1 IR chooser fixture and observations, shared with the original
// point-input characterization. All gestures still call the actual panel.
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

inline juce::var vertices(const Mesh& mesh) {
    juce::Array<juce::var> result;
    for (const auto* vertex : mesh.getVerts()) {
        juce::Array<juce::var> values;
        for (const float value : vertex->values) {
            values.add(value);
        }
        result.add(values);
    }
    return result;
}

inline bool equal(const juce::var& lhs, const juce::var& rhs) {
    return juce::JSON::toString(lhs) == juce::JSON::toString(rhs);
}

struct Fixture {
    explicit Fixture(bool enabled) :
            repo    (harness.getRepo())
        ,   library (repo.get<MeshLibrary>("MeshLibrary"))
        ,   panel   (repo.get<IrModellerUI>("IrModellerUI"))
        ,   effect  (repo.get<IrModeller>("IrModeller"))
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
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = false;
            settings.getGlobalSetting(AppSettings::DrawWave) = 0;
            settings.getGlobalSetting(AppSettings::ViewStage) = ViewStages::PostFX;
            settings.getGlobalSetting(AppSettings::ViewVertsOnlyOnHover) = 0;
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
        effect.bufferSizeChanged(blockSize);
        effect.setParameter(IrModeller::Length, IrModeller::calcKnobValue(1024));
        panel.setEffectEnabled(enabled);
        panel.setMeshAndUpdate(&mesh());
        panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        drainAudio();
        REQUIRE(effect.isEnabled() == enabled);
        REQUIRE(mesh().getNumVerts() >= 4);
        REQUIRE(mesh().getCubes().empty());
        panel.clearSelectedAndCurrent();
        panel.resetFinalSelection();
        panel.updateVertexSizes();
        panel.performUpdate(Update);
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
    int id(const Vertex* vertex) {
        if (vertex == nullptr) {
            return -1;
        }
        const auto& storage = mesh().getVerts();
        const auto found = std::find(storage.begin(), storage.end(), vertex);
        return found == storage.end() ? -2 : int(found - storage.begin());
    }
    juce::var drainAudio() {
        juce::AudioSampleBuffer audio(2, blockSize);
        audio.clear();
        audio.setSample(0, 0, 1.f);
        audio.setSample(1, 0, 0.5f);
        effect.updateSmoothedParameters(blockSize);
        effect.process(audio);
        return juce::Array<juce::var> { floatBytes(Buffer<float>(audio, 0)), floatBytes(Buffer<float>(audio, 1)) };
    }
    juce::var graphicOutput() {
        effect.updateGraphicConvState(blockSize, false);
        ScopedAlloc<float> input(blockSize);
        input.ramp().add(-0.5f);
        effect.processVertexBuffer(input);
        return floatBytes(input);
    }
    void selectInterior() {
        Vertex* point = nullptr;
        for (auto* candidate : mesh().getVerts()) {
            if (candidate->values[Vertex::Phase] > 0.1f && candidate->values[Vertex::Phase] < 0.9f) {
                point = candidate;
                break;
            }
        }
        REQUIRE(point != nullptr);
        const juce::Point<int> pixel { juce::roundToInt(panel.sx(point->values[Vertex::Phase])),
                                      juce::roundToInt(panel.sy(point->values[Vertex::Amp])) };
        const auto pointer = [&](juce::Point<int> position, bool down) {
            return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
                    juce::ModifierKeys(down ? juce::ModifierKeys::leftButtonModifier : 0),
                    1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), pixel.toFloat(), juce::Time(1), 1, false };
        };
        bool hit {};
        for (const int offset : { 0, 12, -12, 24, -24 }) {
            panel.mouseMove(pointer(pixel.translated(0, offset), false));
            if (panel.state.currentVertex == point && panel.state.values[PanelState::HighlitCorner] < 0) {
                hit = true;
                break;
            }
        }
        REQUIRE(hit);
        panel.mouseDown(pointer(pixel, true));
        REQUIRE(panel.state.actionState == PanelState::ClickSelecting);
        panel.mouseUp(pointer(pixel, false));
        panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        REQUIRE(panel.state.currentVertex == point);
        REQUIRE_FALSE(panel.getSelected().empty());
    }
    ResponsiveUndoableAction& delayHistory() {
        auto& parameters = repo.get<DelayUI>("DelayUI").getParamGroup();
        delayBefore = repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback);
        auto* knob = parameters.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(knob != nullptr);
        parameters.sliderDragStarted(knob);
        knob->setValue(0.31, juce::sendNotificationSync);
        knob->setValue(0.73, juce::sendNotificationSync);
        parameters.sliderDragEnded(knob);
        juce::Array<const juce::UndoableAction*> actions;
        watch.getUndoManager().getActionsInCurrentTransaction(actions);
        REQUIRE(actions.size() == 1);
        const auto* result = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
        REQUIRE(result != nullptr);
        auto& action = *const_cast<ResponsiveUndoableAction*>(result);
        action.handleUpdateNowIfNeeded();
        panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        return action;
    }
    void invoke(int command) {
        const juce::ApplicationCommandTarget::InvocationInfo invocation(command);
        REQUIRE(repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager().invoke(invocation, false));
    }

    OriginalSurfaceAuthoring::Recorder recorder;
    std::array<Hook, 5> work;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    MeshLibrary& library;
    IrModellerUI& panel;
    IrModeller& effect;
    EditWatcher& watch;
    juce::Component* canvas {};
    PanelRenderer* previousRenderer {};
    std::unique_ptr<OriginalSurfaceAuthoring::Resources> resources;
    juce::ModifierKeys previousModifiers;
    double delayBefore {};
};

inline juce::var facts(Fixture& fixture, const juce::String& name) {
    const IrModeller::ResourceAccess access(fixture.effect);
    auto result = PresetJson::object();
    auto& panel = fixture.panel;
    auto* effective = fixture.library.getEffectiveMesh(group);
    REQUIRE(effective != nullptr);
    result->setProperty("phase", name);
    result->setProperty("vertices", vertices(fixture.mesh()));
    result->setProperty("effectiveVertices", vertices(*effective));
    result->setProperty("effectiveIsDurable", effective == &fixture.mesh());
    result->setProperty("pending", ConvTest::pendingState(fixture.effect, &fixture.mesh(), effective));
    result->setProperty("dsp", ConvTest::state(fixture.effect));
    result->setProperty("current", fixture.id(panel.state.currentVertex));
    result->setProperty("indices", juce::Array<juce::var> { panel.state.currentIcpt, panel.state.currentFreeVert,
            panel.state.values[PanelState::CurrentCurve], panel.state.values[PanelState::HighlitCorner] });
    juce::Array<juce::var> selected, frames;
    for (const auto* vertex : panel.getSelected()) {
        selected.add(fixture.id(vertex));
    }
    for (const auto* pack : { &panel.state.singleXY, &panel.state.singleHorz,
                            &panel.state.singleAll, &panel.state.selectedFrame }) {
        juce::Array<juce::var> values;
        for (const auto& frame : *pack) {
            values.add(juce::Array<juce::var> { fixture.id(frame.vert), frame.origin.x, frame.origin.y,
                    frame.lastValid.x, frame.lastValid.y });
        }
        frames.add(values);
    }
    result->setProperty("selected", selected);
    result->setProperty("frames", frames);
    const auto raw = fixture.effect.renderProduct();
    juce::Array<juce::var> intercepts;
    for (const auto& point : raw.intercepts()) {
        intercepts.add(juce::Array<juce::var> { point.x, point.y, point.shp });
    }
    result->setProperty("intercepts", intercepts);
    result->setProperty("waveX", floatBytes(raw.waveX()));
    result->setProperty("waveY", floatBytes(raw.waveY()));
    result->setProperty("sampleable", raw.isSampleable());
    result->setProperty("padding", raw.paddingSize());
    const auto graphic = fixture.effect.graphicProduct();
    result->setProperty("graphicImpulse", graphic != nullptr ? floatBytes(graphic->impulse()) : juce::var());
    result->setProperty("magnitudes", graphic != nullptr ? floatBytes(graphic->magnitudes()) : juce::var());
    fixture.recorder.commands.clear();
    panel.drawInterceptLines();
    panel.drawInterceptsAndHighlightClosest();
    panel.drawViewableVerts();
    panel.highlightSelectedVerts();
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
    juce::Array<juce::var> work, undo, redo;
    for (const auto& hook : fixture.work) {
        work.add(juce::Array<juce::var> { juce::int64(hook.calls[0]), juce::int64(hook.calls[1]), juce::int64(hook.calls[2]) });
    }
    for (const auto& description : fixture.watch.getUndoManager().getUndoDescriptions()) {
        undo.add(description);
    }
    for (const auto& description : fixture.watch.getUndoManager().getRedoDescriptions()) {
        redo.add(description);
    }
    result->setProperty("hooks", work);
    result->setProperty("undo", undo);
    result->setProperty("redo", redo);
    result->setProperty("dirty", fixture.watch.getHaveEdited());
    result->setProperty("delayFeedback", fixture.repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback));
    result->setProperty("canPasteClient", panel.canPasteMesh(fixture.library));
    result->setProperty("clipboardStatus", int(fixture.library.clipboardState(group).status));
    const auto counts = MeshOperationDiagnostics::counts();
    result->setProperty("meshWork", juce::Array<juce::var> { juce::int64(counts.vertexCopies),
            juce::int64(counts.ownerEntriesCopied), juce::int64(counts.deepMeshCopies),
            juce::int64(counts.jsonWrites), juce::int64(counts.xmlWrites) });
    result->setProperty("guidePreparations", juce::int64(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount()));
    return PresetJson::toVar(result);
}

}
