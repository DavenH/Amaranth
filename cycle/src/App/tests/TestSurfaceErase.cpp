#include <array>
#include <cstdint>
#include <cstring>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/KeyboardInputHandler.h>
#include <Inter/UndoableActions.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../../UI/Panels/PlaybackPanel.h"

namespace {

namespace Trace = OriginalSurfaceInteractionTrace;
using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;

struct InputAccess : Interactor {
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
};

struct Route {
    Domain domain;
    const char* name;
};

constexpr std::array<Route, 3> routes {{
    { Domain::Time, "wave-time" }, { Domain::Magnitude, "magnitude-time" }, { Domain::Phase, "phase-time" }
}};

std::vector<ResponsiveUndoableAction*> actions(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> recorded;
    fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().getActionsInCurrentTransaction(recorded);
    std::vector<ResponsiveUndoableAction*> result;
    for (const auto* item : recorded) {
        auto* action = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(item));
        REQUIRE(action != nullptr);
        result.push_back(action);
    }
    return result;
}

void invoke(Fixture& fixture, int command, bool key = false) {
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    REQUIRE(keyboard.getCurrentInteractor() == &fixture.input);
    juce::ModifierKeys::currentModifiers = {};
    juce::ApplicationCommandTarget::InvocationInfo invocation(command);
    invocation.originatingComponent = fixture.surface.getComponent();
    if (key) {
        invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
        invocation.keyPress = juce::KeyPress(juce::KeyPress::deleteKey, juce::ModifierKeys(), 0);
        invocation.isKeyDown = true;
        REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(invocation.keyPress) == command);
    }
    REQUIRE(keyboard.getCommandManager().invoke(invocation, false));
}

juce::var strings(const juce::StringArray& source) {
    juce::Array<juce::var> result;
    for (const auto& item : source) {
        result.add(item);
    }
    return result;
}

juce::var floatBytes(Buffer<float> source) {
    const juce::MemoryBlock bytes(source.get(), std::size_t(source.size()) * sizeof(float));
    return Trace::object({ { "samples", source.size() }, { "nativeFloat32", bytes.toBase64Encoding() } });
}

juce::var paint(const std::vector<OriginalSurfaceAuthoring::Command>& source) {
    juce::Array<juce::var> result;
    for (const auto& command : source) {
        juce::Array<juce::var> positions, first, last;
        for (const auto point : command.positions) {
            positions.add(Trace::point(point));
        }
        for (const auto value : command.first.v) {
            first.add(value);
        }
        for (const auto value : command.last.v) {
            last.add(value);
        }
        result.add(Trace::object({ { "kind", int(command.kind) }, { "scale", command.scale },
                { "smoothing", command.lineSmoothing }, { "width", command.width }, { "size", command.pointSize },
                { "first", first }, { "last", last }, { "positions", positions }, { "texture", command.textureRole },
                { "target", juce::Array<juce::var> { command.target.getX(), command.target.getY(),
                        command.target.getWidth(), command.target.getHeight() } },
                { "source", juce::Array<juce::var> { command.source.getX(), command.source.getY(),
                        command.source.getWidth(), command.source.getHeight() } } }));
    }
    return result;
}

// Erase adds no identities. Keep the original lookup through detachment and
// inverse replay so pending raw/pairs may still name history-owned removed cubes.
// Observation helpers and every interaction/render decision remain shared.
struct Evidence {
    Evidence(Fixture& fixture, Updates& oppositeWork) :
            fixture      (fixture)
        ,   ids          (fixture.mesh())
        ,   oppositeWork (oppositeWork)
        ,   observer     (fixture) {
        fixture.opposite().Updateable::addListener(&oppositeWork);
    }

    juce::String columnProduct(const std::vector<Column>& source) {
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
        const auto id = juce::SHA256(identity.getData(), identity.getDataSize()).toHexString();
        if (!products->hasProperty(id)) {
            products->setProperty(id, Trace::object({ { "columns", metadata },
                    { "samples", int(samples.getDataSize() / sizeof(float)) },
                    { "nativeFloat32", samples.getMemoryBlock().toBase64Encoding() } }));
        }
        return id;
    }

