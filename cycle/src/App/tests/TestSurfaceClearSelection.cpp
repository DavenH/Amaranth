#include <array>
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
using OriginalSurfaceAuthoring::Updates;
using OriginalSurfaceInteractionTrace::Observer;
using OriginalSurfaceInteractionTrace::VoiceFlags;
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
    "CYCLE_SURFACE_CLEAR_ORIGINAL_DIR", "CYCLE_SURFACE_CLEAR_EVIDENCE_DIR", ".clear.json", "SurfaceClearOriginal"
};

void record(Fixture& fixture, Observer& observer, const Updates& opposite, const juce::String& name,
            const char* event, const juce::MouseEvent* pointer = nullptr, const juce::MouseEvent* oppositePointer = nullptr) {
    juce::Array<juce::var> origins;
    for (const auto corner : fixture.input.state.cornersStart) {
        origins.add(point(corner));
    }
    const auto box = fixture.input.selection;
    juce::var oppositeInput;
    if (oppositePointer != nullptr) {
        auto& other = fixture.opposite();
        const auto bounds = other.panel->getViewportBounds();
        const auto zoom = other.panel->getZoomPanel()->rect;
        oppositeInput = object({ { "pixel", point({ float(oppositePointer->x), float(oppositePointer->y) }) },
                { "startPixel", point({ oppositePointer->mouseDownPosition.x, oppositePointer->mouseDownPosition.y }) },
                { "buttons", oppositePointer->mods.getRawFlags() },
                { "viewport", juce::Array<juce::var> { bounds.width, bounds.height, bounds.paddingLeft,
                        bounds.paddingRight, bounds.verticalPadding } },
                { "zoom", juce::Array<juce::var> { double(zoom.x), double(zoom.y), double(zoom.w), double(zoom.h) } },
                { "dimensions", juce::Array<juce::var> { other.dims.x, other.dims.y } } });
    }
    const auto additional = object({ { "cornersStart", origins },
            { "marquee", juce::Array<juce::var> { box.getX(), box.getY(), box.getWidth(), box.getHeight() } },
            { "didMeshChange", bool(fixture.input.state.flags[PanelState::DidMeshChange]) },
            { "didIncrementalMeshChange", bool(fixture.input.state.flags[PanelState::DidIncrementalMeshChange]) },
            { "firstMove", bool(fixture.input.state.mouseFlags[PanelState::FirstMove]) },
            { "pendingTransform", (fixture.input.*InputAccess::transform()).isPending() },
            { "oppositeInput", oppositeInput } });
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

void configure(Fixture& fixture) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::SnapMode) = 0;
    settings.getGlobalSetting(AppSettings::CollisionDetection) = 1;
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = 1;
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        settings.getGlobalSetting(key) = 1;
    }
    if (juce::SystemStats::getEnvironmentVariable("CYCLE_SURFACE_CLEAR_SETTLED_SOURCE", {}) == "1") {
        fixture.repo.get<PlaybackPanel>("PlaybackPanel").doPostCallback();
    }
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

juce::Point<int> clearDown(Fixture& fixture, Observer& observer, const Updates& opposite,
                           const juce::String& prefix, bool selectRight, bool command) {
    fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = int(selectRight);
    const auto start = fixture.input.finalSelection.getCentre();
    const int modifier = command ? juce::ModifierKeys::commandModifier : 0;
    const auto hover = pointer(fixture, start, start, modifier);
    fixture.input.mouseMove(hover);
    record(fixture, observer, opposite, prefix + "-hover", "hover", &hover);
    const auto down = pointer(fixture, start, start, juce::ModifierKeys::rightButtonModifier | modifier);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::Idle);
    REQUIRE(fixture.input.getSelected().empty());
    REQUIRE(fixture.input.state.selectedFrame.empty());
    REQUIRE(fixture.input.selectionCorners.empty());
    REQUIRE(fixture.input.state.values[PanelState::HighlitCorner] == -1);
    REQUIRE_FALSE(fixture.input.state.singleAll.empty());
    REQUIRE(fixture.input.state.cornersStart.size() == 4);
    record(fixture, observer, opposite, prefix + "-down", "down", &down);
    fixture.settle();
    record(fixture, observer, opposite, prefix + "-down-ui", "ui");
    return start;
}

}

