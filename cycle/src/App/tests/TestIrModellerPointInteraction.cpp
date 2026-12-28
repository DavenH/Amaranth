#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleTour.h>
#include <App/Directories.h>
#include <App/MeshPresetCatalog.h>
#include <Inter/InteractorListener.h>
#include <UI/Panels/VertexPropertiesPanel.h>
#include <UI/Panels/ZoomPanel.h>
#include <UI/Widgets/Controls/MeshSelector.h>
#include <Util/CommonEnums.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalIrModellerFixture.h"

namespace {

constexpr int group = OriginalIrModeller::group;
using OriginalIrModeller::equal;
using OriginalIrModeller::vertices;

struct InteractionAccess : Interactor {
    static auto undoer() { return &InteractionAccess::vertexTransformUndoer; }
};

void receipt(const juce::String& name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_POINTS_POST_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_POINTS_POST_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "SharedC1IrPoints " << name << " bytes=" << bytes << '\n';
}

struct Fixture : OriginalIrModeller::Fixture {
    Fixture(bool realtime, bool enabled, bool imported) : OriginalIrModeller::Fixture(enabled) {
        auto& settings = repo.get<Settings>("Settings");
        settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
        settings.getGlobalSetting(AppSettings::PointSizeScale) = ScaleSizes::ScaleSmall;
        if (imported) {
            const auto file = IrModellerTestSupport::writeShortImpulseWave();
            REQUIRE(effect.loadWaveSource(file.getFullPathName()) == 0);
            panel.loadWaveFile();
            drainAudio();
            REQUIRE(effect.isWavLoaded());
            REQUIRE(effect.isUsingWave());
            // The actual chooser's preview/revert leaves a legal empty authored
            // raw view while retaining the durable mesh and imported graphic.
            auto* selector = dynamic_cast<MeshSelector<Mesh>*>(panel.getPanelControls()->meshSelector);
            REQUIRE(selector != nullptr);
            MeshPresetCatalog<Mesh> catalog;
            catalog.open(meshPresetCatalogRoots(repo.get<Directories>("Directories"), "ir-modeller"), "mesh", true);
            const auto entry = std::find_if(catalog.entries().begin(), catalog.entries().end(), [](const auto& row) {
                return row.label == "blip-short";
            });
            REQUIRE(entry != catalog.entries().end());
            selector->prepareForPopup();
            selector->mouseOverItem(entry->id);
            selector->revert();
            REQUIRE(library.getEffectiveMesh(group) == &mesh());
            REQUIRE(effect.usesMesh(&mesh()));
            REQUIRE_FALSE(effect.renderProduct().isSampleable());
            drainAudio();
        }
        panel.clearSelectedAndCurrent();
        panel.resetFinalSelection();
        panel.updateVertexSizes();
        REQUIRE(panel.depthVerts.empty());
        REQUIRE((panel.*InteractionAccess::undoer()).isPending() == false);
        REQUIRE(watch.getUndoManager().canUndo() == false);
        juce::ModifierKeys::currentModifiers = {};
    }

    juce::Point<int> pixel(const Vertex* vertex) const {
        return { juce::roundToInt(panel.sx(vertex->values[Vertex::Phase])),
                 juce::roundToInt(panel.sy(vertex->values[Vertex::Amp])) };
    }

