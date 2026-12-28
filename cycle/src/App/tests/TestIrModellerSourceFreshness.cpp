#include <cstring>
#include <iostream>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleTour.h>
#include <UI/Panels/VertexPropertiesPanel.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalIrModellerFixture.h"

namespace {

using Fixture = OriginalIrModeller::Fixture;
using OriginalIrModeller::equal;
using IrModellerTestSupport::floatBytes;

struct Source {
    juce::var impulse;
    juce::var magnitudes;
    juce::var audio;
};

Source source(Fixture& fixture) {
    const auto graphic = fixture.effect.graphicProduct();
    REQUIRE(graphic != nullptr);
    const auto state = ConvTest::state(fixture.effect);
    return { floatBytes(graphic->impulse()), floatBytes(graphic->magnitudes()),
             PresetJson::property(state, "audioFiltered") };
}

bool rasterizePending(Fixture& fixture) {
    const auto pending = ConvTest::pendingState(fixture.effect, &fixture.mesh(),
            fixture.library.getEffectiveMesh(OriginalIrModeller::group));
    const auto actions = PresetJson::property(pending, "actions");
    REQUIRE(actions.getArray() != nullptr);
    for (const auto& action : *actions.getArray()) {
        const auto* pair = action.getArray();
        REQUIRE(pair != nullptr);
        if (int(pair->getReference(0)) == IrModeller::rasterize) {
            return bool(pair->getReference(1));
        }
    }
    FAIL("The existing IR rasterize action was not observed");
    return false;
}

void receipt(const juce::String& name, const juce::var& facts) {
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_FRESHNESS_EVIDENCE_DIR", {});
    if (output.isEmpty()) {
        return;
    }
    const juce::File directory(output);
    REQUIRE(directory.createDirectory().wasOk());
    const auto content = juce::JSON::toString(facts, false) + "\n";
    REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), content.getNumBytesAsUTF8()));
    std::cout << "IrSourceFreshness " << name << '\n';
}

struct Trace {
    explicit Trace(Fixture& fixture) : fixture(fixture) {}
    void record(const juce::String& phase, const juce::var& output = {}) {
        auto row = OriginalIrModeller::facts(fixture, phase);
        row.getDynamicObject()->setProperty("output", output);
        phases.add(std::move(row));
    }
    void write(const juce::String& name) {
        auto result = PresetJson::object();
        result->setProperty("schema", "IrSourceFreshnessContract.v1");
        result->setProperty("phases", phases);
        receipt(name, PresetJson::toVar(result));
    }
    Fixture& fixture;
    juce::Array<juce::var> phases;
};

juce::MouseEvent pointer(Fixture& fixture, juce::Point<int> position,
                         juce::Point<int> pressed, bool down, bool dragged = false) {
    return { juce::Desktop::getInstance().getMainMouseSource(), position.toFloat(),
             juce::ModifierKeys(down ? juce::ModifierKeys::leftButtonModifier : 0),
             1.f, 0.f, 0.f, 0.f, 0.f, fixture.canvas, fixture.canvas, juce::Time(1),
             pressed.toFloat(), juce::Time(1), 1, dragged };
}

ResponsiveUndoableAction& action(Fixture& fixture) {
    juce::Array<const juce::UndoableAction*> actions;
    fixture.watch.getUndoManager().getActionsInCurrentTransaction(actions);
    REQUIRE(actions.size() == 1);
    const auto* responsive = dynamic_cast<const ResponsiveUndoableAction*>(actions.getFirst());
    REQUIRE(responsive != nullptr);
    return *const_cast<ResponsiveUndoableAction*>(responsive);
}

void drag(Fixture& fixture) {
    fixture.selectInterior();
    const auto* vertex = fixture.panel.state.currentVertex;
    REQUIRE(vertex != nullptr);
    const juce::Point<int> start { juce::roundToInt(fixture.panel.sx(vertex->values[Vertex::Phase])),
                                   juce::roundToInt(fixture.panel.sy(vertex->values[Vertex::Amp])) };
    fixture.panel.mouseDown(pointer(fixture, start, start, true));
    REQUIRE(fixture.panel.state.actionState == PanelState::ClickSelecting);
    for (const auto offset : { juce::Point<int>(12, -10), juce::Point<int>(25, -18) }) {
        fixture.panel.mouseDrag(pointer(fixture, start + offset, start, true, true));
        REQUIRE(fixture.panel.state.actionState == PanelState::DraggingVertex);
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    }
    fixture.panel.mouseUp(pointer(fixture, { -17, 291 }, start, false, true));
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    action(fixture).handleUpdateNowIfNeeded();
    fixture.drainAudio();
    REQUIRE_FALSE(rasterizePending(fixture));
}

void requireDeferredSource(Fixture& fixture, Trace& trace, ResponsiveUndoableAction& transform,
                            const Source& expected, const juce::var& previousAudio, const juce::String& phase) {
    INFO("IR history phase=" << phase.toStdString());
    const auto immediate = source(fixture);
    const bool graphicRestored = equal(immediate.impulse, expected.impulse);
    const bool magnitudesRestored = equal(immediate.magnitudes, expected.magnitudes);
    const bool audioQueued = rasterizePending(fixture);
    CHECK(graphicRestored);
    CHECK(magnitudesRestored);
    CHECK(audioQueued);
    CHECK(equal(immediate.audio, previousAudio));
    trace.record(phase + "-immediate");
    fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
    transform.handleUpdateNowIfNeeded();
    trace.record(phase + "-ui-action");
    trace.record(phase + "-audio128", fixture.drainAudio());
    const bool audioRestored = equal(source(fixture).audio, expected.audio);
    CHECK(audioRestored);
    CHECK_FALSE(rasterizePending(fixture));
}

}

