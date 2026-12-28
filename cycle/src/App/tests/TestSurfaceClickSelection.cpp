#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <optional>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Audio/Effects/Delay.h>
#include <Inter/InteractorListener.h>
#include <Inter/UndoableActions.h>
#include <UI/Widgets/Knob.h>

#include "Support/OriginalSurfaceInteractionTrace.h"
#include "../CycleTour.h"
#include "../../Audio/OscillatorLayerState.h"
#include "../../Audio/Voices/SynthesizerVoice.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/VertexPropertiesPanel.h"

namespace {

using OriginalSurfaceAuthoring::Domain;
using OriginalSurfaceAuthoring::Fixture;
using OriginalSurfaceAuthoring::Identities;
using OriginalSurfaceAuthoring::Updates;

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

struct InputAccess : Interactor {
    static auto toggleSelected() { return &InputAccess::addSelectedVertexOrToggle; }
};

using OriginalSurfaceInteractionTrace::Observer;
using OriginalSurfaceInteractionTrace::VoiceFlags;
using OriginalSurfaceInteractionTrace::evidence;
using OriginalSurfaceInteractionTrace::meshValues;

void configure(Fixture& fixture, bool realtime) {
    auto& settings = fixture.repo.get<Settings>("Settings");
    settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = int(realtime);
    for (const int key : { AppSettings::LinkYellow, AppSettings::LinkRed, AppSettings::LinkBlue }) {
        settings.getGlobalSetting(key) = 1;
    }
}

Vertex2 endpoint(Fixture& fixture, bool last) {
    const auto& pairs = fixture.input.getInterceptPairs();
    REQUIRE_FALSE(pairs.empty());
    const auto& pair = last ? pairs.back() : pairs.front();
    return { pair.x, pair.y };
}

void click(Fixture& fixture, Observer& observer, const Updates& oppositeWork, const juce::String& prefix,
           Vertex2 point, int flags) {
    const auto down = fixture.pointer(fixture.input, point, flags);
    fixture.input.mouseDown(down);
    REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
    evidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
    const auto up = fixture.pointer(fixture.input, point, flags & ~juce::ModifierKeys::allMouseButtonModifiers);
    fixture.input.mouseUp(up);
    evidence(fixture, observer, oppositeWork, prefix + "-up", "up", &up);
    fixture.settle();
    evidence(fixture, observer, oppositeWork, prefix + "-ui", "ui");
}

}

TEST_CASE("Original 3D clicks retain cached selection Shift ordering and inspector focus",
          "[cycle][original-surface-click][selection]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        CAPTURE(configuration.name);
        Updates oppositeWork;
        Fixture fixture("Cello", configuration.domain, configuration.axis);
        configure(fixture, false);
        fixture.opposite().Updateable::addListener(&oppositeWork);
        Observer observer(fixture);
        const auto before = meshValues(fixture);
        const auto raw = fixture.input.rasterizerSnapshot();
        const auto first = endpoint(fixture, false);
        const auto last = endpoint(fixture, true);
        const juce::String prefix(configuration.name);
        const int left = juce::ModifierKeys::leftButtonModifier;
        const int right = juce::ModifierKeys::rightButtonModifier;
        const int shift = juce::ModifierKeys::shiftModifier;
        REQUIRE(fixture.input.state.currentVertex == nullptr);
        evidence(fixture, observer, oppositeWork, prefix + "-before", "before");
        click(fixture, observer, oppositeWork, prefix + "-fresh", first, left);
        REQUIRE(fixture.input.getSelected().size() == 1);

        const auto hoverFirst = fixture.pointer(fixture.input, first, 0);
        fixture.input.mouseMove(hoverFirst);
        auto* cached = fixture.input.state.currentVertex;
        REQUIRE(cached != nullptr);
        evidence(fixture, observer, oppositeWork, prefix + "-hover-first", "hover", &hoverFirst);
        click(fixture, observer, oppositeWork, prefix + "-cached-at-last", last, left);
        REQUIRE(fixture.input.getSelected().size() == 1);
        REQUIRE(fixture.input.getSelected().front() == cached);

        const auto hoverLast = fixture.pointer(fixture.input, last, 0);
        fixture.input.mouseMove(hoverLast);
        REQUIRE(fixture.input.state.currentVertex != nullptr);
        REQUIRE(fixture.input.state.currentVertex != cached);
        evidence(fixture, observer, oppositeWork, prefix + "-hover-last", "hover", &hoverLast);
        click(fixture, observer, oppositeWork, prefix + "-shift-add", last, left | shift);
        REQUIRE(fixture.input.getSelected().size() == 2);

        // Right-selection admission avoids the real left-button handle priority
        // at this newly selected endpoint; no selection or hit state is seeded.
        fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::SelectWithRight) = 1;
        const auto hoverRemove = fixture.pointer(fixture.input, last, shift);
        fixture.input.mouseMove(hoverRemove);
        evidence(fixture, observer, oppositeWork, prefix + "-hover-remove-right", "hover", &hoverRemove);
        click(fixture, observer, oppositeWork, prefix + "-shift-remove-right", last, right | shift);
        REQUIRE(fixture.input.getSelected().size() == 1);
        REQUIRE(fixture.input.getSelected().front() == cached);

        const auto hoverRight = fixture.pointer(fixture.input, first, 0);
        fixture.input.mouseMove(hoverRight);
        click(fixture, observer, oppositeWork, prefix + "-ordinary-right", first, right);
        REQUIRE(fixture.input.getSelected().size() == 1);
        REQUIRE(fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel").getCurrentInteractor() == &fixture.input);
        REQUIRE(meshValues(fixture) == before);
        const auto after = fixture.input.rasterizerSnapshot();
        REQUIRE(&after.intercepts() == &raw.intercepts());
        for (const auto& work : fixture.work) {
            REQUIRE(work.updates == 0);
            REQUIRE(work.reductions == 0);
            REQUIRE(work.restores == 0);
        }
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getHaveEdited());
        REQUIRE_FALSE(fixture.repo.get<EditWatcher>("EditWatcher").getUndoManager().canUndo());
    }
}