    juce::MouseEvent pointer(juce::Point<int> position, juce::Point<int> pressed,
                             bool down, bool dragged = false, int keys = 0) {
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys(keys);
        return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
                 juce::ModifierKeys(keys | (down ? juce::ModifierKeys::leftButtonModifier : 0)),
                 1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), pressed.toFloat(),
                 juce::Time(1), 1, dragged };
    }

    Vertex* interior() {
        const auto& storage = mesh().getVerts();
        const auto found = std::find_if(storage.begin(), storage.end(), [](const auto* vertex) {
            return vertex->values[Vertex::Phase] > 0.1f && vertex->values[Vertex::Phase] < 0.85f
                    && vertex->values[Vertex::Amp] > 0.1f && vertex->values[Vertex::Amp] < 0.85f;
        });
        REQUIRE(found != storage.end());
        return *found;
    }

    void hover(Vertex* vertex) {
        const auto position = pixel(vertex);
        panel.mouseEnter(pointer(position, position, false));
        bool hit {};
        for (const int offset : { 0, 12, -12, 24, -24 }) {
            lastHover = position.translated(0, offset);
            panel.mouseMove(pointer(lastHover, lastHover, false));
            if (panel.state.currentVertex == vertex && panel.state.values[PanelState::HighlitCorner] < 0) {
                hit = true;
                break;
            }
        }
        REQUIRE(hit);
        REQUIRE(panel.isCurrentVertexHit(position));
    }

    ResponsiveUndoableAction& action() {
        juce::Array<const juce::UndoableAction*> actions;
        watch.getUndoManager().getActionsInCurrentTransaction(actions);
        REQUIRE(actions.size() == 1);
        const auto* responsive = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
        REQUIRE(responsive != nullptr);
        return *const_cast<ResponsiveUndoableAction*>(responsive);
    }

    juce::Point<int> lastHover;
};

juce::var capture(Fixture& fixture, const juce::String& phase, juce::Point<int> pointer) {
    auto result = OriginalIrModeller::facts(fixture, phase);
    auto* row = result.getDynamicObject();
    auto& panel = fixture.panel;
    row->setProperty("event", juce::Array<juce::var> { pointer.x, pointer.y });
    row->setProperty("lastHover", juce::Array<juce::var> { fixture.lastHover.x, fixture.lastHover.y });
    row->setProperty("pointer", juce::Array<juce::var> { panel.state.currentMouse.x, panel.state.currentMouse.y,
            panel.state.lastMouse.x, panel.state.lastMouse.y });
    row->setProperty("action", int(panel.state.actionState));
    row->setProperty("pendingTransform", (panel.*InteractionAccess::undoer()).isPending());
    row->setProperty("realtime", fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime));
    juce::Array<juce::var> flags, mouseFlags, rectangles, corners, scalars, applicable;
    for (const bool flag : panel.state.flags) {
        flags.add(flag);
    }
    for (const bool flag : panel.state.mouseFlags) {
        mouseFlags.add(flag);
    }
    for (const auto& rectangle : { panel.selection, panel.finalSelection }) {
        rectangles.add(juce::Array<juce::var> { rectangle.getX(), rectangle.getY(), rectangle.getWidth(), rectangle.getHeight() });
    }
    for (const auto& corner : panel.selectionCorners) {
        corners.add(juce::Array<juce::var> { corner.x, corner.y });
    }
    for (const bool value : panel.vertexProps.sliderApplicable) {
        applicable.add(value);
    }
    auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
    for (const int target : { CycleTour::TargTimeSlider, CycleTour::TargPhsSlider, CycleTour::TargAmpSlider,
                             CycleTour::TargKeySlider, CycleTour::TargMorphSlider, CycleTour::TargCrvSlider }) {
        auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(target));
        REQUIRE(slider != nullptr);
        scalars.add(juce::Array<juce::var> { slider->isEnabled(), slider->getValue() });
    }
    row->setProperty("flags", flags);
    row->setProperty("mouseFlags", mouseFlags);
    row->setProperty("rectangles", rectangles);
    row->setProperty("corners", corners);
    row->setProperty("scalarApplicable", applicable);
    row->setProperty("inspectorFocused", inspector.getCurrentInteractor() == &panel);
    row->setProperty("inspectorScalars", scalars);
    row->setProperty("guideWaveforms", juce::int64(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount()));
    juce::Array<juce::var> details;
    auto& dsp = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
    for (auto* stage : { dsp.getTimeProcessor(), dsp.getEnvProcessor(), dsp.getFFTProcessor(), dsp.getFXProcessor() }) {
        const auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(detail != nullptr);
        details.add(detail->isDetailReduced());
    }
    row->setProperty("canonicalDetails", details);
    return result;
}

