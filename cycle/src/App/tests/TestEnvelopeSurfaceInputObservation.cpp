#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/KeyboardInputHandler.h>
#include <Array/Column.h>
#include <Curve/Mesh/EnvelopeMesh.h>
#include <Curve/Rasterization/Rasterizer/EnvRasterizer.h>
#include <Inter/Mesh2DSelection.h>
#include <Design/Updating/Updateable.h>
#include <Inter/EnvelopeMarkerEditing.h>
#include <Inter/VertexGuideEditing.h>
#include <UI/Widgets/Knob.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../../Curve/Rasterization/Rasterizer/E3Rasterizer.h"
#include "../../Inter/EnvelopeInter2D.h"
#include "../../Inter/EnvelopeInter3D.h"
#include "../../UI/Panels/Console.h"
#include "../../UI/Widgets/HSlider.h"
#include "../../UI/VertexPanels/Envelope2D.h"
#include "../../UI/VertexPanels/Envelope3D.h"
#include "../../Updating/DynamicDetailUpdater.h"
#include "../../Updating/VisualDspUpdater.h"

namespace {

namespace Trace = OriginalSurfaceInteractionTrace;
namespace Original = OriginalSurfaceAuthoring;

// Read the actual console state, using the existing test-only private-member
// observation pattern. The producer neither replaces nor writes the console.
template<class Tag, typename Tag::Type Member>
struct PrivateRead {
    friend typename Tag::Type member(Tag) { return Member; }
};

struct ConsoleStateMember {
    using Type = ConsoleState Console::*;
    friend Type member(ConsoleStateMember);
};

template struct PrivateRead<ConsoleStateMember, &Console::consoleState>;

juce::var rectangle(juce::Rectangle<float> value) {
    return juce::Array<juce::var> { value.getX(), value.getY(), value.getWidth(), value.getHeight() };
}

juce::var colour(const Color& value) {
    juce::Array<juce::var> result;
    for (const float channel : value.v) {
        result.add(double(channel));
    }
    return result;
}

juce::var commands(const std::vector<Original::Command>& source) {
    juce::Array<juce::var> result;
    for (const auto& command : source) {
        juce::Array<juce::var> positions;
        for (const auto position : command.positions) {
            positions.add(Trace::point(position));
        }
        result.add(Trace::object({ { "kind", int(command.kind) }, { "scale", command.scale },
                { "lineSmoothing", command.lineSmoothing }, { "width", double(command.width) },
                { "pointSize", double(command.pointSize) }, { "first", colour(command.first) },
                { "last", colour(command.last) }, { "positions", positions },
                { "textureRole", command.textureRole }, { "target", rectangle(command.target) },
                { "source", rectangle(command.source) } }));
    }
    return result;
}

juce::var morph(const MorphPosition& source) {
    juce::Array<juce::var> result;
    for (const int axis : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        result.add(juce::Array<juce::var> { source[axis].getCurrentValue(),
                source[axis].getTargetValue(), source.depthAt(axis) });
    }
    return result;
}

juce::var copies() {
    const auto value = MeshOperationDiagnostics::counts();
    return juce::Array<juce::var> { juce::int64(value.vertexCopies), juce::int64(value.ownerEntriesCopied),
            juce::int64(value.deepMeshCopies), juce::int64(value.jsonWrites), juce::int64(value.xmlWrites) };
}

juce::String address(const void* value) {
    return juce::String::toHexString(juce::int64(reinterpret_cast<std::uintptr_t>(value)));
}

class Observation final : public InteractorListener {
public:
    Observation(Original::Fixture& host, bool capability, std::array<Original::Updates, 2>& work,
                bool interior = false, const char* caseName = nullptr, const char* casePrefix = nullptr,
                const Original::Identities* retainedIdentities = nullptr,
                Original::Identities* growingIdentities = nullptr) :
            host       (host)
        ,   capability (capability)
        ,   interior   (interior)
        ,   caseName   (caseName)
        ,   casePrefix (casePrefix)
        ,   retainedIdentities (retainedIdentities)
        ,   growingIdentities (growingIdentities)
        ,   main       (host.repo.get<MainPanel>("MainPanel"))
        ,   surface    (host.repo.get<Envelope3D>("Envelope3D"))
        ,   input2D    (host.repo.get<EnvelopeInter2D>("EnvelopeInter2D"))
        ,   input      (host.repo.get<EnvelopeInter3D>("EnvelopeInter3D"))
        ,   grid       (host.repo.get<E3Rasterizer>("E3Rasterizer"))
        ,   inspector  (host.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel"))
        ,   watch      (host.repo.get<EditWatcher>("EditWatcher"))
        ,   inputWork  (work[0])
        ,   gridWork   (work[1]) {
        oldRenderer = surface.getPanelRenderer();
        surface.setPanelRenderer(&recorder);
        resources = std::make_unique<Original::Resources>(surface, recorder);
        input.addListener(this);
        input.Updateable::addListener(&inputWork);
        grid.addListener(&gridWork);
    }

    ~Observation() override {
        input.removeListener(this);
        surface.setPanelRenderer(oldRenderer);
    }

    void selectionChanged(Mesh*, const std::vector<VertexFrame>& targets) override { callback("selection", targets); }
    void focusGained(Interactor*) override { callback("focus", input.getSelectedMovingVerts()); }

    void drain() {
        if (replayAction != nullptr) {
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            replayAction->handleUpdateNowIfNeeded();
        }
        input2D.AsyncUIUpdater::handleUpdateNowIfNeeded();
        input.AsyncUIUpdater::handleUpdateNowIfNeeded();
        inspector.handleUpdateNowIfNeeded();
        watch.handleUpdateNowIfNeeded();
        host.settle();
    }

    void captureReplayAction() {
        juce::Array<const juce::UndoableAction*> actions;
        watch.getUndoManager().getActionsInCurrentTransaction(actions);
        for (const auto* action : actions) {
            if (const auto* responsive = dynamic_cast<const ResponsiveUndoableAction*>(action)) {
                replayAction = const_cast<ResponsiveUndoableAction*>(responsive);
                break;
            }
        }
    }

    template<class Operation>
    void step(const char* phase, const char* event, Operation operation, const juce::MouseEvent* pointer = nullptr) {
        juce::String attemptedPhase(phase);
        write(attemptedPhase, "entered-not-completed");
        try {
            operation();
            record(juce::String(phase) + "-return", event, pointer);
            attemptedPhase += "-ui";
            write(attemptedPhase, "entered-not-completed");
            drain();
            record(juce::String(phase) + "-ui", "drained-ui", pointer);
        } catch (...) {
            write(attemptedPhase, "failed-threw");
            throw;
        }
    }

    void record(const juce::String& phase, const char* event, const juce::MouseEvent* pointer = nullptr) {
        write(phase, "entered-paint-and-observation");
        const auto eventCopies = copies();
        const auto eventWork = work();
        recorder.commands.clear();
        {
            const juce::ScopedLock audio(host.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
            const juce::ScopedLock calculation(host.repo.get<VisualDsp>("VisualDsp").getCalculationLock());
            const GuideCurveProvider::ScopedAccess access(&host.repo.get<GuideCurveRuntime>("GuideCurveRuntime"));
            surface.render();
        }
        const auto paintedCopies = copies();
        const auto paintedWork = work();
        auto* mesh = input.getMesh();
        REQUIRE(mesh != nullptr);
        const Original::Identities currentIds(*mesh);
        const auto& ids = observedIdentities(*mesh, currentIds);
        const auto bounds = surface.getViewportBounds();
        const auto zoom = surface.getZoomPanel()->rect;
        auto& settings = host.repo.get<Settings>("Settings");
        auto* props = host.library.getCurrentEnvProps(input2D.layerType);
        REQUIRE(props != nullptr);
        juce::Array<juce::var> pairs;
        for (const auto& pair : input.getInterceptPairs()) {
            pairs.add(Trace::object({ { "position", Trace::point({ pair.x, pair.y }) },
                    { "cube", ids.cube(pair.parent) }, { "pole", pair.pole }, { "wrapped", pair.isWrapped } }));
        }
        juce::Array<juce::var> depth;
        for (const auto& vertex : input.depthVerts) {
            depth.add(Trace::object({ { "position", Trace::point({ vertex.x, vertex.y }) },
                    { "vertex", ids.vertex(vertex.vert) }, { "alpha", double(vertex.alpha) } }));
        }
        juce::Array<juce::var> hidden;
        for (const int dimension : input.dims.hidden) {
            hidden.add(dimension);
        }
        const auto& console = (host.repo.get<Console>("Console").*member(ConsoleStateMember {})).snapshot();
        phases.add(Trace::object({ { "phase", phase }, { "event", event },
                { "explicitInputPerformUpdateApplied", interventionApplied },
                { "pixel", pointer != nullptr ? Trace::point({ float(pointer->x), float(pointer->y) }) : juce::var() },
                { "buttons", pointer != nullptr ? pointer->mods.getRawFlags() : 0 },
                { "primary", settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis) },
                { "realtime", settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) },
                { "currentEnvGroup", settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup) },
                { "tool", settings.getGlobalSettingValue(AppSettings::Tool) },
                { "selectWithRight", settings.getGlobalSettingValue(AppSettings::SelectWithRight) },
                { "snap", settings.getGlobalSettingValue(AppSettings::SnapMode) },
                { "collisionDetection", settings.getGlobalSettingValue(AppSettings::CollisionDetection) },
                { "links", juce::Array<juce::var> { settings.getGlobalSettingValue(AppSettings::LinkYellow),
                        settings.getGlobalSettingValue(AppSettings::LinkRed), settings.getGlobalSettingValue(AppSettings::LinkBlue) } },
                { "meshGroup", input2D.layerType }, { "selectedListGroup", input.layerType },
                { "meshLayer", host.library.getCurrentIndex(input2D.layerType) },
                { "meshIdentity", address(mesh) },
                { "meshIsGroupCurrent", mesh == host.library.getCurrentMesh(input2D.layerType) },
                { "selectedListIdentity", address(&input.getSelected()) },
                { "selectedListIsVolume", &input.getSelected() == &host.library.getSelectedByType(LayerGroups::GroupVolume) },
                { "propsActive", props->active }, { "input3DActive", input.isCurrentMeshActive() },
                { "mainBounds", rectangle(main.getBounds().toFloat()) },
                { "viewport", juce::Array<juce::var> { bounds.width, bounds.height, bounds.paddingLeft,
                        bounds.paddingRight, bounds.verticalPadding } },
                { "zoom", juce::Array<juce::var> { zoom.x, zoom.y, zoom.w, zoom.h } },
                { "dimensions", juce::Array<juce::var> { input.dims.x, input.dims.y } }, { "hidden", hidden },
                { "ownerMorph", morph(input.getMorphPosition()) },
                { "adjustedMorph", morph((input.*Original::InteractionAccess::morph())(true)) },
                { "mesh", Trace::mesh(*mesh, ids) }, { "surface", Trace::interaction(input, ids) },
                { "pairs", pairs }, { "depthVertices", depth },
                { "opposite", input.getOppositeInteractor() != nullptr
                        ? juce::var(address(input.getOppositeInteractor())) : juce::var() },
                { "callbacks", callbacks }, { "inspector", Trace::inspector(inspector, input) },
                { "inspectorOwnerIdentity", address(inspector.getCurrentInteractor()) },
                { "detailReduced", input.isDetailReduced() }, { "gridIncrement", grid.getIncrement() },
                { "rawPublication", raw(ids) }, { "gridProduct", gridProduct() },
                { "commands", commands(recorder.commands) },
                { "copiesAtEventReturn", eventCopies }, { "copiesAfterPaint", paintedCopies },
                { "hooksAtEventReturn", eventWork }, { "hooksAfterPaint", paintedWork },
                { "guidePreparations", juce::int64(host.repo.get<GuideCurveRuntime>("GuideCurveRuntime").preparationCount()) },
                { "guideWaveformPreparations", juce::int64(host.repo.get<GuideCurveRuntime>("GuideCurveRuntime").waveformPreparationCount()) },
                { "didMeshChange", bool(input.state.flags[PanelState::DidMeshChange]) },
                { "didIncrementalMeshChange", bool(input.state.flags[PanelState::DidIncrementalMeshChange]) },
                { "firstMove", bool(input.state.mouseFlags[PanelState::FirstMove]) },
                { "history", history() }, { "console", Trace::object({ { "text", console.text },
                        { "keys", console.keys }, { "priority", console.priority }, { "opacity", console.opacity } }) } }));
        write({}, "checkpoint-complete");
        std::cout << "OriginalEnvelopeInput " << name() << " " << phase << " pairs=" << pairs.size()
                  << " selected=" << input.getSelected().size() << " commands=" << recorder.commands.size() << '\n';
    }

    void write(const juce::String& attemptedPhase, const char* status) const {
        const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_ENVELOPE_INPUT_EVIDENCE_DIR", {});
        if (output.isEmpty()) {
            return;
        }
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        if (juce::SystemStats::getEnvironmentVariable("CYCLE_ENVELOPE_INPUT_CHECKPOINTS_ONLY", {}) == "1"
                && juce::String(status).startsWith("entered-")) {
            const auto progress = Trace::object({ { "schema", "OriginalEnvelopeSurfaceInputProgress.v1" },
                    { "attemptedPhase", attemptedPhase }, { "status", status },
                    { "lastCompletedPhase", phases.isEmpty() ? juce::var() : phases.getLast()["phase"] } });
            REQUIRE(directory.getChildFile(name() + ".progress.json").replaceWithText(juce::JSON::toString(progress)));
            return;
        }
        const auto value = Trace::object({ { "schema", "OriginalEnvelopeSurfaceInput.v1" },
                { "mode", capability ? "explicit-input-capability" : "normal-public-lifecycle" },
                { "intervention", capability ? "EnvelopeInter3D::performUpdate(Update) exactly once after baseline" : "none" },
                { "explicitInputPerformUpdateApplied", interventionApplied },
                { "prefix", casePrefix != nullptr ? casePrefix : "OriginalSurface Fixture Cello Time/Time host; actual 1920x1016 Main; Pitch then Volume callbacks; actual enable if needed; Main setPrimaryDimension(Red,true); RT off; no E3 input cache reset" },
                { "status", status }, { "attemptedPhase", attemptedPhase },
                { "hookOrder", juce::Array<juce::var> { "TimeRasterizer", "SpectRasterizer", "PhaseRasterizer",
                        "TimeProcessor", "EnvelopeProcessor", "FFTProcessor", "FXProcessor",
                        "EnvelopeInter3D Updateable::update", "E3Rasterizer Updateable::update" } },
                { "target", target }, { "outcome", outcome }, { "phases", phases } });
        REQUIRE(directory.getChildFile(name() + ".input.json").replaceWithText(juce::JSON::toString(value)));
    }

    juce::String name() const {
        if (caseName != nullptr) {
            return caseName;
        }
        if (interior) {
            return "volume-red-normal-interior-rt0";
        }
        return capability ? "volume-red-explicit-capability-rt0" : "volume-red-normal-rt0";
    }

    Original::Fixture& host;
    const bool capability;
    const bool interior;
    const char* const caseName;
    const char* const casePrefix;
    const Original::Identities* const retainedIdentities;
    Original::Identities* const growingIdentities;
    MainPanel& main;
    Envelope3D& surface;
    EnvelopeInter2D& input2D;
    EnvelopeInter3D& input;
    E3Rasterizer& grid;
    VertexPropertiesPanel& inspector;
    EditWatcher& watch;
    bool interventionApplied {};
    juce::var target;
    juce::var outcome;

private:
    const Original::Identities& observedIdentities(Mesh& mesh, const Original::Identities& currentIds) {
        if (growingIdentities != nullptr) {
            growingIdentities->append(mesh);
            return *growingIdentities;
        }
        return retainedIdentities != nullptr ? *retainedIdentities : currentIds;
    }

    void callback(const char* kind, const std::vector<VertexFrame>& targets) {
        auto* mesh = input.getMesh();
        REQUIRE(mesh != nullptr);
        const Original::Identities currentIds(*mesh);
        const auto& ids = observedIdentities(*mesh, currentIds);
        callbacks.add(Trace::object({ { "kind", kind },
                { "inspectorOwnsE3", inspector.getCurrentInteractor() == &input },
                { "selected", Trace::selected(input.getSelected(), ids) }, { "frames", Trace::frames(targets, ids) } }));
    }

    juce::var work() const {
        juce::Array<juce::var> result;
        for (const auto& stage : host.work) {
            result.add(juce::Array<juce::var> { juce::int64(stage.updates),
                    juce::int64(stage.reductions), juce::int64(stage.restores) });
        }
        for (const auto* stage : { &inputWork, &gridWork }) {
            result.add(juce::Array<juce::var> { juce::int64(stage->updates),
                    juce::int64(stage->reductions), juce::int64(stage->restores) });
        }
        return result;
    }

    juce::var history() const {
        juce::Array<const juce::UndoableAction*> actions;
        watch.getUndoManager().getActionsInCurrentTransaction(actions);
        return Trace::object({ { "dirty", watch.getHaveEdited() },
                { "canUndo", watch.getUndoManager().canUndo() }, { "canRedo", watch.getUndoManager().canRedo() },
                { "undoDescription", watch.getUndoManager().getUndoDescription() },
                { "redoDescription", watch.getUndoManager().getRedoDescription() },
                { "currentActions", actions.size() }, { "responsiveActionObserved", replayAction != nullptr } });
    }

