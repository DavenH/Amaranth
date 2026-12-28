#include <algorithm>
#include <array>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Effects/Delay.h>
#include <Inter/UndoableActions.h>
#include <UI/Widgets/Knob.h>

#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/PlaybackPanel.h"

namespace {

using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Updates;
using OriginalSurfaceInteractionTrace::Observer;
using OriginalSurfaceInteractionTrace::VoiceFlags;
using OriginalSurfaceInteractionTrace::meshValues;
using OriginalSurfaceInteractionTrace::object;

struct PanelAccess : Panel {
    static auto minorX() { return &PanelAccess::vertMinorLines; }
    static auto minorY() { return &PanelAccess::horzMinorLines; }
};

struct Configuration {
    Domain domain;
    int axis;
    const char* name;
};

const std::array<Configuration, 4> configurations {{
    { Domain::Time, Vertex::Time, "wave-time" },
    { Domain::Magnitude, Vertex::Time, "magnitude-time" },
    { Domain::Phase, Vertex::Time, "phase-time" },
    { Domain::Time, Vertex::Red, "wave-red" }
}};

constexpr OriginalSurfaceInteractionTrace::Output dragOutput {
    "CYCLE_SURFACE_DRAG_ORIGINAL_DIR", "CYCLE_SURFACE_DRAG_EVIDENCE_DIR", ".drag.json", "SurfaceDragOriginal"
};

void dragEvidence(Fixture& fixture, Observer& observer, const Updates& oppositeWork, const juce::String& name,
                  const char* event, const juce::MouseEvent* pointer = nullptr) {
    const char* rasterizerName = fixture.domain == Domain::Time ? "TimeRasterizer"
            : fixture.domain == Domain::Magnitude ? "SpectRasterizer" : "PhaseRasterizer";
    auto& settings = fixture.repo.get<Settings>("Settings");
    const auto xLimits = fixture.input.getVertexPhaseLimits(fixture.input.state.currentVertex);
    const auto yLimits = fixture.input.vertexLimits[fixture.input.dims.y];
    const auto additional = object({
            { "didMeshChange", bool(fixture.input.state.flags[PanelState::DidMeshChange]) },
            { "didIncrementalMeshChange", bool(fixture.input.state.flags[PanelState::DidIncrementalMeshChange]) },
            { "firstMove", bool(fixture.input.state.mouseFlags[PanelState::FirstMove]) },
            { "rawLowResCurves", fixture.repo.get<GraphicRasterizer>(rasterizerName).getRequest().lowResCurves },
            { "minorGridCounts", juce::Array<juce::var> { (fixture.surface.*PanelAccess::minorX()).size(),
                    (fixture.surface.*PanelAccess::minorY()).size() } },
            { "sourceActive", fixture.input.isCurrentMeshActive() },
            { "snap", settings.getGlobalSettingValue(AppSettings::SnapMode) },
            { "collisionDetection", settings.getGlobalSettingValue(AppSettings::CollisionDetection) },
            { "xLimits", juce::Array<juce::var> { double(xLimits.getStart()), double(xLimits.getEnd()) } },
            { "yLimits", juce::Array<juce::var> { double(yLimits.getStart()), double(yLimits.getEnd()) } }
    });
    OriginalSurfaceInteractionTrace::evidence(fixture, observer, oppositeWork, name,
            event, pointer, -1, 0, dragOutput, additional);
}

ResponsiveUndoableAction* currentAction(EditWatcher& watch, const juce::String& description) {
    juce::Array<const juce::UndoableAction*> actions;
    watch.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    auto* action = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst()));
    REQUIRE(action != nullptr);
    REQUIRE(action->getDescription() == description);
    return action;
}