struct Trace final : InteractorListener {
    explicit Trace(Fixture& fixture) : fixture(fixture) { fixture.panel.addListener(this); }
    ~Trace() override { fixture.panel.removeListener(this); }

    void selectionChanged(Mesh*, const std::vector<VertexFrame>&) override { callback(0); }
    void focusGained(Interactor*) override { callback(1); }
    void callback(int kind) {
        auto row = capture(fixture, operation, position);
        row.getDynamicObject()->setProperty("kind", kind);
        callbacks.add(std::move(row));
    }
    void record(const juce::String& phase, const juce::var& output = {}) {
        auto row = capture(fixture, phase, position);
        row.getDynamicObject()->setProperty("output", output);
        row.getDynamicObject()->setProperty("callbackCount", callbacks.size());
        phases.add(std::move(row));
    }
    void finishPhases(juce::String phase, ResponsiveUndoableAction* action = nullptr) {
        operation = phase + "-ui";
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        record(operation);
        if (action != nullptr) {
            operation = phase + "-action";
            action->handleUpdateNowIfNeeded();
            record(operation);
        }
        record(phase + "-graphic128-before-audio", fixture.graphicOutput());
        record(phase + "-audio128", fixture.drainAudio());
        record(phase + "-graphic128", fixture.graphicOutput());
    }
    void write(const juce::String& name, bool enabled, bool realtime, bool imported) {
        auto result = PresetJson::object();
        result->setProperty("schema", "IrPointInteractionPostCorrection.v1");
        result->setProperty("baseline", "IR source corrections over frozen original 5e25220d point interaction; original bytes preserved separately");
        result->setProperty("enabled", enabled);
        result->setProperty("realtime", realtime);
        result->setProperty("imported", imported);
        result->setProperty("phases", phases);
        result->setProperty("callbacks", callbacks);
        receipt(name, PresetJson::toVar(result));
    }

    Fixture& fixture;
    juce::String operation { "setup" };
    juce::Point<int> position;
    juce::Array<juce::var> phases;
    juce::Array<juce::var> callbacks;
};

void requireNoUnrelatedWork(Fixture& fixture, const MeshOperationDiagnostics::Counts& copies,
                            std::uint64_t guides, std::uint64_t guideWaveforms) {
    const auto now = MeshOperationDiagnostics::counts();
    REQUIRE(now.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(now.jsonWrites == copies.jsonWrites);
    REQUIRE(now.xmlWrites == copies.xmlWrites);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount() == guides);
    REQUIRE(fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount() == guideWaveforms);
}

}