    juce::var raw(const Original::Identities& ids) {
        const auto value = input.rasterizerSnapshot();
        juce::Array<juce::var> intercepts;
        for (const auto& intercept : value.intercepts()) {
            intercepts.add(Trace::object({ { "x", double(intercept.x) }, { "y", double(intercept.y) },
                    { "sharpness", double(intercept.shp) }, { "cube", ids.cube(intercept.cube) } }));
        }
        return Trace::object({ { "opaquePublicationIdentity", address(&value.intercepts()) },
                { "sampleable", value.isSampleable() }, { "wraps", value.wrapsVertices() },
                { "zeroIndex", value.zeroIndex() }, { "oneIndex", value.oneIndex() },
                { "padding", value.paddingSize() }, { "intercepts", intercepts },
                { "x", Trace::buffer(value.waveX()) }, { "y", Trace::buffer(value.waveY()) } });
    }

    juce::var gridProduct() {
        const juce::ScopedLock lock(grid.getArrayLock());
        const auto values = grid.getArray();
        const juce::MemoryBlock bytes(values.get(), std::size_t(values.size()) * sizeof(float));
        juce::Array<juce::var> columns;
        int offset = 0;
        for (const auto& column : grid.getColumns()) {
            columns.add(Trace::object({ { "offset", offset }, { "samples", column.size() },
                    { "x", column.x }, { "key", int(column.midiKey) }, { "latency", column.latency },
                    { "averagePower", column.averagePower } }));
            offset += column.size();
        }
        return Trace::object({ { "opaqueStorageIdentity", address(values.get()) }, { "samples", values.size() },
                { "columns", columns }, { "nativeFloat32", bytes.toBase64Encoding() },
                { "bytesSha256", juce::SHA256(bytes).toHexString() } });
    }

    Original::Recorder recorder;
    PanelRenderer* oldRenderer {};
    std::unique_ptr<Original::Resources> resources;
    Original::Updates& inputWork;
    Original::Updates& gridWork;
    ResponsiveUndoableAction* replayAction {};
    juce::Array<juce::var> callbacks;
    juce::Array<juce::var> phases;
};

void configureVolume(Original::Fixture& host, int storageGroup = LayerGroups::GroupVolume) {
    auto& main = host.repo.get<MainPanel>("MainPanel");
    auto& curve = host.repo.get<Envelope2D>("Envelope2D");
    auto& input2D = host.repo.get<EnvelopeInter2D>("EnvelopeInter2D");
    auto& input3D = host.repo.get<EnvelopeInter3D>("EnvelopeInter3D");
    host.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) = 0;
    {
        const juce::ScopedValueSetter<bool> force(main.getForceResizeFlag(), true);
        main.setSize(1920, 1016);
    }
    const auto drain = [&] {
        input2D.AsyncUIUpdater::handleUpdateNowIfNeeded();
        input3D.AsyncUIUpdater::handleUpdateNowIfNeeded();
        host.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel").handleUpdateNowIfNeeded();
        host.settle();
    };
    for (const int target : { CycleTour::TargPitch, CycleTour::TargVol }) {
        auto* button = dynamic_cast<juce::Button*>(curve.getComponent(target));
        REQUIRE(button != nullptr);
        input2D.buttonClicked(button);
        drain();
    }
    REQUIRE(input2D.layerType == LayerGroups::GroupVolume);
    REQUIRE(input3D.layerType == LayerGroups::GroupVolume);
    if (!input2D.isCurrentMeshActive()) {
        input2D.triggerButton(CycleTour::IdBttnEnable);
        drain();
    }
    main.setPrimaryDimension(Vertex::Red, true);
    drain();
    if (storageGroup != LayerGroups::GroupVolume) {
        REQUIRE((storageGroup == LayerGroups::GroupPitch || storageGroup == LayerGroups::GroupScratch));
        const int target = storageGroup == LayerGroups::GroupPitch ? CycleTour::TargPitch : CycleTour::TargScratch;
        auto* button = dynamic_cast<juce::Button*>(curve.getComponent(target));
        REQUIRE(button != nullptr);
        input2D.buttonClicked(button);
        drain();
        REQUIRE(input2D.layerType == storageGroup);
        REQUIRE(input3D.layerType == LayerGroups::GroupVolume);
    }
    host.repo.get<EditWatcher>("EditWatcher").reset();
    for (auto& stage : host.work) {
        stage = {};
    }
    MeshOperationDiagnostics::reset();
}

void observeInput(bool capability, bool interior = false) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    // Updateable has no removeListener; counters must outlive host teardown.
    std::array<Original::Updates, 2> work;
    Original::Fixture host("Cello", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    Observation evidence(host, capability, work, interior);
    evidence.record("normal-public-baseline", "baseline");
    if (capability) {
        evidence.step("explicit-input-perform-update", "explicit-intervention", [&] {
            evidence.input.performUpdate(Update);
            evidence.interventionApplied = true;
        });
    }
    auto& surface = evidence.surface;
    const auto bounds = surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    REQUIRE(plot.getWidth() > 48);
    REQUIRE(plot.getHeight() > 32);
    auto pixel = plot.getCentre();
    const char* choice = "plot-centre-no-visible-low-pole";
    const auto zoom = surface.getZoomPanel()->rect;
    const float phaseMinimum = zoom.y + 0.05f * zoom.h;
    const float phaseMaximum = zoom.y + 0.95f * zoom.h;
    int pairIndex = -1;
    bool foundInterior = false;
    for (const auto& pair : evidence.input.getInterceptPairs()) {
        ++pairIndex;
        if (interior && !(pair.y > phaseMinimum && pair.y < phaseMaximum)) {
            continue;
        }
        const juce::Point<int> candidate(juce::roundToInt(surface.sx(pair.x)), juce::roundToInt(surface.sy(pair.y)));
        if (!pair.pole && plot.contains(candidate)) {
            pixel = candidate;
            choice = interior ? "first-visible-existing-low-pole-interior-phase"
                    : "first-visible-existing-low-pole";
            foundInterior = interior;
            break;
        }
    }
    if (interior && !foundInterior) {
        evidence.target = Trace::object({ { "choice", "no-visible-existing-low-pole-interior-phase" },
                { "phaseMinimumExclusive", phaseMinimum }, { "phaseMaximumExclusive", phaseMaximum } });
        evidence.outcome = Trace::object({ { "interiorTargetAvailable", false } });
        evidence.write({}, "no-visible-interior-target");
        std::cout << "OriginalEnvelopeInput " << evidence.name() << " no visible interior target\n";
        return;
    }
    const auto world = [&](juce::Point<int> value) {
        return Vertex2(surface.invertScaleX(value.x), surface.invertScaleY(value.y));
    };
    const int inwardX = pixel.x <= plot.getCentreX() ? 1 : -1;
    const int inwardY = pixel.y <= plot.getCentreY() ? 1 : -1;
    evidence.target = Trace::object({ { "choice", choice }, { "pixel", Trace::point({ float(pixel.x), float(pixel.y) }) },
            { "world", Trace::point(world(pixel)) }, { "movePixels", juce::Array<juce::var> {
                    Trace::point({ float(pixel.x + 12 * inwardX), float(pixel.y + 8 * inwardY) }),
                    Trace::point({ float(pixel.x + 24 * inwardX), float(pixel.y + 16 * inwardY) }) } } });
    if (interior) {
        evidence.target.getDynamicObject()->setProperty("pairIndex", pairIndex);
        evidence.target.getDynamicObject()->setProperty("phaseMinimumExclusive", phaseMinimum);
        evidence.target.getDynamicObject()->setProperty("phaseMaximumExclusive", phaseMaximum);
    }
    const auto before = Trace::meshValues(*evidence.input.getMesh());
    const auto hover = host.pointer(evidence.input, world(pixel), 0);
    evidence.step("hover", "mouseMove", [&] { evidence.input.mouseMove(hover); }, &hover);
    const int left = juce::ModifierKeys::leftButtonModifier;
    const auto down = host.pointer(evidence.input, world(pixel), left);
    evidence.step("down", "mouseDown", [&] { evidence.input.mouseDown(down); }, &down);
    for (int update = 1; update <= 2; ++update) {
        const auto move = host.pointer(evidence.input,
                world(pixel.translated(12 * inwardX * update, 8 * inwardY * update)), left);
        const auto phase = juce::String("move") + juce::String(update);
        evidence.step(phase.toRawUTF8(), "mouseDrag", [&] { evidence.input.mouseDrag(move); }, &move);
    }
    const auto up = host.pointer(evidence.input, world(pixel.translated(24 * inwardX, 16 * inwardY)), 0);
    evidence.step("up", "mouseUp", [&] {
        evidence.input.mouseUp(up);
        evidence.captureReplayAction();
    }, &up);
    const auto authored = Trace::meshValues(*evidence.input.getMesh());
    evidence.outcome = Trace::object({ { "gestureMeshChanged", authored != before },
            { "undoAvailableAfterRelease", evidence.watch.getUndoManager().canUndo() } });
    evidence.step("undo", "EditWatcher::undo", [&] { evidence.watch.undo(); });
    evidence.outcome.getDynamicObject()->setProperty("meshMatchesBaselineAfterUndo",
            Trace::meshValues(*evidence.input.getMesh()) == before);
    evidence.step("redo", "EditWatcher::redo", [&] { evidence.watch.redo(); });
    evidence.outcome.getDynamicObject()->setProperty("meshMatchesAuthoredAfterRedo",
            Trace::meshValues(*evidence.input.getMesh()) == authored);
    evidence.write({}, "sequence-complete");
    std::cout << "OriginalEnvelopeInput " << evidence.name() << " finalMeshChanged="
              << (Trace::meshValues(*evidence.input.getMesh()) != before) << '\n';
}

void observeViewInput(bool middle) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    // Updateable has no removeListener; counters must outlive host teardown.
    std::array<Original::Updates, 2> work;
    Original::Fixture host("Cello", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    Observation evidence(host, false, work, false,
            middle ? "volume-red-normal-middle-rt0" : "volume-red-normal-click-rt0");
    evidence.record("normal-public-baseline", "baseline");
    auto& surface = evidence.surface;
    const auto bounds = surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    REQUIRE(plot.getWidth() > 48);
    REQUIRE(plot.getHeight() > 32);
    juce::Point<int> pixel(plot.getX() + juce::roundToInt(0.37f * float(plot.getWidth())),
                           plot.getY() + juce::roundToInt(0.62f * float(plot.getHeight())));
    const char* choice = middle ? "noncentral-physical-middle-37x62" : "noncentral-no-visible-low-pole";
    if (!middle) {
        for (const auto& pair : evidence.input.getInterceptPairs()) {
            const juce::Point<int> candidate(juce::roundToInt(surface.sx(pair.x)), juce::roundToInt(surface.sy(pair.y)));
            if (!pair.pole && plot.contains(candidate)) {
                pixel = candidate;
                choice = "first-visible-existing-low-pole-click-only";
                break;
            }
        }
    }
    const auto pointer = [&](juce::Point<int> physical, int flags) {
        // Re-read current zoom for every submission, then retain its exact local pixel.
        const Vertex2 world(surface.invertScaleX(physical.x), surface.invertScaleY(physical.y));
        return host.pointer(evidence.input, world, flags).withNewPosition(physical.toFloat());
    };
    const auto before = Trace::meshValues(*evidence.input.getMesh());
    const auto beforeZoom = surface.getZoomPanel()->rect;
    juce::Array<juce::var> movePixels;
    if (middle) {
        for (const int offset : { 8, 16 }) {
            movePixels.add(Trace::point({ float(pixel.x), float(pixel.y - offset) }));
        }
    }
    evidence.target = Trace::object({ { "choice", choice },
            { "pixel", Trace::point({ float(pixel.x), float(pixel.y) }) }, { "movePixels", movePixels } });
    const auto hover = pointer(pixel, 0);
    evidence.step("hover", "mouseMove", [&] { evidence.input.mouseMove(hover); }, &hover);
    const int button = middle ? juce::ModifierKeys::middleButtonModifier : juce::ModifierKeys::leftButtonModifier;
    const auto down = pointer(pixel, button);
    evidence.step("down", "mouseDown", [&] { evidence.input.mouseDown(down); }, &down);
    if (middle) {
        for (int update = 1; update <= 2; ++update) {
            const auto move = pointer(pixel.translated(0, -8 * update), button);
            const auto phase = juce::String("move") + juce::String(update);
            evidence.step(phase.toRawUTF8(), "mouseDrag", [&] { evidence.input.mouseDrag(move); }, &move);
        }
    }
    const auto up = pointer(middle ? pixel.translated(0, -16) : pixel, 0);
    evidence.step("up", "mouseUp", [&] {
        evidence.input.mouseUp(up);
        evidence.captureReplayAction();
    }, &up);
    const auto released = Trace::meshValues(*evidence.input.getMesh());
    const auto releasedZoom = surface.getZoomPanel()->rect;
    evidence.outcome = Trace::object({ { "gestureMeshChanged", released != before },
            { "zoomChanged", !(releasedZoom == beforeZoom) },
            { "inspectorOwnsE3AfterRelease", evidence.inspector.getCurrentInteractor() == &evidence.input },
            { "undoAvailableAfterRelease", evidence.watch.getUndoManager().canUndo() },
            { "redoAvailableAfterRelease", evidence.watch.getUndoManager().canRedo() } });
    if (middle) {
        evidence.step("undo", "EditWatcher::undo", [&] { evidence.watch.undo(); });
        evidence.outcome.getDynamicObject()->setProperty("meshMatchesBaselineAfterUndo",
                Trace::meshValues(*evidence.input.getMesh()) == before);
        evidence.outcome.getDynamicObject()->setProperty("zoomMatchesReleasedAfterUndo",
                surface.getZoomPanel()->rect == releasedZoom);
        evidence.step("redo", "EditWatcher::redo", [&] { evidence.watch.redo(); });
        evidence.outcome.getDynamicObject()->setProperty("meshMatchesReleasedAfterRedo",
                Trace::meshValues(*evidence.input.getMesh()) == released);
        evidence.outcome.getDynamicObject()->setProperty("zoomMatchesReleasedAfterRedo",
                surface.getZoomPanel()->rect == releasedZoom);
    }
    evidence.write({}, "sequence-complete");
}

}

