#include <cstring>
#include <iostream>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <App/CycleTour.h>
#include <UI/Panels/VertexPropertiesPanel.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/OriginalIrModellerFixture.h"

namespace {

using OriginalIrModeller::equal;
using OriginalIrModeller::vertices;
using Fixture = OriginalIrModeller::Fixture;

void receipt(const juce::String& name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_INSPECTOR_POST_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_IR_INSPECTOR_POST_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "SharedC1IrInspector " << name << " bytes=" << bytes << '\n';
}

struct Trace {
    Trace(Fixture& fixture, VertexPropertiesPanel& inspector, juce::Slider& slider) :
            fixture   (fixture)
        ,   inspector (inspector)
        ,   slider    (slider) {
    }
    void record(const juce::String& phase, const juce::var& output = {}) {
        auto row = OriginalIrModeller::facts(fixture, phase);
        auto* facts = row.getDynamicObject();
        facts->setProperty("output", output);
        facts->setProperty("inspectorFocused", inspector.getCurrentInteractor() == &fixture.panel);
        facts->setProperty("controlValue", slider.getValue());
        facts->setProperty("controlEnabled", slider.isEnabled());
        facts->setProperty("realtime", fixture.repo.get<Settings>("Settings").getGlobalSettingValue(AppSettings::UpdateGfxRealtime));
        phases.add(std::move(row));
    }
    void finishPhases(const juce::String& phase, ResponsiveUndoableAction* retained = nullptr) {
        fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
        record(phase + "-ui");
        if (retained != nullptr) {
            retained->handleUpdateNowIfNeeded();
            record(phase + "-action");
        }
        record(phase + "-graphic128-before-audio", fixture.graphicOutput());
        record(phase + "-audio128", fixture.drainAudio());
        record(phase + "-graphic128", fixture.graphicOutput());
    }

    Fixture& fixture;
    VertexPropertiesPanel& inspector;
    juce::Slider& slider;
    juce::Array<juce::var> phases;
};

}

TEST_CASE("Shared C1 IR inspector retains corrected source preparation and unrelated Delay history",
          "[cycle][ir-inspector-post-correction][scalar][source-phases]") {
    for (const bool enabled : { true, false }) {
        for (const bool realtime : { false, true }) {
            CAPTURE(enabled, realtime);
            ColdBootstrapProof::PrivateHome home;
            Fixture fixture(enabled);
            auto& settings = fixture.repo.get<Settings>("Settings");
            settings.getGlobalSetting(AppSettings::UpdateGfxRealtime) = realtime;
            auto& retained = fixture.delayHistory();
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            retained.handleUpdateNowIfNeeded();
            fixture.panel.AsyncUIUpdater::handleUpdateNowIfNeeded();
            fixture.selectInterior();
            auto& inspector = fixture.repo.get<VertexPropertiesPanel>("VertexPropertiesPanel");
            REQUIRE(inspector.getCurrentInteractor() == &fixture.panel);
            auto* slider = dynamic_cast<juce::Slider*>(inspector.getComponent(CycleTour::TargAmpSlider));
            REQUIRE(slider != nullptr);
            REQUIRE(slider->isEnabled());
            const auto before = vertices(fixture.mesh());
            const auto history = fixture.watch.getUndoManager().getUndoDescriptions();
            REQUIRE(fixture.effect.renderProduct().isSampleable());
            Trace trace(fixture, inspector, *slider);
            trace.record("before");
            inspector.sliderDragStarted(slider);
            trace.record("down");
            trace.finishPhases("down");
            auto previous = before;
            for (const double value : { 0.31, 0.57 }) {
                const juce::String phase = value == 0.31 ? "value1" : "value2";
                slider->setValue(value, juce::dontSendNotification);
                inspector.sliderValueChanged(slider);
                REQUIRE_FALSE(equal(vertices(fixture.mesh()), previous));
                previous = vertices(fixture.mesh());
                REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
                trace.record(phase);
                trace.finishPhases(phase);
            }
            const auto edited = vertices(fixture.mesh());
            inspector.sliderDragEnded(slider);
            trace.record("release");
            trace.finishPhases("release");
            REQUIRE(fixture.watch.getUndoManager().getUndoDescriptions() == history);
            fixture.invoke(KeyboardInputHandler::CommandUndo);
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            trace.record("delay-undo");
            trace.finishPhases("delay-undo", &retained);
            REQUIRE(equal(vertices(fixture.mesh()), edited));
            REQUIRE(fixture.repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback) == fixture.delayBefore);
            fixture.invoke(KeyboardInputHandler::CommandRedo);
            REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
            trace.record("delay-redo");
            trace.finishPhases("delay-redo", &retained);
            REQUIRE(equal(vertices(fixture.mesh()), edited));
            REQUIRE(fixture.repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback) == 0.73);
            auto result = PresetJson::object();
            result->setProperty("schema", "IrInspectorInteractionPostCorrection.v1");
            result->setProperty("baseline", "IR source corrections over frozen original 5e25220d inspector; original bytes preserved separately");
            result->setProperty("enabled", enabled);
            result->setProperty("realtime", realtime);
            result->setProperty("phases", trace.phases);
            const auto name = juce::String("ir-inspector-post-") + (enabled ? "enabled" : "disabled")
                    + "-rt" + juce::String(int(realtime)) + ".json";
            receipt(name, PresetJson::toVar(result));
        }
    }
}
