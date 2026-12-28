#include <array>
#include <cmath>
#include <optional>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Effects/Delay.h>
#include <Inter/UndoableActions.h>

#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/PlaybackPanel.h"

namespace {

using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;
using OriginalSurfaceInteractionTrace::Observer;
using OriginalSurfaceInteractionTrace::meshValues;
using OriginalSurfaceInteractionTrace::object;
using OriginalSurfaceInteractionTrace::point;

struct InputAccess : Interactor {
    static auto transform() { return &InputAccess::vertexTransformUndoer; }
};

struct Configuration {
    Domain domain;
    int axis;
    const char* name;
};

const std::array<Configuration, 4> configurations {{
    { Domain::Time, Vertex::Time, "wave-time" }, { Domain::Time, Vertex::Red, "wave-red" },
    { Domain::Magnitude, Vertex::Time, "magnitude-time" }, { Domain::Phase, Vertex::Time, "phase-time" }
}};

constexpr OriginalSurfaceInteractionTrace::Output output {
    "CYCLE_SURFACE_CONNECTED_ORIGINAL_DIR", "CYCLE_SURFACE_CONNECTED_EVIDENCE_DIR",
    ".connected.json", "SurfaceConnectedOriginal"
};

void record(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& name,
            const char* event, const juce::MouseEvent* pointer = nullptr,
            const juce::var& construction = {}) {
    const Identities ids(fixture.mesh());
    juce::Array<juce::var> origins;
    for (const auto corner : fixture.input.state.cornersStart) {
        origins.add(point(corner));
    }
    juce::Array<juce::var> neighbours;
    auto append = [&](Vertex* vertex) {
        if (vertex == nullptr) {
            return;
        }
        juce::Array<juce::var> owners;
        for (auto* cube : vertex->owners) {
            owners.add(object({ { "cube", ids.cube(cube) },
                    { "other", ids.vertex(cube == nullptr ? nullptr
                            : cube->getOtherVertexAlong(fixture.input.dims.x, vertex)) } }));
        }
        neighbours.add(object({ { "vertex", ids.vertex(vertex) }, { "owners", owners } }));
    };
    append(fixture.input.state.currentVertex);
    for (auto* vertex : fixture.input.getSelected()) {
        append(vertex);
    }
    const auto box = fixture.input.selection;
    const auto additional = object({ { "cornersStart", origins },
            { "marquee", juce::Array<juce::var> { box.getX(), box.getY(), box.getWidth(), box.getHeight() } },
            { "didMeshChange", bool(fixture.input.state.flags[PanelState::DidMeshChange]) },
            { "didIncrementalMeshChange", bool(fixture.input.state.flags[PanelState::DidIncrementalMeshChange]) },
            { "firstMove", bool(fixture.input.state.mouseFlags[PanelState::FirstMove]) },
            { "pendingTransform", (fixture.input.*InputAccess::transform()).isPending() },
            { "primaryNeighbours", neighbours }, { "construction", construction } });
    OriginalSurfaceInteractionTrace::evidence(fixture, observer, opposite, name, event,
            pointer, -1, 0, output, additional);
}

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> position, juce::Point<int> start, int flags) {
    auto* canvas = fixture.surface.getComponent();
    REQUIRE(canvas != nullptr);
    const juce::ModifierKeys keys(flags);
    juce::ModifierKeys::currentModifiers = keys;
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), keys,
             1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), start.toFloat(), juce::Time(1), 1, position != start };
}

void configure(Fixture& fixture) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        settings.getGlobalSetting(key) = 1;
    }
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_CONNECTED_SETTLED_SOURCE", {}) == "1") {
        fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
    }
}

void recordConstructedMesh(Fixture& fixture) {
    const auto text = juce::JSON::toString(fixture.mesh().writeJSON());
    const juce::String name("connected-wave-time-loop.mesh.json");
    const auto original = juce::SystemStats::getEnvironmentVariable(output.originalEnvironment, {});
    if (original.isNotEmpty()) {
        const auto file = juce::File(original).getChildFile(name);
        REQUIRE(file.existsAsFile());
        REQUIRE(file.loadFileAsString() == text);
    }
    const auto destination = juce::SystemStats::getEnvironmentVariable(output.evidenceEnvironment, {});
    if (destination.isNotEmpty()) {
        const juce::File directory(destination);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithText(text));
    }
}

