// Original-only diagnostic candidate. Public C/E dispatch and genuine
// rejection are observations, not proof of a working Connect/Extrude workflow.
#include <algorithm>
#include <array>
#include <iostream>
#include <memory>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <App/KeyboardInputHandler.h>
#include <Inter/UndoableActions.h>
#include <UI/Presentation/EditMenuPresentation.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../UI/Panels/PlaybackPanel.h"

namespace {

namespace Trace = OriginalSurfaceInteractionTrace;
using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;

constexpr Trace::Output output {
    "CYCLE_SURFACE_CONNECT_ORIGINAL_DIR", "CYCLE_SURFACE_CONNECT_EVIDENCE_DIR",
    ".connection.json", "SurfaceConnectOriginal"
};

template<class Pointer>
bool contains(const std::vector<Pointer>& values, Pointer pointer) {
    return std::find(values.begin(), values.end(), pointer) != values.end();
}

void write(const juce::String& name, const juce::var& value) {
    const auto text = juce::JSON::toString(value, false) + "\n";
    const auto original = juce::SystemStats::getEnvironmentVariable(output.originalEnvironment, {});
    if (original.isNotEmpty()) {
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsString() == text);
    }
    const auto destination = juce::SystemStats::getEnvironmentVariable(output.evidenceEnvironment, {});
    if (destination.isNotEmpty()) {
        const juce::File directory(destination);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithText(text));
    }
    std::cout << "SurfaceConnectDiagnostic " << name << " bytes=" << text.getNumBytesAsUTF8() << '\n';
}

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

struct Admission {
    bool storage { true };
    bool logical { true };
    bool trace { true };
};

// Observe aliases before Trace's deliberately stricter current-Mesh-only IDs.
// Unknown pointers are compared with storage/corners, never dereferenced or fixed.
// These two owned-point probes require returned selection to be actual corners.
struct Probe {
    Probe(Fixture& fixture, Updates& opposite, juce::String prefix) :
            fixture  (fixture)
        ,   opposite (opposite)
        ,   prefix   (std::move(prefix))
        ,   ids      (fixture.mesh())
        ,   observer (std::make_unique<Trace::Observer>(fixture)) {
        fixture.opposite().Updateable::addListener(&opposite);
    }

    int vertex(Vertex* value) const {
        const auto found = ids.vertices.find(value);
        return found == ids.vertices.end() ? -1 : found->second;
    }

    int cube(VertCube* value) const {
        const auto found = ids.cubes.find(value);
        return found == ids.cubes.end() ? -1 : found->second;
    }