    void record(const juce::String& phase, const juce::MouseEvent* pointer = nullptr) {
        INFO(phase);
        fixture.paint();
        const auto raw = fixture.input.rasterizerSnapshot();
        juce::Array<juce::var> intercepts, pairs, work, detail;
        for (const auto& point : raw.intercepts()) {
            intercepts.add(Trace::object({ { "x", point.x }, { "y", point.y },
                    { "curve", point.shp }, { "cube", ids.cube(point.cube) } }));
        }
        for (const auto& pair : fixture.input.getInterceptPairs()) {
            pairs.add(Trace::object({ { "position", Trace::point({ pair.x, pair.y }) },
                    { "cube", ids.cube(pair.parent) }, { "pole", pair.pole }, { "wrapped", pair.isWrapped } }));
        }
        for (const auto& stage : fixture.work) {
            work.add(juce::Array<juce::var> { juce::int64(stage.updates), juce::int64(stage.reductions),
                                            juce::int64(stage.restores) });
        }
        auto& updater = fixture.repo.get<VisualDspUpdater>("VisualDspUpdater");
        for (const auto* stage : { updater.getTimeProcessor(), updater.getEnvProcessor(),
                                   updater.getFFTProcessor(), updater.getFXProcessor() }) {
            const auto* owner = dynamic_cast<const DynamicDetailUpdateable*>(stage);
            REQUIRE(owner != nullptr);
            detail.add(owner->isDetailReduced());
        }
        auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
        auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
        juce::ApplicationCommandInfo command(KeyboardInputHandler::CommandEraseSelected);
        keyboard.getCommandInfo(command.commandID, command);
        auto& visual = fixture.repo.get<VisualDsp>("VisualDsp");
        const juce::ScopedLock gate(visual.getCalculationLock());
        const auto copies = MeshOperationDiagnostics::counts();
        auto& guides = fixture.repo.get<GuideCurveRuntime>("GuideCurveRuntime");
        phases.add(Trace::object({ { "phase", phase },
                { "event", pointer != nullptr ? Trace::point({ float(pointer->x), float(pointer->y) }) : juce::var() },
                { "buttons", pointer != nullptr ? pointer->mods.getRawFlags() : 0 },
                { "mesh", Trace::mesh(fixture, ids) }, { "surface", Trace::interaction(fixture.input, ids) },
                { "opposite", Trace::interaction(fixture.opposite(), ids) }, { "pairs", pairs },
                { "callbacks", observer.callbacks }, { "inspector", Trace::inspector(fixture) },
                { "pendingTransform", (fixture.input.*InputAccess::transform()).isPending() },
                { "keyboardFocused", keyboard.getCurrentInteractor() == &fixture.input }, { "eraseFlags", command.flags },
                { "sourceActive", fixture.input.isCurrentMeshActive() }, { "canonicalDetails", detail },
                { "raw", Trace::object({ { "changed", &raw.intercepts() != &observer.previous.intercepts() },
                        { "sampleable", raw.isSampleable() }, { "wraps", raw.wrapsVertices() },
                        { "padding", raw.paddingSize() }, { "zero", raw.zeroIndex() }, { "one", raw.oneIndex() },
                        { "intercepts", intercepts }, { "x", floatBytes(raw.waveX()) }, { "y", floatBytes(raw.waveY()) } }) },
                { "timeColumns", columnProduct(visual.getTimeColumns()) },
                { "frequencyColumns", columnProduct(visual.getFreqColumns()) },
                { "paint", paint(fixture.recorder.commands) }, { "audio", Trace::audio(fixture) },
                { "updateHooks", work }, { "directRemovalWork", -1 },
                { "oppositeUpdateHooks", juce::Array<juce::var> { juce::int64(oppositeWork.updates),
                        juce::int64(oppositeWork.reductions), juce::int64(oppositeWork.restores) } },
                { "copies", juce::Array<juce::var> { juce::int64(copies.vertexCopies), juce::int64(copies.ownerEntriesCopied),
                        juce::int64(copies.deepMeshCopies), juce::int64(copies.jsonWrites), juce::int64(copies.xmlWrites) } },
                { "guidePreparations", juce::int64(guides.preparationCount()) },
                { "guideWaveformPreparations", juce::int64(guides.waveformPreparationCount()) },
                { "history", Trace::object({ { "dirty", watch.getHaveEdited() }, { "undo", strings(watch.getUndoManager().getUndoDescriptions()) },
                        { "redo", strings(watch.getUndoManager().getRedoDescriptions()) } }) } }));
        observer.previous = raw;
    }