TEST_CASE("Original 3D focused inspector applies two scalar values without replacing prior Delay history",
          "[cycle][original-surface-click][inspector]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        for (const bool realtime : { false, true }) {
            CAPTURE(configuration.name, realtime);
            Updates oppositeWork;
            Fixture fixture("Cello", configuration.domain, configuration.axis);
            configure(fixture, realtime);
            fixture.opposite().Updateable::addListener(&oppositeWork);
            Observer observer(fixture);
            auto& watch = fixture.repo.get<EditWatcher>("EditWatcher");
            auto& delay = fixture.repo.get<DelayUI>("DelayUI").getParamGroup();
            auto* knob = delay.getKnob<juce::Slider>(CycDelay::Feedback);
            REQUIRE(knob != nullptr);
            const auto previousDelay = fixture.repo.get<SynthAudioSource>("SynthAudioSource")
                    .getDelay().parameters().commandValue(CycDelay::Feedback);
            delay.sliderDragStarted(knob);
            knob->setValue(previousDelay < 0.5 ? 0.73 : 0.21, juce::dontSendNotification);
            delay.sliderValueChanged(knob);
            delay.sliderDragEnded(knob);
            delay.handleUpdateNowIfNeeded();
            juce::Array<const juce::UndoableAction*> prior;
            watch.getUndoManager().getActionsInCurrentTransaction(prior);
            REQUIRE(prior.size() == 1);
            auto* action = const_cast<ResponsiveUndoableAction*>(
                    dynamic_cast<const ResponsiveUndoableAction*>(prior.getFirst()));
            REQUIRE(action != nullptr);
            action->handleUpdateNowIfNeeded();

            const auto location = endpoint(fixture, false);
            const auto hover = fixture.pointer(fixture.input, location, 0);
            fixture.input.mouseMove(hover);
            const auto prefix = juce::String(configuration.name) + "-scalar-rt" + juce::String(int(realtime));
            click(fixture, observer, oppositeWork, prefix + "-select", location, juce::ModifierKeys::leftButtonModifier);
            auto& panel = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
            REQUIRE(panel.getCurrentInteractor() == &fixture.input);
            const auto retainedFrames = fixture.input.state.selectedFrame;
            fixture.opposite().performUpdate(Update);
            evidence(fixture, observer, oppositeWork, prefix + "-foreign-local", "oppositeLocalUpdate");
            std::optional<juce::MouseEvent> foreignHover;
            Vertex* foreign = nullptr;
            const auto& logical = fixture.input.getSelected();
            int probe = 0;
            for (const float phase : { 0.08f, 0.42f, 0.74f, 0.95f }) {
                foreignHover.emplace(fixture.pointer(fixture.opposite(), { phase, 0.97f }, 0));
                fixture.opposite().mouseMove(*foreignHover);
                evidence(fixture, observer, oppositeWork, prefix + "-foreign-hover-" + juce::String(probe++),
                        "oppositeHover", &*foreignHover);
                foreign = fixture.opposite().state.currentVertex;
                if (foreign != nullptr && std::find(logical.begin(), logical.end(), foreign) == logical.end()) {
                    break;
                }
            }
            REQUIRE(foreign != nullptr);
            REQUIRE(std::find(logical.begin(), logical.end(), foreign) == logical.end());
            (fixture.opposite().*InputAccess::toggleSelected())(foreign);
            fixture.opposite().updateSelectionFrames();
            REQUIRE(panel.getCurrentInteractor() == &fixture.input);
            REQUIRE(fixture.input.state.selectedFrame.size() == retainedFrames.size());
            for (std::size_t index = 0; index < retainedFrames.size(); ++index) {
                REQUIRE(fixture.input.state.selectedFrame[index].vert == retainedFrames[index].vert);
            }
            evidence(fixture, observer, oppositeWork, prefix + "-foreign-selection", "oppositeSelectionNotify", &*foreignHover);
            auto* slider = dynamic_cast<juce::Slider*>(panel.getComponent(CycleTour::TargCrvSlider));
            REQUIRE(slider != nullptr);
            REQUIRE(slider->isEnabled());
            evidence(fixture, observer, oppositeWork, prefix + "-before", "before", nullptr, Vertex::Curve, slider->getValue());
            panel.sliderDragStarted(slider);
            evidence(fixture, observer, oppositeWork, prefix + "-down", "scalarDown");
            fixture.settle();
            evidence(fixture, observer, oppositeWork, prefix + "-down-ui", "ui");
            auto previous = meshValues(fixture);
            for (int index = 0; index < 2; ++index) {
                const double requested = index == 0 ? 0.23 : 0.67;
                slider->setValue(requested, juce::sendNotificationSync);
                REQUIRE(slider->getValue() == requested);
                const auto current = meshValues(fixture);
                REQUIRE(current != previous);
                previous = current;
                const auto name = prefix + "-value" + juce::String(index + 1);
                evidence(fixture, observer, oppositeWork, name, "scalarValue", nullptr, Vertex::Curve, requested);
                fixture.settle();
                evidence(fixture, observer, oppositeWork, name + "-ui", "ui", nullptr, Vertex::Curve, requested);
            }
            panel.sliderDragEnded(slider);
            evidence(fixture, observer, oppositeWork, prefix + "-up", "scalarUp");
            fixture.settle();
            evidence(fixture, observer, oppositeWork, prefix + "-up-ui", "ui");
            juce::Array<const juce::UndoableAction*> after;
            watch.getUndoManager().getActionsInCurrentTransaction(after);
            REQUIRE(after == prior);
        }
    }
}