ResponsiveUndoableAction* seedDelay(Fixture& fixture) {
    auto& group = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double previous = fixture.repo.get<SynthAudioSource>("SynthAudioSource")
            .getDelay().parameters().commandValue(CycDelay::Feedback);
    group.sliderDragStarted(knob);
    knob->setValue(previous < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
    group.sliderValueChanged(knob);
    group.sliderDragEnded(knob);
    group.handleUpdateNowIfNeeded();
    juce::Array<const juce::UndoableAction*> actions;
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    watch.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    auto* action = const_cast<ResponsiveUndoableAction*>(dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst()));
    REQUIRE(action != nullptr);
    action->handleUpdateNowIfNeeded();
    fixture.settle();
    return action;
}

void settleReplay(Fixture& fixture, ResponsiveUndoableAction& action) {
    REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    action.handleUpdateNowIfNeeded();
    fixture.settle();
}

void configure(Fixture& fixture, bool realtime = false) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = int(realtime);
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        settings.getGlobalSetting(key) = 1;
    }
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_DRAG_SETTLED_SOURCE", {}) == "1") {
        // Resolve the original raw roles once against the already settled
        // SourceMorph/Scratch inputs. Preserve pointer/view and selection state.
        fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
    }
}

Vertex2 endpoint(Fixture& fixture, bool last = false) {
    const auto& pairs = fixture.input.getInterceptPairs();
    REQUIRE_FALSE(pairs.empty());
    const auto& pair = last ? pairs.back() : pairs.front();
    return { pair.x, pair.y };
}

void selectRight(Fixture& fixture, Observer& observer, const Updates& oppositeWork, const juce::String& prefix,
                 Vertex2 point, bool shift = false) {
    const int modifier = shift ? juce::ModifierKeys::shiftModifier : 0;
    const auto hover = fixture.pointer(fixture.input, point, modifier);
    fixture.input.mouseMove(hover);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-hover", "hover", &hover);
    const auto down = fixture.pointer(fixture.input, point, juce::ModifierKeys::rightButtonModifier | modifier);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
    const auto up = fixture.pointer(fixture.input, point, modifier);
    fixture.input.mouseUp(up);
    fixture.settle();
    dragEvidence(fixture, observer, oppositeWork, prefix + "-up-ui", "ui", &up);
}

void finishAndReplay(Fixture& fixture, Observer& observer, const Updates& oppositeWork, const juce::String& prefix,
                     Vertex2 point, const std::vector<float>& before) {
    auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
    const auto up = fixture.pointer(fixture.input, point, 0);
    fixture.input.mouseUp(up);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-up", "up", &up);
    fixture.settle();
    dragEvidence(fixture, observer, oppositeWork, prefix + "-up-ui", "ui");
    const auto authored = meshValues(fixture);
    if (authored == before) {
        REQUIRE_FALSE(watch.getUndoManager().canUndo());
        return;
    }
    auto* transform = currentAction(watch, "Transform Vertices");
    watch.undo();
    REQUIRE(meshValues(fixture) == before);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-undo", "undo");
    settleReplay(fixture, *transform);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-undo-ui", "ui");
    watch.redo();
    REQUIRE(meshValues(fixture) == authored);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-redo", "redo");
    settleReplay(fixture, *transform);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-redo-ui", "ui");
}

}

