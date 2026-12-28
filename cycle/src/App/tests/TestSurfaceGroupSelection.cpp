#include <algorithm>
#include <array>
#include <set>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Effects/Delay.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Inter/UndoableActions.h>

#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../CycleTour.h"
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
    "CYCLE_SURFACE_GROUP_ORIGINAL_DIR", "CYCLE_SURFACE_GROUP_EVIDENCE_DIR", ".group.json", "SurfaceGroupOriginal"
};

void record(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& name,
            const char* event, const juce::MouseEvent* pointer = nullptr, int warmRestored = -1) {
    const Identities ids(fixture.mesh());
    auto& collider = fixture.input.getCollisionDetector();
    std::vector<int> cubeIds;
    for (auto* cube : collider.*member(SelectedLines {})) {
        cubeIds.push_back(ids.cube(cube));
    }
    std::sort(cubeIds.begin(), cubeIds.end());
    juce::Array<juce::var> selectedCubes;
    for (const int id : cubeIds) {
        selectedCubes.add(id);
    }
    juce::Array<juce::var> origins;
    for (const auto& corner : fixture.input.state.cornersStart) {
        origins.add(point(corner));
    }
    juce::Array<juce::var> actions;
    juce::Array<const juce::UndoableAction*> current;
    fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().getActionsInCurrentTransaction(current);
    for (const auto* action : current) {
        auto* responsive = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(action));
        actions.add(object({ { "description", responsive != nullptr ? responsive->getDescription() : juce::String() },
                { "pending", responsive != nullptr && responsive->isUpdatePending() } }));
    }
    const auto selection = fixture.input.selection;
    const char* rasterizer = fixture.domain == Domain::Time ? "TimeRasterizer"
            : fixture.domain == Domain::Magnitude ? "SpectRasterizer" : "PhaseRasterizer";
    const auto additional = object({ { "cornersStart", origins },
            { "marquee", juce::Array<juce::var> { selection.getX(), selection.getY(), selection.getWidth(), selection.getHeight() } },
            { "didMeshChange", bool(fixture.input.state.flags[PanelState::DidMeshChange]) },
            { "didIncrementalMeshChange", bool(fixture.input.state.flags[PanelState::DidIncrementalMeshChange]) },
            { "firstMove", bool(fixture.input.state.mouseFlags[PanelState::FirstMove]) },
            { "rawLowResCurves", fixture.repo.get<GraphicRasterizer>(rasterizer).getRequest().lowResCurves },
            { "sourceActive", fixture.input.isCurrentMeshActive() },
            { "pendingTransform", (fixture.input.*InputAccess::transform()).isPending() },
            { "colliderSelectedCubes", selectedCubes }, { "colliderComparisonCount", collider.*member(ComparisonCount {}) },
            { "actions", actions }, { "warmCoordinatesRestored", warmRestored } });
    OriginalSurfaceInteractionTrace::evidence(fixture, observer, opposite, name, event, pointer, -1, 0, output, additional);
}

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> position, juce::Point<int> start, int flags) {
    auto* canvas = fixture.surface.getComponent();
    REQUIRE(canvas != nullptr);
    const juce::ModifierKeys keys(flags);
    juce::ModifierKeys::currentModifiers = keys;
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(), keys,
             1.f, 0.f, 0.f, 0.f, 0.f, canvas, canvas, juce::Time(1), start.toFloat(), juce::Time(1), 1, position != start };
}

void configure(Fixture& fixture, bool realtime, int links = 7) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = int(realtime);
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    for (const auto key : { std::pair<int, int>(AppSettings::LinkYellow, 1),
                           { AppSettings::LinkRed, 2 }, { AppSettings::LinkBlue, 4 } }) {
        settings.getGlobalSetting(key.first) = (links & key.second) != 0;
    }
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_GROUP_SETTLED_SOURCE", {}) == "1") {
        fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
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