namespace {

void observeInspectorAmp(bool realtime) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    std::array<Original::Updates, 2> work;
    Original::Fixture host("Cello", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    Observation evidence(host, false, work, false,
            realtime ? "volume-red-normal-inspector-amp-rt1" : "volume-red-normal-inspector-amp-rt0");
    auto* mesh = dynamic_cast<EnvelopeMesh*>(evidence.input.getMesh());
    REQUIRE(mesh != nullptr);
    auto* amp = dynamic_cast<juce::Slider*>(evidence.inspector.getComponent(CycleTour::TargAmpSlider));
    REQUIRE(amp != nullptr);
    const auto vertices = mesh->getVerts();
    const auto cubes = mesh->getCubes();
    const auto baseline = Trace::meshValues(*mesh);
    juce::Array<juce::var> authorityPhases;
    juce::Array<juce::var> values;
    evidence.outcome = Trace::object({ { "requestedRealtime", realtime }, { "dimension", int(Vertex::Amp) },
            { "prefixRealtime", 0 }, { "vertexDragAdmissionClaim", false },
            { "gridHookQualification", "Updateable hooks do not count direct E3Rasterizer::performUpdate calls" } });
    const auto authority = [&](const juce::String& phase, bool valuePhase, double requested) {
        const Original::Identities ids(*mesh);
        juce::Array<juce::var> loop;
        juce::Array<juce::var> sustain;
        for (auto* cube : mesh->getCubes()) {
            if (mesh->loopCubes.count(cube) != 0) {
                loop.add(ids.cube(cube));
            }
            if (mesh->sustainCubes.count(cube) != 0) {
                sustain.add(ids.cube(cube));
            }
        }
        auto* rasterizer = evidence.input2D.getEnvRasterizer();
        REQUIRE(rasterizer != nullptr);
        int loopIndex = -1;
        int sustainIndex = -1;
        rasterizer->getIndices(loopIndex, sustainIndex);
        const auto direction = EnvelopeMarkerEditing::implicitDirection(*mesh, evidence.input2D.getSelected(),
                evidence.input2D.state.currentVertex, evidence.input2D.state.currentCube);
        auto& updater = host.repo.get<VisualDspUpdater>("VisualDspUpdater");
        juce::Array<juce::var> stageDetail;
        for (auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                             updater.getFFTProcessor(), updater.getFXProcessor() }) {
            auto* detail = dynamic_cast<const DynamicDetailUpdateable*>(stage);
            REQUIRE(detail != nullptr);
            stageDetail.add(detail->isDetailReduced());
        }
        authorityPhases.add(Trace::object({ { "phase", phase }, { "valuePhase", valuePhase },
                { "requested", requested }, { "displayed", amp->getValue() },
                { "displayAccepted", valuePhase && amp->getValue() == requested },
                { "inspectorOwnsE3", evidence.inspector.getCurrentInteractor() == &evidence.input },
                { "inspectorOwnsE2", evidence.inspector.getCurrentInteractor() == &evidence.input2D },
                { "e2Current", Trace::interaction(evidence.input2D, ids) },
                { "e2MeshIsObservedMesh", evidence.input2D.getMesh() == mesh },
                { "e2CurrentVertexPresent", evidence.input2D.state.currentVertex != nullptr },
                { "e2CurrentCubePresent", evidence.input2D.state.currentCube != nullptr },
                { "e3Source", evidence.input.getUpdateSource() }, { "e2Source", evidence.input2D.getUpdateSource() },
                { "e3Active", evidence.input.isCurrentMeshActive() },
                { "e2Active", evidence.input2D.isCurrentMeshActive() },
                { "e3DetailReduced", evidence.input.isDetailReduced() },
                { "e2DetailReduced", evidence.input2D.isDetailReduced() },
                { "stageDetailReducedTimeEnvFftFx", stageDetail },
                { "curveMeshIsObservedMesh", rasterizer->getEnvMesh() == mesh },
                { "curveLoopIndex", loopIndex }, { "curveSustainIndex", sustainIndex },
                { "loopCubes", loop }, { "sustainCubes", sustain },
                { "implicitFromLoop", direction.movingLoop }, { "implicitFromSustain", direction.movingSustain },
                { "implicitSynchronize", direction.synchronize } }));
        evidence.outcome.getDynamicObject()->setProperty("authorityPhases", authorityPhases);
    };
    const auto step = [&](const char* phase, const char* event, const auto& operation,
                          const juce::MouseEvent* pointer = nullptr, bool valuePhase = false, double requested = 0) {
        evidence.step(phase, event, [&] {
            operation();
            authority(juce::String(phase) + "-return", valuePhase, requested);
        }, pointer);
        authority(juce::String(phase) + "-ui", valuePhase, requested);
        evidence.write({}, "inspector-checkpoint-complete");
    };
    authority("normal-public-baseline", false, 0);
    evidence.record("normal-public-baseline", "baseline");
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    std::optional<juce::Point<int>> pixel;
    for (const auto& pair : evidence.input.getInterceptPairs()) {
        const juce::Point<int> candidate(juce::roundToInt(evidence.surface.sx(pair.x)),
                                         juce::roundToInt(evidence.surface.sy(pair.y)));
        if (!pair.pole && plot.contains(candidate)) {
            pixel = candidate;
            break;
        }
    }
    REQUIRE(pixel.has_value());
    evidence.target = Trace::object({ { "choice", "first-visible-existing-low-pole-click-then-inspector-amp" },
            { "pixel", Trace::point({ float(pixel->x), float(pixel->y) }) } });
    const auto pointer = [&](int flags) {
        const Vertex2 world(evidence.surface.invertScaleX(pixel->x), evidence.surface.invertScaleY(pixel->y));
        return host.pointer(evidence.input, world, flags).withNewPosition(pixel->toFloat());
    };
    const auto hover = pointer(0);
    step("hover", "mouseMove", [&] { evidence.input.mouseMove(hover); }, &hover);
    auto* selected = evidence.input.state.currentVertex;
    REQUIRE(selected != nullptr);
    const auto down = pointer(juce::ModifierKeys::leftButtonModifier);
    step("down", "mouseDown", [&] { evidence.input.mouseDown(down); }, &down);
    const auto up = pointer(0);
    step("up", "mouseUp", [&] { evidence.input.mouseUp(up); }, &up);
    REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
    REQUIRE(evidence.input.getSelected() == std::vector<Vertex*> { selected });
    REQUIRE_FALSE(evidence.input.getSelectedMovingVerts().empty());
    REQUIRE(amp->isEnabled());
    REQUIRE(Trace::meshValues(*mesh) == baseline);
    REQUIRE_FALSE(evidence.watch.getUndoManager().canUndo());
    if (realtime) {
        step("enable-realtime", "Settings::UpdateGfxRealtime=1", [&] {
            host.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
        });
    }
    REQUIRE(host.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) == int(realtime));
    const double initial = amp->getValue();
    const double direction = initial < 0.5 ? 1 : -1;
    const std::array<double, 2> requests { initial + direction * 0.125, initial + direction * 0.25 };
    evidence.target.getDynamicObject()->setProperty("initialAmp", initial);
    evidence.target.getDynamicObject()->setProperty("requestedAmps", juce::Array<juce::var> { requests[0], requests[1] });
    step("amp-down", "VertexPropertiesPanel::sliderDragStarted", [&] { evidence.inspector.sliderDragStarted(amp); });
    int accepted = 0;
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const double requested = requests[index];
        REQUIRE(requested > amp->getMinimum());
        REQUIRE(requested < amp->getMaximum());
        const double previous = amp->getValue();
        const auto beforeValue = Trace::meshValues(*mesh);
        bool returnedAccepted = false;
        bool returnedRestored = false;
        bool returnMeshChanged = false;
        const auto phase = juce::String("amp-value") + juce::String(int(index + 1));
        step(phase.toRawUTF8(), "Slider::setValue(sendNotificationSync)", [&] {
            amp->setValue(requested, juce::sendNotificationSync);
            returnedAccepted = amp->getValue() == requested;
            returnedRestored = amp->getValue() == previous;
            returnMeshChanged = Trace::meshValues(*mesh) != beforeValue;
        }, nullptr, true, requested);
        accepted += int(returnedAccepted);
        values.add(Trace::object({ { "requested", requested }, { "previousDisplayed", previous },
                { "returnedAccepted", returnedAccepted }, { "returnedRestored", returnedRestored },
                { "meshChangedAtReturn", returnMeshChanged },
                { "meshChangedAfterDrain", Trace::meshValues(*mesh) != beforeValue } }));
        evidence.outcome.getDynamicObject()->setProperty("values", values);
        evidence.write({}, "inspector-value-classified");
        REQUIRE((returnedAccepted || returnedRestored));
        REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
        REQUIRE(evidence.input.getSelected() == std::vector<Vertex*> { selected });
        REQUIRE(mesh->getVerts() == vertices);
        REQUIRE(mesh->getCubes() == cubes);
    }
    step("amp-up", "VertexPropertiesPanel::sliderDragEnded", [&] {
        evidence.inspector.sliderDragEnded(amp);
        evidence.captureReplayAction();
    });
    const auto released = Trace::meshValues(*mesh);
    const bool undoAvailable = evidence.watch.getUndoManager().canUndo();
    auto* outcome = evidence.outcome.getDynamicObject();
    outcome->setProperty("acceptedValues", accepted);
    outcome->setProperty("restoredValues", int(requests.size()) - accepted);
    outcome->setProperty("gestureMeshChanged", released != baseline);
    outcome->setProperty("undoAvailableAfterRelease", undoAvailable);
    outcome->setProperty("displayOutcome", accepted == 2 ? "both-values-accepted"
            : accepted == 0 ? "both-values-restored" : "mixed-acceptance");
    step("undo", "EditWatcher::undo", [&] { evidence.watch.undo(); });
    const auto undone = Trace::meshValues(*mesh);
    outcome->setProperty("meshMatchesBaselineAfterUndo", undone == baseline);
    outcome->setProperty("undoChangedMesh", undone != released);
    if (!undoAvailable) {
        REQUIRE(undone == released);
    }
    const bool redoAvailable = evidence.watch.getUndoManager().canRedo();
    step("redo", "EditWatcher::redo", [&] { evidence.watch.redo(); });
    const auto redone = Trace::meshValues(*mesh);
    outcome->setProperty("meshMatchesReleasedAfterRedo", redone == released);
    outcome->setProperty("redoChangedMesh", redone != undone);
    outcome->setProperty("workingScalarInverseObserved", accepted == 2 && released != baseline
            && undoAvailable && undone == baseline && redone == released);
    if (!redoAvailable) {
        REQUIRE(redone == undone);
    }
    REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
    REQUIRE(mesh->getVerts() == vertices);
    REQUIRE(mesh->getCubes() == cubes);
    REQUIRE(authorityPhases.size() == (realtime ? 21 : 19));
    evidence.write({}, "sequence-complete");
}

}

TEST_CASE("Original Envelope3D Volume input records the normal public Red lifecycle without repair",
          "[cycle][original-envelope-surface-input][normal-lifecycle]") {
    observeInput(false);
}

TEST_CASE("Original Envelope3D Volume input separately records explicit input update capability",
          "[cycle][original-envelope-surface-input-capability][explicit-intervention]") {
    observeInput(true);
}

TEST_CASE("Public primary switching prepares visible Envelope3D interaction without an explicit input update",
          "[cycle][envelope-surface-visible-input][regression]") {
    ColdBootstrapProof::PrivateHome home;
    Original::Fixture host("Cello", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    auto& input = host.repo.get<EnvelopeInter3D>("EnvelopeInter3D");
    auto& main = host.repo.get<MainPanel>("MainPanel");
    REQUIRE_FALSE(input.getInterceptPairs().empty());
    main.setPrimaryDimension(Vertex::Time, true);
    host.settle();
    main.setPrimaryDimension(Vertex::Blue, true);
    host.settle();
    REQUIRE_FALSE(input.getInterceptPairs().empty());
}

TEST_CASE("Original Envelope3D Volume input separately records one visible interior phase target",
          "[cycle][original-envelope-surface-input-interior][normal-lifecycle][interior-target]") {
    observeInput(false, true);
}

TEST_CASE("Original Envelope3D Volume separately records an isolated click and inspector release",
          "[cycle][original-envelope-surface-input-click][normal-lifecycle][click-only]") {
    observeViewInput(false);
}

TEST_CASE("Original Envelope3D Volume separately records physical middle navigation and history observations",
          "[cycle][original-envelope-surface-input-middle][normal-lifecycle][middle-navigation]") {
    observeViewInput(true);
}

TEST_CASE("Original Envelope3D Volume observes actual Amp inspector callbacks with realtime off",
          "[cycle][original-envelope-surface-inspector-amp-rt0][normal-lifecycle][inspector-amp]") {
    observeInspectorAmp(false);
}

TEST_CASE("Original Envelope3D Volume observes actual Amp inspector callbacks with realtime on",
          "[cycle][original-envelope-surface-inspector-amp-rt1][normal-lifecycle][inspector-amp]") {
    observeInspectorAmp(true);
}

namespace {

void observeGuideAmpGain(bool realtime = false) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    std::array<Original::Updates, 2> work;
    Original::Fixture host("SimpleBass", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    Observation evidence(host, false, work, false,
            realtime ? "volume-red-simplebass-guide-amp-gain-rt1" : "volume-red-simplebass-guide-amp-gain-rt0",
            "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume public Pitch/Volume/enable/Red prefix; "
            "RT off; named FileManager post-load catalog leaf; actual point click; existing guide retained or public "
            "assignment/Undo/Redo; peerless MainPanel keyboard-focus callback omitted; no E3 cache/selection repair");
    auto* mesh = evidence.input.getMesh();
    REQUIRE(mesh != nullptr);
    auto* gain = dynamic_cast<Knob*>(evidence.inspector.getComponent(CycleTour::TargAmpGain));
    auto* box = dynamic_cast<juce::ComboBox*>(evidence.inspector.getComponent(CycleTour::TargAmpBox));
    REQUIRE(gain != nullptr);
    REQUIRE(box != nullptr);
    VertCube* owner = nullptr;
    juce::Array<juce::var> gainPhases;
    evidence.outcome = Trace::object({ { "dimension", int(Vertex::Amp) },
            { "realtime", host.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0 },
            { "coordinateDragClaim", false }, { "gainHistoryClaim", "No new gain Undo action" } });
    const auto observeGain = [&](const juce::String& phase, double requested) {
        const Original::Identities ids(*mesh);
        juce::Array<juce::var> allGains;
        for (const auto* cube : mesh->getCubes()) {
            juce::Array<juce::var> values;
            for (const float value : VertexGuideEditing::gains(*cube)) {
                values.add(double(value));
            }
            allGains.add(values);
        }
        gainPhases.add(Trace::object({ { "phase", phase }, { "requested", requested },
                { "displayed", gain->getValue() }, { "enabled", gain->isEnabled() },
                { "guideBoxId", box->getSelectedId() }, { "owner", ids.cube(owner) },
                { "channel", owner != nullptr ? owner->guideCurveAt(Vertex::Amp) : -1 },
                { "stored", owner != nullptr ? double(owner->guideCurveGainAt(Vertex::Amp)) : -1.0 },
                { "cubeGuideGains", allGains } }));
        evidence.outcome.getDynamicObject()->setProperty("gainPhases", gainPhases);
    };
    const auto step = [&](const char* phase, const char* event, const auto& operation,
                          const juce::MouseEvent* pointer = nullptr, double requested = 0) {
        evidence.step(phase, event, [&] {
            operation();
            observeGain(juce::String(phase) + "-return", requested);
        }, pointer);
        observeGain(juce::String(phase) + "-ui", requested);
        evidence.write({}, "guide-gain-checkpoint-complete");
    };
    observeGain("normal-public-baseline", 0);
    evidence.record("normal-public-baseline", "baseline");
    const auto guideExists = [&](int channel) {
        return juce::isPositiveAndBelow(channel, host.library.getLayerGroup(LayerGroups::GroupGuideCurve).size())
                && host.library.getMesh(LayerGroups::GroupGuideCurve, channel) != nullptr;
    };
    const int guideLayers = host.library.getLayerGroup(LayerGroups::GroupGuideCurve).size();
    REQUIRE(guideLayers > 0);
    evidence.outcome.getDynamicObject()->setProperty("existingGuideLayers", guideLayers);
    evidence.outcome.getDynamicObject()->setProperty("catalogRowsBeforeRefresh", box->getNumItems());
    step("guide-catalog-refresh", "VertexPropertiesPanel::updateComboBoxes (FileManager post-load leaf)", [&] {
        evidence.inspector.updateComboBoxes();
        evidence.outcome.getDynamicObject()->setProperty("catalogRowsAfterRefresh", box->getNumItems());
    });
    REQUIRE(box->getNumItems() > 1);
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    std::optional<juce::Point<int>> pixel;
    bool preferredMappedPair = false;
    for (const auto& pair : evidence.input.getInterceptPairs()) {
        const juce::Point<int> candidate(juce::roundToInt(evidence.surface.sx(pair.x)),
                                         juce::roundToInt(evidence.surface.sy(pair.y)));
        if (!pair.pole && pair.parent != nullptr && plot.contains(candidate)) {
            if (!pixel) {
                pixel = candidate;
            }
            if (guideExists(pair.parent->guideCurveAt(Vertex::Amp))) {
                pixel = candidate;
                preferredMappedPair = true;
                break;
            }
        }
    }
    REQUIRE(pixel.has_value());
    evidence.target = Trace::object({ { "choice", preferredMappedPair
            ? "first-visible-low-pole-with-existing-Amp-guide" : "first-visible-owned-low-pole" },
            { "pixel", Trace::point({ float(pixel->x), float(pixel->y) }) } });
    const auto pointer = [&](int flags) {
        const Vertex2 world(evidence.surface.invertScaleX(pixel->x), evidence.surface.invertScaleY(pixel->y));
        return host.pointer(evidence.input, world, flags).withNewPosition(pixel->toFloat());
    };
    const auto click = [&](bool repeated) {
        const auto hover = pointer(0);
        step(repeated ? "guide-reclick-hover" : "hover", "mouseMove", [&] { evidence.input.mouseMove(hover); }, &hover);
        const auto down = pointer(juce::ModifierKeys::leftButtonModifier);
        step(repeated ? "guide-reclick-down" : "down", "mouseDown", [&] { evidence.input.mouseDown(down); }, &down);
        const auto up = pointer(0);
        step(repeated ? "guide-reclick-up" : "up", "mouseUp", [&] { evidence.input.mouseUp(up); }, &up);
        REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
        REQUIRE(evidence.input.getSelected().size() == 1);
        auto* selected = evidence.input.getSelected().front();
        REQUIRE_FALSE(selected->owners.isEmpty());
        owner = selected->owners.getFirst();
        REQUIRE(Original::Identities(*mesh).cube(owner) >= 0);
    };
    click(false);
    REQUIRE(evidence.input.vertexProps.guideCurveApplicable[Vertex::Amp]);
    const bool assignmentNeeded = !guideExists(owner->guideCurveAt(Vertex::Amp));
    evidence.outcome.getDynamicObject()->setProperty("publicAssignmentNeeded", assignmentNeeded);
    if (assignmentNeeded) {
        REQUIRE(box->isEnabled());
        int guideId = 0;
        for (int row = 0; row < box->getNumItems(); ++row) {
            const int id = box->getItemId(row);
            if (id >= 2 && guideExists(id - 2)) {
                guideId = id;
                break;
            }
        }
        REQUIRE(guideId >= 2);
        evidence.target.getDynamicObject()->setProperty("assignedExistingGuideId", guideId);
        step("guide-assign", "ComboBox::setSelectedId(sendNotificationSync)", [&] {
            box->setSelectedId(guideId, juce::sendNotificationSync);
            evidence.captureReplayAction();
            // This peerless fixture omits only the panel's Main keyboard-focus callback.
            evidence.inspector.cancelPendingUpdate();
            evidence.outcome.getDynamicObject()->setProperty("mainKeyboardFocusCallbackOmitted", true);
        });
        REQUIRE(evidence.watch.getUndoManager().canUndo());
        step("guide-assign-undo", "EditWatcher::undo", [&] { evidence.watch.undo(); });
        step("guide-assign-redo", "EditWatcher::redo", [&] { evidence.watch.redo(); });
        click(true);
    }
    REQUIRE(guideExists(owner->guideCurveAt(Vertex::Amp)));
    REQUIRE(box->getSelectedId() == owner->guideCurveAt(Vertex::Amp) + 2);
    REQUIRE(gain->isEnabled());
    if (realtime) {
        step("enable-realtime", "Settings::UpdateGfxRealtime=1", [&] {
            host.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
            evidence.outcome.getDynamicObject()->setProperty("realtime",
                    host.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) != 0);
        });
    }
    REQUIRE(host.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) == int(realtime));
    const auto vertices = Trace::meshValues(*mesh);
    const auto selected = evidence.input.getSelected();
    const float beforeGain = owner->guideCurveGainAt(Vertex::Amp);
    juce::Array<const juce::UndoableAction*> beforeActions;
    evidence.watch.getUndoManager().getActionsInCurrentTransaction(beforeActions);
    const auto beforeUndo = evidence.watch.getUndoManager().getUndoDescription();
    const auto beforeRedo = evidence.watch.getUndoManager().getRedoDescription();
    const auto beforeUndoDescriptions = evidence.watch.getUndoManager().getUndoDescriptions();
    const auto beforeRedoDescriptions = evidence.watch.getUndoManager().getRedoDescriptions();
    observeGain("guide-gain-baseline", 0);
    evidence.record("guide-gain-baseline", "admitted-nonnull-guide");
    const auto knobPointer = [&](bool down) {
        const auto position = gain->getLocalBounds().getCentre().toFloat();
        return juce::MouseEvent { juce::Desktop::getInstance().getMainMouseSource(), position,
                juce::ModifierKeys(down ? juce::ModifierKeys::leftButtonModifier : 0),
                1.f, 0.f, 0.f, 0.f, 0.f, gain, gain, juce::Time(1), position, juce::Time(1), 1, false };
    };
    const auto down = knobPointer(true);
    step("guide-gain-down", "Knob::mouseDown", [&] { gain->mouseDown(down); }, &down);
    const std::array<double, 2> requests { 0.9123456789, 0.7312345678 };
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const double requested = requests[index];
        REQUIRE(requested > gain->getMinimum());
        REQUIRE(requested < gain->getMaximum());
        const float previous = owner->guideCurveGainAt(Vertex::Amp);
        const auto phase = juce::String("guide-gain-value") + juce::String(int(index + 1));
        step(phase.toRawUTF8(), "Knob::setValue(sendNotificationSync)", [&] {
            gain->setValue(requested, juce::sendNotificationSync);
            REQUIRE(gain->getValue() == requested);
            REQUIRE(owner->guideCurveGainAt(Vertex::Amp) != previous);
        }, nullptr, requested);
        REQUIRE(Trace::meshValues(*mesh) == vertices);
        REQUIRE(evidence.input.getSelected() == selected);
    }
    const auto up = knobPointer(false);
    step("guide-gain-up", "Knob::mouseUp", [&] { gain->mouseUp(up); }, &up);
    juce::Array<const juce::UndoableAction*> afterActions;
    evidence.watch.getUndoManager().getActionsInCurrentTransaction(afterActions);
    REQUIRE(afterActions == beforeActions);
    REQUIRE(evidence.watch.getUndoManager().getUndoDescription() == beforeUndo);
    REQUIRE(evidence.watch.getUndoManager().getRedoDescription() == beforeRedo);
    REQUIRE(evidence.watch.getUndoManager().getUndoDescriptions() == beforeUndoDescriptions);
    REQUIRE(evidence.watch.getUndoManager().getRedoDescriptions() == beforeRedoDescriptions);
    REQUIRE(owner->guideCurveGainAt(Vertex::Amp) != beforeGain);
    REQUIRE(Trace::meshValues(*mesh) == vertices);
    REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
    evidence.outcome.getDynamicObject()->setProperty("storedGuideGainChanged", true);
    evidence.outcome.getDynamicObject()->setProperty("newUndoActionAdded", false);
    evidence.outcome.getDynamicObject()->setProperty("acceptedValueCount", int(requests.size()));
    evidence.write({}, "sequence-complete");
}

}