    Admission record(const juce::String& phase, const juce::MouseEvent* pointer = nullptr) {
        ids.append(fixture.mesh());
        const auto& vertices = fixture.mesh().getVerts();
        const auto& cubes = fixture.mesh().getCubes();
        Admission admitted;
        juce::Array<juce::var> points, lines, selected, frameReferences;
        for (auto* point : vertices) {
            juce::Array<juce::var> owners;
            for (auto* owner : point->owners) {
                const bool current = contains(cubes, owner);
                const int corner = current ? owner->indexOf(point) : -1;
                admitted.storage &= current && corner >= 0;
                owners.add(Trace::object({ { "cube", cube(owner) }, { "inCurrentStorage", current },
                        { "corner", corner } }));
            }
            points.add(Trace::object({ { "id", vertex(point) }, { "values", Trace::vertexValues(*point) },
                    { "owners", owners } }));
        }
        for (auto* line : cubes) {
            juce::Array<juce::var> corners, channels, gains;
            for (auto* point : line->lineVerts) {
                const bool current = contains(vertices, point);
                const bool reciprocal = current && point->isOwnedBy(line);
                admitted.storage &= reciprocal;
                corners.add(Trace::object({ { "vertex", vertex(point) }, { "inCurrentStorage", current },
                        { "reciprocalOwner", reciprocal } }));
            }
            for (const int channel : line->guideCurveChans) {
                channels.add(channel);
            }
            for (const float gain : line->guideCurveGains) {
                gains.add(gain);
            }
            lines.add(Trace::object({ { "id", cube(line) }, { "corners", corners },
                    { "guideChannels", channels }, { "guideGains", gains } }));
        }
        for (auto* point : fixture.input.getSelected()) {
            const bool current = contains(vertices, point);
            admitted.logical &= current;
            juce::Array<juce::var> cornerOwners;
            for (auto* line : cubes) {
                const int corner = line->indexOf(point);
                if (corner >= 0) {
                    cornerOwners.add(Trace::object({ { "cube", cube(line) }, { "corner", corner } }));
                }
            }
            admitted.logical &= !cornerOwners.isEmpty();
            selected.add(Trace::object({ { "vertex", vertex(point) }, { "inCurrentStorage", current },
                    { "actualCornerOwners", cornerOwners } }));
        }
        admitted.trace = admitted.storage && admitted.logical;
        auto checkView = [&](Interactor& view) {
            admitted.trace &= view.state.currentVertex == nullptr || contains(vertices, view.state.currentVertex);
            admitted.trace &= view.state.currentCube == nullptr || contains(cubes, view.state.currentCube);
            for (const auto* pack : { &view.state.singleXY, &view.state.singleHorz,
                                     &view.state.singleAll, &view.state.selectedFrame }) {
                for (const auto& frame : *pack) {
                    const bool current = contains(vertices, frame.vert);
                    admitted.trace &= current;
                    frameReferences.add(Trace::object({ { "vertex", vertex(frame.vert) },
                            { "inCurrentStorage", current } }));
                }
            }
            const auto raw = view.rasterizerSnapshot();
            for (const auto& point : raw.intercepts()) {
                admitted.trace &= point.cube == nullptr || contains(cubes, point.cube);
            }
        };
        checkView(fixture.input);
        checkView(fixture.opposite());
        for (const auto& pair : fixture.input.getInterceptPairs()) {
            admitted.trace &= pair.parent == nullptr || contains(cubes, pair.parent);
        }
        auto& history = fixture.repo.get<EditWatcher>("EditWatcher");
        auto& settings = fixture.repo.get<Settings>("Settings");
        write(prefix + "-" + phase + ".admission.json", Trace::object({
                { "schema", "OriginalSurfaceConnectProbe.v1" }, { "identityScope", "append-only diagnostic" },
                { "phase", phase }, { "primary", fixture.input.dims.x }, { "vertical", fixture.input.dims.y },
                { "currentMorphAxis", settings.getGlobalSettingValue(AppSettings::CurrentMorphAxis) },
                { "collisions", settings.getGlobalSettingValue(AppSettings::CollisionDetection) },
                { "realtime", settings.getGlobalSettingValue(AppSettings::UpdateGfxRealtime) },
                { "sourceActive", fixture.input.isCurrentMeshActive() },
                { "vertices", points }, { "cubes", lines }, { "selected", selected },
                { "frameReferences", frameReferences }, { "storageAdmitted", admitted.storage },
                { "logicalAdmitted", admitted.logical }, { "genericTraceSafe", admitted.trace },
                { "diagnosticObserverPreviouslyAttached", bool(observer) },
                { "currentVertex", vertex(fixture.input.state.currentVertex) },
                { "currentVertexNull", fixture.input.state.currentVertex == nullptr },
                { "currentCube", cube(fixture.input.state.currentCube) },
                { "currentCubeNull", fixture.input.state.currentCube == nullptr },
                { "dirty", history.getHaveEdited() }, { "canUndo", history.getUndoManager().canUndo() },
                { "canRedo", history.getUndoManager().canRedo() },
                { "undoDescription", history.getUndoManager().getUndoDescription() } }));
        if (admitted.trace) {
            if (!observer) {
                observer = std::make_unique<Trace::Observer>(fixture);
            }
            Trace::evidence(fixture, *observer, opposite, prefix + "-" + phase, phase.toRawUTF8(), pointer,
                    -1, 0, output);
        } else {
            observer.reset();
        }
        return admitted;
    }

    void drain(const juce::String& phase, const std::vector<ResponsiveUndoableAction*>& recorded,
               bool reverse = false) {
        fixture.settle();
        record(phase + "-input-ui");
        for (std::size_t index = 0; index < recorded.size(); ++index) {
            recorded[reverse ? recorded.size() - index - 1 : index]->handleUpdateNowIfNeeded();
            record(phase + "-role" + juce::String(int(index)));
        }
        fixture.settle();
        record(phase + "-settled");
    }

    juce::MemoryBlock storage() {
        juce::MemoryOutputStream stream;
        OriginalSurfaceAuthoring::writeMesh(stream, fixture.mesh(), ids);
        for (const auto* line : fixture.mesh().getCubes()) {
            for (const float gain : line->guideCurveGains) {
                stream.writeFloat(gain);
            }
        }
        return stream.getMemoryBlock();
    }

    Fixture& fixture;
    Updates& opposite;
    juce::String prefix;
    Identities ids;
    std::unique_ptr<Trace::Observer> observer;
};