TEST_CASE("Shared C1 IR hover drag and inverse history retain explicit corrected source phases",
          "[cycle][ir-points-post-correction][drag][source-phases]") {
    for (const bool enabled : { true, false }) {
        for (const bool realtime : { false, true }) {
            for (const bool imported : { false, true }) {
                CAPTURE(enabled, realtime, imported);
                ColdBootstrapProof::PrivateHome home;
                Fixture fixture(realtime, enabled, imported);
                Trace trace(fixture);
                auto* point = fixture.interior();
                const auto start = fixture.pixel(point);
                const auto before = vertices(fixture.mesh());
                trace.position = start;
                trace.record("before");
                trace.operation = "hover";
                fixture.hover(point);
                trace.record("hover");
                REQUIRE(fixture.panel.state.currentVertex == point);
                const auto copies = MeshOperationDiagnostics::counts();
                const auto guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount();
                const auto guideWaveforms = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount();
                trace.operation = "down";
                fixture.panel.mouseDown(fixture.pointer(start, start, true));
                REQUIRE(fixture.panel.state.actionState == PanelState::ClickSelecting);
                REQUIRE(fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel").getCurrentInteractor()
                        == &fixture.panel);
                trace.record("down");
                trace.finishPhases("down");
                auto previous = before;
                for (const auto delta : { juce::Point<int>(12, -10), juce::Point<int>(25, -18) }) {
                    trace.position = start + delta;
                    trace.operation = delta.x == 12 ? "move1" : "move2";
                    fixture.panel.mouseDrag(fixture.pointer(trace.position, start, true, true));
                    REQUIRE(fixture.panel.state.actionState == PanelState::DraggingVertex);
                    REQUIRE_FALSE(equal(vertices(fixture.mesh()), previous));
                    previous = vertices(fixture.mesh());
                    trace.record(trace.operation);
                    trace.finishPhases(trace.operation);
                    requireNoUnrelatedWork(fixture, copies, guides, guideWaveforms);
                }
                const auto moved = vertices(fixture.mesh());
                trace.position = { -17, 291 };
                trace.operation = "release";
                fixture.panel.mouseUp(fixture.pointer(trace.position, start, false, true));
                REQUIRE(equal(vertices(fixture.mesh()), moved));
                REQUIRE(fixture.watch.getUndoManager().canUndo());
                auto& action = fixture.action();
                trace.record("release");
                trace.finishPhases("release", &action);
                trace.operation = "undo";
                fixture.invoke(KeyboardInputHandler::CommandUndo);
                REQUIRE(equal(vertices(fixture.mesh()), before));
                trace.record("undo");
                trace.finishPhases("undo", &action);
                trace.operation = "redo";
                fixture.invoke(KeyboardInputHandler::CommandRedo);
                REQUIRE(equal(vertices(fixture.mesh()), moved));
                trace.record("redo");
                trace.finishPhases("redo", &action);
                requireNoUnrelatedWork(fixture, copies, guides, guideWaveforms);
                const auto name = juce::String("ir-points-post-") + (enabled ? "enabled" : "disabled")
                        + "-rt" + juce::String(int(realtime)) + (imported ? "-imported" : "-authored") + ".json";
                trace.write(name, enabled, realtime, imported);
            }
        }
    }
}