TEST_CASE("Original Envelope3D Volume observes admitted nonnull Amp guide gain through the actual knob",
          "[cycle][original-envelope-surface-guide-amp-gain][normal-lifecycle][guide-gain]") {
    observeGuideAmpGain();
}

TEST_CASE("Original Envelope3D Volume observes admitted nonnull Amp guide gain with realtime on",
          "[cycle][original-envelope-surface-guide-amp-gain-rt1][normal-lifecycle][guide-gain]") {
    observeGuideAmpGain(true);
}

namespace {

void observeInspectorCurve(bool implicitTarget) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    std::array<Original::Updates, 2> work;
    Original::Fixture host("SimpleBass", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    Observation evidence(host, false, work, false,
            implicitTarget ? "volume-red-simplebass-inspector-curve-restoration-rt0"
                           : "volume-red-simplebass-inspector-curve-nonmarker-rt0",
            "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume public Pitch/Volume/enable/Red prefix; "
            "RT off; named FileManager post-load catalog leaf; actual owned point click; actual Curve slider Down/two Values/End; "
            "actual EnvelopeMesh marker facts and shared implicit direction; public Undo/Redo policy observed; "
            "no collision change or E3 cache/selection repair");
    auto* mesh = dynamic_cast<EnvelopeMesh*>(evidence.input.getMesh());
    REQUIRE(mesh != nullptr);
    auto* curve = dynamic_cast<juce::Slider*>(evidence.inspector.getComponent(CycleTour::TargCrvSlider));
    REQUIRE(curve != nullptr);
    const auto vertices = mesh->getVerts();
    const auto cubes = mesh->getCubes();
    const auto baseline = Trace::meshValues(*mesh);
    evidence.outcome = Trace::object({ { "dimension", int(Vertex::Curve) }, { "realtime", false },
            { "coordinateDragClaim", false }, { "implicitTarget", implicitTarget },
            { "historyClaim", "Observe actual public Undo/Redo; no inverse assumed" },
            { "widgetIsHSlider", dynamic_cast<HSlider*>(curve) != nullptr },
            { "widgetIsKnob", dynamic_cast<Knob*>(curve) != nullptr }, { "widgetName", curve->getName() } });
    evidence.record("normal-public-baseline", "baseline");
    REQUIRE(dynamic_cast<HSlider*>(curve) != nullptr);
    evidence.step("inspector-catalog-refresh", "VertexPropertiesPanel::updateComboBoxes (FileManager post-load leaf)", [&] {
        evidence.inspector.updateComboBoxes();
    });
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    std::optional<juce::Point<int>> pixel;
    VertCube* targetCube {};
    for (const auto& pair : evidence.input.getInterceptPairs()) {
        const juce::Point<int> candidate(juce::roundToInt(evidence.surface.sx(pair.x)),
                                         juce::roundToInt(evidence.surface.sy(pair.y)));
        if (pair.pole || pair.parent == nullptr || !plot.contains(candidate)) {
            continue;
        }
        const bool marker = mesh->loopCubes.count(pair.parent) != 0 || mesh->sustainCubes.count(pair.parent) != 0;
        if (implicitTarget || !marker) {
            pixel = candidate;
            targetCube = pair.parent;
            break;
        }
    }
    REQUIRE(pixel.has_value());
    const Original::Identities ids(*mesh);
    evidence.target = Trace::object({ { "choice", implicitTarget ? "first-visible-owned-low-pole-implicit-restoration"
                    : "first-visible-owned-non-marker-low-pole" },
            { "pixel", Trace::point({ float(pixel->x), float(pixel->y) }) }, { "cube", ids.cube(targetCube) },
            { "parentLoop", mesh->loopCubes.count(targetCube) != 0 },
            { "parentSustain", mesh->sustainCubes.count(targetCube) != 0 } });
    const auto pointer = [&](int flags) {
        const Vertex2 world(evidence.surface.invertScaleX(pixel->x), evidence.surface.invertScaleY(pixel->y));
        return host.pointer(evidence.input, world, flags).withNewPosition(pixel->toFloat());
    };
    const auto hover = pointer(0);
    evidence.step("hover", "mouseMove", [&] { evidence.input.mouseMove(hover); }, &hover);
    const auto down = pointer(juce::ModifierKeys::leftButtonModifier);
    evidence.step("down", "mouseDown", [&] { evidence.input.mouseDown(down); }, &down);
    const auto up = pointer(0);
    evidence.step("up", "mouseUp", [&] { evidence.input.mouseUp(up); }, &up);
    REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
    REQUIRE(evidence.input.getSelected().size() == 1);
    auto* selected = evidence.input.getSelected().front();
    const auto logical = evidence.input.getSelected();
    const auto frames = evidence.input.getSelectedMovingVerts();
    REQUIRE_FALSE(frames.empty());
    auto* rasterizer = evidence.input2D.getEnvRasterizer();
    REQUIRE(rasterizer != nullptr);
    REQUIRE(rasterizer->getEnvMesh() == mesh);
    const auto direction = EnvelopeMarkerEditing::implicitDirection(*mesh, evidence.input2D.getSelected(),
            evidence.input2D.state.currentVertex, evidence.input2D.state.currentCube);
    evidence.target.getDynamicObject()->setProperty("implicitFromLoop", direction.movingLoop);
    evidence.target.getDynamicObject()->setProperty("implicitFromSustain", direction.movingSustain);
    evidence.target.getDynamicObject()->setProperty("implicitSynchronize", direction.synchronize);
    evidence.target.getDynamicObject()->setProperty("actualE2", Trace::interaction(evidence.input2D, ids));
    REQUIRE(direction.synchronize == implicitTarget);
    if (implicitTarget) {
        REQUIRE(direction.movingSustain);
    }
    REQUIRE(evidence.input.vertexProps.sliderApplicable[Vertex::Curve]);
    REQUIRE(curve->isEnabled());
    REQUIRE(Trace::meshValues(*mesh) == baseline);
    REQUIRE(host.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime) == 0);
    const auto beforeUndo = evidence.watch.getUndoManager().getUndoDescriptions();
    const auto beforeRedo = evidence.watch.getUndoManager().getRedoDescriptions();
    evidence.target.getDynamicObject()->setProperty("initialCurve", curve->getValue());
    evidence.target.getDynamicObject()->setProperty("movingFrameCount", int(frames.size()));
    evidence.record("curve-baseline", "admitted-inspector-Curve");
    evidence.step("curve-down", "VertexPropertiesPanel::sliderDragStarted", [&] {
        evidence.inspector.sliderDragStarted(curve);
    });
    const std::array<double, 2> requests { 0.9123456789, 0.7312345678 };
    juce::Array<juce::var> values;
    for (std::size_t index = 0; index < requests.size(); ++index) {
        const double requested = requests[index];
        REQUIRE(requested > curve->getMinimum());
        REQUIRE(requested < curve->getMaximum());
        REQUIRE(requested != curve->getValue());
        const auto beforeValue = Trace::meshValues(*mesh);
        const float previous = selected->values[Vertex::Curve];
        const auto phase = juce::String("curve-value") + juce::String(int(index + 1));
        evidence.step(phase.toRawUTF8(), "Slider::setValue(sendNotificationSync)", [&] {
            curve->setValue(requested, juce::sendNotificationSync);
            values.add(Trace::object({ { "phase", phase + "-return" }, { "requested", requested },
                    { "displayed", curve->getValue() }, { "selectedStoredCurve", double(selected->values[Vertex::Curve]) },
                    { "meshChangedBeforeRecordPaint", Trace::meshValues(*mesh) != beforeValue } }));
            evidence.outcome.getDynamicObject()->setProperty("values", values);
            REQUIRE(curve->getValue() == requested);
            if (implicitTarget) {
                REQUIRE(selected->values[Vertex::Curve] == 1.f);
                REQUIRE(Trace::meshValues(*mesh) == baseline);
            } else {
                REQUIRE(selected->values[Vertex::Curve] != previous);
                REQUIRE(Trace::meshValues(*mesh) != beforeValue);
            }
        });
        for (std::size_t vertex = 0; vertex < vertices.size(); ++vertex) {
            bool moving {};
            for (const auto& frame : frames) {
                moving |= frame.vert == vertices[vertex];
            }
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                if (dimension != Vertex::Curve || !moving) {
                    REQUIRE(vertices[vertex]->values[dimension] == baseline[vertex * Vertex::numElements + dimension]);
                }
            }
        }
        REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
        REQUIRE(evidence.input.getSelected() == logical);
        REQUIRE(mesh->getVerts() == vertices);
        REQUIRE(mesh->getCubes() == cubes);
    }
    evidence.step("curve-up", "VertexPropertiesPanel::sliderDragEnded", [&] {
        evidence.inspector.sliderDragEnded(curve);
        evidence.captureReplayAction();
    });
    const auto released = Trace::meshValues(*mesh);
    if (implicitTarget) {
        REQUIRE(selected->values[Vertex::Curve] == 1.f);
        REQUIRE(released == baseline);
    } else {
        REQUIRE(released != baseline);
    }
    auto* outcome = evidence.outcome.getDynamicObject();
    outcome->setProperty("requestedValueCount", int(requests.size()));
    outcome->setProperty("gestureMeshChanged", released != baseline);
    outcome->setProperty("implicitSharpnessRestored", implicitTarget && released == baseline);
    outcome->setProperty("dirtyAfterRelease", evidence.watch.getHaveEdited());
    outcome->setProperty("newUndoDescriptions", evidence.watch.getUndoManager().getUndoDescriptions() != beforeUndo);
    outcome->setProperty("newRedoDescriptions", evidence.watch.getUndoManager().getRedoDescriptions() != beforeRedo);
    const bool undoAvailable = evidence.watch.getUndoManager().canUndo();
    outcome->setProperty("undoAvailableAfterRelease", undoAvailable);
    evidence.step("undo", "EditWatcher::undo", [&] { evidence.watch.undo(); });
    const auto undone = Trace::meshValues(*mesh);
    if (!undoAvailable) {
        REQUIRE(undone == released);
    }
    const bool redoAvailable = evidence.watch.getUndoManager().canRedo();
    evidence.step("redo", "EditWatcher::redo", [&] { evidence.watch.redo(); });
    const auto redone = Trace::meshValues(*mesh);
    if (!redoAvailable) {
        REQUIRE(redone == undone);
    }
    outcome->setProperty("meshMatchesBaselineAfterUndo", undone == baseline);
    outcome->setProperty("meshMatchesReleasedAfterRedo", redone == released);
    outcome->setProperty("workingScalarInverseObserved", undoAvailable && undone == baseline && redone == released);
    REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
    REQUIRE(evidence.input.getSelected() == logical);
    REQUIRE(mesh->getVerts() == vertices);
    REQUIRE(mesh->getCubes() == cubes);
    evidence.write({}, "sequence-complete");
}

}

TEST_CASE("Original Envelope3D Volume restores sustain Curve sharpness after normal scalar callbacks",
          "[cycle][original-envelope-surface-inspector-curve][original-envelope-surface-inspector-curve-restoration]"
          "[normal-lifecycle][inspector-curve]") {
    observeInspectorCurve(true);
}

TEST_CASE("Original Envelope3D Volume admits two non-marker Curve values through normal scalar callbacks",
          "[cycle][original-envelope-surface-inspector-curve][original-envelope-surface-inspector-curve-nonmarker]"
          "[normal-lifecycle][inspector-curve]") {
    observeInspectorCurve(false);
}


namespace {

struct OriginalE3CoordinateGrid {
    using Type = juce::var (Observation::*)();
    friend Type member(OriginalE3CoordinateGrid);
};

template struct PrivateRead<OriginalE3CoordinateGrid, &Observation::gridProduct>;


// Same metadata and native-float writer as TestSurfaceCreate::columnProduct.
// The observer owns each copy before the next real canonical update can replace it.
juce::var coordinateCanonicalColumns(const std::vector<Column>& source) {
    juce::MemoryOutputStream identity, samples;
    identity.writeInt(int(source.size()));
    juce::Array<juce::var> metadata;
    for (const auto& column : source) {
        identity.writeFloat(column.x);
        identity.writeInt(column.midiKey);
        identity.writeInt(column.latency);
        identity.writeFloat(column.averagePower);
        identity.writeInt(column.size());
        const auto bytes = std::size_t(column.size()) * sizeof(float);
        identity.write(column.get(), bytes);
        metadata.add(Trace::object({ { "x", column.x }, { "key", int(column.midiKey) },
                { "latency", column.latency }, { "averagePower", column.averagePower },
                { "offset", int(samples.getDataSize() / sizeof(float)) }, { "samples", column.size() } }));
        samples.write(column.get(), bytes);
    }
    return Trace::object({ { "identity", juce::SHA256(identity.getData(), identity.getDataSize()).toHexString() },
            { "columns", metadata }, { "samples", int(samples.getDataSize() / sizeof(float)) },
            { "nativeFloat32", samples.getMemoryBlock().toBase64Encoding() } });
}

struct CoordinateCanonicalCompletion final : Updateable::Listener {
    void postUpdateHook(int type) override {
        if (type == Update && capture) {
            capture();
        }
    }