void invoke(Fixture& fixture, int command, juce::juce_wchar key) {
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    REQUIRE(keyboard.getCurrentInteractor() == &fixture.input);
    juce::ModifierKeys::currentModifiers = {};
    juce::ApplicationCommandTarget::InvocationInfo invocation(command);
    invocation.originatingComponent = fixture.surface.getComponent();
    invocation.invocationMethod = juce::ApplicationCommandTarget::InvocationInfo::fromKeyPress;
    invocation.keyPress = juce::KeyPress(int(key), juce::ModifierKeys(), key);
    invocation.isKeyDown = true;
    REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(invocation.keyPress) == command);
    REQUIRE(keyboard.getCommandManager().invoke(invocation, false));
}

void createPrefix(Fixture& fixture, Probe& probe, Vertex2 start, const juce::String& name) {
    const auto before = fixture.mesh().getNumCubes();
    fixture.input.mouseMove(fixture.pointer(fixture.input, start, 0));
    probe.record(name + "-before");
    const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::rightButtonModifier);
    fixture.input.mouseDown(down);
    probe.record(name + "-down", &down);
    REQUIRE(fixture.mesh().getNumCubes() == before + 1);
    const auto recorded = actions(fixture);
    probe.drain(name + "-down", recorded);
    for (int update = 1; update <= 2; ++update) {
        const auto move = fixture.pointer(fixture.input,
                { start.x + 0.03f * update, start.y + 0.012f * update }, juce::ModifierKeys::rightButtonModifier);
        fixture.input.mouseDrag(move);
        probe.record(name + "-move" + juce::String(update), &move);
        fixture.settle();
        probe.record(name + "-move" + juce::String(update) + "-ui");
    }
    const auto beforeUp = actions(fixture);
    const auto up = fixture.pointer(fixture.input, { start.x + 0.09f, start.y + 0.05f }, 0);
    fixture.input.mouseUp(up);
    probe.record(name + "-up", &up);
    const auto afterUp = actions(fixture);
    probe.drain(name + "-up", afterUp == beforeUp ? std::vector<ResponsiveUndoableAction*> {} : afterUp);
}

void emptyLayer(Fixture& fixture) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    fixture.wave.triggerButton(CycleTour::IdBttnAdd);
    const auto& group = fixture.library.getLayerGroup(fixture.input.layerType);
    fixture.wave.selectLayer(group.size() - 1);
    fixture.wave.AsyncUIUpdater::handleUpdateNowIfNeeded();
    const auto target = fixture.library.currentLayerTarget(fixture.input.layerType);
    fixture.repo.get<OscillatorLayerState>("OscillatorLayerState").setActive(target.group, target.layer, true);
    REQUIRE(fixture.input.isCurrentMeshActive());
    fixture.repo.get<SynthAudioSource>("SynthAudioSource").enablementChanged();
    fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
    fixture.settle();
}

void emptyPrefix(Fixture& fixture, Probe& probe, int cubes) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    probe.record("empty-source");
    REQUIRE(fixture.mesh().getVerts().empty());
    createPrefix(fixture, probe, { 0.2f, 0.3f }, "first");
    if (cubes == 2) {
        createPrefix(fixture, probe, { 0.7f, 0.6f }, "second");
    }
    invoke(fixture, KeyboardInputHandler::CommandDeselectAll, 'a');
    fixture.settle();
    fixture.repo.get<EditWatcher>("EditWatcher").reset();
    settings.getGlobalSetting(AppSettings::SelectWithRight) = 1;
    probe.record("prepared-prefix");
}

void select(Fixture& fixture, Probe& probe, const SimpleIcpt& point, bool extend, const juce::String& name) {
    const int modifiers = extend ? juce::ModifierKeys::shiftModifier : 0;
    const Vertex2 world(point.x, point.y);
    fixture.input.mouseMove(fixture.pointer(fixture.input, world, modifiers));
    const auto down = fixture.pointer(fixture.input, world, modifiers | juce::ModifierKeys::rightButtonModifier);
    fixture.input.mouseDown(down);
    probe.record(name + "-down", &down);
    const auto up = fixture.pointer(fixture.input, world, modifiers);
    fixture.input.mouseUp(up);
    fixture.settle();
    probe.record(name + "-up-ui", &up);
}