TEST_CASE("IR point history prepares the restored graphic source and defers its audio impulse",
          "[cycle][ir-point-source-freshness][history][pending-audio]") {
    for (const bool enabled : { true, false }) {
        for (const bool redo : { false, true }) {
            CAPTURE(enabled, redo);
            ColdBootstrapProof::PrivateHome home;
            Fixture fixture(enabled);
            const auto original = source(fixture);
            drag(fixture);
            const auto moved = source(fixture);
            REQUIRE_FALSE(equal(moved.impulse, original.impulse));
            REQUIRE_FALSE(equal(moved.audio, original.audio));
            auto& transform = action(fixture);
            Trace trace(fixture);
            if (redo) {
                fixture.invoke(KeyboardInputHandler::CommandUndo);
                fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
                transform.handleUpdateNowIfNeeded();
                // Existing public owner preparation establishes the real before
                // source, so Redo cannot pass by retaining the last dragged kernel.
                fixture.panel.updateDspSync();
                fixture.drainAudio();
                REQUIRE(equal(source(fixture).impulse, original.impulse));
                REQUIRE(equal(source(fixture).audio, original.audio));
            }
            trace.record("before-history");
            const auto previousAudio = source(fixture).audio;
            fixture.invoke(redo ? KeyboardInputHandler::CommandRedo : KeyboardInputHandler::CommandUndo);
            requireDeferredSource(fixture, trace, transform, redo ? moved : original,
                    previousAudio, redo ? "redo" : "undo");
            trace.write(juce::String("ir-point-history-") + (enabled ? "enabled-" : "disabled-")
                    + (redo ? "redo.json" : "undo.json"));
        }
    }
}

TEST_CASE("IR scalar source preparation follows realtime values and unconditional release without adding history",
          "[cycle][ir-scalar-source-freshness][scalar][pending-audio]") {
    for (const bool enabled : { true, false }) {
        for (const bool realtime : { false, true }) {
            CAPTURE(enabled, realtime);
            ColdBootstrapProof::PrivateHome home;
            Fixture fixture(enabled);
            fixture.repo.get<Settings>("Settings").getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            fixture.selectInterior();
            auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
            REQUIRE(inspector.getCurrentInteractor() == &fixture.panel);
            auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(CycleTour::TargAmpSlider));
            REQUIRE(slider != nullptr);
            REQUIRE(slider->isEnabled());
            REQUIRE_FALSE(fixture.watch.getUndoManager().canUndo());
            const auto before = source(fixture);
            Trace trace(fixture);
            trace.record("before-scalar");
            inspector.sliderDragStarted(slider);
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            trace.record("down-ui");
            for (const double value : { 0.31, 0.57 }) {
                CAPTURE(value);
                const juce::String phase = value == 0.31 ? "value1" : "value2";
                const auto previous = source(fixture);
                slider->setValue(value, juce::dontSendNotification);
                inspector.sliderValueChanged(slider);
                const auto immediate = source(fixture);
                if (realtime) {
                    CHECK_FALSE(equal(immediate.impulse, previous.impulse));
                    CHECK_FALSE(equal(immediate.magnitudes, previous.magnitudes));
                    CHECK(rasterizePending(fixture));
                } else {
                    CHECK(equal(immediate.impulse, before.impulse));
                    CHECK(equal(immediate.magnitudes, before.magnitudes));
                    CHECK_FALSE(rasterizePending(fixture));
                }
                CHECK(equal(immediate.audio, previous.audio));
                trace.record(phase + "-immediate");
                fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
                trace.record(phase + "-ui");
                trace.record(phase + "-audio128", fixture.drainAudio());
                if (realtime) {
                    CHECK_FALSE(equal(source(fixture).audio, previous.audio));
                } else {
                    CHECK(equal(source(fixture).audio, before.audio));
                }
                CHECK_FALSE(rasterizePending(fixture));
                CHECK_FALSE(fixture.watch.getUndoManager().canUndo());
            }
            const auto beforeReleaseAudio = source(fixture).audio;
            inspector.sliderDragEnded(slider);
            const auto released = source(fixture);
            CHECK_FALSE(equal(released.impulse, before.impulse));
            CHECK_FALSE(equal(released.magnitudes, before.magnitudes));
            CHECK(rasterizePending(fixture));
            CHECK(equal(released.audio, beforeReleaseAudio));
            trace.record("release-immediate");
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            trace.record("release-ui");
            trace.record("release-audio128", fixture.drainAudio());
            CHECK_FALSE(equal(source(fixture).audio, before.audio));
            CHECK_FALSE(rasterizePending(fixture));
            CHECK_FALSE(fixture.watch.getUndoManager().canUndo());
            trace.write(juce::String("ir-scalar-") + (enabled ? "enabled" : "disabled")
                    + "-rt" + juce::String(int(realtime)) + ".json");
        }
    }
}