    std::function<void()> capture;
};

void recordEnvelopeCanonicalCompletion(Original::Fixture& host, Observation& evidence, Settings& settings,
        VisualDspUpdater& updater, std::array<std::uint64_t, 4>& previousCanonical,
        juce::Array<juce::var>& canonicalCompletions) {
    auto& visual = host.repo.get<VisualDsp>("VisualDsp");
    const juce::ScopedLock audio(host.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
    const juce::ScopedLock calculation(visual.getCalculationLock());
    juce::Array<juce::var> delta, details;
    for (std::size_t index = 0; index < previousCanonical.size(); ++index) {
        const auto current = host.work[index + 3].updates;
        delta.add(juce::int64(current - previousCanonical[index]));
        previousCanonical[index] = current;
    }
    for (const auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                               updater.getFFTProcessor(), updater.getFXProcessor() }) {
        const auto* owner = dynamic_cast<const DynamicDetailUpdateable*>(stage);
        REQUIRE(owner != nullptr);
        details.add(owner->isDetailReduced());
    }
    const auto& time = visual.getTimeColumns();
    const auto& frequency = visual.getFreqColumns();
    const auto context = Trace::object({
            { "primary", settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis) },
            { "group", settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup) },
            { "layer", host.library.getCurrentIndex(evidence.input2D.layerType) },
            { "meshIdentity", address(evidence.input.getMesh()) },
            { "viewStage", settings.getGlobalSettingValue(AppSettings::ViewStage) },
            { "drawWave", settings.getGlobalSettingValue(AppSettings::DrawWave) },
            { "magnitude", settings.getGlobalSettingValue(AppSettings::MagnitudeDrawMode) },
            { "realtime", settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) },
            { "width", host.wave.getWindowWidthPixels() },
            { "morph", morph(host.repo.getMorphPosition().getMorphPosition()) },
            { "inputMorph", morph(evidence.input.getMorphPosition()) }, { "canonicalDetails", details } });
    canonicalCompletions.add(Trace::object({ { "sourceContext", context }, { "stageDelta", delta },
            { "timeColumns", coordinateCanonicalColumns(time) },
            { "frequencyColumns", coordinateCanonicalColumns(frequency) },
            { "opaqueTimeColumnsIdentity", address(time.data()) },
            { "opaqueFrequencyColumnsIdentity", address(frequency.data()) } }));
}

void observeCoordinate(bool sustainTarget = false, int envGroup = LayerGroups::GroupVolume) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    std::array<Original::Updates, 2> work;
    CoordinateCanonicalCompletion canonicalListener;
    Original::Fixture host("SimpleBass", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    const bool pitchRoute = envGroup == LayerGroups::GroupPitch;
    const bool scratchRoute = envGroup == LayerGroups::GroupScratch;
    const bool alternateRoute = pitchRoute || scratchRoute;
    Observation evidence(host, false, work, false,
            scratchRoute ? "scratch-red-simplebass-coordinate-owned-downward-rt0"
                         : pitchRoute ? "pitch-red-simplebass-coordinate-owned-upward-rt0"
                       : sustainTarget ? "volume-red-simplebass-coordinate-sustain-upward-rt0"
                          : "volume-red-simplebass-coordinate-nonmarker-upward-rt0",
            scratchRoute
                    ? "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume public Pitch/Volume/enable/Red prefix; "
                      "then actual public TargScratch Button/input2D.buttonClicked and normal drain; "
                      "RT off; first visible existing owned Scratch low-pole with downward room; "
                      "hover/down/two literal downward pixel moves/up; "
                      "actual public Undo/Redo; logical selection remains Volume; no marker/settings/selection repair or explicit input update"
                    : pitchRoute
                    ? "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume public Pitch/Volume/enable/Red prefix; "
                      "then actual public TargPitch Button/input2D.buttonClicked and normal drain; "
                      "RT off; first visible existing owned Pitch low-pole; hover/down/two literal upward pixel moves/up; "
                      "actual public Undo/Redo; logical selection remains Volume; no marker/settings/selection repair or explicit input update"
                    : sustainTarget
                    ? "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume public Pitch/Volume/enable/Red prefix; "
                      "RT off; first visible existing owned sustain low-pole; hover/down/two literal upward pixel moves/up; "
                      "actual public Undo/Redo; collision enabled; no marker/settings/selection repair or explicit input update"
                    : "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume public Pitch/Volume/enable/Red prefix; "
                      "RT off; first visible existing owned non-marker low-pole; hover/down/two literal upward pixel moves/up; "
                      "actual public Undo/Redo; collision enabled; no marker/settings/selection repair or explicit input update");
    if (alternateRoute) {
        REQUIRE_FALSE(sustainTarget);
        auto& curve = host.repo.get<Envelope2D>("Envelope2D");
        const int target = scratchRoute ? CycleTour::TargScratch : CycleTour::TargPitch;
        auto* button = dynamic_cast<juce::Button*>(curve.getComponent(target));
        REQUIRE(button != nullptr);
        evidence.input2D.buttonClicked(button);
        evidence.drain();
    }
    auto* mesh = dynamic_cast<EnvelopeMesh*>(evidence.input.getMesh());
    REQUIRE(mesh != nullptr);
    const auto membership = evidence.input.captureMeshMembershipTarget();
    REQUIRE(membership.resolve);
    REQUIRE(membership.resolve() == mesh);
    REQUIRE(membership.current);
    REQUIRE(membership.current());
    const auto vertices = mesh->getVerts();
    const auto cubes = mesh->getCubes();
    const auto baseline = Trace::meshValues(*mesh);
    evidence.outcome = Trace::object({ { "dimension", int(Vertex::Phase) }, { "realtime", false },
            { "coordinateDragClaim", "Requires two stored changes before record paint" },
            { "historyClaim", "Observe actual public release/Undo/Redo; no inverse assumed" } });
    juce::Array<juce::var> groupPhases;
    juce::Array<juce::var> scratchPolicyPhases;
    const auto recordGroup = [&](const juce::String& phase) {
        if (!alternateRoute) {
            return;
        }
        const Original::Identities current(*mesh);
        auto& groupSettings = host.repo.get<Settings>("Settings");
        auto* props = host.library.getCurrentEnvProps(evidence.input2D.layerType);
        REQUIRE(props != nullptr);
        REQUIRE(groupSettings.getGlobalSettingValue(AppSettings::CurrentEnvGroup) == envGroup);
        REQUIRE(evidence.input2D.layerType == envGroup);
        REQUIRE(evidence.input.layerType == LayerGroups::GroupVolume);
        REQUIRE(evidence.input.getMesh() == mesh);
        REQUIRE(mesh == host.library.getCurrentMesh(envGroup));
        REQUIRE(mesh != host.library.getCurrentMesh(LayerGroups::GroupVolume));
        REQUIRE(&evidence.input.getSelected() == &host.library.getSelectedByType(LayerGroups::GroupVolume));
        REQUIRE(&evidence.input2D.getSelected() == &host.library.getSelectedByType(envGroup));
        groupPhases.add(Trace::object({ { "phase", phase }, { "storageGroup", evidence.input2D.layerType },
                { "storageLayer", host.library.getCurrentIndex(evidence.input2D.layerType) },
                { "storageMeshIdentity", address(mesh) },
                { "volumeMeshIdentity", address(host.library.getCurrentMesh(LayerGroups::GroupVolume)) },
                { "logicalSelectionGroup", evidence.input.layerType },
                { "logicalSelectionIdentity", address(&evidence.input.getSelected()) },
                { "logicalSelection", Trace::selected(evidence.input.getSelected(), current) },
                { "e2SelectionGroup", evidence.input2D.layerType },
                { "e2SelectionIdentity", address(&evidence.input2D.getSelected()) },
                { "e2Selection", Trace::selected(evidence.input2D.getSelected(), current) },
                { "propsActive", props->active }, { "input3DActive", evidence.input.isCurrentMeshActive() } }));
        evidence.outcome.getDynamicObject()->setProperty("groupPhases", groupPhases);
        if (scratchRoute) {
            auto* selector = evidence.input2D.getScratchSelector();
            REQUIRE(selector != nullptr);
            REQUIRE(evidence.input.getUpdateSource() == UpdateSources::SourceEnvelope3D);
            REQUIRE(evidence.input2D.getUpdateSource() == UpdateSources::SourceScratch);
            scratchPolicyPhases.add(Trace::object({ { "phase", phase },
                    { "e3Source", evidence.input.getUpdateSource() },
                    { "e2Source", evidence.input2D.getUpdateSource() },
                    { "selectorVisible", selector->isVisible() },
                    { "selectorHasParent", selector->getParentComponent() != nullptr },
                    { "layerCount", host.library.getLayerGroup(envGroup).size() },
                    { "propsActive", props->active }, { "propsDynamic", props->dynamic },
                    { "propsGlobal", props->global }, { "propsTempoSync", props->tempoSync },
                    { "e2Active", evidence.input2D.isCurrentMeshActive() },
                    { "e3Active", evidence.input.isCurrentMeshActive() } }));
            evidence.outcome.getDynamicObject()->setProperty("scratchPolicyPhases", scratchPolicyPhases);
        }
    };
    const auto originalLoops = sustainTarget || alternateRoute ? mesh->loopCubes : std::set<VertCube*> {};
    const auto originalSustains = sustainTarget || alternateRoute ? mesh->sustainCubes : std::set<VertCube*> {};
    juce::Array<juce::var> markerPhases;
    const auto recordMarkers = [&](const juce::String& phase) {
        if (!sustainTarget && !alternateRoute) {
            return;
        }
        const Original::Identities current(*mesh);
        juce::Array<juce::var> loops;
        juce::Array<juce::var> sustains;
        for (auto* cube : mesh->getCubes()) {
            if (mesh->loopCubes.count(cube) != 0) {
                loops.add(current.cube(cube));
            }
            if (mesh->sustainCubes.count(cube) != 0) {
                sustains.add(current.cube(cube));
            }
        }
        auto* rasterizer = evidence.input2D.getEnvRasterizer();
        REQUIRE(rasterizer != nullptr);
        int loop = -1;
        int sustain = -1;
        rasterizer->getIndices(loop, sustain);
        const auto implicit = EnvelopeMarkerEditing::implicitDirection(*mesh, evidence.input2D.getSelected(),
                evidence.input2D.state.currentVertex, evidence.input2D.state.currentCube);
        markerPhases.add(Trace::object({ { "phase", phase }, { "loopCubes", loops }, { "sustainCubes", sustains },
                { "loopSetSize", int(mesh->loopCubes.size()) }, { "sustainSetSize", int(mesh->sustainCubes.size()) },
                { "curveLoopIndex", loop }, { "curveSustainIndex", sustain },
                { "e2Current", Trace::interaction(evidence.input2D, current) },
                { "e2MeshIsObservedMesh", evidence.input2D.getMesh() == mesh },
                { "implicitFromLoop", implicit.movingLoop }, { "implicitFromSustain", implicit.movingSustain },
                { "implicitSynchronize", implicit.synchronize } }));
        evidence.outcome.getDynamicObject()->setProperty("markerPhases", markerPhases);
        recordGroup(phase);
        REQUIRE(mesh->loopCubes == originalLoops);
        REQUIRE(mesh->sustainCubes == originalSustains);
    };
    const auto step = [&](const char* phase, const char* event, const auto& operation,
                          const juce::MouseEvent* pointer = nullptr) {
        if (!sustainTarget && !alternateRoute) {
            evidence.step(phase, event, operation, pointer);
            return;
        }
        evidence.step(phase, event, [&] {
            operation();
            recordMarkers(juce::String(phase) + "-return");
        }, pointer);
        recordMarkers(juce::String(phase) + "-ui");
        evidence.write({}, "checkpoint-complete");
    };
    recordMarkers("normal-public-baseline");
    evidence.record("normal-public-baseline", "baseline");
    auto& settings = host.repo.get<Settings>("Settings");
    REQUIRE(settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1);
    REQUIRE(settings.getGlobalSettingValue(AppSettings::SnapMode) == 0);
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    std::optional<juce::Point<int>> pixel;
    VertCube* targetCube {};
    for (const auto& pair : evidence.input.getInterceptPairs()) {
        const juce::Point<int> candidate(juce::roundToInt(evidence.surface.sx(pair.x)),
                                        juce::roundToInt(evidence.surface.sy(pair.y)));
        if (pair.pole || pair.parent == nullptr || !plot.contains(candidate)
                || (scratchRoute && !plot.contains(candidate.translated(0, 2)))
                || (!alternateRoute && (sustainTarget
                        ? mesh->sustainCubes.count(pair.parent) == 0 || mesh->loopCubes.count(pair.parent) != 0
                        : mesh->loopCubes.count(pair.parent) != 0 || mesh->sustainCubes.count(pair.parent) != 0))) {
            continue;
        }
        pixel = candidate;
        targetCube = pair.parent;
        break;
    }
    REQUIRE(pixel.has_value());
    if (scratchRoute) {
        REQUIRE(plot.contains(pixel->translated(0, 2)));
    } else {
        REQUIRE(plot.contains(pixel->translated(0, -2)));
    }
    const Original::Identities ids(*mesh);
    evidence.target = Trace::object({ { "choice", scratchRoute ? "first-visible-owned-scratch-low-pole-with-downward-room"
                    : pitchRoute ? "first-visible-owned-pitch-low-pole"
                    : sustainTarget ? "first-visible-owned-sustain-low-pole"
                                    : "first-visible-owned-non-marker-low-pole" },
            { "pixel", Trace::point({ float(pixel->x), float(pixel->y) }) }, { "cube", ids.cube(targetCube) },
            { "parentLoop", mesh->loopCubes.count(targetCube) != 0 },
            { "parentSustain", mesh->sustainCubes.count(targetCube) != 0 },
            { "deliveredOffsets", juce::Array<juce::var> {
                    Trace::point({ 0.f, -1.f }), Trace::point({ 0.f, -2.f }) } } });
    if (scratchRoute) {
        evidence.target.getDynamicObject()->setProperty("direction", "downward");
        evidence.target.getDynamicObject()->setProperty("deliveredOffsets", juce::Array<juce::var> {
                Trace::point({ 0.f, 1.f }), Trace::point({ 0.f, 2.f }) });
    }
    const auto pointer = [&](juce::Point<int> delivered, int flags) {
        const Vertex2 world(evidence.surface.invertScaleX(delivered.x), evidence.surface.invertScaleY(delivered.y));
        return host.pointer(evidence.input, world, flags).withNewPosition(delivered.toFloat());
    };
    const auto hover = pointer(*pixel, 0);
    step("hover", "mouseMove", [&] { evidence.input.mouseMove(hover); }, &hover);
    const int left = juce::ModifierKeys::leftButtonModifier;
    const auto down = pointer(*pixel, left);
    step("down", "mouseDown", [&] { evidence.input.mouseDown(down); }, &down);
    REQUIRE(evidence.inspector.getCurrentInteractor() == &evidence.input);
    REQUIRE(evidence.input.getSelected().size() == 1);
    auto* selected = evidence.input.getSelected().front();
    REQUIRE(selected->isOwnedBy(targetCube));
    const auto logical = evidence.input.getSelected();
    const auto frames = evidence.input.getSelectedMovingVerts();
    REQUIRE_FALSE(frames.empty());
    const auto direction = EnvelopeMarkerEditing::implicitDirection(*mesh, evidence.input2D.getSelected(),
            evidence.input2D.state.currentVertex, evidence.input2D.state.currentCube);
    evidence.target.getDynamicObject()->setProperty("implicitSynchronize", direction.synchronize);
    evidence.target.getDynamicObject()->setProperty("selectedVertex", ids.vertex(selected));
    evidence.target.getDynamicObject()->setProperty("initialPhase", double(selected->values[Vertex::Phase]));
    if (sustainTarget) {
        REQUIRE(ids.cube(targetCube) == 1);
        REQUIRE(ids.vertex(selected) == 8);
        REQUIRE(mesh->sustainCubes.count(targetCube) != 0);
        REQUIRE(mesh->loopCubes.count(targetCube) == 0);
    } else if (!alternateRoute) {
        REQUIRE_FALSE(direction.synchronize);
    }
    REQUIRE(Trace::meshValues(*mesh) == baseline);
    const auto beforeUndo = evidence.watch.getUndoManager().getUndoDescriptions();
    const auto beforeRedo = evidence.watch.getUndoManager().getRedoDescriptions();
    juce::Array<juce::var> values;
    for (int update = 1; update <= 2; ++update) {
        const auto delivered = scratchRoute ? pixel->translated(0, update) : pixel->translated(0, -update);
        const auto move = pointer(delivered, left);
        const auto beforeValue = Trace::meshValues(*mesh);
        const float previous = selected->values[Vertex::Phase];
        const auto phase = juce::String("move") + juce::String(update);
        step(phase.toRawUTF8(), "mouseDrag", [&] {
            evidence.input.mouseDrag(move);
            const auto afterValue = Trace::meshValues(*mesh);
            values.add(Trace::object({ { "phase", phase + "-return" },
                    { "pixel", Trace::point({ float(delivered.x), float(delivered.y) }) },
                    { "previousStoredPhase", double(previous) },
                    { "selectedStoredPhase", double(selected->values[Vertex::Phase]) },
                    { "meshChangedBeforeRecordPaint", afterValue != beforeValue } }));
            evidence.outcome.getDynamicObject()->setProperty("values", values);
            if (scratchRoute) {
                REQUIRE(selected->values[Vertex::Phase] < previous);
            } else {
                REQUIRE(selected->values[Vertex::Phase] > previous);
            }
            REQUIRE(afterValue != beforeValue);
        }, &move);
        for (std::size_t vertex = 0; vertex < vertices.size(); ++vertex) {
            bool moving {};
            for (const auto& frame : frames) {
                moving |= frame.vert == vertices[vertex];
            }
            for (int dimension = 0; dimension < Vertex::numElements; ++dimension) {
                if (dimension != Vertex::Phase || !moving) {
                    REQUIRE(vertices[vertex]->values[dimension] == baseline[vertex * Vertex::numElements + dimension]);
                }
            }
        }
        REQUIRE(evidence.input.getSelected() == logical);
        REQUIRE(mesh->getVerts() == vertices);
        REQUIRE(mesh->getCubes() == cubes);
    }
    const auto canonicalDirectory = juce::SystemStats::getEnvironmentVariable(
            "CYCLE_ENVELOPE_CANONICAL_EVIDENCE_DIR", {});
    juce::Array<juce::var> canonicalCompletions;
    std::array<std::uint64_t, 4> previousCanonical;
    for (std::size_t index = 0; index < previousCanonical.size(); ++index) {
        previousCanonical[index] = host.work[index + 3].updates;
    }
    std::function<void()> captureCanonical;
    if (canonicalDirectory.isNotEmpty()) {
        auto& updater = host.repo.get<VisualDspUpdater>("VisualDspUpdater");
        updater.getFXProcessor()->addListener(&canonicalListener);
        captureCanonical = [&] {
            recordEnvelopeCanonicalCompletion(host, evidence, settings, updater, previousCanonical, canonicalCompletions);
        };
    }
    // Updateable has no removeListener. The listener outlives host teardown;
    // this scope clears its borrowed callback before evidence is destroyed.
    const juce::ScopedValueSetter<std::function<void()>> observeCanonical(
            canonicalListener.capture, std::move(captureCanonical));
    const auto up = pointer(scratchRoute ? pixel->translated(0, 2) : pixel->translated(0, -2), 0);
    step("up", "mouseUp", [&] {
        evidence.input.mouseUp(up);
        const auto beforeRecord = (evidence.*member(OriginalE3CoordinateGrid {}))();
        evidence.outcome.getDynamicObject()->setProperty("upBeforeRecordPaint", Trace::object({
                { "detailReduced", evidence.input.isDetailReduced() },
                { "gridIncrement", evidence.grid.getIncrement() }, { "gridProduct", beforeRecord } }));
        evidence.captureReplayAction();
    }, &up);
    canonicalListener.capture = {};
    if (canonicalDirectory.isNotEmpty()) {
        const juce::File directory(canonicalDirectory);
        REQUIRE(directory.createDirectory().wasOk());
        const auto proof = Trace::object({ { "schema", "OriginalEnvelopeCanonicalCompletion.v1" },
                { "case", evidence.name() }, { "boundary", "FXProcessor Updateable postUpdateHook after actual Update" },
                { "scope", "Up only; owning current-view Time/frequency outputs; no forced update or paint" },
                { "completions", canonicalCompletions } });
        REQUIRE(directory.getChildFile(evidence.name() + ".canonical-up.json")
                .replaceWithText(juce::JSON::toString(proof)));
        if (!alternateRoute) {
            REQUIRE(canonicalCompletions.size() == 2);
        }
        for (const auto& completion : canonicalCompletions) {
            REQUIRE(int(completion["timeColumns"]["samples"]) > 0);
            REQUIRE(int(completion["frequencyColumns"]["samples"]) > 0);
            if (!alternateRoute) {
                REQUIRE(juce::JSON::toString(completion["stageDelta"])
                        == juce::JSON::toString(juce::Array<juce::var> { 0, 1, 1, 1 }));
            }
        }
        if (!alternateRoute) {
            for (const char* field : { "sourceContext", "timeColumns", "frequencyColumns" }) {
                REQUIRE(juce::JSON::toString(canonicalCompletions[0][field])
                        == juce::JSON::toString(canonicalCompletions[1][field]));
            }
        }
    }
    const auto released = Trace::meshValues(*mesh);
    REQUIRE(released != baseline);
    auto* outcome = evidence.outcome.getDynamicObject();
    outcome->setProperty("gestureMeshChanged", released != baseline);
    outcome->setProperty("dirtyAfterRelease", evidence.watch.getHaveEdited());
    outcome->setProperty("newUndoDescriptions", evidence.watch.getUndoManager().getUndoDescriptions() != beforeUndo);
    outcome->setProperty("newRedoDescriptions", evidence.watch.getUndoManager().getRedoDescriptions() != beforeRedo);
    const bool undoAvailable = evidence.watch.getUndoManager().canUndo();
    outcome->setProperty("undoAvailableAfterRelease", undoAvailable);
    step("undo", "EditWatcher::undo", [&] { evidence.watch.undo(); });
    const auto undone = Trace::meshValues(*mesh);
    const bool redoAvailable = evidence.watch.getUndoManager().canRedo();
    outcome->setProperty("redoAvailableAfterUndo", redoAvailable);
    step("redo", "EditWatcher::redo", [&] { evidence.watch.redo(); });
    const auto redone = Trace::meshValues(*mesh);
    outcome->setProperty("meshMatchesBaselineAfterUndo", undone == baseline);
    outcome->setProperty("meshMatchesReleasedAfterRedo", redone == released);
    outcome->setProperty("workingCoordinateInverseObserved", undoAvailable && undone == baseline && redone == released);
    if (!undoAvailable) {
        REQUIRE(undone == released);
    }
    if (!redoAvailable) {
        REQUIRE(redone == undone);
    }
    REQUIRE(mesh->getVerts() == vertices);
    REQUIRE(mesh->getCubes() == cubes);
    evidence.write({}, "sequence-complete");
}

}