TEST_CASE("Original physical 3D release refreshes actual voice enablement without a small-mesh gate",
          "[cycle][original-surface-click][release]") {
    const juce::ScopedValueSetter<juce::ModifierKeys> modifiers(
            juce::ModifierKeys::currentModifiers, juce::ModifierKeys());
    for (const auto& configuration : configurations) {
        CAPTURE(configuration.name);
        Updates oppositeWork;
        Fixture fixture("Cello", configuration.domain, configuration.axis);
        configure(fixture, false);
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
        const auto location = endpoint(fixture, false);
        const auto hover = fixture.pointer(fixture.input, location, 0);
        fixture.input.mouseMove(hover);
        const auto down = fixture.pointer(fixture.input, location, juce::ModifierKeys::leftButtonModifier);
        fixture.input.mouseDown(down);
        REQUIRE(fixture.input.state.actionState == PanelState::ClickSelecting);
        if (configuration.domain == Domain::Magnitude) {
            REQUIRE(fixture.mesh().getNumCubes() >= 6);
        }
        const auto prefix = juce::String(configuration.name) + "-release-enablement";
        evidence(fixture, observer, oppositeWork, prefix + "-down", "down", &down);
        // This actual control command leaves publication/voice refresh to its
        // caller. The stale flag is therefore an observable release witness.
        for (int index = 0; index < layers.layerCount(LayerGroups::GroupTime); ++index) {
            layers.setActive(LayerGroups::GroupTime, index, false);
        }
        REQUIRE_FALSE(layers.availability().time);
        REQUIRE((voice->*member(VoiceFlags {})).haveTime);
        evidence(fixture, observer, oppositeWork, prefix + "-armed", "enablementArmed");
        const auto up = fixture.pointer(fixture.input, location, 0);
        fixture.input.mouseUp(up);
        REQUIRE_FALSE((voice->*member(VoiceFlags {})).haveTime);
        evidence(fixture, observer, oppositeWork, prefix + "-up", "up", &up);
        fixture.settle();
        evidence(fixture, observer, oppositeWork, prefix + "-ui", "ui");
    }
}
