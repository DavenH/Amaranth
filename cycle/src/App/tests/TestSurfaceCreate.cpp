// Independent original C1 surface characterization: Create, Axe, Connect and Extrude.
// Includes the real spectral prefix and dense-preset collision rejection.
// No native construction, movement or placement algorithm serves as the oracle.
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <iostream>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/KeyboardInputHandler.h>
#include <Inter/UndoableActions.h>
#include <Util/ScopedFunction.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../CycleVisualOptions.h"
#include "../../UI/Panels/PlaybackPanel.h"

namespace {

namespace Trace = OriginalSurfaceInteractionTrace;
using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;

struct InputAccess : Interactor {
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
    static auto box() { return &InputAccess::getCube; }
    static auto interaction() { return &InputAccess::getModPosition; }
};

struct Route {
    Domain domain;
    const char* name;
};

constexpr std::array<Route, 3> routes {{
    { Domain::Time, "wave" }, { Domain::Magnitude, "magnitude" }, { Domain::Phase, "phase" }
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

juce::MemoryBlock surfaceStorage(Fixture& fixture, const Identities& ids) {
    juce::MemoryOutputStream stream;
    OriginalSurfaceAuthoring::writeMesh(stream, fixture.mesh(), ids);
    for (auto* cube : fixture.mesh().getCubes()) {
        for (const float gain : cube->guideCurveGains) {
            stream.writeFloat(gain);
        }
    }
    return stream.getMemoryBlock();
}

bool surfaceMembership(Fixture& fixture) {
    const auto& vertices = fixture.mesh().getVerts();
    const auto& cubes = fixture.mesh().getCubes();
    for (auto* cube : cubes) {
        for (auto* vertex : cube->lineVerts) {
            if (std::find(vertices.begin(), vertices.end(), vertex) == vertices.end()
                    || !vertex->isOwnedBy(cube)) {
                return false;
            }
        }
    }
    for (auto* vertex : vertices) {
        for (auto* owner : vertex->owners) {
            if (std::find(cubes.begin(), cubes.end(), owner) == cubes.end()
                    || owner->indexOf(vertex) == CommonEnums::Null) {
                return false;
            }
        }
    }
    return true;
}

juce::var morphFacts(const MorphPosition& morph) {
    juce::Array<juce::var> result;
    for (const int dimension : { Vertex::Time, Vertex::Red, Vertex::Blue }) {
        result.add(juce::Array<juce::var> { morph[dimension].getCurrentValue(),
                morph[dimension].getTargetValue(), morph.depthAt(dimension) });
    }
    return result;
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

// Reuse the sealed Erase gate observation shape and shared trace writers.
// Append new live identities before each row and retain them through detachment;
// history, construction, selection, rendering and source behavior stay original.
struct Evidence {
    Evidence(Fixture& fixture, Updates& oppositeWork, bool retainIdentities = false) :
            fixture      (fixture)
        ,   ids          (fixture.mesh())
        ,   oppositeWork (oppositeWork)
        ,   observer     (fixture, retainIdentities ? &ids : nullptr) {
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
        observer.appendIdentities();
        ids.append(fixture.mesh());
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
        const auto oppositeRaw = fixture.opposite().rasterizerSnapshot();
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
                { "didMeshChange", bool(fixture.input.state.flags[PanelState::DidMeshChange]) },
                { "didIncrementalMeshChange", bool(fixture.input.state.flags[PanelState::DidIncrementalMeshChange]) },
                { "keyboardFocused", keyboard.getCurrentInteractor() == &fixture.input },
                { "constructionHelperCount", int(raw.intercepts().size()) },
                { "oppositeInterceptCount", int(oppositeRaw.intercepts().size()) },
                { "constructionBox", morphFacts((fixture.input.*InputAccess::box())()) },
                { "interactionMorph", morphFacts((fixture.input.*InputAccess::interaction())(true)) },
                { "sourceActive", fixture.input.isCurrentMeshActive() }, { "canonicalDetails", detail },
                { "raw", Trace::object({ { "changed", &raw.intercepts() != &observer.previous.intercepts() },
                        { "sampleable", raw.isSampleable() }, { "wraps", raw.wrapsVertices() },
                        { "padding", raw.paddingSize() }, { "zero", raw.zeroIndex() }, { "one", raw.oneIndex() },
                        { "intercepts", intercepts }, { "x", floatBytes(raw.waveX()) }, { "y", floatBytes(raw.waveY()) } }) },
                { "timeColumns", columnProduct(visual.getTimeColumns()) },
                { "frequencyColumns", columnProduct(visual.getFreqColumns()) },
                { "paint", paint(fixture.recorder.commands) }, { "audio", Trace::audio(fixture) },
                { "updateHooks", work }, { "directConstructionWork", -1 },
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

    void drain(const juce::String& phase, const std::vector<ResponsiveUndoableAction*>& recorded, bool reverse = false,
               const std::function<void(const juce::String&)>& checkpoint = {}) {
        const auto observe = [&](const juce::String& label) {
            if (checkpoint) {
                checkpoint(label);
            } else {
                record(label);
            }
        };
        fixture.settle();
        observe(phase + "-input-ui");
        for (std::size_t index = 0; index < recorded.size(); ++index) {
            recorded[reverse ? recorded.size() - index - 1 : index]->handleUpdateNowIfNeeded();
            observe(phase + "-role" + juce::String(int(index)));
        }
        fixture.settle();
        observe(phase + "-settled");
    }

    void dispatch(const juce::String& phase) {
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
        fixture.settle();
        record(phase + "-message-loop-settled");
    }

    void write(const juce::String& name, bool realtime, bool active, const char* scenario,
               bool selectWithRight, bool compareOriginal = true) {
        const auto bounds = fixture.surface.getViewportBounds();
        const auto zoom = fixture.surface.getZoomPanel()->rect;
        juce::Array<juce::var> hidden;
        for (const int dimension : fixture.input.dims.hidden) {
            hidden.add(dimension);
        }
        const auto content = juce::JSON::toString(Trace::object({ { "schema", "OriginalSurfaceCreate.v1" },
                { "prefix", "Cello; normal public playback cross-section completion; actual pointer focus; no explicit focus setter" },
                { "domain", int(fixture.domain) }, { "primary", fixture.input.dims.x },
                { "dimensions", juce::Array<juce::var> { fixture.input.dims.x, fixture.input.dims.y } },
                { "hidden", hidden },
                { "viewport", juce::Array<juce::var> { bounds.width, bounds.height, bounds.paddingLeft,
                        bounds.paddingRight, bounds.verticalPadding } },
                { "zoom", juce::Array<juce::var> { zoom.x, zoom.y, zoom.w, zoom.h } },
                { "realtime", realtime }, { "active", active }, { "scenario", scenario },
                { "selectWithRight", selectWithRight }, { "phases", phases },
                { "canonicalProducts", juce::var(products.get()) } }), false) + "\n";
        const auto bytes = std::size_t(content.getNumBytesAsUTF8());
        const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_CREATE_ORIGINAL_DIR", {});
        if (compareOriginal && original.isNotEmpty()) {
            juce::MemoryBlock expected;
            REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
            REQUIRE(expected.getSize() == bytes);
            REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
        }
        const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_CREATE_EVIDENCE_DIR", {});
        if (output.isNotEmpty()) {
            const juce::File directory(output);
            REQUIRE(directory.createDirectory().wasOk());
            REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
        }
        std::cout << "OriginalSurfaceCreate " << name << " phases=" << phases.size() << " bytes=" << bytes << '\n';
    }

    Fixture& fixture;
    Identities ids;
    Updates& oppositeWork;
    Trace::Observer observer;
    juce::Array<juce::var> phases;
    juce::DynamicObject::Ptr products { new juce::DynamicObject() };
};

void configure(Fixture& fixture, bool realtime, bool active, bool selectWithRight = false) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::Tool) = Tools::Selector;
    settings.getGlobalSetting(AppSettings::SelectWithRight) = int(selectWithRight);
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = int(realtime);
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        settings.getGlobalSetting(key) = 1;
    }
    const auto target = fixture.library.currentLayerTarget(fixture.input.layerType);
    fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").setActive(target.group, target.layer, active);
    REQUIRE(fixture.input.isCurrentMeshActive() == active);
    fixture.repo.get<SynthAudioSource>("SynthAudioSource").enablementChanged();
    fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
    fixture.settle();
    fixture.repo.get<EditWatcher>("EditWatcher").reset();
    MeshOperationDiagnostics::reset();
}

void emptyLayer(Fixture& fixture) {
    auto& group = fixture.library.getLayerGroup(fixture.input.layerType);
    const int count = group.size();
    if (fixture.domain == Domain::Time) {
        fixture.wave.triggerButton(CycleTour::IdBttnAdd);
        REQUIRE(group.size() == count + 1);
        fixture.wave.selectLayer(group.size() - 1);
        fixture.wave.AsyncUIUpdater::handleUpdateNowIfNeeded();
    } else {
        fixture.spectrum.triggerButton(CycleTour::IdBttnAdd);
        REQUIRE(group.size() == count + 1);
        fixture.spectrum.selectLayer(group.size() - 1);
        fixture.spectrum.AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    fixture.settle();
    REQUIRE(fixture.mesh().getVerts().empty());
    REQUIRE(fixture.mesh().getCubes().empty());
}

bool createAndReplay(Fixture& fixture, Evidence& evidence, const juce::String& prefix,
                     Vertex2 start, int moves, bool requireAccepted, bool requireEachMove,
                     const std::function<void()>& failureSnapshot = {}) {
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    const auto before = Trace::meshValues(fixture);
    const auto vertices = fixture.mesh().getVerts();
    const auto cubes = fixture.mesh().getCubes();
    const auto previousActions = actions(fixture);
    const auto hover = fixture.pointer(fixture.input, start, 0);
    fixture.input.mouseMove(hover);
    evidence.record(prefix + "-before", &hover);
    const bool selectWithRight = fixture.repo.get<Settings>("Settings")
            .getGlobalSettingValue(AppSettings::SelectWithRight) == 1;
    const int button = selectWithRight ? juce::ModifierKeys::leftButtonModifier
                                       : juce::ModifierKeys::rightButtonModifier;
    const auto down = fixture.pointer(fixture.input, start, button);
    fixture.input.mouseDown(down);
    const bool added = fixture.mesh().getNumCubes() == int(cubes.size()) + 1;
    if (failureSnapshot && requireAccepted && !added) {
        evidence.record(prefix + "-rejected-down", &down);
        failureSnapshot();
    }
    REQUIRE(fixture.input.state.actionState == PanelState::CreatingVertex);
    REQUIRE(fixture.input.getSelected().empty());
    REQUIRE(fixture.input.getSelectedMovingVerts().empty());
    REQUIRE(fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel").getCurrentInteractor() == &fixture.input);
    REQUIRE(fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCurrentInteractor() == &fixture.input);
    CAPTURE(added);
    if (requireAccepted) {
        REQUIRE(added);
    }
    const auto membership = added ? actions(fixture) : std::vector<ResponsiveUndoableAction*> {};
    if (added) {
        REQUIRE(fixture.mesh().getNumVerts() == int(vertices.size()) + int(VertCube::numVerts));
        REQUIRE(membership.size() == 2);
    } else {
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        REQUIRE(Trace::meshValues(fixture) == before);
        REQUIRE(actions(fixture) == previousActions);
    }
    evidence.record(prefix + (added ? "-accepted-down" : "-rejected-down"), &down);
    evidence.drain(prefix + "-down", membership);
    const auto inserted = Trace::meshValues(fixture);
    const auto insertedVertices = fixture.mesh().getVerts();
    const auto insertedCubes = fixture.mesh().getCubes();
    auto previous = inserted;
    for (int move = 1; move <= moves; ++move) {
        const auto event = fixture.pointer(fixture.input,
                { start.x + 0.03f * move, start.y + 0.012f * move }, button);
        fixture.input.mouseDrag(event);
        const auto current = Trace::meshValues(fixture);
        if (failureSnapshot && requireEachMove && current == previous) {
            evidence.record(prefix + "-move" + juce::String(move), &event);
            failureSnapshot();
        }
        if (requireEachMove) {
            REQUIRE(current != previous);
        }
        evidence.record(prefix + "-move" + juce::String(move), &event);
        fixture.settle();
        evidence.record(prefix + "-move" + juce::String(move) + "-ui");
        previous = current;
    }
    const auto endpoint = fixture.input.state.currentMouse;
    const auto up = fixture.pointer(fixture.input,
            { start.x + 0.09f, start.y + 0.05f }, 0);
    fixture.input.mouseUp(up);
    REQUIRE(fixture.input.state.currentMouse == endpoint);
    REQUIRE_FALSE((fixture.input.*InputAccess::transform()).isPending());
    evidence.record(prefix + "-up", &up);
    const auto edited = Trace::meshValues(fixture);
    const bool transformed = edited != inserted;
    const auto transform = transformed ? actions(fixture) : std::vector<ResponsiveUndoableAction*> {};
    if (transformed) {
        REQUIRE(transform.size() == 1);
        REQUIRE(transform.front()->getDescription() == "Transform Vertices");
    }
    evidence.drain(prefix + "-up", transform);
    if (transformed) {
        watch.undo();
        REQUIRE(Trace::meshValues(fixture) == inserted);
        REQUIRE(fixture.mesh().getVerts() == insertedVertices);
        REQUIRE(fixture.mesh().getCubes() == insertedCubes);
        evidence.record(prefix + "-undo-transform");
        evidence.drain(prefix + "-undo-transform", transform, true);
        evidence.dispatch(prefix + "-undo-transform");
    }
    if (added) {
        watch.undo();
        REQUIRE(fixture.mesh().getVerts() == vertices);
        REQUIRE(fixture.mesh().getCubes() == cubes);
        REQUIRE(Trace::meshValues(fixture) == before);
        evidence.record(prefix + "-undo-create");
        evidence.drain(prefix + "-undo-create", membership, true);
        watch.redo();
        REQUIRE(Trace::meshValues(fixture) == inserted);
        REQUIRE(fixture.mesh().getVerts() == insertedVertices);
        REQUIRE(fixture.mesh().getCubes() == insertedCubes);
        evidence.record(prefix + "-redo-create");
        evidence.drain(prefix + "-redo-create", membership);
    }
    if (transformed) {
        watch.redo();
        REQUIRE(Trace::meshValues(fixture) == edited);
        REQUIRE(fixture.mesh().getVerts() == insertedVertices);
        REQUIRE(fixture.mesh().getCubes() == insertedCubes);
        evidence.record(prefix + "-redo-transform");
        evidence.drain(prefix + "-redo-transform", transform);
        evidence.dispatch(prefix + "-redo-transform");
    }
    REQUIRE(Trace::meshValues(fixture) == edited);
    return added;
}

void warmCreate(Fixture& fixture, Updates& oppositeWork, const juce::String& name, Vertex2 start) {
    const auto before = fixture.mesh().getNumCubes();
    const auto hover = fixture.pointer(fixture.input, start, 0);
    fixture.input.mouseMove(hover);
    fixture.paint();
    const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::rightButtonModifier);
    fixture.input.mouseDown(down);
    const bool added = fixture.mesh().getNumCubes() == before + 1;
    const auto membership = actions(fixture);
    if (!added || membership.size() != 2) {
        Evidence failure(fixture, oppositeWork);
        failure.record("public-prefix-rejected-down", &down);
        failure.write(name, true, true, "public-prefix-failure", false, false);
    }
    REQUIRE(added);
    REQUIRE(membership.size() == 2);
    fixture.paint();
    fixture.settle();
    fixture.paint();
    for (auto* role : membership) {
        role->handleUpdateNowIfNeeded();
        fixture.paint();
    }
    fixture.settle();
    fixture.paint();
    const auto up = fixture.pointer(fixture.input, { start.x + 0.09f, start.y + 0.05f }, 0);
    fixture.input.mouseUp(up);
    fixture.paint();
    fixture.settle();
    fixture.paint();
    fixture.settle();
    fixture.paint();
}

void successful(const Route& route, int primary, bool realtime, bool active, bool swappedButton = false) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", route.domain, primary);
    const auto name = juce::String(route.name) + "-primary" + juce::String(primary)
            + "-rt" + juce::String(int(realtime)) + (active ? "-active" : "-inactive")
            + (swappedButton ? "-left-create" : "-right-create") + ".create.json";
    if (route.domain != Domain::Time) {
        configure(fixture, true, true);
        emptyLayer(fixture);
        configure(fixture, true, true);
        warmCreate(fixture, oppositeWork, name, { 0.2f, 0.3f });
        warmCreate(fixture, oppositeWork, name, { 0.7f, 0.6f });
    }
    configure(fixture, realtime, active, swappedButton);
    Evidence evidence(fixture, oppositeWork);
    const auto failureSnapshot = [&] {
        evidence.write(name, realtime, active, "candidate-failure", swappedButton, false);
    };
    if (route.domain != Domain::Time) {
        evidence.record("public-third-prefix");
        const auto helper = fixture.input.rasterizerSnapshot();
        const auto opposite = fixture.opposite().rasterizerSnapshot();
        if (helper.intercepts().size() <= 1 || opposite.intercepts().size() <= 1) {
            failureSnapshot();
        }
        REQUIRE(helper.intercepts().size() > 1);
        REQUIRE(opposite.intercepts().size() > 1);
    }
    // Use the real public prefix for the multiple-intercept construction path.
    const Vertex2 start = route.domain == Domain::Time ? Vertex2 { 0.43f, 0.13f } : Vertex2 { 0.43f, 0.45f };
    createAndReplay(fixture, evidence, "create", start, 2, true, true, failureSnapshot);
    evidence.write(name, realtime, active,
            route.domain == Domain::Time ? "accepted" : "public-third-accepted", swappedButton);
}

}

TEST_CASE("Original 3D Selector Create preserves down trailing locate two moves and separate inverses",
          "[cycle][original-surface-create][source-policy][membership]") {
    for (const auto& route : routes) {
        for (const bool realtime : { false, true }) {
            for (const bool active : { false, true }) {
                successful(route, Vertex::Time, realtime, active);
            }
        }
        successful(route, Vertex::Red, true, true, route.domain == Domain::Time);
    }
}

TEST_CASE("Original empty 3D source recovers through actual first and second Selector creation",
          "[cycle][original-surface-create][empty-recovery][membership]") {
    for (const auto& route : routes) {
        ColdBootstrapProof::PrivateHome home;
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
                juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        Updates oppositeWork;
        Fixture fixture("Cello", route.domain, Vertex::Time);
        configure(fixture, true, true);
        emptyLayer(fixture);
        configure(fixture, true, true);
        Evidence evidence(fixture, oppositeWork);
        evidence.record("empty-layer");
        createAndReplay(fixture, evidence, "first", { 0.2f, 0.3f }, 2, true, false);
        REQUIRE(fixture.mesh().getNumCubes() == 1);
        createAndReplay(fixture, evidence, "second", { 0.7f, 0.6f }, 2, true, false);
        REQUIRE(fixture.mesh().getNumCubes() == 2);
        evidence.write(juce::String(route.name) + "-empty-first-second.create.json",
                true, true, "empty-first-second", false);
    }
}

TEST_CASE("Original 3D duplicate Create records actual collision admission and continuation",
          "[cycle][original-surface-create][collision-probe][membership]") {
    for (const auto& route : routes) {
        ColdBootstrapProof::PrivateHome home;
        const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
                juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
        Updates oppositeWork;
        Fixture fixture("Cello", route.domain, Vertex::Time);
        configure(fixture, true, true);
        emptyLayer(fixture);
        configure(fixture, true, true);
        Evidence evidence(fixture, oppositeWork);
        const Vertex2 start { 0.47f, 0.65f };
        createAndReplay(fixture, evidence, "warm", start, 0, true, false);
        const bool acceptedDuplicate = createAndReplay(fixture, evidence, "duplicate", start, 2, false, false);
        // This is an admission probe until C1 establishes a reachable rejection.
        // Never turn an accepted duplicate into a fabricated rejection oracle.
        evidence.write(juce::String(route.name) + "-duplicate.create.json", true, true,
                acceptedDuplicate ? "duplicate-accepted" : "collision-rejected", false);
    }
}

TEST_CASE("Original rich Magnitude Create rejects the characterized crossing and rolls back storage",
          "[cycle][original-surface-create][rich-collision][membership]") {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", Domain::Magnitude, Vertex::Time);
    configure(fixture, false, false);
    Evidence evidence(fixture, oppositeWork);
    const juce::String name("magnitude-primary0-rt0-inactive-cello-crossing-rejected.create.json");
    const bool added = createAndReplay(fixture, evidence, "crossing", { 0.43f, 0.13f }, 2, false, false);
    if (added) {
        evidence.write(name, false, false, "unexpected-crossing-accepted", false, false);
    }
    REQUIRE_FALSE(added);
    evidence.write(name, false, false, "cello-crossing-rejected", false);
}

namespace {

void observeWaveformAxe(int heldButton, const juce::String& name) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    configure(fixture, true, true, false);
    Evidence evidence(fixture, oppositeWork, true);
    const auto requireObserved = [&](bool accepted, const char* failure) {
        INFO(failure);
        if (!accepted) {
            evidence.write(name, true, true, failure, false, false);
        }
        REQUIRE(accepted);
    };
    const auto storage = [&] { return surfaceStorage(fixture, evidence.ids); };
    const auto membership = [&] { return surfaceMembership(fixture); };
    evidence.record("axe-initial");
    const auto before = storage();
    const auto beforeVertices = fixture.mesh().getVerts();
    const auto beforeCubes = fixture.mesh().getCubes();
    // Choose one real visible segment interior. There is one click, no retries,
    // fabricated mesh, expected intersection result or alternate-point sweep.
    Vertex2 start;
    float widest = 0.f;
    const auto& pairs = fixture.input.getInterceptPairs();
    for (std::size_t index = 0; index + 1 < pairs.size(); index += 2) {
        const auto& first = pairs[index];
        const auto& last = pairs[index + 1];
        const Vertex2 middle((first.x + last.x) * 0.5f, (first.y + last.y) * 0.5f);
        const float width = juce::jmax(first.x - last.x, last.x - first.x);
        if (first.parent == last.parent && first.parent != nullptr && !first.isWrapped && !last.isWrapped
                && middle.x > 0.12f && middle.x < 0.82f && middle.y > 0.12f && middle.y < 0.82f
                && width > widest) {
            widest = width;
            start = middle;
        }
    }
    requireObserved(widest > 0.f, "axe-no-visible-segment");
    CAPTURE(start.x, start.y, widest);
    const auto hover = fixture.pointer(fixture.input, start, 0);
    fixture.input.mouseMove(hover);
    evidence.record("axe-before-command", &hover);
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    requireObserved(keyboard.getCurrentInteractor() == &fixture.input, "axe-public-focus-rejected");
    juce::ApplicationCommandTarget::InvocationInfo invocation(KeyboardInputHandler::CommandAxeTool);
    invocation.originatingComponent = fixture.surface.getComponent();
    invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
    invocation.keyPress = juce::KeyPress('6', juce::ModifierKeys(), '6');
    invocation.isKeyDown = true;
    requireObserved(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(invocation.keyPress)
            == KeyboardInputHandler::CommandAxeTool, "axe-default-key-rejected");
    requireObserved(keyboard.getCommandManager().invoke(invocation, false), "axe-public-command-rejected");
    evidence.record("axe-command", &hover);
    const auto down = fixture.pointer(fixture.input, start, heldButton);
    fixture.input.mouseDown(down);
    evidence.record("axe-down", &down);
    requireObserved(membership(), "axe-down-off-storage-or-nonreciprocal");
    requireObserved(fixture.mesh().getCubes().size() > beforeCubes.size()
            && fixture.mesh().getVerts().size() > beforeVertices.size(), "axe-cut-not-positive");
    requireObserved(fixture.input.state.actionState == PanelState::DraggingVertex
            && !fixture.input.getSelected().empty() && !fixture.input.getSelectedMovingVerts().empty(),
            "axe-continuation-not-admitted");
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    juce::Array<const juce::UndoableAction*> cutActions;
    watch.getUndoManager().getActionsInCurrentTransaction(cutActions);
    std::vector<ResponsiveUndoableAction*> cutRoles;
    for (const auto* action : cutActions) {
        auto* responsive = dynamic_cast<ResponsiveUndoableAction*>(const_cast<juce::UndoableAction*>(action));
        requireObserved(responsive != nullptr, "axe-unknown-history-role");
        cutRoles.push_back(responsive);
    }
    requireObserved(cutRoles.size() == 2
            && watch.getUndoManager().getUndoDescriptions().size() == 1, "axe-cut-history-rejected");
    evidence.drain("axe-down", cutRoles);
    const auto cut = storage();
    const auto cutValues = Trace::meshValues(fixture);
    const auto cutVertices = fixture.mesh().getVerts();
    const auto cutCubes = fixture.mesh().getCubes();
    auto previous = cutValues;
    for (int move = 1; move <= 2; ++move) {
        const auto event = fixture.pointer(fixture.input,
                { start.x, start.y + 0.015f * move }, heldButton);
        fixture.input.mouseDrag(event);
        evidence.record("axe-move" + juce::String(move), &event);
        const auto current = Trace::meshValues(fixture);
        requireObserved(current != previous, "axe-held-move-did-not-change-coordinates");
        requireObserved(fixture.mesh().getVerts() == cutVertices && fixture.mesh().getCubes() == cutCubes
                && membership(), "axe-held-move-changed-membership");
        fixture.settle();
        evidence.record("axe-move" + juce::String(move) + "-ui");
        previous = current;
    }
    const auto up = fixture.pointer(fixture.input, { start.x, start.y + 0.03f }, 0);
    fixture.input.mouseUp(up);
    evidence.record("axe-up", &up);
    requireObserved(!(fixture.input.*InputAccess::transform()).isPending()
            && Trace::meshValues(fixture) != cutValues, "axe-transform-not-committed");
    const auto transform = actions(fixture);
    requireObserved(transform.size() == 1 && transform.front()->getDescription() == "Transform Vertices"
            && watch.getUndoManager().getUndoDescriptions().size() == 2, "axe-separate-transform-history-rejected");
    evidence.drain("axe-up", transform);
    const auto edited = storage();
    watch.undo();
    evidence.record("axe-undo-transform");
    evidence.drain("axe-undo-transform", transform, true);
    evidence.dispatch("axe-undo-transform");
    requireObserved(storage() == cut && membership(), "axe-undo-transform-did-not-restore-cut");
    watch.undo();
    evidence.record("axe-undo-cut");
    evidence.drain("axe-undo-cut", cutRoles, true);
    requireObserved(storage() == before && fixture.mesh().getVerts() == beforeVertices
            && fixture.mesh().getCubes() == beforeCubes && membership(), "axe-undo-cut-did-not-restore-original");
    watch.redo();
    evidence.record("axe-redo-cut");
    evidence.drain("axe-redo-cut", cutRoles);
    requireObserved(storage() == cut && membership(), "axe-redo-cut-did-not-restore-cut");
    watch.redo();
    evidence.record("axe-redo-transform");
    evidence.drain("axe-redo-transform", transform);
    evidence.dispatch("axe-redo-transform");
    requireObserved(storage() == edited && membership(), "axe-redo-transform-did-not-restore-edit");
    evidence.write(name, true, true, "axe-click-cut-two-moves", false);