void click(Fixture& fixture, Observer& observer, const Updates& opposite, Vertex2 location,
           const juce::String& prefix, bool shift) {
    const int keys = shift ? juce::ModifierKeys::shiftModifier : 0;
    const auto hover = fixture.pointer(fixture.input, location, keys);
    fixture.input.mouseMove(hover);
    record(fixture, observer, opposite, prefix + "-hover", "hover", &hover);
    const auto down = fixture.pointer(fixture.input, location, keys | juce::ModifierKeys::rightButtonModifier);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
    record(fixture, observer, opposite, prefix + "-down", "down", &down);
    const auto up = fixture.pointer(fixture.input, location, keys);
    fixture.input.mouseUp(up);
    fixture.settle();
    record(fixture, observer, opposite, prefix + "-up-ui", "ui", &up);
}

void selectGroup(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& prefix) {
    const auto pairs = fixture.input.getInterceptPairs();
    REQUIRE(pairs.size() >= 4);
    REQUIRE(pairs[0].parent == pairs[1].parent);
    REQUIRE(pairs[0].parent != pairs.back().parent);
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 1;
    int index {};
    for (const auto pair : { pairs[0], pairs[1], pairs.back() }) {
        click(fixture, observer, opposite, { pair.x, pair.y }, prefix + "-select" + juce::String(index), index != 0);
        ++index;
    }
    REQUIRE(fixture.input.getSelected().size() == 3);
    REQUIRE(fixture.input.selectionCorners.size() == 4);
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 0;
}

void warmCollider(Fixture& fixture, Observer& observer, const Updates& opposite,
                  const juce::String& prefix, int kind) {
    if (kind == 0) {
        return;
    }
    const auto pair = fixture.input.getInterceptPairs().front();
    const Vertex2 start(pair.x, pair.y);
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 1;
    click(fixture, observer, opposite, start, prefix + "-warm-select", false);
    const auto before = meshValues(fixture);
    if (kind == 1) {
        const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::rightButtonModifier);
        fixture.input.mouseDown(down);
        for (int update = 1; update <= 2; ++update) {
            const auto move = fixture.pointer(fixture.input,
                    { start.x + 0.03f * update, start.y + 0.012f * update }, juce::ModifierKeys::rightButtonModifier);
            fixture.input.mouseDrag(move);
            REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
            fixture.settle();
        }
        const auto up = fixture.pointer(fixture.input, { start.x + 0.06f, start.y + 0.024f }, 0);
        fixture.input.mouseUp(up);
        auto& transform = action(fixture);
        drain(fixture, &transform);
        fixture.repo.get<EditWatcher>("EditWatcher").undo();
        drain(fixture, &transform);
        REQUIRE(meshValues(fixture) == before);
    } else {
        auto& panel = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
        auto* slider = dynamic_cast<juce::Slider*>(panel.getComponent(CycleTour::TargCrvSlider));
        REQUIRE(slider != nullptr);
        REQUIRE(slider->isEnabled());
        const double previous = slider->getValue();
        panel.sliderDragStarted(slider);
        for (const double value : { 0.23, 0.67, previous }) {
            slider->setValue(value, juce::sendNotificationSync);
            fixture.settle();
        }
        panel.sliderDragEnded(slider);
        fixture.settle();
    }
    record(fixture, observer, opposite, prefix + "-warm-ui", "warmup", nullptr, int(meshValues(fixture) == before));
}

juce::Point<int> handle(Fixture& fixture, int edge) {
    const auto& corners = fixture.input.selectionCorners;
    REQUIRE(corners.size() == 4);
    if (edge == PanelState::MoveHandle) {
        return fixture.input.finalSelection.getCentre();
    }
    const auto middle = (corners[std::size_t(edge)] + corners[std::size_t((edge + 1) % 4)]) * 0.5f;
    return { juce::roundToInt(middle.x), juce::roundToInt(middle.y) };
}