TEST_CASE("Original surface right clear keeps down frames and Idle release even after foreign selection",
          "[cycle][original-surface-clear][idle]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        for (const bool selectRight : { false, true }) {
            CAPTURE(configuration.name, selectRight);
            Updates opposite;
            Fixture fixture("Cello", configuration.domain, configuration.axis);
            configure(fixture);
            fixture.opposite().Updateable::addListener(&opposite);
            Observer observer(fixture);
            const auto prefix = juce::String("clear-") + configuration.name + "-idle-right" + juce::String(int(selectRight));
            selectGroup(fixture, observer, opposite, prefix);
            const auto before = meshValues(fixture);
            const auto raw = fixture.input.rasterizerSnapshot();
            const auto work = hooks(fixture);
            const auto start = clearDown(fixture, observer, opposite, prefix, selectRight,
                    configuration.axis == Vertex::Red || configuration.domain == Domain::Phase);
            const auto xy = fixture.input.state.singleXY;
            const auto horizontal = fixture.input.state.singleHorz;
            const auto all = fixture.input.state.singleAll;
            const auto pivots = fixture.input.state.pivots;
            const auto origins = fixture.input.state.cornersStart;
            const bool foreign = configuration.domain == Domain::Time && configuration.axis == Vertex::Time && !selectRight;
            auto& source = fixture.repo.get<SynthAudioSource>("SynthAudioSource");
            if (foreign) {
                // Public opposite input is a reentrant source-event probe, not
                // a claim that physical capture routes two simultaneous clicks.
                auto& other = fixture.opposite();
                const auto hover = fixture.pointer(other, { 0.42f, 0.97f }, 0);
                other.mouseMove(hover);
                record(fixture, observer, opposite, prefix + "-foreign-hover", "oppositeHover", nullptr, &hover);
                const auto down = fixture.pointer(other, { 0.42f, 0.97f }, juce::ModifierKeys::leftButtonModifier);
                other.mouseDown(down);
                REQUIRE(other.state.actionState == PanelState::ClickSelecting);
                record(fixture, observer, opposite, prefix + "-foreign-down", "oppositeDown", nullptr, &down);
                const auto foreignUp = fixture.pointer(other, { 0.42f, 0.97f }, 0);
                other.mouseUp(foreignUp);
                record(fixture, observer, opposite, prefix + "-foreign-up", "oppositeUp", nullptr, &foreignUp);
                fixture.settle();
                REQUIRE_FALSE(fixture.input.getSelected().empty());
                record(fixture, observer, opposite, prefix + "-foreign-up-ui", "ui");
                source.enablementChanged();
                auto& layers = fixture.repo.get<OscillatorLayerState>("OscillatorLayerState");
                REQUIRE(layers.availability().time);
                REQUIRE(source.synth.getNumVoices() > 0);
                const auto* voice = dynamic_cast<const SynthesizerVoice*>(source.synth.getVoice(0));
                REQUIRE(voice != nullptr);
                REQUIRE((voice->*member(VoiceFlags {})).haveTime);
                for (int index = 0; index < layers.layerCount(LayerGroups::GroupTime); ++index) {
                    layers.setActive(LayerGroups::GroupTime, index, false);
                }
                REQUIRE_FALSE(layers.availability().time);
                REQUIRE((voice->*member(VoiceFlags {})).haveTime);
                record(fixture, observer, opposite, prefix + "-audio-armed", "enablementArmed");
            }
            const auto callbacks = observer.callbacks.size();
            const auto up = pointer(fixture, { 2, 2 }, start, 0);
            fixture.input.mouseUp(up);
            REQUIRE(fixture.input.state.actionState == PanelState::Idle);
            REQUIRE(observer.callbacks.size() == callbacks);
            REQUIRE(fixture.input.state.selectedFrame.empty());
            requireFrames(fixture.input.state.singleXY, xy);
            requireFrames(fixture.input.state.singleHorz, horizontal);
            requireFrames(fixture.input.state.singleAll, all);
            REQUIRE(fixture.input.state.pivots == pivots);
            REQUIRE(fixture.input.state.cornersStart == origins);
            REQUIRE(fixture.input.selectionCorners.empty());
            if (foreign) {
                const auto* voice = dynamic_cast<const SynthesizerVoice*>(source.synth.getVoice(0));
                REQUIRE(voice != nullptr);
                REQUIRE_FALSE((voice->*member(VoiceFlags {})).haveTime);
                REQUIRE(fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel").getCurrentInteractor() == &fixture.opposite());
            }
            record(fixture, observer, opposite, prefix + "-up", "up", &up);
            fixture.settle();
            record(fixture, observer, opposite, prefix + "-up-ui", "ui");
            REQUIRE(meshValues(fixture) == before);
            REQUIRE(hooks(fixture) == work);
            const auto after = fixture.input.rasterizerSnapshot();
            REQUIRE(&after.intercepts() == &raw.intercepts());
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            REQUIRE_FALSE(watch.getHaveEdited());
            REQUIRE_FALSE(watch.getUndoManager().canUndo());
        }
    }
}