TEST_CASE("Original 3D point drag preserves two held updates completion and a separate prior inverse",
          "[cycle][original-surface-drag][point-drag]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        for (const bool realtime : { false, true }) {
            CAPTURE(configuration.name, realtime);
            Updates oppositeWork;
            Fixture fixture("Cello", configuration.domain, configuration.axis);
            configure(fixture, realtime);
            auto* delay = seedDelay(fixture);
            fixture.opposite().Updateable::addListener(&oppositeWork);
            Observer observer(fixture);
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            REQUIRE_FALSE(fixture.input.getInterceptPairs().empty());
            const auto first = fixture.input.getInterceptPairs().front();
            const Vertex2 start(first.x, first.y);
            const auto before = meshValues(fixture);
            const auto prefix = juce::String(configuration.name) + "-plain-rt" + juce::String(int(realtime));
            dragEvidence(fixture, observer, oppositeWork, prefix + "-before", "before");
            const auto hover = fixture.pointer(fixture.input, start, 0);
            fixture.input.mouseMove(hover);
            REQUIRE(fixture.input.state.currentVertex != nullptr);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-hover", "hover", &hover);
            const int left = juce::ModifierKeys::leftButtonModifier;
            const auto down = fixture.pointer(fixture.input, start, left);
            fixture.input.mouseDown(down);
            REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
            fixture.settle();
            dragEvidence(fixture, observer, oppositeWork, prefix + "-down-ui", "ui");
            auto previous = before;
            for (int update = 1; update <= 2; ++update) {
                const Vertex2 position(start.x + 0.03f * update, start.y + 0.012f * update);
                const auto move = fixture.pointer(fixture.input, position, left);
                fixture.input.mouseDrag(move);
                REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
                const auto current = meshValues(fixture);
                REQUIRE(current != previous);
                previous = current;
                const auto name = prefix + "-move" + juce::String(update);
                dragEvidence(fixture, observer, oppositeWork, name, "drag", &move);
                fixture.settle();
                dragEvidence(fixture, observer, oppositeWork, name + "-ui", "ui");
            }
            const auto up = fixture.pointer(fixture.input, { start.x + 0.06f, start.y + 0.024f }, 0);
            fixture.input.mouseUp(up);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-up", "up", &up);
            auto* transform = currentAction(watch, "Transform Vertices");
            fixture.settle();
            transform->handleUpdateNowIfNeeded();
            fixture.settle();
            dragEvidence(fixture, observer, oppositeWork, prefix + "-up-ui", "ui");
            const auto authored = meshValues(fixture);
            REQUIRE(authored != before);

            watch.undo();
            REQUIRE(meshValues(fixture) == before);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-undo", "undo");
            settleReplay(fixture, *transform);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-undo-ui", "ui");
            watch.undo();
            REQUIRE(meshValues(fixture) == before);
            settleReplay(fixture, *delay);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-delay-undo-ui", "ui");
            watch.redo();
            REQUIRE(meshValues(fixture) == before);
            settleReplay(fixture, *delay);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-delay-redo-ui", "ui");
            watch.redo();
            REQUIRE(meshValues(fixture) == authored);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-redo", "redo");
            settleReplay(fixture, *transform);
            dragEvidence(fixture, observer, oppositeWork, prefix + "-redo-ui", "ui");
        }
    }
}