TEST_CASE("Original Envelope3D Volume observes two upward non-marker coordinate movements",
          "[cycle][original-envelope-surface-coordinate-nonmarker][normal-lifecycle][coordinate-drag]") {
    observeCoordinate();
}

TEST_CASE("Original Envelope3D Volume observes two upward sustain coordinate movements",
          "[cycle][original-envelope-surface-coordinate-sustain][normal-lifecycle][coordinate-drag]") {
    observeCoordinate(true);
}

TEST_CASE("Original Envelope3D Pitch observes two upward owned coordinate movements with logical Volume selection",
          "[cycle][original-envelope-surface-coordinate-pitch][normal-lifecycle][coordinate-drag]") {
    observeCoordinate(false, LayerGroups::GroupPitch);
}

TEST_CASE("Original Envelope3D Scratch observes two downward owned coordinate movements with logical Volume selection",
          "[cycle][original-envelope-surface-coordinate-scratch][normal-lifecycle][coordinate-drag]") {
    observeCoordinate(false, LayerGroups::GroupScratch);
}


namespace {

void observeErase(Original::Fixture& host, Observation& evidence,
                  const Original::Identities& ids, VertCube* requestedCube = nullptr, bool markedTarget = false) {
    auto& input = evidence.input;
    auto* mesh = dynamic_cast<EnvelopeMesh*>(input.getMesh());
    REQUIRE(mesh != nullptr);
    auto& keyboard = host.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    auto& manager = evidence.watch.getUndoManager();
    juce::Array<juce::var> structuralPhases;
    juce::DynamicObject::Ptr canonicalProducts = new juce::DynamicObject();
    const bool combined = requestedCube != nullptr;
    const auto createdPrefix = evidence.outcome;
    const auto createdTarget = evidence.target;
    evidence.outcome = Trace::object({ { "claim", "Observe membership change or honest no-op; no inverse assumed" } });
    if (combined && !markedTarget) {
        evidence.outcome.getDynamicObject()->setProperty("createdPrefix", createdPrefix);
        evidence.outcome.getDynamicObject()->setProperty("createdTarget", createdTarget);
    }
    const auto storage = [&] {
        juce::MemoryOutputStream stream;
        Original::writeMesh(stream, *mesh, ids);
        for (auto* cube : mesh->getCubes()) {
            for (const float gain : cube->guideCurveGains) {
                stream.writeFloat(gain);
            }
        }
        return stream.getMemoryBlock();
    };
    const auto strings = [](const juce::StringArray& source) {
        juce::Array<juce::var> result;
        for (const auto& value : source) {
            result.add(value);
        }
        return result;
    };
    const auto columnProduct = [&](const std::vector<Column>& columns) {
        const auto value = coordinateCanonicalColumns(columns);
        const auto identity = value["identity"].toString();
        if (!canonicalProducts->hasProperty(identity)) {
            canonicalProducts->setProperty(identity, value);
        }
        return identity;
    };
    const auto record = [&](const juce::String& phase, const char* event) {
        const auto recordedPhase = combined && !phase.startsWith("erase") ? "erase-" + phase : phase;
        juce::Array<juce::var> vertices, cubes, loops, sustains;
        for (auto* vertex : mesh->getVerts()) {
            vertices.add(ids.vertex(vertex));
        }
        for (auto* cube : mesh->getCubes()) {
            cubes.add(ids.cube(cube));
        }
        std::set<int> loopIds, sustainIds;
        for (auto* cube : mesh->loopCubes) {
            loopIds.insert(ids.cube(cube));
        }
        for (auto* cube : mesh->sustainCubes) {
            sustainIds.insert(ids.cube(cube));
        }
        for (const int cube : loopIds) {
            loops.add(cube);
        }
        for (const int cube : sustainIds) {
            sustains.add(cube);
        }
        {
            auto& visual = host.repo.get<VisualDsp>("VisualDsp");
            const juce::ScopedLock audio(host.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
            const juce::ScopedLock calculation(visual.getCalculationLock());
            structuralPhases.add(Trace::object({ { "phase", markedTarget ? recordedPhase : phase },
                    { "vertexIds", vertices }, { "cubeIds", cubes },
                    { "loopCubeIds", loops }, { "sustainCubeIds", sustains },
                    { "timeColumns", columnProduct(visual.getTimeColumns()) },
                    { "frequencyColumns", columnProduct(visual.getFreqColumns()) },
                    { "undoDescriptions", strings(manager.getUndoDescriptions()) },
                    { "redoDescriptions", strings(manager.getRedoDescriptions()) },
                    { "keyboardOwnsE3", keyboard.getCurrentInteractor() == &input } }));
        }
        const bool canonical = !markedTarget || EnvelopeMarkerEditing::TopologyMembership::canonical(*mesh);
        if (markedTarget) {
            auto* row = structuralPhases.getReference(structuralPhases.size() - 1).getDynamicObject();
            row->setProperty("loop", loops);
            row->setProperty("sustain", sustains);
            row->setProperty("allMarkersInStorage", canonical);
        }
        evidence.outcome.getDynamicObject()->setProperty("structuralPhases", structuralPhases);
        evidence.outcome.getDynamicObject()->setProperty("canonicalProducts", juce::var(canonicalProducts.get()));
        evidence.record(recordedPhase, event);
        if (markedTarget) {
            REQUIRE(canonical);
        }
    };
    record("normal-public-baseline", "baseline");
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    std::optional<juce::Point<int>> pixel;
    VertCube* targetCube {};
    for (const auto& pair : input.getInterceptPairs()) {
        const juce::Point<int> candidate(juce::roundToInt(evidence.surface.sx(pair.x)),
                                        juce::roundToInt(evidence.surface.sy(pair.y)));
        if ((!combined || pair.parent == requestedCube) && !pair.pole && pair.parent != nullptr && plot.contains(candidate)
                && (markedTarget || (mesh->loopCubes.count(pair.parent) == 0 && mesh->sustainCubes.count(pair.parent) == 0))) {
            pixel = candidate;
            targetCube = pair.parent;
            break;
        }
    }
    if (combined && !pixel.has_value()) {
        evidence.write("erase-target", markedTarget ? "no-visible-marked-cut-child-low-pole"
                                                    : "no-visible-publicly-created-nonmarker-low-pole");
    }
    REQUIRE(pixel.has_value());
    const auto choice = markedTarget ? "visible-marked-cut-child-low-pole"
            : combined ? "publicly-created-visible-nonmarker-low-pole" : "first-visible-owned-non-marker-low-pole";
    evidence.target = Trace::object({ { "choice", choice },
            { "pixel", Trace::point({ float(pixel->x), float(pixel->y) }) }, { "cube", ids.cube(targetCube) } });
    const auto pointer = [&](int flags) {
        const Vertex2 world(evidence.surface.invertScaleX(pixel->x), evidence.surface.invertScaleY(pixel->y));
        return host.pointer(input, world, flags).withNewPosition(pixel->toFloat());
    };
    const auto hover = pointer(0);
    evidence.step(combined ? "erase-hover" : "hover", "mouseMove", [&] { input.mouseMove(hover); }, &hover);
    const auto down = pointer(juce::ModifierKeys::leftButtonModifier);
    evidence.step(combined ? "erase-down" : "down", "mouseDown", [&] { input.mouseDown(down); }, &down);
    const auto up = pointer(0);
    evidence.step(combined ? "erase-up" : "up", "mouseUp", [&] { input.mouseUp(up); }, &up);
    REQUIRE(evidence.inspector.getCurrentInteractor() == &input);
    REQUIRE(keyboard.getCurrentInteractor() == &input);
    REQUIRE(input.getSelected().size() == 1);
    REQUIRE(input.getSelected().front()->isOwnedBy(targetCube));
    if (markedTarget) {
        REQUIRE(mesh->sustainCubes.count(targetCube) == 1);
    }
    if (!combined) {
        REQUIRE(ids.cube(targetCube) == 2);
        REQUIRE(ids.vertex(input.getSelected().front()) == 16);
    }
    evidence.target.getDynamicObject()->setProperty("selectedVertex", ids.vertex(input.getSelected().front()));
    const auto beforeVertices = mesh->getVerts();
    const auto beforeCubes = mesh->getCubes();
    const auto beforeValues = Trace::meshValues(*mesh);
    const auto beforeStorage = combined ? storage() : juce::MemoryBlock();
    const int previousHistory = manager.getUndoDescriptions().size();
    const auto beforeLoops = combined ? mesh->loopCubes : std::set<VertCube*>();
    const auto beforeSustains = combined ? mesh->sustainCubes : std::set<VertCube*>();
    const auto invoke = [&](int command, bool deleteKey) {
        REQUIRE(keyboard.getCurrentInteractor() == &input);
        juce::ModifierKeys::currentModifiers = {};
        juce::ApplicationCommandTarget::InvocationInfo invocation(command);
        invocation.originatingComponent = evidence.surface.getComponent();
        if (deleteKey) {
            invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
            invocation.keyPress = juce::KeyPress(juce::KeyPress::deleteKey, juce::ModifierKeys(), 0);
            invocation.isKeyDown = true;
            REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(invocation.keyPress) == command);
        }
        return keyboard.getCommandManager().invoke(invocation, false);
    };
    record("selected", "actual-click-up");
    evidence.write("erase-return", "entered-public-Delete");
    const bool eraseInvoked = invoke(KeyboardInputHandler::CommandEraseSelected, true);
    auto* outcome = evidence.outcome.getDynamicObject();
    outcome->setProperty("eraseCommandInvoked", eraseInvoked);
    outcome->setProperty("membershipChangedAtReturn", mesh->getVerts() != beforeVertices || mesh->getCubes() != beforeCubes);
    outcome->setProperty("meshValuesChangedAtReturn", Trace::meshValues(*mesh) != beforeValues);
    juce::Array<const juce::UndoableAction*> actions;
    manager.getActionsInCurrentTransaction(actions);
    std::vector<ResponsiveUndoableAction*> roles;
    juce::Array<juce::var> actionKinds;
    for (const auto* action : actions) {
        auto* responsive = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(action));
        actionKinds.add(responsive != nullptr ? "responsive" : "other");
        if (responsive != nullptr) {
            roles.push_back(responsive);
        }
    }
    outcome->setProperty("actionKindsAfterErase", actionKinds);
    const auto complete = [&](const char* phase, bool reverse) {
        record(juce::String(phase) + "-return", "public-command-return");
        evidence.drain();
        record(juce::String(phase) + "-input-ui", "normal-input-ui");
        for (std::size_t index = 0; index < roles.size(); ++index) {
            roles[reverse ? roles.size() - index - 1 : index]->handleUpdateNowIfNeeded();
            record(juce::String(phase) + "-role" + juce::String(int(index)), "existing-queued-responsive-role");
        }
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        evidence.drain();
        record(juce::String(phase) + "-ui", "normal-message-and-input-ui");
    };
    complete("erase", false);
    const auto erasedStorage = combined ? storage() : juce::MemoryBlock();
    auto erasedLoops = beforeLoops;
    auto erasedSustains = beforeSustains;
    if (markedTarget) {
        for (auto* cube : beforeCubes) {
            if (std::find(mesh->getCubes().begin(), mesh->getCubes().end(), cube) == mesh->getCubes().end()) {
                erasedLoops.erase(cube);
                erasedSustains.erase(cube);
            }
        }
        REQUIRE(erasedSustains.size() < beforeSustains.size());
        REQUIRE(std::find(mesh->getCubes().begin(), mesh->getCubes().end(), targetCube) == mesh->getCubes().end());
    }
    if (combined) {
        const bool removed = mesh->getCubes().size() < beforeCubes.size()
                && mesh->getVerts().size() < beforeVertices.size();
        outcome->setProperty("positiveEraseObserved", removed);
        evidence.write("erase-positive", "observed-before-assert");
        REQUIRE(eraseInvoked);
        REQUIRE(removed);
        REQUIRE(manager.getUndoDescriptions().size() == previousHistory + 1);
        REQUIRE(roles.size() == 2);
        REQUIRE(mesh->loopCubes == erasedLoops);
        REQUIRE(mesh->sustainCubes == erasedSustains);
    }
    outcome->setProperty("undoAvailableAfterErase", manager.canUndo());
    evidence.write("undo-return", "entered-public-Undo");
    outcome->setProperty("undoCommandInvoked", invoke(KeyboardInputHandler::CommandUndo, false));
    complete("undo", true);
    const auto restoredRaw = input.rasterizerSnapshot();
    const auto admission = input.meshElementAdmission(restoredRaw);
    const bool restoredCubeAdmitted = !admission.cube || admission.cube(targetCube);
    outcome->setProperty("undoAdmission", Trace::object({ { "restoredCube", ids.cube(targetCube) },
            { "admitted", restoredCubeAdmitted }, { "intercepts", int(restoredRaw.intercepts().size()) },
            { "curves", int(restoredRaw.curves().size()) }, { "colorPoints", int(restoredRaw.colorPoints().size()) } }));
    evidence.write("undo-admission", "observed-before-assert");
    REQUIRE(mesh->getCubes() == beforeCubes);
    REQUIRE(restoredRaw.intercepts().empty());
    REQUIRE(restoredRaw.curves().empty());
    REQUIRE(restoredRaw.colorPoints().empty());
    REQUIRE(restoredCubeAdmitted);
    outcome->setProperty("meshMembershipMatchesBaselineAfterUndo",
            mesh->getVerts() == beforeVertices && mesh->getCubes() == beforeCubes);
    outcome->setProperty("meshValuesMatchBaselineAfterUndo", Trace::meshValues(*mesh) == beforeValues);
    outcome->setProperty("redoAvailableAfterUndo", manager.canRedo());
    if (combined) {
        const bool restored = storage() == beforeStorage;
        outcome->setProperty("exactStorageRestoredAfterEraseUndo", restored);
        evidence.write("erase-undo-positive", "observed-before-assert");
        REQUIRE(restored);
        REQUIRE(mesh->loopCubes == beforeLoops);
        REQUIRE(mesh->sustainCubes == beforeSustains);
        REQUIRE(manager.canRedo());
    }
    evidence.write("redo-return", "entered-public-Redo");
    outcome->setProperty("redoCommandInvoked", invoke(KeyboardInputHandler::CommandRedo, false));
    complete("redo", false);
    outcome->setProperty("membershipChangedAfterRedo", mesh->getVerts() != beforeVertices || mesh->getCubes() != beforeCubes);
    if (combined) {
        const bool replayed = storage() == erasedStorage;
        outcome->setProperty("exactStorageRestoredAfterEraseRedo", replayed);
        evidence.write("erase-redo-positive", "observed-before-assert");
        REQUIRE(replayed);
        REQUIRE(mesh->loopCubes == erasedLoops);
        REQUIRE(mesh->sustainCubes == erasedSustains);
    }
    if (markedTarget) {
        evidence.watch.reset();
        record("erase-history-cleared", "EditWatcher::reset");
        REQUIRE_FALSE(manager.canUndo());
        REQUIRE_FALSE(manager.canRedo());
        REQUIRE(mesh->loopCubes == erasedLoops);
        REQUIRE(mesh->sustainCubes == erasedSustains);
        const auto saved = mesh->writeJSON();
        REQUIRE(saved["sustainIndices"].getArray() != nullptr);
        REQUIRE(saved["sustainIndices"].getArray()->size() == int(erasedSustains.size()));
    }
    evidence.write({}, "sequence-complete");
}