void canonicalLoop(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& prefix) {
    // Explicit legal test topology, not a successful original Connect command.
    // C1's unchanged pointer/traversal path supplies every expected selection.
    const std::array<Vertex2, 6> positions {{
        { 0.2f, 0.6f }, { 0.5f, 0.75f }, { 0.8f, 0.6f },
        { 0.5f, 0.45f }, { 0.1f, 0.8f }, { 0.05f, 0.9f }
    }};
    const std::array<std::pair<int, int>, 6> edges {{
        { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 0 }, { 0, 4 }, { 4, 5 }
    }};
    std::array<std::array<Vertex*, 4>, 6> faces {};
    for (std::size_t node = 0; node < faces.size(); ++node) {
        for (std::size_t corner = 0; corner < faces[node].size(); ++corner) {
            auto* vertex = new Vertex(positions[node].y, 0.5f);
            vertex->values[Vertex::Time] = positions[node].x;
            vertex->values[Vertex::Red] = float(corner / 2);
            vertex->values[Vertex::Blue] = float(corner % 2);
            vertex->values[Vertex::Curve] = 0.375f;
            fixture.mesh().addVertex(vertex);
            faces[node][corner] = vertex;
        }
    }
    for (const auto edge : edges) {
        auto* cube = new VertCube();
        const bool forward = positions[std::size_t(edge.first)].x < positions[std::size_t(edge.second)].x;
        const auto& low = faces[std::size_t(forward ? edge.first : edge.second)];
        const auto& high = faces[std::size_t(forward ? edge.second : edge.first)];
        for (std::size_t corner = 0; corner < 4; ++corner) {
            REQUIRE(cube->setVertex(low[corner], int(corner)));
            REQUIRE(cube->setVertex(high[corner], int(corner) + 4));
        }
        fixture.mesh().addCube(cube);
    }
    fixture.mesh().validate();
    fixture.repo.get<Updater>("Updater").update(UpdateSources::SourceMorph, Update);
    fixture.input.performUpdate(Update);
    fixture.settle();
    record(fixture, observer, opposite, prefix + "-canonical-setup", "canonicalSetup", nullptr,
            object({ { "kind", "canonical-mesh-test-topology" }, { "seed", point(positions[0]) } }));
    recordConstructedMesh(fixture);
}

auto hooks(const Fixture& fixture) {
    std::array<std::array<std::uint64_t, 3>, 7> result;
    for (std::size_t index = 0; index < result.size(); ++index) {
        result[index] = { fixture.work[index].updates, fixture.work[index].reductions, fixture.work[index].restores };
    }
    return result;
}

void requireFrames(const std::vector<VertexFrame>& actual, const std::vector<VertexFrame>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        REQUIRE(actual[index].vert == expected[index].vert);
        REQUIRE(actual[index].origin == expected[index].origin);
        REQUIRE(actual[index].lastValid == expected[index].lastValid);
    }
}

void requirePivots(const std::vector<Vertex2>& actual, const std::vector<Vertex2>& expected) {
    REQUIRE(actual.size() == expected.size());
    for (std::size_t index = 0; index < actual.size(); ++index) {
        for (const auto values : { std::pair<float, float>(actual[index].x, expected[index].x),
                                   std::pair<float, float>(actual[index].y, expected[index].y) }) {
            if (std::isnan(values.second)) {
                REQUIRE(std::isnan(values.first));
            } else {
                REQUIRE(values.first == values.second);
            }
        }
    }
}