TEST_CASE("Original cleared right holds remain Idle or enter point dragging according to the selection preference",
          "[cycle][original-surface-clear][held][history]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const bool selectRight : { false, true }) {
        CAPTURE(selectRight);
        Updates opposite;
        Fixture fixture("Cello", Domain::Time, Vertex::Time);
        configure(fixture);
        fixture.opposite().Updateable::addListener(&opposite);
        Observer observer(fixture);
        const auto prefix = juce::String("clear-wave-time-held-right") + juce::String(int(selectRight));
        selectGroup(fixture, observer, opposite, prefix);
        auto& delay = seedDelay(fixture);
        const auto before = meshValues(fixture);
        const auto work = hooks(fixture);
        const auto start = clearDown(fixture, observer, opposite, prefix, selectRight, false);
        auto previous = before;
        for (int update = selectRight ? 0 : 1; update <= 2; ++update) {
            const auto move = pointer(fixture, start.translated(8 * update, -3 * update), start,
                    juce::ModifierKeys::rightButtonModifier);
            fixture.input.mouseDrag(move);
            REQUIRE(fixture.input.state.actionState == (selectRight ? PanelState::DraggingVertex : PanelState::Idle));
            if (selectRight && update > 0) {
                REQUIRE(meshValues(fixture) != previous);
            }
            previous = meshValues(fixture);
            const auto phase = prefix + "-move" + juce::String(update);
            record(fixture, observer, opposite, phase, "drag", &move);
            fixture.settle();
            record(fixture, observer, opposite, phase + "-ui", "ui");
        }
        const auto up = pointer(fixture, { 2, 2 }, start, 0);
        fixture.input.mouseUp(up);
        record(fixture, observer, opposite, prefix + "-up", "up", &up);
        auto* transform = selectRight ? &action(fixture) : nullptr;
        if (transform != nullptr) {
            REQUIRE(transform->getDescription() == "Transform Vertices");
        } else {
            REQUIRE(&action(fixture) == &delay);
            REQUIRE(meshValues(fixture) == before);
            REQUIRE(hooks(fixture) == work);
        }
        drain(fixture, transform);
        record(fixture, observer, opposite, prefix + "-up-ui", "ui");
        auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
        const auto authored = meshValues(fixture);
        if (transform != nullptr) {
            watch.undo();
            REQUIRE(meshValues(fixture) == before);
            drain(fixture, transform);
            record(fixture, observer, opposite, prefix + "-undo-ui", "ui");
        }
        watch.undo();
        drain(fixture, &delay);
        REQUIRE(meshValues(fixture) == before);
        record(fixture, observer, opposite, prefix + "-delay-undo-ui", "ui");
        watch.redo();
        drain(fixture, &delay);
        record(fixture, observer, opposite, prefix + "-delay-redo-ui", "ui");
        if (transform != nullptr) {
            watch.redo();
            REQUIRE(meshValues(fixture) == authored);
            drain(fixture, transform);
            record(fixture, observer, opposite, prefix + "-redo-ui", "ui");
        }
    }
}