void observeVolumeErase() {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    // Updateable has no removeListener; counters outlive repository teardown.
    std::array<Original::Updates, 2> work;
    Original::Fixture host("SimpleBass", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    auto& input = host.repo.get<EnvelopeInter3D>("EnvelopeInter3D");
    auto* mesh = dynamic_cast<EnvelopeMesh*>(input.getMesh());
    REQUIRE(mesh != nullptr);
    // Erase adds no identities; detached identities remain history-owned.
    const Original::Identities ids(*mesh);
    Observation evidence(host, false, work, false, "volume-red-simplebass-erase-nonmarker-rt0",
            "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume Pitch/Volume/enable/Red prefix; "
            "RT off; actual non-marker hover/down/up; focused mapped Delete; public command-manager Undo/Redo; "
            "no selection/focus/marker/collision repair or explicit input update", &ids);
    observeErase(host, evidence, ids);
}

}

TEST_CASE("Original Envelope3D Volume observes focused Delete on the owned nonmarker point and public Undo/Redo",
          "[cycle][original-envelope-surface-erase-volume][normal-lifecycle][membership]") {
    observeVolumeErase();
}


namespace {

struct OriginalE3CreateAccess : Interactor {
    static auto box() { return &OriginalE3CreateAccess::getCube; }
};

void observeVolumeCreate(int storageGroup = LayerGroups::GroupVolume) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    std::array<Original::Updates, 2> work;
    CoordinateCanonicalCompletion canonicalListener;
    Original::Fixture host("SimpleBass", Original::Domain::Time, Vertex::Time);
    configureVolume(host, storageGroup);
    const bool combined = storageGroup != LayerGroups::GroupVolume;
    const int heldUpdates = combined ? 0 : 2;
    auto& input = host.repo.get<EnvelopeInter3D>("EnvelopeInter3D");
    auto* mesh = dynamic_cast<EnvelopeMesh*>(input.getMesh());
    REQUIRE(mesh != nullptr);
    Original::Identities ids(*mesh);
    Observation evidence(host, false, work, false,
            storageGroup == LayerGroups::GroupPitch ? "pitch-red-simplebass-create-erase-interior-rt0"
                    : storageGroup == LayerGroups::GroupScratch ? "scratch-red-simplebass-create-erase-interior-rt0"
                    : "volume-red-simplebass-create-interior-rt0",
            combined
                    ? "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume Pitch/Volume/enable/Red prefix; "
                      "actual public Pitch/Scratch button and drain; RT off; same fixed plot37pctX/62pctY right Create click; "
                      "public Undo/Redo; select that publicly-created visible nonmarker low-pole and Delete/Undo/Redo; "
                      "logical selection remains Volume; no mesh/marker/focus/selection repair or retry"
                    : "OriginalSurface Fixture SimpleBass Time/Time; unchanged configureVolume Pitch/Volume/enable/Red prefix; "
                      "RT off; actual plot37pctX/62pctY right Create; two held updates only if inserted; "
                      "normal release and available public Undo/Redo; no focus/selection/raw/marker repair", nullptr, &ids);
    auto& keyboard = host.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    auto& manager = evidence.watch.getUndoManager();
    const auto beforeVertices = mesh->getVerts();
    const auto beforeCubes = mesh->getCubes();
    const auto beforeValues = Trace::meshValues(*mesh);
    const auto ownRaw = input.rasterizerSnapshot();
    const bool constructionIs3D = input.is3DInteractor() && input.getOppositeInteractor() != nullptr;
    evidence.outcome = Trace::object({ { "claim", combined
                    ? "Observe one fixed public insertion click and owning replay; no held movement claim"
                    : "Observe actual public insertion and two stored updates; no success assumed" },
            { "construction", Trace::object({ { "source", input.getUpdateSource() },
                    { "oppositePresent", input.getOppositeInteractor() != nullptr },
                    { "is3D", constructionIs3D }, { "ownHelperIntercepts", int(ownRaw.intercepts().size()) },
                    { "ownCurves", int(ownRaw.curves().size()) }, { "ownColorPoints", int(ownRaw.colorPoints().size()) },
                    { "outerInterceptCount", int(ownRaw.intercepts().size()) }, { "yDimension", input.dims.y },
                    { "insertionBox", morph((input.*OriginalE3CreateAccess::box())()) } }) } });
    auto* outcome = evidence.outcome.getDynamicObject();
    REQUIRE(input.getOppositeInteractor() == nullptr);
    REQUIRE_FALSE(constructionIs3D);
    REQUIRE(ownRaw.intercepts().empty());
    REQUIRE(ownRaw.curves().empty());
    REQUIRE(ownRaw.colorPoints().empty());
    REQUIRE(input.getUpdateSource() == UpdateSources::SourceEnvelope3D);
    REQUIRE(mesh == host.library.getCurrentMesh(storageGroup));
    REQUIRE(input.layerType == LayerGroups::GroupVolume);
    REQUIRE(&input.getSelected() == &host.library.getSelectedByType(LayerGroups::GroupVolume));
    const auto membership = input.captureMeshMembershipTarget();
    REQUIRE(membership.resolve);
    REQUIRE(membership.resolve() == mesh);
    REQUIRE(membership.current);
    REQUIRE(membership.current());
    REQUIRE(input.dims.x == Vertex::Red);
    REQUIRE(input.dims.y == Vertex::Phase);
    REQUIRE(host.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::SelectWithRight) == 0);
    std::vector<ResponsiveUndoableAction*> roles;
    juce::Array<juce::var> observations;
    juce::DynamicObject::Ptr products = new juce::DynamicObject();
    const auto strings = [](const juce::StringArray& source) {
        juce::Array<juce::var> result;
        for (const auto& value : source) {
            result.add(value);
        }
        return result;
    };
    const auto markers = [&](const auto& source) {
        std::set<int> ordered;
        for (auto* cube : source) {
            ordered.insert(ids.cube(cube));
        }
        juce::Array<juce::var> result;
        for (const int cube : ordered) {
            result.add(cube);
        }
        return result;
    };
    const auto product = [&](const std::vector<Column>& columns) {
        const auto value = coordinateCanonicalColumns(columns);
        const auto identity = value["identity"].toString();
        if (!products->hasProperty(identity)) {
            products->setProperty(identity, value);
        }
        return identity;
    };
    const auto record = [&](const juce::String& phase, const char* event, const juce::MouseEvent* pointer = nullptr) {
        ids.append(*mesh);
        juce::Array<const juce::UndoableAction*> actions;
        manager.getActionsInCurrentTransaction(actions);
        juce::Array<juce::var> descriptions;
        for (const auto* action : actions) {
            auto* responsive = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(action));
            if (responsive != nullptr) {
                descriptions.add(responsive->getDescription());
                if (std::find(roles.begin(), roles.end(), responsive) == roles.end()) {
                    roles.push_back(responsive);
                }
            }
        }
        auto& visual = host.repo.get<VisualDsp>("VisualDsp");
        {
            const juce::ScopedLock audio(host.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
            const juce::ScopedLock calculation(visual.getCalculationLock());
            observations.add(Trace::object({ { "phase", phase }, { "meshBeforePaint", Trace::mesh(*mesh, ids) },
                    { "surfaceBeforePaint", Trace::interaction(input, ids) },
                    { "loopCubeIds", markers(mesh->loopCubes) },
                    { "sustainCubeIds", markers(mesh->sustainCubes) }, { "currentActions", actions.size() },
                    { "responsiveDescriptions", descriptions }, { "undoDescriptions", strings(manager.getUndoDescriptions()) },
                    { "redoDescriptions", strings(manager.getRedoDescriptions()) },
                    { "timeColumns", product(visual.getTimeColumns()) },
                    { "frequencyColumns", product(visual.getFreqColumns()) },
                    { "gridBeforePaint", (evidence.*member(OriginalE3CoordinateGrid {}))() },
                    { "keyboardOwnsE3", keyboard.getCurrentInteractor() == &input },
                    { "inspectorOwnsE3", evidence.inspector.getCurrentInteractor() == &input } }));
        }
        outcome->setProperty("observations", observations);
        outcome->setProperty("canonicalProducts", juce::var(products.get()));
        evidence.record(phase, event, pointer);
    };
    const auto step = [&](const juce::String& phase, const char* event, const auto& operation,
                          const juce::MouseEvent* pointer = nullptr, bool reverse = false) {
        evidence.write(phase, "entered-public-operation");
        operation();
        // JUCE clears its owned actions when an inverse rejects.
        if (!manager.canUndo() && !manager.canRedo()) {
            roles.clear();
        }
        record(phase + "-return", event, pointer);
        evidence.drain();
        // Existing TestSurfaceCreate/Erase delivery: only queued work is handled.
        for (std::size_t index = 0; index < roles.size(); ++index) {
            roles[reverse ? roles.size() - index - 1 : index]->handleUpdateNowIfNeeded();
        }
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        evidence.drain();
        record(phase + "-ui", "normal-queued-completion", pointer);
    };
    record("normal-public-baseline", "baseline");
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    REQUIRE(plot.getWidth() > 32);
    REQUIRE(plot.getHeight() > 32);
    const juce::Point<int> pixel(plot.getX() + juce::roundToInt(0.37 * (plot.getWidth() - 1)),
                                 plot.getY() + juce::roundToInt(0.62 * (plot.getHeight() - 1)));
    REQUIRE(plot.contains(pixel));
    REQUIRE(plot.contains(pixel.translated(-2, -2)));
    evidence.target = Trace::object({ { "choice", "actual-plot-37pctX-62pctY-interior" },
            { "pixel", Trace::point({ float(pixel.x), float(pixel.y) }) },
            { "world", Trace::point({ evidence.surface.invertScaleX(pixel.x), evidence.surface.invertScaleY(pixel.y) }) },
            { "deliveredOffsets", juce::Array<juce::var> { Trace::point({ -1.f, -1.f }), Trace::point({ -2.f, -2.f }) } } });
    const auto pointer = [&](juce::Point<int> delivered, int buttons) {
        const Vertex2 world(evidence.surface.invertScaleX(delivered.x), evidence.surface.invertScaleY(delivered.y));
        return host.pointer(input, world, buttons).withNewPosition(delivered.toFloat());
    };
    const auto hover = pointer(pixel, 0);
    step("hover", "mouseMove", [&] { input.mouseMove(hover); }, &hover);
    const int right = juce::ModifierKeys::rightButtonModifier;
    const auto down = pointer(pixel, right);
    bool added {};
    VertCube* createdCube {};
    step("down", "mouseDown", [&] {
        input.mouseDown(down);
        added = mesh->getCubes().size() == beforeCubes.size() + 1;
        if (added) {
            for (auto* cube : mesh->getCubes()) {
                if (std::find(beforeCubes.begin(), beforeCubes.end(), cube) == beforeCubes.end()) {
                    createdCube = cube;
                    break;
                }
            }
        }
        ids.append(*mesh);
        outcome->setProperty("createdCube", ids.cube(createdCube));
        outcome->setProperty("routedToCreatingVertex", input.state.actionState == PanelState::CreatingVertex);
        outcome->setProperty("insertedAtPublicReturn", added);
        outcome->setProperty("verticesAddedAtReturn", int(mesh->getVerts().size()) - int(beforeVertices.size()));
        outcome->setProperty("meshChangedAtReturn", Trace::meshValues(*mesh) != beforeValues);
        outcome->setProperty("selectedAtReturn", int(input.getSelected().size()));
    }, &down);
    if (combined) {
        evidence.write("create-positive", "observed-before-assert");
        REQUIRE(added);
        REQUIRE(createdCube != nullptr);
        REQUIRE(mesh->getVerts().size() == beforeVertices.size() + VertCube::numVerts);
    }
    const auto inserted = Trace::meshValues(*mesh);
    const auto createdValues = [&] {
        std::vector<float> result;
        if (createdCube != nullptr) {
            for (const auto* vertex : createdCube->lineVerts) {
                result.insert(result.end(), vertex->values, vertex->values + Vertex::numElements);
            }
        }
        return result;
    };
    int changedMoves {};
    juce::Array<juce::var> moves;
    if (added) {
        for (int update = 1; update <= heldUpdates; ++update) {
            const auto move = pointer(pixel.translated(-update, -update), right);
            const auto previous = Trace::meshValues(*mesh);
            const auto previousCreated = createdValues();
            step("move" + juce::String(update), "mouseDrag", [&] {
                input.mouseDrag(move);
                const bool changed = Trace::meshValues(*mesh) != previous;
                const bool createdChanged = createdValues() != previousCreated;
                changedMoves += createdChanged;
                moves.add(Trace::object({ { "update", update }, { "storedChangeBeforePaint", changed },
                        { "createdCubeStoredChangeBeforePaint", createdChanged } }));
                outcome->setProperty("moves", moves);
            }, &move);
        }
    }
    const auto canonicalDirectory = juce::SystemStats::getEnvironmentVariable(
            "CYCLE_ENVELOPE_CANONICAL_EVIDENCE_DIR", {});
    juce::Array<juce::var> canonicalCompletions;
    std::array<std::uint64_t, 4> previousCanonical;
    for (std::size_t index = 0; index < previousCanonical.size(); ++index) {
        previousCanonical[index] = host.work[index + 3].updates;
    }
    std::function<void()> captureCanonical;
    if (canonicalDirectory.isNotEmpty()) {
        auto& updater = host.repo.get<VisualDspUpdater>("VisualDspUpdater");
        auto& settings = host.repo.get<Settings>("Settings");
        updater.getFXProcessor()->addListener(&canonicalListener);
        captureCanonical = [&] {
            recordEnvelopeCanonicalCompletion(host, evidence, settings, updater, previousCanonical, canonicalCompletions);
        };
    }
    // Updateable has no removeListener. The listener outlives host teardown;
    // this scope clears its borrowed callback before lower locals are destroyed.
    const juce::ScopedValueSetter<std::function<void()>> observeCanonical(
            canonicalListener.capture, std::move(captureCanonical));
    const auto up = pointer(added ? pixel.translated(-heldUpdates, -heldUpdates) : pixel, 0);
    step("up", "mouseUp", [&] { input.mouseUp(up); }, &up);
    canonicalListener.capture = {};
    if (canonicalDirectory.isNotEmpty()) {
        const juce::File directory(canonicalDirectory);
        REQUIRE(directory.createDirectory().wasOk());
        const auto proof = Trace::object({ { "schema", "OriginalEnvelopeCanonicalCompletion.v1" },
                { "case", evidence.name() }, { "boundary", "FXProcessor Updateable postUpdateHook after actual Update" },
                { "scope", "Up only; owning current-view Time/frequency outputs; no forced update or paint" },
                { "completions", canonicalCompletions } });
        REQUIRE(directory.getChildFile(evidence.name() + ".canonical-up.json")
                .replaceWithText(juce::JSON::toString(proof)));
        if (!combined) {
            REQUIRE(canonicalCompletions.size() == 2);
        }
        for (const auto& completion : canonicalCompletions) {
            REQUIRE(int(completion["timeColumns"]["samples"]) > 0);
            REQUIRE(int(completion["frequencyColumns"]["samples"]) > 0);
        }
    }
    const auto released = Trace::meshValues(*mesh);
    const auto releasedVertices = mesh->getVerts();
    const auto releasedCubes = mesh->getCubes();
    outcome->setProperty("changedMoveCount", changedMoves);
    outcome->setProperty("postCreateMovementObserved", released != inserted);
    const auto invoke = [&](int command) {
        juce::ModifierKeys::currentModifiers = {};
        juce::ApplicationCommandTarget::InvocationInfo invocation(command);
        invocation.originatingComponent = evidence.surface.getComponent();
        return keyboard.getCommandManager().invoke(invocation, false);
    };
    const int undoCount = manager.getUndoDescriptions().size();
    outcome->setProperty("availableUndoTransactionsAfterRelease", undoCount);
    int undone {};
    for (int index = 0; index < undoCount && manager.canUndo(); ++index) {
        step("undo" + juce::String(index + 1), "public-command-Undo", [&] {
            outcome->setProperty("lastUndoInvoked", invoke(KeyboardInputHandler::CommandUndo));
        }, nullptr, true);
        ++undone;
    }
    const bool restored = mesh->getVerts() == beforeVertices && mesh->getCubes() == beforeCubes
            && Trace::meshValues(*mesh) == beforeValues;
    outcome->setProperty("baselineRestoredAfterAvailableUndo", restored);
    for (int index = 0; index < undone && manager.canRedo(); ++index) {
        step("redo" + juce::String(index + 1), "public-command-Redo", [&] {
            outcome->setProperty("lastRedoInvoked", invoke(KeyboardInputHandler::CommandRedo));
        });
    }
    const bool replayed = mesh->getVerts() == releasedVertices && mesh->getCubes() == releasedCubes
            && Trace::meshValues(*mesh) == released;
    outcome->setProperty("releasedMembershipAndValuesRestoredAfterAvailableRedo", replayed);
    outcome->setProperty("workingCreateGestureObserved", added && changedMoves == 2 && restored && replayed);
    outcome->setProperty("honestNoOp", !added && mesh->getVerts() == beforeVertices
            && mesh->getCubes() == beforeCubes && Trace::meshValues(*mesh) == beforeValues);
    evidence.write({}, "sequence-complete");
    if (combined) {
        outcome->setProperty("workingCreateClickObserved", added && restored && replayed);
        outcome->setProperty("createHeldUpdateCount", heldUpdates);
        evidence.write("create-replay-positive", "observed-before-assert");
        REQUIRE(undoCount == 1);
        REQUIRE(undone == 1);
        REQUIRE(restored);
        REQUIRE(replayed);
        observeErase(host, evidence, ids, createdCube);
    }
}

}