ResponsiveUndoableAction& action(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> current;
    fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().getActionsInCurrentTransaction(current);
    REQUIRE(current.size() == 1);
    const auto* result = dynamic_cast<const ResponsiveUndoableAction*>(current.getFirst());
    REQUIRE(result != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(result);
}

void drain(Fixture& fixture, ResponsiveUndoableAction* pending = nullptr) {
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    fixture.settle();
    if (pending != nullptr) {
        pending->handleUpdateNowIfNeeded();
        fixture.settle();
    }
}

ResponsiveUndoableAction& seedDelay(Fixture& fixture) {
    auto& controls = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = controls.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const auto previous = fixture.repo.get<SynthAudioSource>("SynthAudioSource")
            .getDelay().parameters().commandValue(CycDelay::Feedback);
    controls.sliderDragStarted(knob);
    knob->setValue(previous < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    controls.sliderValueChanged(knob);
    controls.sliderDragEnded(knob);
    controls.handleUpdateNowIfNeeded();
    auto& recorded = action(fixture);
    drain(fixture, &recorded);
    return recorded;
}

void selectGroup(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& prefix) {
    const auto pairs = fixture.input.getInterceptPairs();
    REQUIRE(pairs.size() >= 4);
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 1;
    int index {};
    for (const auto pair : { pairs[0], pairs[1], pairs.back() }) {
        const int keys = index == 0 ? 0 : juce::ModifierKeys::shiftModifier;
        const Vertex2 location(pair.x, pair.y);
        fixture.input.mouseMove(fixture.pointer(fixture.input, location, keys));
        const auto down = fixture.pointer(fixture.input, location, keys | juce::ModifierKeys::rightButtonModifier);
        fixture.input.mouseDown(down);
        REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
        record(fixture, observer, opposite, prefix + "-select" + juce::String(index) + "-down", "down", &down);
        const auto up = fixture.pointer(fixture.input, location, keys);
        fixture.input.mouseUp(up);
        fixture.settle();
        record(fixture, observer, opposite, prefix + "-select" + juce::String(index++) + "-up-ui", "ui", &up);
    }
    REQUIRE(fixture.input.getSelected().size() == 3);
    REQUIRE(fixture.input.selectionCorners.size() == 4);
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 0;
}

juce::Point<int> connectedDown(Fixture& fixture, Observer& observer, const Updates& opposite,
                               const juce::String& prefix, bool cached, bool staleBox = false,
                               std::optional<Vertex2> cachedPosition = {}) {
    const auto pairs = fixture.input.getInterceptPairs();
    REQUIRE(pairs.size() >= 2);
    if (cached) {
        const auto position = cachedPosition.value_or(Vertex2(pairs.front().x, pairs.front().y));
        const auto hover = fixture.pointer(fixture.input, position, 0);
        fixture.input.mouseMove(hover);
        REQUIRE(fixture.input.state.currentVertex != nullptr);
        record(fixture, observer, opposite, prefix + "-hover", "hover", &hover);
    } else {
        REQUIRE(fixture.input.state.currentVertex == nullptr);
    }
    auto* cachedVertex = fixture.input.state.currentVertex;
    const auto location = staleBox ? juce::Point<int>(2, 2)
            : fixture.pointer(fixture.input, { pairs.back().x, pairs.back().y }, 0).getPosition();
    REQUIRE_FALSE(fixture.input.finalSelection.contains(location));
    const auto down = pointer(fixture, location, location,
            juce::ModifierKeys::commandModifier | juce::ModifierKeys::rightButtonModifier);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::SelectingConnected);
    if (cachedVertex == nullptr) {
        REQUIRE(fixture.input.getSelected().empty());
    } else {
        REQUIRE_FALSE(fixture.input.getSelected().empty());
        REQUIRE(fixture.input.getSelected().front() == cachedVertex);
    }
    record(fixture, observer, opposite, prefix + "-down", "down", &down);
    fixture.settle();
    record(fixture, observer, opposite, prefix + "-down-ui", "ui");
    return location;
}

void idleFinish(Fixture& fixture, Observer& observer, const Updates& opposite,
                 const juce::String& prefix, juce::Point<int> start) {
    const auto frames = fixture.input.state.selectedFrame;
    const auto corners = fixture.input.selectionCorners;
    const auto origins = fixture.input.state.cornersStart;
    const auto pivots = fixture.input.state.pivots;
    const auto box = fixture.input.finalSelection;
    for (int update = 0; update < 2; ++update) {
        const auto move = pointer(fixture, start.translated(6 * update, -3 * update), start,
                juce::ModifierKeys::rightButtonModifier);
        fixture.input.mouseDrag(move);
        REQUIRE(fixture.input.state.actionState == PanelState::SelectingConnected);
        record(fixture, observer, opposite, prefix + "-move" + juce::String(update), "drag", &move);
        fixture.settle();
        record(fixture, observer, opposite, prefix + "-move" + juce::String(update) + "-ui", "ui");
    }
    const auto callbacks = observer.callbacks.size();
    const auto up = pointer(fixture, { 2, 2 }, start, 0);
    fixture.input.mouseUp(up);
    REQUIRE(observer.callbacks.size() == callbacks);
    requireFrames(fixture.input.state.selectedFrame, frames);
    REQUIRE(fixture.input.selectionCorners == corners);
    REQUIRE(fixture.input.state.cornersStart == origins);
    requirePivots(fixture.input.state.pivots, pivots);
    REQUIRE(fixture.input.finalSelection == box);
    record(fixture, observer, opposite, prefix + "-up", "up", &up);
    fixture.settle();
    record(fixture, observer, opposite, prefix + "-up-ui", "ui");
}

}