void history(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& prefix,
             const std::vector<float>& before, ResponsiveUndoableAction& delay) {
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    const auto authored = meshValues(fixture);
    auto* transform = authored != before ? &action(fixture) : nullptr;
    REQUIRE(action(fixture).getDescription() == (transform != nullptr ? "Transform Vertices" : delay.getDescription()));
    drain(fixture, transform);
    record(fixture, observer, opposite, prefix + "-up-ui", "ui");
    if (transform != nullptr) {
        watch.undo();
        REQUIRE(meshValues(fixture) == before);
        record(fixture, observer, opposite, prefix + "-undo", "undo");
        drain(fixture, transform);
        record(fixture, observer, opposite, prefix + "-undo-ui", "ui");
    }
    watch.undo();
    REQUIRE(meshValues(fixture) == before);
    drain(fixture, &delay);
    record(fixture, observer, opposite, prefix + "-delay-undo-ui", "ui");
    watch.redo();
    drain(fixture, &delay);
    record(fixture, observer, opposite, prefix + "-delay-redo-ui", "ui");
    if (transform != nullptr) {
        watch.redo();
        REQUIRE(meshValues(fixture) == authored);
        record(fixture, observer, opposite, prefix + "-redo", "redo");
        drain(fixture, transform);
        record(fixture, observer, opposite, prefix + "-redo-ui", "ui");
    }
}

}

TEST_CASE("Original surface marquee cumulatively expands shrinks and removes through both selection button settings",
          "[cycle][original-surface-group][marquee]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        for (const bool selectRight : { false, true }) {
            CAPTURE(configuration.name, selectRight);
            Updates opposite;
            Fixture fixture("Cello", configuration.domain, configuration.axis);
            configure(fixture, false);
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = int(selectRight);
            fixture.opposite().Updateable::addListener(&opposite);
            Observer observer(fixture);
            const auto before = meshValues(fixture);
            const auto prefix = juce::String("group-") + configuration.name + "-marquee-right" + juce::String(int(selectRight));
            const juce::Point<int> start(1, 1);
            const int button = selectRight ? juce::ModifierKeys::leftButtonModifier : juce::ModifierKeys::rightButtonModifier;
            const int keys = button | juce::ModifierKeys::shiftModifier;
            record(fixture, observer, opposite, prefix + "-before", "before");
            const auto down = pointer(fixture, start, start, keys);
            fixture.input.mouseDown(down);
            REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
            record(fixture, observer, opposite, prefix + "-down", "down", &down);
            const auto notifications = observer.callbacks.size();
            std::size_t expanded {};
            const std::array<juce::Point<int>, 3> positions {{ { 319, 219 }, { 160, 110 }, { 319, 219 } }};
            for (std::size_t update = 0; update < positions.size(); ++update) {
                const auto move = pointer(fixture, positions[update], start,
                        keys | (update == 2 ? juce::ModifierKeys::commandModifier : 0));
                fixture.input.mouseDrag(move);
                REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
                if (update == 0) {
                    expanded = fixture.input.getSelected().size();
                    REQUIRE(expanded >= 2);
                } else if (update == 1) {
                    REQUIRE(fixture.input.getSelected().size() == expanded);
                } else {
                    REQUIRE(fixture.input.getSelected().empty());
                }
                const auto phase = prefix + "-move" + juce::String(int(update + 1));
                record(fixture, observer, opposite, phase, "drag", &move);
                fixture.settle();
                record(fixture, observer, opposite, phase + "-ui", "ui");
                REQUIRE(observer.callbacks.size() == notifications);
            }
            const auto up = pointer(fixture, positions.back(), start, 0);
            fixture.input.mouseUp(up);
            record(fixture, observer, opposite, prefix + "-up", "up", &up);
            fixture.settle();
            record(fixture, observer, opposite, prefix + "-up-ui", "ui");
            if (configuration.domain == Domain::Time && configuration.axis == Vertex::Time && !selectRight) {
                const auto nonemptyDown = pointer(fixture, start, start, keys);
                fixture.input.mouseDown(nonemptyDown);
                REQUIRE(fixture.input.state.actionState == PanelState::BoxSelecting);
                record(fixture, observer, opposite, prefix + "-nonempty-down", "down", &nonemptyDown);
                const auto nonemptyMove = pointer(fixture, positions.front(), start, keys);
                fixture.input.mouseDrag(nonemptyMove);
                REQUIRE(fixture.input.getSelected().size() >= 2);
                record(fixture, observer, opposite, prefix + "-nonempty-move", "drag", &nonemptyMove);
                fixture.settle();
                record(fixture, observer, opposite, prefix + "-nonempty-move-ui", "ui");
                const auto nonemptyUp = pointer(fixture, positions.front(), start, 0);
                fixture.input.mouseUp(nonemptyUp);
                REQUIRE_FALSE(fixture.input.state.selectedFrame.empty());
                record(fixture, observer, opposite, prefix + "-nonempty-up", "up", &nonemptyUp);
                fixture.settle();
                record(fixture, observer, opposite, prefix + "-nonempty-up-ui", "ui");
            }
            REQUIRE(meshValues(fixture) == before);
            REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
            REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo());
        }
    }
}