TEST_CASE("Original IR right Create retains its actual current selection and continued movement",
          "[cycle][original-ir-create-continuation][membership][source-phases]") {
    for (const bool imported : { false, true }) {
        CAPTURE(imported);
        ColdBootstrapProof::PrivateHome home;
        const bool enabled = !imported;
        Fixture fixture(true, enabled, false);
        if (imported) {
            // Match Main's disabled-then-load prefix. The older imported drag
            // gate additionally previews/reverts a chooser; this case does not.
            const auto file = IrModellerTestSupport::writeShortImpulseWave();
            REQUIRE(fixture.effect.loadWaveSource(file.getFullPathName()) == 0);
            fixture.panel.loadWaveFile();
            fixture.drainAudio();
            REQUIRE(fixture.effect.isWavLoaded());
            REQUIRE(fixture.effect.isUsingWave());
        }
        const int width = 553;
        const int height = imported ? 228 : 157;
        fixture.canvas->setSize(width, height);
        const auto bounds = fixture.panel.getViewportBounds();
        const auto zoom = fixture.panel.getZoomPanel()->rect;
        REQUIRE(bounds.width == width);
        REQUIRE(bounds.height == height);
        REQUIRE(bounds.paddingLeft == 0);
        REQUIRE(bounds.paddingRight == 0);
        REQUIRE(bounds.verticalPadding == 0);
        REQUIRE(zoom.x == 0.f);
        REQUIRE(zoom.y == 0.f);
        REQUIRE(zoom.w == 1.f);
        REQUIRE(zoom.h == 1.f);
        const auto raw = fixture.effect.renderProduct();
        REQUIRE_FALSE(raw.intercepts().empty());
        const juce::Point<int> start { juce::roundToInt(0.73 * width), juce::roundToInt(0.3 * height) };
        const auto pointer = [&](juce::Point<int> position, bool down, bool dragged = false) {
            const juce::ModifierKeys modifiers(down ? juce::ModifierKeys::rightButtonModifier : 0);
            juce::ModifierKeys::currentModifiers = modifiers;
            return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
                    modifiers, 1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1),
                    start.toFloat(), juce::Time(1), 1, dragged };
        };
        Trace trace(fixture);
        trace.position = start;
        trace.record("before");
        trace.operation = "hover";
        fixture.lastHover = start;
        fixture.panel.mouseEnter(pointer(start, false));
        fixture.panel.mouseMove(pointer(start, false));
        trace.record("hover");
        const auto before = vertices(fixture.mesh());
        const auto created = fixture.mesh().getVerts().size();
        trace.operation = "down";
        fixture.panel.mouseDown(pointer(start, true));
        REQUIRE(fixture.panel.state.actionState == PanelState::CreatingVertex);
        REQUIRE(fixture.mesh().getVerts().size() == created + 1);
        const auto inserted = vertices(fixture.mesh());
        for (std::size_t index = 0; index < created; ++index) {
            REQUIRE(equal(inserted[int(index)], before[int(index)]));
        }
        trace.record("down");
        auto& append = fixture.action();
        trace.finishPhases("down", &append);
        auto previous = vertices(fixture.mesh());
        juce::Array<juce::var> changedPerMove;
        for (const auto delta : { juce::Point<int>(6, -4), juce::Point<int>(12, -8) }) {
            trace.position = start + delta;
            trace.operation = delta.x == 6 ? "move1" : "move2";
            fixture.panel.mouseDrag(pointer(trace.position, true, true));
            REQUIRE(fixture.panel.state.actionState == PanelState::DraggingVertex);
            REQUIRE(fixture.mesh().getVerts().size() == created + 1);
            const auto moved = vertices(fixture.mesh());
            juce::Array<juce::var> changed;
            for (int index = 0; index < moved.size(); ++index) {
                if (!equal(previous[index], moved[index])) {
                    changed.add(index);
                }
            }
            REQUIRE_FALSE(changed.isEmpty());
            changedPerMove.add(changed);
            trace.record(trace.operation);
            trace.finishPhases(trace.operation);
            previous = moved;
        }
        trace.operation = "release";
        fixture.panel.mouseUp(pointer(trace.position, false, true));
        REQUIRE(equal(vertices(fixture.mesh()), previous));
        trace.record("release");
        trace.finishPhases("release");

        auto result = PresetJson::object();
        result->setProperty("schema", "OriginalIrCreateContinuation.v1");
        result->setProperty("baseline", "Current shared C1 source corrections; mature Create and pointer interaction unchanged");
        result->setProperty("prefix", imported ? "disabled then public Wave load; no chooser preview"
                                               : "enabled authored; no Wave load");
        result->setProperty("enabled", enabled);
        result->setProperty("realtime", true);
        result->setProperty("imported", imported);
        result->setProperty("viewport", juce::Array<juce::var> { width, height, 0, 0, 0, zoom.x, zoom.y, zoom.w, zoom.h });
        result->setProperty("createdIndex", int(created));
        result->setProperty("changedPerMove", changedPerMove);
        result->setProperty("phases", trace.phases);
        result->setProperty("callbacks", trace.callbacks);
        const auto content = juce::JSON::toString(PresetJson::toVar(result), false) + "\n";
        const auto bytes = std::size_t(content.getNumBytesAsUTF8());
        const auto name = juce::String("ir-create-continuation-")
                + (imported ? "disabled-imported" : "enabled-authored") + ".json";
        const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_CREATE_CONTINUATION_ORIGINAL_DIR", {});
        if (original.isNotEmpty()) {
            juce::MemoryBlock expected;
            REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
            REQUIRE(expected.getSize() == bytes);
            REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
        }
        const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_CREATE_CONTINUATION_EVIDENCE_DIR", {});
        if (output.isNotEmpty()) {
            const juce::File directory(output);
            REQUIRE(directory.createDirectory().wasOk());
            REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
        }
        std::cout << "OriginalC1IrCreate " << name << " bytes=" << bytes
                  << " created=" << created << " changed=" << juce::JSON::toString(changedPerMove, true) << '\n';
    }
}