TEST_CASE("Original 3D drag keeps the cached moving frames when its trailing current is already selected",
          "[cycle][original-surface-drag][trailing-current]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    Updates oppositeWork;
    Fixture fixture("Cello", Domain::Time, Vertex::Time);
    configure(fixture);
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 1;
    fixture.opposite().Updateable::addListener(&oppositeWork);
    Observer observer(fixture);
    const auto first = endpoint(fixture);
    const auto last = endpoint(fixture, true);
    const juce::String prefix("wave-time-trailing-selected");
    dragEvidence(fixture, observer, oppositeWork, prefix + "-before", "before");
    selectRight(fixture, observer, oppositeWork, prefix + "-first", first);
    auto* cached = fixture.input.state.currentVertex;
    REQUIRE(cached != nullptr);
    selectRight(fixture, observer, oppositeWork, prefix + "-last", last, true);
    auto* trailing = fixture.input.state.currentVertex;
    REQUIRE(trailing != nullptr);
    REQUIRE(trailing != cached);
    REQUIRE(fixture.input.getSelected().size() == 2);

    const auto hover = fixture.pointer(fixture.input, first, 0);
    fixture.input.mouseMove(hover);
    REQUIRE(fixture.input.state.currentVertex == cached);
    dragEvidence(fixture, observer, oppositeWork, prefix + "-hover-cached", "hover", &hover);
    const auto down = fixture.pointer(fixture.input, last, juce::ModifierKeys::rightButtonModifier);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
    REQUIRE(fixture.input.state.currentVertex == trailing);
    REQUIRE_FALSE(fixture.input.state.singleXY.empty());
    REQUIRE(std::any_of(fixture.input.state.singleXY.begin(), fixture.input.state.singleXY.end(),
            [cached](const VertexFrame& frame) { return frame.vert == cached; }));
    REQUIRE(std::none_of(fixture.input.state.singleXY.begin(), fixture.input.state.singleXY.end(),
            [trailing](const VertexFrame& frame) { return frame.vert == trailing; }));
    const auto retained = fixture.input.state.singleXY;
    dragEvidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
    fixture.settle();
    dragEvidence(fixture, observer, oppositeWork, prefix + "-down-ui", "ui");
    const auto before = meshValues(fixture);
    for (int update = 1; update <= 2; ++update) {
        const Vertex2 position(last.x - 0.02f * update, last.y + 0.012f * update);
        const auto move = fixture.pointer(fixture.input, position, juce::ModifierKeys::rightButtonModifier);
        fixture.input.mouseDrag(move);
        REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
        REQUIRE(fixture.input.state.currentVertex == trailing);
        REQUIRE(fixture.input.state.singleXY.size() == retained.size());
        for (std::size_t index = 0; index < retained.size(); ++index) {
            REQUIRE(fixture.input.state.singleXY[index].vert == retained[index].vert);
        }
        const auto phase = prefix + "-move" + juce::String(update);
        dragEvidence(fixture, observer, oppositeWork, phase, "drag", &move);
        fixture.settle();
        dragEvidence(fixture, observer, oppositeWork, phase + "-ui", "ui");
    }
    finishAndReplay(fixture, observer, oppositeWork, prefix, { last.x - 0.04f, last.y + 0.024f }, before);
}

TEST_CASE("Original 3D held modifiers snap and large boundary moves retain literal source outcomes",
          "[cycle][original-surface-drag][limits]") {
    struct Route {
        const char* name;
        int modifier;
        bool snap;
        bool large;
        bool zeroFirst {};
    };
    const int command = juce::ModifierKeys::commandModifier;
    const int shift = juce::ModifierKeys::shiftModifier;
    const std::array<Route, 5> routes {{
        { "command-over-shift", command | shift, false, false },
        { "shift-lock", shift, false, false },
        { "snap", 0, true, false },
        { "clamp-wrap", 0, false, true },
        { "zero-first", 0, false, false, true }
    }};
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& route : routes) {
        CAPTURE(route.name);
        Updates oppositeWork;
        Fixture fixture("Cello", Domain::Time, Vertex::Time);
        configure(fixture);
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SnapMode) = int(route.snap);
        fixture.opposite().Updateable::addListener(&oppositeWork);
        Observer observer(fixture);
        const auto start = endpoint(fixture);
        const auto before = meshValues(fixture);
        const auto prefix = juce::String("wave-time-") + route.name;
        dragEvidence(fixture, observer, oppositeWork, prefix + "-before", "before");
        const auto hover = fixture.pointer(fixture.input, start, 0);
        fixture.input.mouseMove(hover);
        dragEvidence(fixture, observer, oppositeWork, prefix + "-hover", "hover", &hover);
        const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::leftButtonModifier);
        fixture.input.mouseDown(down);
        REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
        dragEvidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
        const std::array<Vertex2, 2> positions = route.zeroFirst
                ? std::array<Vertex2, 2> {{ start, { start.x + 0.06f, start.y + 0.024f } }}
                : route.large
                ? std::array<Vertex2, 2> {{ { 1.3f, start.y + 1.2f }, { -0.3f, start.y + 1.4f } }}
                : std::array<Vertex2, 2> {{ { start.x + 0.03f, start.y + 0.012f },
                        { start.x + 0.06f, start.y + 0.024f } }};
        for (std::size_t update = 0; update < positions.size(); ++update) {
            const auto move = fixture.pointer(fixture.input, positions[update],
                    juce::ModifierKeys::leftButtonModifier | route.modifier);
            fixture.input.mouseDrag(move);
            REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
            const auto phase = prefix + "-move" + juce::String(int(update + 1));
            dragEvidence(fixture, observer, oppositeWork, phase, "drag", &move);
            fixture.settle();
            dragEvidence(fixture, observer, oppositeWork, phase + "-ui", "ui");
        }
        finishAndReplay(fixture, observer, oppositeWork, prefix, positions.back(), before);
    }
}