TEST_CASE("Original surface five handles preserve ordered aliases pivots collision history and a prior Delay inverse",
          "[cycle][original-surface-group][handles]") {
    struct Route {
        int configuration;
        int edge;
        bool realtime;
        int links;
        bool centred;
        int warm;
        const char* variant;
    };
    const std::array<Route, 9> routes {{
        { 0, 0, false, 7, false, 0, "ordinary" }, { 0, 1, true, 7, false, 0, "ordinary" },
        { 0, 2, false, 7, true, 0, "centred" }, { 0, 3, true, 7, false, 0, "clamped" },
        { 0, 4, true, 7, false, 1, "point-warm" }, { 1, 0, false, 0, true, 0, "centred" },
        { 1, 4, true, 7, false, 0, "net-zero" }, { 2, 4, true, 7, false, 2, "scalar-warm" },
        { 3, 1, false, 7, false, 0, "zero-first" }
    }};
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& route : routes) {
        const auto& configuration = configurations[std::size_t(route.configuration)];
        CAPTURE(configuration.name, route.edge, route.variant);
        Updates opposite;
        Fixture fixture("Cello", configuration.domain, configuration.axis);
        configure(fixture, route.realtime, route.links);
        fixture.opposite().Updateable::addListener(&opposite);
        Observer observer(fixture);
        const auto prefix = juce::String("group-") + configuration.name + "-handle" + juce::String(route.edge) + "-" + route.variant;
        record(fixture, observer, opposite, prefix + "-before", "before");
        warmCollider(fixture, observer, opposite, prefix, route.warm);
        auto& delay = seedDelay(fixture);
        selectGroup(fixture, observer, opposite, prefix);
        const auto before = meshValues(fixture);
        const auto start = handle(fixture, route.edge);
        const int modifier = route.centred ? juce::ModifierKeys::commandModifier : 0;
        const auto hover = pointer(fixture, start, start, modifier);
        fixture.input.mouseMove(hover);
        REQUIRE(fixture.input.state.values[PanelState::HighlitCorner] == route.edge);
        record(fixture, observer, opposite, prefix + "-hover", "hover", &hover);
        const auto down = pointer(fixture, start, start, juce::ModifierKeys::leftButtonModifier | modifier);
        fixture.input.mouseDown(down);
        REQUIRE(fixture.input.state.actionState == PanelState::DraggingCorner);
        record(fixture, observer, opposite, prefix + "-down", "down", &down);
        const auto notifications = observer.callbacks.size();
        for (int update = 1; update <= 2; ++update) {
            const bool zero = (juce::String(route.variant) == "zero-first" && update == 1)
                    || (juce::String(route.variant) == "net-zero" && update == 2);
            const auto position = zero ? start : juce::String(route.variant) == "clamped"
                    ? start.translated(0, 400 * update) : start.translated(12 * update, -8 * update);
            const auto move = pointer(fixture, position, start, juce::ModifierKeys::leftButtonModifier | modifier);
            fixture.input.mouseDrag(move);
            REQUIRE(fixture.input.state.actionState == PanelState::DraggingCorner);
            const auto phase = prefix + "-move" + juce::String(update);
            record(fixture, observer, opposite, phase, "drag", &move);
            fixture.settle();
            record(fixture, observer, opposite, phase + "-ui", "ui");
            REQUIRE(observer.callbacks.size() == notifications);
        }
        const auto up = pointer(fixture, start.translated(70, 30), start, 0);
        fixture.input.mouseUp(up);
        record(fixture, observer, opposite, prefix + "-up", "up", &up);
        history(fixture, observer, opposite, prefix, before, delay);
    }
}
