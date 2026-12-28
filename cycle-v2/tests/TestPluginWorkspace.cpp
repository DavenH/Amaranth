#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../Plugin/AutomationPanel.h"
#include "UI/NodeWorkspace.h"

using namespace CycleV2;

namespace {

template <typename Child>
Child* findChild(Component& parent) {
    for (auto* component : parent.getChildren()) {
        if (auto* child = dynamic_cast<Child*>(component)) {
            return child;
        }
    }
    return nullptr;
}

AudioProcessorParameter& parameter(AudioProcessor& plugin, const String& id) {
    for (auto* item : plugin.getParameters()) {
        if (static_cast<AudioProcessorParameterWithID*>(item)->getParameterID() == id) {
            return *item;
        }
    }
    throw std::runtime_error("Missing parameter " + id.toStdString());
}

}

TEST_CASE("Cycle 2 workspace edits, audition and session recall use the hosted processor",
        "[cycle-v2][host-automation][plugin-workspace]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    plugin->prepareToPlay(48000., 256);
    MemoryBlock original;
    plugin->getStateInformation(original);
    auto& wet = parameter(*plugin, "delay.wet");
    auto& level = parameter(*plugin, "output.level");
    const float initialWet = wet.getValue();
    level.setValue(0.63f);

    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    REQUIRE(workspace->isVisible());
    auto* automation = findChild<AutomationPanel>(*editor);
    REQUIRE(automation);
    REQUIRE_FALSE(automation->isVisible());
    TextButton* toggle {};
    for (auto* child : editor->getChildren()) {
        auto* button = dynamic_cast<TextButton*>(child);
        if (button && button->getButtonText() == "Automation") {
            toggle = button;
        }
    }
    REQUIRE(toggle);
    toggle->setToggleState(true, sendNotificationSync);
    REQUIRE(automation->isVisible());
    REQUIRE_FALSE(workspace->isVisible());
    toggle->setToggleState(false, sendNotificationSync);
    REQUIRE(workspace->isVisible());

    REQUIRE(workspace->performancePointerDownForAutomation(60, 1.f));
    MidiBuffer midi;
    AudioBuffer<float> buffer(2, 256);
    float peak {};
    for (int i = 0; i < 10; ++i) {
        plugin->processBlock(buffer, midi);
        peak = jmax(peak, buffer.getMagnitude(0, 256));
    }
    REQUIRE(peak > 0.f);
    REQUIRE(workspace->performancePointerUpForAutomation());

    const auto before = workspace->performanceStateForAutomation();
    CHECK((int) before["callbackCount"] == 10);
    CHECK((int) before["audioPlanCopyCount"] == 0);
    REQUIRE(workspace->moveNodeForAutomation("delay", { 920.f, 1300.f }));
    CHECK(workspace->performanceStateForAutomation()["graphRevision"] == before["graphRevision"]);

    REQUIRE(workspace->setNodeParameterForAutomation("delay", "wet", "Wet", "0.83"));
    CHECK(workspace->performanceStateForAutomation()["graphRevision"] != before["graphRevision"]);
    CHECK(wet.getValue() == Catch::Approx(0.83f));
    CHECK(level.getValue() == Catch::Approx(0.63f));
    PresetMidiSequence phrase;
    phrase.durationSeconds = 2.;
    phrase.notes = {{ 60, 100, 0., 0.5 }};
    REQUIRE(workspace->setPresetSequenceForAutomation(phrase));
    MemoryBlock edited;
    plugin->getStateInformation(edited);
    editor.reset();
    plugin->releaseResources();
    plugin->prepareToPlay(44100., 128);
    editor.reset(plugin->createEditor());
    workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    REQUIRE(workspace->undoForAutomation());
    CHECK(wet.getValue() == Catch::Approx(initialWet));
    REQUIRE(workspace->redoForAutomation());
    CHECK(wet.getValue() == Catch::Approx(0.83f));

    plugin->setStateInformation(original.getData(), (int) original.getSize());
    Thread::sleep(150);
    Timer::callPendingTimersSynchronously();
    workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    String value;
    REQUIRE(workspace->getNodeParameterForAutomation("delay", "wet", value));
    CHECK(value.getFloatValue() == Catch::Approx(initialWet));
    CHECK(level.getValue() == Catch::Approx(1.f));
    editor.reset();
    plugin->setStateInformation(edited.getData(), (int) edited.getSize());
    editor.reset(plugin->createEditor());
    workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    REQUIRE(workspace->getNodeParameterForAutomation("delay", "wet", value));
    CHECK(value.getFloatValue() == Catch::Approx(0.83f));
    CHECK((int) workspace->performanceStateForAutomation()["previewSequenceNoteCount"] == 1);
    CHECK(level.getValue() == Catch::Approx(0.63f));
    editor.reset();
    plugin->releaseResources();
}