    void drain(const juce::String& phase, const std::vector<ResponsiveUndoableAction*>& recorded, bool reverse = false) {
        fixture.settle();
        record(phase + "-input-ui");
        for (std::size_t index = 0; index < recorded.size(); ++index) {
            recorded[reverse ? recorded.size() - index - 1 : index]->handleUpdateNowIfNeeded();
            record(phase + "-role" + juce::String(int(index)));
        }
        fixture.settle();
        record(phase + "-settled");
    }

    void dispatch(const juce::String& phase) {
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        fixture.settle();
        record(phase + "-message-loop-settled");
    }

    void write(const juce::String& name, bool realtime, bool active, bool held) {
        const auto bounds = fixture.surface.getViewportBounds();
        const auto zoom = fixture.surface.getZoomPanel()->rect;
        const auto content = juce::JSON::toString(Trace::object({ { "schema", "OriginalSurfaceErase.v2" },
                { "prefix", "Cello; normal public playback cross-section completion; actual pointer focus; no explicit focus setter" },
                { "domain", int(fixture.domain) }, { "primary", fixture.input.dims.x },
                { "viewport", juce::Array<juce::var> { bounds.width, bounds.height, bounds.paddingLeft,
                        bounds.paddingRight, bounds.verticalPadding } },
                { "zoom", juce::Array<juce::var> { zoom.x, zoom.y, zoom.w, zoom.h } },
                { "realtime", realtime }, { "active", active }, { "held", held }, { "phases", phases },
                { "canonicalProducts", juce::var(products.get()) } }), false) + "\n";
        const auto bytes = std::size_t(content.getNumBytesAsUTF8());
        const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_ERASE_ORIGINAL_DIR", {});
        if (original.isNotEmpty()) {
            juce::MemoryBlock expected;
            REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
            REQUIRE(expected.getSize() == bytes);
            REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
        }
        const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_ERASE_EVIDENCE_DIR", {});
        if (output.isNotEmpty()) {
            const juce::File directory(output);
            REQUIRE(directory.createDirectory().wasOk());
            REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
        }
        std::cout << "OriginalSurfaceErase " << name << " phases=" << phases.size() << " bytes=" << bytes << '\n';
    }

    Fixture& fixture;
    Identities ids;
    Updates& oppositeWork;
    Trace::Observer observer;
    juce::Array<juce::var> phases;
    juce::DynamicObject::Ptr products { new juce::DynamicObject() };
};

void configure(Fixture& fixture, bool realtime, bool active) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        settings.getGlobalSetting(key) = 1;
    }
    fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").setActive(fixture.input.layerType, 0, active);
    REQUIRE(fixture.input.isCurrentMeshActive() == active);
    fixture.repo.get<SynthAudioSource>("SynthAudioSource").enablementChanged();
    fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
    fixture.settle();
    fixture.repo.get<EditWatcher>("EditWatcher").reset();
    MeshOperationDiagnostics::reset();
}