TEST_CASE("Original Envelope3D Volume observes public interior Selector Create and available inverses",
          "[cycle][original-envelope-surface-create-volume][normal-lifecycle][membership]") {
    observeVolumeCreate();
}

TEST_CASE("Original Envelope3D Pitch admits fixed Create and selected Erase with owning public replay",
          "[cycle][original-envelope-surface-structure-pitch][normal-lifecycle][membership]") {
    observeVolumeCreate(LayerGroups::GroupPitch);
}

TEST_CASE("Original Envelope3D Scratch admits fixed Create and selected Erase with owning public replay",
          "[cycle][original-envelope-surface-structure-scratch][normal-lifecycle][membership]") {
    observeVolumeCreate(LayerGroups::GroupScratch);
}

TEST_CASE("Original Envelope3D Axe transfers real sustain ownership through public replay and history clear",
          "[cycle][original-envelope-surface-axe-markers][normal-lifecycle][membership]") {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    std::array<Original::Updates, 2> work;
    Original::Fixture host("SimpleBass", Original::Domain::Time, Vertex::Time);
    configureVolume(host);
    auto& input = host.repo.get<EnvelopeInter3D>("EnvelopeInter3D");
    auto* const mesh = dynamic_cast<EnvelopeMesh*>(input.getMesh());
    REQUIRE(mesh != nullptr);
    REQUIRE(mesh->sustainCubes.size() == 1);
    Original::Identities ids(*mesh);
    Observation evidence(host, false, work, false, "volume-red-simplebass-axe-sustain-rt0",
            "OriginalSurface SimpleBass normal public Volume/Red setup; actual sustain segment midpoint; "
            "real Selector focus click, mapped key6, one Axe click and public Undo/Redo; applied history clear; "
            "no marker/selection/source repair or alternate-point retry", nullptr, &ids);
    const auto beforeCubes = mesh->getCubes();
    const auto beforeVertices = mesh->getVerts();
    const auto beforeValues = Trace::meshValues(*mesh);
    const auto beforeLoops = mesh->loopCubes;
    const auto beforeSustains = mesh->sustainCubes;
    auto* const marked = *beforeSustains.begin();
    auto& keyboard = host.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    auto& manager = evidence.watch.getUndoManager();
    juce::Array<juce::var> markerPhases;
    juce::DynamicObject::Ptr products = new juce::DynamicObject();
    evidence.outcome = Trace::object({ { "claim", "One real marked cut; no held movement claim" } });
    auto& settings = host.repo.get<Settings>("Settings");
    evidence.outcome.getDynamicObject()->setProperty("canonicalContext", Trace::object({
            { "primary", settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis) },
            { "group", settings.getGlobalSettingValue(AppSettings::CurrentEnvGroup) },
            { "viewStage", settings.getGlobalSettingValue(AppSettings::ViewStage) },
            { "drawWave", settings.getGlobalSettingValue(AppSettings::DrawWave) },
            { "magnitude", settings.getGlobalSettingValue(AppSettings::MagnitudeDrawMode) },
            { "realtime", settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) },
            { "width", host.wave.getWindowWidthPixels() } }));
    const auto product = [&](const std::vector<Column>& columns) {
        const auto value = coordinateCanonicalColumns(columns);
        const auto identity = value["identity"].toString();
        if (!products->hasProperty(identity)) {
            products->setProperty(identity, value);
        }
        return identity;
    };
    const auto canonical = [&] {
        for (const auto* memberships : { &mesh->loopCubes, &mesh->sustainCubes }) {
            for (auto* cube : *memberships) {
                if (std::find(mesh->getCubes().begin(), mesh->getCubes().end(), cube) == mesh->getCubes().end()) {
                    return false;
                }
            }
        }
        return true;
    };
    const auto record = [&](const juce::String& phase, const char* event, const juce::MouseEvent* pointer = nullptr) {
        ids.append(*mesh);
        const auto markers = [&](const auto& source) {
            std::set<int> ordered;
            for (auto* cube : source) {
                ordered.insert(ids.cube(cube));
            }
            juce::Array<juce::var> result;
            for (const int cube : ordered) {
                result.add(cube);
            }
            return result;
        };
        auto& visual = host.repo.get<VisualDsp>("VisualDsp");
        {
            const juce::ScopedLock audio(host.repo.get<SynthAudioSource>("SynthAudioSource").getLock());
            const juce::ScopedLock calculation(visual.getCalculationLock());
            markerPhases.add(Trace::object({ { "phase", phase }, { "loop", markers(mesh->loopCubes) },
                    { "sustain", markers(mesh->sustainCubes) }, { "allMarkersInStorage", canonical() },
                    { "timeColumns", product(visual.getTimeColumns()) },
                    { "frequencyColumns", product(visual.getFreqColumns()) } }));
        }
        evidence.outcome.getDynamicObject()->setProperty("markerPhases", markerPhases);
        evidence.outcome.getDynamicObject()->setProperty("canonicalProducts", juce::var(products.get()));
        evidence.record(phase, event, pointer);
        REQUIRE(canonical());
    };
    std::optional<Vertex2> point;
    const auto& pairs = input.getInterceptPairs();
    for (std::size_t index = 0; index + 1 < pairs.size(); index += 2) {
        const auto& low = pairs[index];
        const auto& high = pairs[index + 1];
        if (low.parent == marked && high.parent == marked && !low.isWrapped && !high.isWrapped) {
            point = Vertex2((low.x + high.x) * 0.5f, (low.y + high.y) * 0.5f);
            break;
        }
    }
    REQUIRE(point);
    evidence.target = Trace::object({ { "choice", "actual-sustain-segment-midpoint" },
            { "cube", ids.cube(marked) }, { "world", Trace::point(*point) } });
    const auto hover = host.pointer(input, *point, 0);
    input.mouseMove(hover);
    record("axe-focus-hover", "mouseMove", &hover);
    const auto focusDown = host.pointer(input, *point, juce::ModifierKeys::leftButtonModifier);
    input.mouseDown(focusDown);
    record("axe-focus-down", "mouseDown", &focusDown);
    const auto focusUp = host.pointer(input, *point, 0);
    input.mouseUp(focusUp);
    evidence.drain();
    record("axe-baseline", "normal-public-selector-focus-click", &focusUp);
    input.mouseMove(hover);
    record("axe-hover", "mouseMove", &hover);
    REQUIRE(keyboard.getCurrentInteractor() == &input);
    juce::ApplicationCommandTarget::InvocationInfo axe(KeyboardInputHandler::CommandAxeTool);
    axe.originatingComponent = evidence.surface.getComponent();
    axe.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
    axe.keyPress = juce::KeyPress('6', juce::ModifierKeys(), '6');
    axe.isKeyDown = true;
    REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(axe.keyPress)
            == KeyboardInputHandler::CommandAxeTool);
    REQUIRE(keyboard.getCommandManager().invoke(axe, false));
    record("axe-command", "public-key6", &hover);
    const auto down = host.pointer(input, *point, juce::ModifierKeys::leftButtonModifier);
    input.mouseDown(down);
    record("axe-down-return", "mouseDown", &down);
    REQUIRE(mesh->getCubes().size() > beforeCubes.size());
    REQUIRE(mesh->getVerts().size() > beforeVertices.size());
    REQUIRE(mesh->sustainCubes.count(marked) == 0);
    REQUIRE(mesh->sustainCubes.size() == beforeSustains.size() + 1);
    REQUIRE(mesh->loopCubes == beforeLoops);
    juce::Array<const juce::UndoableAction*> actions;
    manager.getActionsInCurrentTransaction(actions);
    std::vector<ResponsiveUndoableAction*> roles;
    for (const auto* action : actions) {
        auto* responsive = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(action));
        REQUIRE(responsive != nullptr);
        roles.push_back(responsive);
    }
    REQUIRE(roles.size() == 2);
    const auto complete = [&](const char* phase, bool reverse) {
        evidence.drain();
        for (std::size_t index = 0; index < roles.size(); ++index) {
            roles[reverse ? roles.size() - index - 1 : index]->handleUpdateNowIfNeeded();
            record(juce::String(phase) + "-role" + juce::String(int(index)), "existing-responsive-role");
        }
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        evidence.drain();
        record(juce::String(phase) + "-settled", "normal-message-and-input-ui");
    };
    complete("axe-down", false);
    const auto up = host.pointer(input, *point, 0);
    input.mouseUp(up);
    record("axe-up", "mouseUp", &up);
    evidence.drain();
    record("axe-up-settled", "normal-input-ui-completion", &up);
    const auto splitCubes = mesh->getCubes();
    const auto splitVertices = mesh->getVerts();
    const auto splitValues = Trace::meshValues(*mesh);
    const auto splitLoops = mesh->loopCubes;
    const auto splitSustains = mesh->sustainCubes;
    REQUIRE(manager.getUndoDescriptions().size() == 1);
    const auto invoke = [&](int command) {
        juce::ModifierKeys::currentModifiers = {};
        juce::ApplicationCommandTarget::InvocationInfo invocation(command);
        invocation.originatingComponent = evidence.surface.getComponent();
        return keyboard.getCommandManager().invoke(invocation, false);
    };
    REQUIRE(invoke(KeyboardInputHandler::CommandUndo));
    record("axe-undo-return", "public-Undo");
    complete("axe-undo", true);
    REQUIRE(mesh->getCubes() == beforeCubes);
    REQUIRE(mesh->getVerts() == beforeVertices);
    REQUIRE(Trace::meshValues(*mesh) == beforeValues);
    REQUIRE(mesh->loopCubes == beforeLoops);
    REQUIRE(mesh->sustainCubes == beforeSustains);
    REQUIRE(invoke(KeyboardInputHandler::CommandRedo));
    record("axe-redo-return", "public-Redo");
    complete("axe-redo", false);
    REQUIRE(mesh->getCubes() == splitCubes);
    REQUIRE(mesh->getVerts() == splitVertices);
    REQUIRE(Trace::meshValues(*mesh) == splitValues);
    REQUIRE(mesh->loopCubes == splitLoops);
    REQUIRE(mesh->sustainCubes == splitSustains);
    evidence.watch.reset();
    record("axe-history-cleared", "EditWatcher::reset");
    REQUIRE_FALSE(manager.canUndo());
    REQUIRE_FALSE(manager.canRedo());
    REQUIRE(mesh->loopCubes == splitLoops);
    REQUIRE(mesh->sustainCubes == splitSustains);
    const auto saved = mesh->writeJSON();
    REQUIRE(saved["sustainIndices"].getArray() != nullptr);
    REQUIRE(saved["sustainIndices"].getArray()->size() == int(splitSustains.size()));
    const auto cutOutcome = evidence.outcome;
    const auto cutTarget = evidence.target;
    REQUIRE(invoke(KeyboardInputHandler::CommandSelectTool));
    const auto bounds = evidence.surface.getViewportBounds();
    const juce::Rectangle<int> plot(bounds.paddingLeft, bounds.verticalPadding,
            bounds.width - bounds.paddingLeft - bounds.paddingRight, bounds.height - 2 * bounds.verticalPadding);
    VertCube* eraseChild {};
    for (const auto& pair : input.getInterceptPairs()) {
        const juce::Point<int> candidate(juce::roundToInt(evidence.surface.sx(pair.x)),
                                        juce::roundToInt(evidence.surface.sy(pair.y)));
        if (!pair.pole && pair.parent != nullptr && plot.contains(candidate)
                && splitSustains.count(pair.parent) != 0) {
            eraseChild = pair.parent;
            break;
        }
    }
    REQUIRE(eraseChild != nullptr);
    observeErase(host, evidence, ids, eraseChild, true);
    const auto eraseOutcome = evidence.outcome;
    const auto eraseTarget = evidence.target;
    evidence.outcome = cutOutcome;
    evidence.outcome.getDynamicObject()->setProperty("markedErase", eraseOutcome);
    evidence.outcome.getDynamicObject()->setProperty("markedEraseTarget", eraseTarget);
    evidence.target = cutTarget;
    evidence.write({}, "sequence-complete");
}