TEST_CASE("Original connected selection uses cached primary-pole ownership and retains its release box",
          "[cycle][original-surface-connected][selection]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        for (const bool cached : { false, true }) {
            CAPTURE(configuration.name, cached);
            Updates opposite;
            Fixture fixture("Cello", configuration.domain, configuration.axis);
            configure(fixture);
            fixture.opposite().Updateable::addListener(&opposite);
            Observer observer(fixture);
            const auto prefix = juce::String("connected-") + configuration.name + (cached ? "-cached" : "-null");
            record(fixture, observer, opposite, prefix + "-before", "before");
            const auto before = meshValues(fixture);
            const auto work = hooks(fixture);
            const auto raw = fixture.input.rasterizerSnapshot();
            const auto start = connectedDown(fixture, observer, opposite, prefix, cached);
            REQUIRE(fixture.input.selectionCorners.empty());
            idleFinish(fixture, observer, opposite, prefix, start);
            REQUIRE(meshValues(fixture) == before);
            REQUIRE(hooks(fixture) == work);
            const auto after = fixture.input.rasterizerSnapshot();
            REQUIRE(&raw.intercepts() == &after.intercepts());
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            REQUIRE_FALSE(watch.getHaveEdited());
            REQUIRE_FALSE(watch.getUndoManager().canUndo());
        }
    }
    Updates opposite;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    configure(fixture);
    fixture.opposite().Updateable::addListener(&opposite);
    Observer observer(fixture);
    const juce::String prefix("connected-wave-time-stale-box");
    selectGroup(fixture, observer, opposite, prefix);
    const auto corners = fixture.input.selectionCorners;
    const auto box = fixture.input.finalSelection;
    const auto start = connectedDown(fixture, observer, opposite, prefix, true, true);
    REQUIRE(fixture.input.selectionCorners == corners);
    REQUIRE(fixture.input.finalSelection == box);
    idleFinish(fixture, observer, opposite, prefix, start);
    REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
}

TEST_CASE("Original connected traversal on canonical loop topology and alternate right continuation preserve history",
          "[cycle][original-surface-connected][loop][history]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool loop : { false, true }) {
        CAPTURE(loop);
        Updates opposite;
        Fixture fixture("Cello", Domain::Time, Vertex::Time);
        configure(fixture);
        fixture.opposite().Updateable::addListener(&opposite);
        Observer observer(fixture);
        const auto prefix = juce::String("connected-wave-time-") + (loop ? "loop" : "held-right");
        if (loop) {
            canonicalLoop(fixture, observer, opposite, prefix);
            // Native comparison loads the exact canonical setup through the
            // mature Mesh codec. It does not claim a ported Connect workflow.
            fixture.repo.get<EditWatcher>("EditWatcher").reset();
            observer.callbacks.clear();
            observer.previous = fixture.input.rasterizerSnapshot();
            for (auto* work : { &fixture.work[0], &fixture.work[1], &fixture.work[2], &fixture.work[3],
                                &fixture.work[4], &fixture.work[5], &fixture.work[6], &opposite }) {
                work->updates = 0;
                work->reductions = 0;
                work->restores = 0;
            }
            MeshOperationDiagnostics::reset();
        }
        auto& delay = seedDelay(fixture);
        const auto before = meshValues(fixture);
        const auto work = hooks(fixture);
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = int(!loop);
        record(fixture, observer, opposite, prefix + "-before", "before");
        const auto start = connectedDown(fixture, observer, opposite, prefix, true, false,
                loop ? std::optional<Vertex2>(Vertex2(0.2f, 0.6f)) : std::nullopt);
        if (loop) {
            REQUIRE(fixture.input.getSelected().size() >= 4);
            idleFinish(fixture, observer, opposite, prefix, start);
            REQUIRE(meshValues(fixture) == before);
            REQUIRE(hooks(fixture) == work);
            REQUIRE(&action(fixture) == &delay);
        } else {
            auto previous = before;
            for (int update = 0; update <= 2; ++update) {
                const auto move = pointer(fixture, start.translated(7 * update, -3 * update), start,
                        juce::ModifierKeys::rightButtonModifier);
                fixture.input.mouseDrag(move);
                REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
                if (update > 0) {
                    REQUIRE(meshValues(fixture) != previous);
                }
                previous = meshValues(fixture);
                record(fixture, observer, opposite, prefix + "-move" + juce::String(update), "drag", &move);
                fixture.settle();
                record(fixture, observer, opposite, prefix + "-move" + juce::String(update) + "-ui", "ui");
            }
            const auto up = pointer(fixture, { 2, 2 }, start, 0);
            fixture.input.mouseUp(up);
            record(fixture, observer, opposite, prefix + "-up", "up", &up);
            auto& transform = action(fixture);
            REQUIRE(transform.getDescription() == "Transform Vertices");
            drain(fixture, &transform);
            record(fixture, observer, opposite, prefix + "-up-ui", "ui");
            const auto authored = meshValues(fixture);
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            watch.undo();
            drain(fixture, &transform);
            REQUIRE(meshValues(fixture) == before);
            record(fixture, observer, opposite, prefix + "-undo-ui", "ui");
            watch.undo();
            drain(fixture, &delay);
            record(fixture, observer, opposite, prefix + "-delay-undo-ui", "ui");
            watch.redo();
            drain(fixture, &delay);
            record(fixture, observer, opposite, prefix + "-delay-redo-ui", "ui");
            watch.redo();
            drain(fixture, &transform);
            REQUIRE(meshValues(fixture) == authored);
            record(fixture, observer, opposite, prefix + "-redo-ui", "ui");
        }
    }
}