    struct BeforeLoad final : Document::Listener {
        explicit BeforeLoad(std::function<void()> callback) : callback(std::move(callback)) {}
        void documentAboutToLoad() override { callback(); }
        void documentHasLoaded() override {}
        std::function<void()> callback;
    };
    auto& document = fixture.repo.get<Document>("Document");
    const auto generation = fixture.library.getLoadGeneration();
    auto* originalMesh = &fixture.mesh();
    bool retiredBeforeReplacement = false;
    BeforeLoad probe([&] {
        retiredBeforeReplacement = !watch.getUndoManager().canUndo() && !watch.getUndoManager().canRedo()
                && fixture.library.getLoadGeneration() == generation && fixture.input.getMesh() == originalMesh
                && storage() == edited;
    });
    const ScopedLambda registration([&] { document.addListener(&probe); },
                                    [&] { document.removeListener(&probe); });
    {
        CycleTestSupport::ScopedPresetLoadSuppression suppression(fixture.repo);
        REQUIRE(document.open(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/Cello.cyc"));
    }
    REQUIRE(retiredBeforeReplacement);
    REQUIRE(fixture.library.getLoadGeneration() > generation);
    REQUIRE_FALSE(watch.getUndoManager().canUndo());
    REQUIRE_FALSE(watch.getUndoManager().canRedo());
}

}

TEST_CASE("Original Waveform3D Axe cuts and continues two moves with ordered inverses",
          "[cycle][original-surface-axe][membership]") {
    observeWaveformAxe(juce::ModifierKeys::leftButtonModifier,
            "wave-primary0-rt1-active-cello-axe.cut.json");
}

TEST_CASE("Original Waveform3D right-button Axe continues the cut with ordinary left-button selection policy",
          "[cycle][original-surface-axe-right][membership]") {
    observeWaveformAxe(juce::ModifierKeys::rightButtonModifier,
            "wave-primary0-rt1-active-cello-axe-right.cut.json");
}

TEST_CASE("Original Waveform3D Axe NoHit preserves command history and unchanged held input",
          "[cycle][original-surface-axe-nohit][membership]") {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    configure(fixture, true, true);
    Evidence evidence(fixture, oppositeWork, true);
    const juce::String name("wave-primary0-rt1-active-cello-axe-nohit.cut.json");
    const auto observed = [&](bool accepted, const char* failure) {
        INFO(failure);
        if (!accepted) {
            evidence.write(name, true, true, failure, false, false);
        }
        REQUIRE(accepted);
    };
    const auto beforeVertices = fixture.mesh().getVerts();
    const auto beforeCubes = fixture.mesh().getCubes();
    const auto before = Trace::meshValues(fixture);
    evidence.record("axe-initial");
    // Fixed one-shot point, above every actual Cello line in the retained
    // independent capsule; no radius tuning or search for a passing result.
    const Vertex2 start(0.5f, 0.9f);
    const auto hover = fixture.pointer(fixture.input, start, 0);
    fixture.input.mouseMove(hover);
    evidence.record("axe-before-command", &hover);
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    observed(keyboard.getCurrentInteractor() == &fixture.input, "axe-nohit-public-focus-rejected");
    juce::ApplicationCommandTarget::InvocationInfo invocation(KeyboardInputHandler::CommandAxeTool);
    invocation.originatingComponent = fixture.surface.getComponent();
    invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
    invocation.keyPress = juce::KeyPress('6', juce::ModifierKeys(), '6');
    invocation.isKeyDown = true;
    observed(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(invocation.keyPress)
            == KeyboardInputHandler::CommandAxeTool, "axe-nohit-default-key-rejected");
    observed(keyboard.getCommandManager().invoke(invocation, false), "axe-nohit-public-command-rejected");
    evidence.record("axe-command", &hover);
    const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::leftButtonModifier);
    fixture.input.mouseDown(down);
    evidence.record("axe-down", &down);
    observed(fixture.mesh().getVerts() == beforeVertices && fixture.mesh().getCubes() == beforeCubes
            && Trace::meshValues(fixture) == before, "axe-nohit-unexpected-crossing-or-storage-change");
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    const auto command = actions(fixture);
    observed(command.size() == 2 && watch.getUndoManager().getUndoDescriptions().size() == 1
            && fixture.input.getSelected().empty()
            && fixture.input.state.actionState == PanelState::DraggingVertex,
            "axe-nohit-command-or-continuation-rejected");
    std::vector<Vertex*> movingBeforeRoles;
    for (const auto& frame : fixture.input.state.singleAll) {
        movingBeforeRoles.push_back(frame.vert);
    }
    observed(!movingBeforeRoles.empty(), "axe-nohit-initial-moving-frames-missing");
    evidence.drain("axe-down", command);
    std::vector<Vertex*> movingAfterRoles;
    for (const auto& frame : fixture.input.state.singleAll) {
        movingAfterRoles.push_back(frame.vert);
    }
    observed(movingAfterRoles == movingBeforeRoles, "axe-nohit-initial-role-cleared-moving-frames");
    auto previous = before;
    for (int move = 1; move <= 2; ++move) {
        const auto event = fixture.pointer(fixture.input,
                { start.x, start.y + 0.015f * move }, juce::ModifierKeys::leftButtonModifier);
        fixture.input.mouseDrag(event);
        evidence.record("axe-move" + juce::String(move), &event);
        const auto current = Trace::meshValues(fixture);
        observed(current == previous && fixture.mesh().getVerts() == beforeVertices
                && fixture.mesh().getCubes() == beforeCubes && fixture.input.getSelected().empty(),
                "axe-nohit-held-move-changed-selection-or-geometry");
        fixture.settle();
        evidence.record("axe-move" + juce::String(move) + "-ui");
        previous = current;
    }
    const auto up = fixture.pointer(fixture.input, { start.x, start.y + 0.03f }, 0);
    fixture.input.mouseUp(up);
    evidence.record("axe-up", &up);
    observed(watch.getUndoManager().getUndoDescriptions().size() == 1
            && !(fixture.input.*InputAccess::transform()).isPending()
            && Trace::meshValues(fixture) == before && fixture.input.getSelected().empty(),
            "axe-nohit-invented-transform-history-or-coordinate-change");
    evidence.drain("axe-up", {});
    watch.undo();
    evidence.record("axe-undo-cut");
    evidence.drain("axe-undo-cut", command, true);
    observed(Trace::meshValues(fixture) == before && fixture.mesh().getVerts() == beforeVertices
            && fixture.mesh().getCubes() == beforeCubes && !watch.getUndoManager().canUndo(),
            "axe-nohit-command-undo-rejected");
    watch.redo();
    evidence.record("axe-redo-cut");
    evidence.drain("axe-redo-cut", command);
    observed(Trace::meshValues(fixture) == before && watch.getUndoManager().canUndo()
            && !watch.getUndoManager().canRedo(), "axe-nohit-command-redo-rejected");
    evidence.write(name, true, true, "axe-no-hit-two-moves", false);
}

namespace {

void recordStored(Evidence& evidence, const juce::String& phase, const juce::MouseEvent* event,
                  const std::function<void(bool, const char*)>& requireObserved,
                  const char* aliasFailure, const char* ownershipFailure) {
    auto& fixture = evidence.fixture;
    evidence.ids.append(fixture.mesh());
    juce::Array<juce::var> vertices;
    juce::Array<juce::var> cubes;
    juce::Array<juce::var> aliases;
    juce::Array<juce::var> ownershipViolations;
    const auto& vertexStorage = fixture.mesh().getVerts();
    const auto& cubeStorage = fixture.mesh().getCubes();
    for (auto* vertex : vertexStorage) {
        vertices.add(evidence.ids.vertex(vertex));
    }
    for (auto* cube : cubeStorage) {
        cubes.add(evidence.ids.cube(cube));
    }
    bool admitted = true;
    for (auto* owner : { static_cast<Interactor*>(&fixture.input), &fixture.opposite() }) {
        const auto vertexCurrent = [&](Vertex* vertex) {
            return std::find(vertexStorage.begin(), vertexStorage.end(), vertex) != vertexStorage.end();
        };
        const bool currentVertex = owner->state.currentVertex == nullptr || vertexCurrent(owner->state.currentVertex);
        const bool currentCube = owner->state.currentCube == nullptr
                || std::find(cubeStorage.begin(), cubeStorage.end(), owner->state.currentCube) != cubeStorage.end();
        bool logical = true;
        for (auto* vertex : owner->getSelected()) {
            logical = vertexCurrent(vertex) && logical;
        }
        bool frames = true;
        for (const auto* pack : { &owner->state.singleXY, &owner->state.singleHorz,
                                 &owner->state.singleAll, &owner->state.selectedFrame }) {
            for (const auto& frame : *pack) {
                frames = vertexCurrent(frame.vert) && frames;
            }
        }
        aliases.add(Trace::object({ { "caller", owner == &fixture.input ? 1 : 2 },
                { "currentVertexInStorage", currentVertex }, { "currentCubeInStorage", currentCube },
                { "selectedInStorage", logical }, { "framesInStorage", frames } }));
        admitted = admitted && currentVertex && currentCube && logical && frames;
    }
    for (auto* vertex : vertexStorage) {
        for (auto* owner : vertex->owners) {
            const bool current = std::find(cubeStorage.begin(), cubeStorage.end(), owner) != cubeStorage.end();
            const int corner = current ? owner->indexOf(vertex) : CommonEnums::Null;
            if (!current || corner == CommonEnums::Null) {
                const auto found = evidence.ids.cubes.find(owner);
                ownershipViolations.add(Trace::object({ { "vertex", evidence.ids.vertex(vertex) },
                        { "cube", found != evidence.ids.cubes.end() ? found->second : -1 },
                        { "cubeInStorage", current }, { "corner", corner } }));
            }
        }
    }
    for (auto* cube : cubeStorage) {
        for (int corner = 0; corner < VertCube::numVerts; ++corner) {
            auto* vertex = cube->lineVerts[corner];
            const bool current = std::find(vertexStorage.begin(), vertexStorage.end(), vertex) != vertexStorage.end();
            if (!current || !vertex->isOwnedBy(cube)) {
                const auto found = evidence.ids.vertices.find(vertex);
                ownershipViolations.add(Trace::object({ { "cube", evidence.ids.cube(cube) },
                        { "corner", corner }, { "vertex", found != evidence.ids.vertices.end() ? found->second : -1 },
                        { "vertexInStorage", current } }));
            }
        }
    }
    const bool reciprocal = surfaceMembership(fixture);
    const auto facts = Trace::object({ { "vertexIds", vertices }, { "cubeIds", cubes },
            { "storageReciprocal", reciprocal }, { "aliases", aliases },
            { "ownershipViolations", ownershipViolations } });
    if (!admitted || !reciprocal) {
        // Preserve actual bad links without dereferencing absent objects in
        // paint/Trace. Queued validation cannot certify a bad returned mesh.
        auto& manager = fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager();
        evidence.phases.add(Trace::object({ { "phase", phase }, { "admission", facts },
                { "history", Trace::object({ { "undo", strings(manager.getUndoDescriptions()) },
                        { "redo", strings(manager.getRedoDescriptions()) } }) },
                { "fullTraceSkippedForInvalidStorageOrAliases", true } }));
        requireObserved(admitted, aliasFailure);
        requireObserved(reciprocal, ownershipFailure);
    }
    evidence.record(phase, event);
    evidence.phases.getReference(evidence.phases.size() - 1).getDynamicObject()->setProperty("admission", facts);
}

void observeWaveformConnectGap(bool extrude = false) {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    configure(fixture, true, true, false);
    Evidence evidence(fixture, oppositeWork, true);
    const juce::String name(extrude ? "wave-primary0-rt1-active-cello-gap-extrude-collisions-off.extrude.json"
                                    : "wave-primary0-rt1-active-cello-connect-gap-collisions-off.connection.json");
    const auto requireObserved = [&](bool accepted, const char* failure) {
        INFO(failure);
        if (!accepted) {
            evidence.write(name, true, true, failure, false, false);
        }
        REQUIRE(accepted);
    };
    const auto record = [&](const juce::String& phase, const juce::MouseEvent* event = nullptr) {
        recordStored(evidence, phase, event, requireObserved,
                extrude ? "extrude-returned-off-storage-alias" : "connect-gap-returned-off-storage-alias",
                extrude ? "extrude-returned-nonreciprocal-storage" : "connect-gap-returned-nonreciprocal-storage");
    };
    const auto pointer = [&](int x, int y, int flags) {
        const Vertex2 world(fixture.surface.invertScaleX(x), fixture.surface.invertScaleY(y));
        return fixture.pointer(fixture.input, world, flags).withNewPosition(juce::Point<float>(float(x), float(y)));
    };
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    const auto invoke = [&](int command, int key, const char* phase) {
        requireObserved(keyboard.getCurrentInteractor() == &fixture.input, "connect-gap-public-focus-rejected");
        juce::ModifierKeys::currentModifiers = {};
        juce::ApplicationCommandTarget::InvocationInfo invocation(command);
        invocation.originatingComponent = fixture.surface.getComponent();
        if (key != 0) {
            invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
            invocation.keyPress = juce::KeyPress(key, juce::ModifierKeys(), juce::juce_wchar(key < 128 ? key : 0));
            invocation.isKeyDown = true;
            requireObserved(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(invocation.keyPress)
                    == command, "connect-gap-default-key-rejected");
        }
        const bool dispatched = keyboard.getCommandManager().invoke(invocation, false);
        record(phase);
        requireObserved(dispatched, "connect-gap-public-command-rejected");
    };
    const auto click = [&](int x, int y, bool shift, const char* phase) {
        const int modifier = shift ? juce::ModifierKeys::shiftModifier : 0;
        const auto hover = pointer(x, y, modifier);
        fixture.input.mouseMove(hover);
        record(juce::String(phase) + "-hover", &hover);
        const auto down = pointer(x, y, modifier | juce::ModifierKeys::leftButtonModifier);
        fixture.input.mouseDown(down);
        record(juce::String(phase) + "-down", &down);
        fixture.settle();
        record(juce::String(phase) + "-down-ui");
        const auto up = pointer(x, y, modifier);
        fixture.input.mouseUp(up);
        record(juce::String(phase) + "-up", &up);
        fixture.settle();
        record(juce::String(phase) + "-settled");
    };

    record("connect-initial");
    requireObserved(fixture.mesh().getVerts().size() == 40
            && fixture.mesh().getCubes().size() == 5 && surfaceMembership(fixture),
            "connect-gap-cello-prefix-changed");
    const auto hover = pointer(160, 114, 0);
    fixture.input.mouseMove(hover);
    record("connect-axe-hover", &hover);
    invoke(KeyboardInputHandler::CommandAxeTool, '6', "connect-axe-tool");
    const auto axeDown = pointer(160, 114, juce::ModifierKeys::leftButtonModifier);
    fixture.input.mouseDown(axeDown);
    record("connect-axe-down", &axeDown);
    requireObserved(fixture.mesh().getVerts().size() == 44
            && fixture.mesh().getCubes().size() == 6 && surfaceMembership(fixture),
            "connect-gap-public-cut-not-positive");
    const auto cutRoles = actions(fixture);
    requireObserved(cutRoles.size() == 2
            && watch.getUndoManager().getUndoDescriptions().size() == 1,
            "connect-gap-cut-history-rejected");
    evidence.drain("connect-axe-down", cutRoles);
    record("connect-axe-down-complete");
    const auto axeUp = pointer(160, 114, 0);
    fixture.input.mouseUp(axeUp);
    record("connect-axe-up", &axeUp);
    evidence.drain("connect-axe-up", {});
    record("connect-axe-up-complete");
    requireObserved(!(fixture.input.*InputAccess::transform()).isPending()
            && watch.getUndoManager().getUndoDescriptions().size() == 1,
            "connect-gap-no-move-cut-invented-transform");

    invoke(KeyboardInputHandler::CommandSelectTool, '4', "connect-selector-tool");
    click(317, 114, false, "connect-outer-high");
    const auto& selectedHigh = fixture.input.getSelected();
    requireObserved(selectedHigh.size() == 1, "connect-gap-high-face-selection-not-single");
    requireObserved(selectedHigh.front()->owners.size() == 1, "connect-gap-high-face-owner-count-changed");
    requireObserved(evidence.ids.vertex(selectedHigh.front()) == 4
            && evidence.ids.cube(selectedHigh.front()->owners.getFirst()) == 6,
            "connect-gap-high-face-selection-missed");
    invoke(KeyboardInputHandler::CommandEraseSelected, juce::KeyPress::deleteKey, "connect-gap-erase");
    const auto eraseRoles = actions(fixture);
    requireObserved(eraseRoles.size() == 2
            && watch.getUndoManager().getUndoDescriptions().size() == 2,
            "connect-gap-erase-history-rejected");
    evidence.drain("connect-gap-erase", eraseRoles);
    record("connect-gap-open");
    requireObserved(fixture.mesh().getVerts().size() == 40
            && fixture.mesh().getCubes().size() == 5 && surfaceMembership(fixture),
            "connect-gap-public-erase-did-not-open-gap");
    std::vector<int> expectedVertices { 0, 1, 2, 3 };
    for (int id = 8; id < 44; ++id) {
        expectedVertices.push_back(id);
    }
    for (std::size_t index = 0; index < expectedVertices.size(); ++index) {
        requireObserved(evidence.ids.vertex(fixture.mesh().getVerts()[index]) == expectedVertices[index],
                "connect-gap-erase-changed-unrelated-vertex-order");
    }
    for (std::size_t index = 0; index < fixture.mesh().getCubes().size(); ++index) {
        requireObserved(evidence.ids.cube(fixture.mesh().getCubes()[index]) == int(index) + 1,
                "connect-gap-erase-changed-unrelated-cube-order");
    }
    click(160, 114, false, "connect-split-high");
    click(317, 94, true, "connect-upper-high");
    const auto& selected = fixture.input.getSelected();
    requireObserved(selected.size() == 2, "connect-gap-public-two-point-selection-rejected");
    requireObserved(evidence.ids.vertex(selected[0]) == 40 && evidence.ids.vertex(selected[1]) == 20,
            "connect-gap-public-selection-missed-owned-faces");
    requireObserved(selected[0]->owners.size() == 1 && selected[1]->owners.size() == 1,
            "connect-gap-selected-face-owner-count-changed");
    requireObserved(evidence.ids.cube(selected[0]->owners.getFirst()) == 5
            && evidence.ids.cube(selected[1]->owners.getFirst()) == 2,
            "connect-gap-selected-owners-missed");
    // The unchanged validator rejects shared endpoints with the Visual option
    // enabled. Exercise its shipping public command, not a private setting write.
    CycleVisualOptions visualOptions(fixture.repo);
    const juce::ScopeGuard restoreCollisionPreference { [&visualOptions] {
        visualOptions.setPreventLineCollisions(true);
    } };
    requireObserved(visualOptions.facts().collisionDetection == 1,
            "connect-gap-collision-option-prefix-changed");
    requireObserved(visualOptions.setPreventLineCollisions(false)
            && visualOptions.facts().collisionDetection == 0,
            "connect-gap-public-collision-option-rejected");
    requireObserved(watch.getUndoManager().getUndoDescriptions().size() == 2,
            "connect-gap-public-collision-option-changed-edit-state");
    record("connect-public-prevent-line-collisions-off");
    evidence.phases.getReference(evidence.phases.size() - 1).getDynamicObject()->setProperty(
            "preventLineCollisions", false);
    const auto before = surfaceStorage(fixture, evidence.ids);
    const auto beforeVertices = fixture.mesh().getVerts();
    const auto beforeCubes = fixture.mesh().getCubes();
    const auto copies = MeshOperationDiagnostics::counts();
    // Save the valid public prefix before the one candidate C command. A source
    // rejection remains a failed witness, with no alternate click or repair.
    evidence.write(name, true, true, "connect-gap-before-public-C", false, false);
    invoke(KeyboardInputHandler::CommandConnectSelected, 'c', "connect-return");
    requireObserved(fixture.mesh().getVerts() == beforeVertices
            && fixture.mesh().getCubes().size() == beforeCubes.size() + 1,
            "connect-gap-public-C-did-not-add-one-owned-cube");
    requireObserved(surfaceMembership(fixture) && fixture.input.getSelected().empty(),
            "connect-gap-public-C-left-invalid-storage-or-selection");
    const auto command = actions(fixture);
    requireObserved(command.size() == 2 && watch.getUndoManager().getUndoDescriptions().size() == 3,
            "connect-gap-public-C-history-rejected");
    auto* added = fixture.mesh().getCubes().back();
    requireObserved(evidence.ids.cube(added) == 7,
            "connect-gap-public-C-storage-order-changed");
    constexpr std::array<int, VertCube::numVerts> corners { 40, 41, 42, 43, 20, 21, 22, 23 };
    for (std::size_t index = 0; index < corners.size(); ++index) {
        requireObserved(evidence.ids.vertex(added->lineVerts[index]) == corners[index],
                "connect-gap-public-C-did-not-share-the-selected-faces");
    }
    const auto afterCopies = MeshOperationDiagnostics::counts();
    requireObserved(afterCopies.vertexCopies == copies.vertexCopies
            && afterCopies.ownerEntriesCopied == copies.ownerEntriesCopied
            && afterCopies.deepMeshCopies == copies.deepMeshCopies
            && afterCopies.jsonWrites == copies.jsonWrites && afterCopies.xmlWrites == copies.xmlWrites,
            "connect-gap-owned-connect-copied-model-content");
    evidence.drain("connect", command);
    record("connect-complete");
    requireObserved(surfaceMembership(fixture), "connect-gap-completion-invalid-storage");
    const auto connected = surfaceStorage(fixture, evidence.ids);
    const auto connectedCubes = fixture.mesh().getCubes();
    invoke(KeyboardInputHandler::CommandUndo, 0, "connect-undo-return");
    evidence.drain("connect-undo", command, true);
    record("connect-undo-complete");
    requireObserved(surfaceStorage(fixture, evidence.ids) == before && fixture.mesh().getVerts() == beforeVertices
            && fixture.mesh().getCubes() == beforeCubes && surfaceMembership(fixture),
            "connect-gap-undo-did-not-restore-exact-gap");
    requireObserved(watch.getUndoManager().getUndoDescriptions().size() == 2
            && watch.getUndoManager().canRedo(), "connect-gap-undo-damaged-prefix-history");
    invoke(KeyboardInputHandler::CommandRedo, 0, "connect-redo-return");
    evidence.drain("connect-redo", command);
    record("connect-redo-complete");
    requireObserved(surfaceStorage(fixture, evidence.ids) == connected && fixture.mesh().getVerts() == beforeVertices
            && fixture.mesh().getCubes() == connectedCubes && surfaceMembership(fixture),
            "connect-gap-redo-did-not-restore-exact-connection");
    requireObserved(watch.getUndoManager().getUndoDescriptions().size() == 3
            && !watch.getUndoManager().canRedo(), "connect-gap-redo-damaged-history");
    invoke(KeyboardInputHandler::CommandUndo, 0, "connect-clear-undo-return");
    evidence.drain("connect-clear-undo", command, true);
    record("connect-clear-undo-complete");
    requireObserved(surfaceStorage(fixture, evidence.ids) == before && surfaceMembership(fixture),
            "connect-gap-clear-prefix-invalid-storage");
    if (!extrude) {
        watch.getUndoManager().clearUndoHistory();
        record("connect-history-cleared");
        requireObserved(surfaceStorage(fixture, evidence.ids) == before
                && !watch.getUndoManager().canUndo() && !watch.getUndoManager().canRedo(),
                "connect-gap-history-clear-changed-live-shared-corners");
        evidence.write(name, true, true, "connect-public-collisions-off-owned-faces-click-and-inverse", false);
        return;
    }

    // Keep absent old objects alive until E has allocated its new objects;
    // this recorder's persistent address identities must not be reused.
    record("extrude-prefix-history-retained");
    click(160, 114, false, "extrude-split-high");
    const auto& extrudeSelected = fixture.input.getSelected();
    requireObserved(extrudeSelected.size() == 1 && evidence.ids.vertex(extrudeSelected.front()) == 40
            && extrudeSelected.front()->owners.size() == 1,
            "extrude-gap-public-single-face-selection-missed");
    auto* endpoint = extrudeSelected.front();
    const auto extrudeHover = pointer(200, 114, 0);
    fixture.input.mouseMove(extrudeHover);
    record("extrude-hover", &extrudeHover);
    visualOptions.setPreventLineCollisions(false);
    requireObserved(visualOptions.facts().collisionDetection == 0,
            "extrude-gap-public-collision-option-rejected");
    record("extrude-public-prevent-line-collisions-off");
    evidence.phases.getReference(evidence.phases.size() - 1).getDynamicObject()->setProperty(
            "preventLineCollisions", false);
    requireObserved(watch.getUndoManager().getUndoDescriptions().size() == 2
            && watch.getUndoManager().canRedo(),
            "extrude-gap-selection-or-visual-command-created-history");
    const auto extrudeBefore = surfaceStorage(fixture, evidence.ids);
    const auto extrudeVertices = fixture.mesh().getVerts();
    const auto extrudeCubes = fixture.mesh().getCubes();
    evidence.write(name, true, true, "extrude-gap-before-public-E", false, false);
    invoke(KeyboardInputHandler::CommandExtrudeSelected, 'e', "extrude-return");
    requireObserved(fixture.mesh().getVerts().size() == extrudeVertices.size() + 4
            && fixture.mesh().getCubes().size() == extrudeCubes.size() + 1,
            "extrude-gap-public-E-did-not-add-four-vertices-and-one-cube");
    const auto& continuation = fixture.input.getSelected();
    requireObserved(continuation.size() == 1 && continuation.front() != endpoint
            && std::find(fixture.mesh().getVerts().begin(), fixture.mesh().getVerts().end(), continuation.front())
                    != fixture.mesh().getVerts().end()
            && continuation.front()->owners.size() == 1 && surfaceMembership(fixture),
            "extrude-gap-public-E-left-off-storage-or-invalid-continuation");
    const auto extrudeRoles = actions(fixture);
    requireObserved(extrudeRoles.size() == 2 && watch.getUndoManager().getUndoDescriptions().size() == 3,
            "extrude-gap-public-E-history-rejected");
    evidence.drain("extrude", extrudeRoles, false, record);
    record("extrude-complete");
    const auto extruded = surfaceStorage(fixture, evidence.ids);
    const auto extrudedVertices = fixture.mesh().getVerts();
    const auto extrudedCubes = fixture.mesh().getCubes();
    invoke(KeyboardInputHandler::CommandUndo, 0, "extrude-undo-return");
    evidence.drain("extrude-undo", extrudeRoles, true, record);
    record("extrude-undo-complete");
    requireObserved(surfaceStorage(fixture, evidence.ids) == extrudeBefore
            && fixture.mesh().getVerts() == extrudeVertices && fixture.mesh().getCubes() == extrudeCubes
            && surfaceMembership(fixture) && watch.getUndoManager().getUndoDescriptions().size() == 2
            && watch.getUndoManager().canRedo(),
            "extrude-gap-undo-did-not-restore-exact-gap");
    invoke(KeyboardInputHandler::CommandRedo, 0, "extrude-redo-return");
    evidence.drain("extrude-redo", extrudeRoles, false, record);
    record("extrude-redo-complete");
    requireObserved(surfaceStorage(fixture, evidence.ids) == extruded
            && fixture.mesh().getVerts() == extrudedVertices && fixture.mesh().getCubes() == extrudedCubes
            && surfaceMembership(fixture) && watch.getUndoManager().getUndoDescriptions().size() == 3
            && !watch.getUndoManager().canRedo(), "extrude-gap-redo-did-not-restore-exact-extrusion");
    invoke(KeyboardInputHandler::CommandUndo, 0, "extrude-clear-undo-return");
    evidence.drain("extrude-clear-undo", extrudeRoles, true, record);
    record("extrude-clear-undo-complete");
    requireObserved(surfaceStorage(fixture, evidence.ids) == extrudeBefore && surfaceMembership(fixture),
            "extrude-gap-clear-prefix-invalid-storage");
    watch.getUndoManager().clearUndoHistory();
    record("extrude-history-cleared");
    requireObserved(surfaceStorage(fixture, evidence.ids) == extrudeBefore
            && fixture.mesh().getVerts() == extrudeVertices && fixture.mesh().getCubes() == extrudeCubes
            && !watch.getUndoManager().canUndo() && !watch.getUndoManager().canRedo(),
            "extrude-gap-absent-history-clear-changed-live-storage");
    evidence.write(name, true, true, "extrude-public-collisions-off-single-face-and-inverse", false, false);
}

}

TEST_CASE("Original Waveform3D Connect with the public collision preference off fills one Cello gap",
          "[.][cycle][original-surface-connect-gap][normal-lifecycle][original-parity]") {
    observeWaveformConnectGap();
}

TEST_CASE("Original Waveform3D Extrude with the public collision preference off extends one Cello gap face",
          "[.][cycle][original-surface-extrude-gap][normal-lifecycle][original-parity]") {
    observeWaveformConnectGap(true);
}