void workflow(const Route& route, bool realtime, bool active, bool held) {
    CAPTURE(route.name, realtime, active, held);
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", route.domain, Vertex::Time);
    configure(fixture, realtime, active);
    Evidence evidence(fixture, oppositeWork);
    const auto original = Trace::mesh(fixture, evidence.ids);
    const auto before = Trace::meshValues(fixture);
    REQUIRE_FALSE(fixture.input.getInterceptPairs().empty());
    const auto first = fixture.input.getInterceptPairs().front();
    const Vertex2 start(first.x, first.y);
    evidence.record("before");
    const auto hover = fixture.pointer(fixture.input, start, 0);
    fixture.input.mouseMove(hover);
    REQUIRE(fixture.input.state.currentVertex != nullptr);
    evidence.record("hover", &hover);
    const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::leftButtonModifier);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
    REQUIRE_FALSE(fixture.input.getSelected().empty());
    REQUIRE(fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel").getCurrentInteractor() == &fixture.input);
    REQUIRE(fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCurrentInteractor() == &fixture.input);
    evidence.record("down", &down);
    fixture.settle();
    evidence.record("down-ui");
    auto moved = before;
    if (held) {
        for (int update = 1; update <= 2; ++update) {
            const auto move = fixture.pointer(fixture.input, { start.x + 0.03f * update, start.y + 0.012f * update },
                    juce::ModifierKeys::leftButtonModifier);
            fixture.input.mouseDrag(move);
            REQUIRE(Trace::meshValues(fixture) != moved);
            moved = Trace::meshValues(fixture);
            evidence.record("move" + juce::String(update), &move);
            fixture.settle();
            evidence.record("move" + juce::String(update) + "-ui");
        }
        REQUIRE((fixture.input.*InputAccess::transform()).isPending());
    } else {
        const auto up = fixture.pointer(fixture.input, start, 0);
        fixture.input.mouseUp(up);
        evidence.record("up", &up);
        fixture.settle();
        evidence.record("up-ui");
    }
    const auto selectedMesh = Trace::mesh(fixture, evidence.ids);
    const auto cubesBefore = fixture.mesh().getNumCubes();
    invoke(fixture, KeyboardInputHandler::CommandEraseSelected, held);
    REQUIRE_FALSE((fixture.input.*InputAccess::transform()).isPending());
    REQUIRE(fixture.mesh().getNumCubes() < cubesBefore);
    evidence.record("erase");
    const auto removal = actions(fixture);
    REQUIRE(removal.size() == 2);
    evidence.drain("erase", removal);
    const auto erased = Trace::mesh(fixture, evidence.ids);
    if (held) {
        const auto up = fixture.pointer(fixture.input, { start.x + 0.06f, start.y + 0.024f }, 0);
        fixture.input.mouseUp(up);
        REQUIRE(Trace::meshValues(fixture).size() < moved.size());
        evidence.record("late-up", &up);
        fixture.settle();
        evidence.record("late-up-ui");
    }
    invoke(fixture, KeyboardInputHandler::CommandUndo);
    REQUIRE(juce::JSON::toString(Trace::mesh(fixture, evidence.ids)) == juce::JSON::toString(selectedMesh));
    evidence.record("undo-erase");
    evidence.drain("undo-erase", removal, true);
    if (held) {
        auto& manager = fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager();
        REQUIRE(manager.canUndo());
        REQUIRE(manager.getUndoDescription() == "Transform Vertices");
        invoke(fixture, KeyboardInputHandler::CommandUndo);
        REQUIRE(Trace::meshValues(fixture) == before);
        evidence.record("undo-transform");
        evidence.dispatch("undo-transform");
        REQUIRE(manager.getRedoDescription() == "Transform Vertices");
        invoke(fixture, KeyboardInputHandler::CommandRedo);
        REQUIRE(Trace::meshValues(fixture) == moved);
        evidence.record("redo-transform");
        evidence.dispatch("redo-transform");
    } else {
        REQUIRE(juce::JSON::toString(Trace::mesh(fixture, evidence.ids)) == juce::JSON::toString(original));
    }
    invoke(fixture, KeyboardInputHandler::CommandRedo);
    REQUIRE(juce::JSON::toString(Trace::mesh(fixture, evidence.ids)) == juce::JSON::toString(erased));
    evidence.record("redo-erase");
    evidence.drain("redo-erase", removal);
    const auto name = juce::String(route.name) + (held ? "-held" : "-selected")
            + "-rt" + juce::String(int(realtime)) + (active ? "-active" : "-inactive") + ".erase.json";
    evidence.write(name, realtime, active, held);
}

}

TEST_CASE("Original focused 3D Erase restores exact selected source storage and queued products",
          "[cycle][original-surface-erase][source-policy][membership]") {
    for (const auto& route : routes) {
        for (const bool realtime : { false, true }) {
            for (const bool active : { false, true }) {
                workflow(route, realtime, active, false);
            }
        }
    }
}

TEST_CASE("Original focused 3D Delete commits two held moves before its separate structural inverse",
          "[cycle][original-surface-erase][held-finish][membership]") {
    for (const auto& route : routes) {
        workflow(route, true, true, true);
    }
}