TEST_CASE("Original inactive 3D drag prepares locally and physical up refreshes actual voice enablement",
          "[cycle][original-surface-drag][inactive-release]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        CAPTURE(configuration.name);
        Updates oppositeWork;
        Fixture fixture("Cello", configuration.domain, configuration.axis);
        configure(fixture, true);
        fixture.opposite().Updateable::addListener(&oppositeWork);
        Observer observer(fixture);
        auto& source = fixture.repo.get<SynthAudioSource>("SynthAudioSource");
        auto& layers = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState");
        source.enablementChanged();
        REQUIRE(layers.availability().time);
        REQUIRE(source.synth.getNumVoices() > 0);
        const auto* voice = dynamic_cast<const SynthesizerVoice*>(source.synth.getVoice(0));
        REQUIRE(voice != nullptr);
        REQUIRE((voice->*member(VoiceFlags {})).haveTime);
        layers.setActive(fixture.input.layerType, 0, false);
        REQUIRE_FALSE(fixture.input.isCurrentMeshActive());
        const auto start = endpoint(fixture);
        const auto prefix = juce::String(configuration.name) + "-inactive-release";
        dragEvidence(fixture, observer, oppositeWork, prefix + "-before", "before");
        const auto hover = fixture.pointer(fixture.input, start, 0);
        fixture.input.mouseMove(hover);
        const auto down = fixture.pointer(fixture.input, start, juce::ModifierKeys::leftButtonModifier);
        fixture.input.mouseDown(down);
        REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
        dragEvidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
        auto previous = meshValues(fixture);
        for (int update = 1; update <= 2; ++update) {
            const auto move = fixture.pointer(fixture.input,
                    { start.x + 0.03f * update, start.y + 0.012f * update }, juce::ModifierKeys::leftButtonModifier);
            fixture.input.mouseDrag(move);
            REQUIRE(fixture.input.state.actionState == PanelState::DraggingVertex);
            const auto current = meshValues(fixture);
            REQUIRE(current != previous);
            previous = current;
            const auto phase = prefix + "-move" + juce::String(update);
            dragEvidence(fixture, observer, oppositeWork, phase, "drag", &move);
            fixture.settle();
            dragEvidence(fixture, observer, oppositeWork, phase + "-ui", "ui");
        }
        for (int index = 0; index < layers.layerCount(LayerGroups::GroupTime); ++index) {
            layers.setActive(LayerGroups::GroupTime, index, false);
        }
        REQUIRE_FALSE(layers.availability().time);
        REQUIRE((voice->*member(VoiceFlags {})).haveTime);
        dragEvidence(fixture, observer, oppositeWork, prefix + "-armed", "enablementArmed");
        const auto authored = meshValues(fixture);
        const auto up = fixture.pointer(fixture.input, { 0.83f, 1.7f }, 0);
        fixture.input.mouseUp(up);
        REQUIRE(meshValues(fixture) == authored);
        REQUIRE_FALSE((voice->*member(VoiceFlags {})).haveTime);
        dragEvidence(fixture, observer, oppositeWork, prefix + "-up", "up", &up);
        auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
        auto* transform = currentAction(watch, "Transform Vertices");
        fixture.settle();
        transform->handleUpdateNowIfNeeded();
        fixture.settle();
        dragEvidence(fixture, observer, oppositeWork, prefix + "-up-ui", "ui");
    }
}