void commandAndInverse(Fixture& fixture, Probe& probe, int command, juce::juce_wchar key) {
    REQUIRE(probe.record("before-command").storage);
    const auto before = probe.storage();
    const auto cubes = fixture.mesh().getNumCubes();
    // Retire only the diagnostic listener; real product listeners stay attached.
    // It maps logical pointers through Mesh-only IDs and cannot observe a ghost.
    probe.observer.reset();
    invoke(fixture, command, key);
    const auto immediate = probe.record("command-immediate");
    const int cubeDelta = fixture.mesh().getNumCubes() - cubes;
    const auto recorded = actions(fixture);
    probe.drain("command", recorded);
    const auto settled = probe.record("command-complete");
    write(probe.prefix + "-outcome.json", Trace::object({ { "command", command }, { "cubeDelta", cubeDelta },
            { "recognizedDispatchIsNotSuccess", true }, { "featureWorkingCertified", false },
            { "commandCallbackTraceQualified", "Diagnostic observer withdrawn for dispatch; product listeners unchanged." },
            { "immediateLogicalAdmitted", immediate.logical },
            { "settledStorageAdmitted", settled.storage }, { "settledTraceSafe", settled.trace },
            { "topologyOutcome", cubeDelta == 0 ? "observed-rejection-or-no-op" : "observed-topology-change" } }));
    REQUIRE(settled.storage);
    const auto after = probe.storage();
    if (fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo()) {
        fixture.repo.get<EditWatcher>("EditWatcher").undo();
        probe.record("undo");
        probe.drain("undo", recorded, true);
        REQUIRE(probe.record("undo-complete").storage);
        REQUIRE(probe.storage() == before);
        fixture.repo.get<EditWatcher>("EditWatcher").redo();
        probe.record("redo");
        probe.drain("redo", recorded);
        REQUIRE(probe.record("redo-complete").storage);
        REQUIRE(probe.storage() == after);
    }
    // Rejection is retained as a result. Off-mesh logical selection is an
    // invariant failure, recorded before trace/drain/inverse, never normalized.
    REQUIRE(immediate.logical);
}

}

TEST_CASE("Original owned Connect records its actual command admission storage and inverse",
          "[cycle][original-surface-connect][owned-connect]") {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates opposite;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    emptyLayer(fixture);
    Probe probe(fixture, opposite, "connect-owned");
    emptyPrefix(fixture, probe, 2);
    const auto pairs = fixture.input.getInterceptPairs();
    const auto first = std::find_if(pairs.begin(), pairs.end(), [](const auto& point) {
        return point.parent != nullptr && point.pole && !point.isWrapped;
    });
    REQUIRE(first != pairs.end());
    const auto second = std::find_if(pairs.begin(), pairs.end(), [&](const auto& point) {
        return point.parent != nullptr && point.parent != first->parent && !point.pole && !point.isWrapped;
    });
    REQUIRE(second != pairs.end());
    select(fixture, probe, *first, false, "select-first");
    select(fixture, probe, *second, true, "select-second");
    REQUIRE(fixture.input.getSelected().size() == 2);
    REQUIRE(fixture.input.getSelected()[0]->getNumOwners() > 0);
    REQUIRE(fixture.input.getSelected()[1]->getNumOwners() > 0);
    REQUIRE(fixture.input.getSelected()[0]->owners.getFirst() != fixture.input.getSelected()[1]->owners.getFirst());
    commandAndInverse(fixture, probe, KeyboardInputHandler::CommandConnectSelected, 'c');
}

TEST_CASE("Original owned Extrude records immediate copy admission before queued cleanup and inverse",
          "[cycle][original-surface-connect][owned-extrude]") {
    ColdBootstrapProof::PrivateHome home;
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates opposite;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    emptyLayer(fixture);
    Probe probe(fixture, opposite, "extrude-owned");
    emptyPrefix(fixture, probe, 1);
    const auto pairs = fixture.input.getInterceptPairs();
    const auto selected = std::find_if(pairs.begin(), pairs.end(), [](const auto& point) {
        return point.parent != nullptr && point.pole && !point.isWrapped;
    });
    REQUIRE(selected != pairs.end());
    select(fixture, probe, *selected, false, "select-owned");
    REQUIRE(fixture.input.getSelected().size() == 1);
    REQUIRE(fixture.input.getSelected().front()->getNumOwners() > 0);
    const auto hover = fixture.pointer(fixture.input, { selected->x - 0.02f, selected->y + 0.01f }, 0);
    fixture.input.mouseMove(hover);
    probe.record("offset-hover", &hover);
    REQUIRE(EditMenuPresentation::command(EditMenuPresentation::Action::ExtrudeSelected).commandId
            == KeyboardInputHandler::CommandExtrudeSelected);
    commandAndInverse(fixture, probe, KeyboardInputHandler::CommandExtrudeSelected, 'e');
}
