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

Slider* controlFor(Component& root, const String& id) {
    if (auto* control = dynamic_cast<Slider*>(root.findChildWithID(id))) {
        return control;
    }
    for (auto* child : root.getChildren()) {
        if (auto* control = controlFor(*child, id)) {
            return control;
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
    auto* toggle = dynamic_cast<TextButton*>(editor->findChildWithID("plugin.automation"));
    REQUIRE(toggle);
    REQUIRE(toggle->getY() == workspace->getY() - toggle->getBottom());
    const auto overview = workspace->exportAutomationState();
    toggle->setToggleState(true, sendNotificationSync);
    REQUIRE(workspace->isVisible());
    CHECK(workspace->getRight() == automation->getX());
    CHECK((double) workspace->exportAutomationState()["zoom"] < (double) overview["zoom"]);
    auto* output = controlFor(*automation, "output.level");
    auto* delay = controlFor(*automation, "delay.wet");
    REQUIRE(output);
    REQUIRE(delay);
    CHECK(output->getX() == delay->getX());
    CHECK(output->getWidth() == delay->getWidth());
    auto* row = output->getParentComponent();
    CHECK(row->getX() == row->getParentWidth() - row->getRight());
    CHECK(output->getY() == row->getHeight() - output->getBottom());
    const int outputX = output->getX();
    auto* readout = dynamic_cast<Label*>(row->getComponentAt(row->getWidth() - 38, 16));
    REQUIRE(readout);
    readout->setText("100", sendNotificationSync);
    CHECK(level.getValue() == 1.f);
    readout->setText("0", sendNotificationSync);
    CHECK(level.getValue() == 0.f);
    readout->setText("63.00", sendNotificationSync);
    CHECK(output->getX() == outputX);
    REQUIRE(output->keyPressed(KeyPress(KeyPress::rightKey, ModifierKeys::shiftModifier, 0)));
    CHECK(level.getValue() == Catch::Approx(0.6301f));
    REQUIRE(output->keyPressed(KeyPress(KeyPress::leftKey, ModifierKeys::shiftModifier, 0)));
    CHECK(level.getValue() == Catch::Approx(0.63f));

    editor->setSize(900, 600);
    CHECK(automation->getBounds().getCentreX() == editor->getWidth() / 2);
    REQUIRE(automation->isVisible());
    REQUIRE_FALSE(workspace->isVisible());
    auto* compact = findChild<Viewport>(*automation);
    REQUIRE(compact);
    CHECK(compact->getViewedComponent()->getHeight() <= compact->getHeight());
    editor->setSize(1240, 800);
    toggle->setToggleState(false, sendNotificationSync);
    CHECK(workspace->exportAutomationState()["zoom"] == overview["zoom"]);
    REQUIRE(workspace->isVisible());

    auto& canvas = workspace->getCanvas();
    const Point<float> anchor { 510.f, 280.f };
    const Time now = Time::getCurrentTime();
    const MouseEvent pinch(Desktop::getInstance().getMainMouseSource(), anchor, {},
            1.f, 0.f, 0.f, 0.f, 0.f, &canvas, &canvas, now, anchor, now, 1, false);
    canvas.mouseMagnify(pinch, 1.5f);
    const auto zoomed = workspace->exportAutomationState();
    REQUIRE((double) zoomed["zoom"] > (double) overview["zoom"]);
    toggle->setToggleState(true, sendNotificationSync);
    const auto docked = workspace->exportAutomationState();
    CHECK(docked["zoom"] == zoomed["zoom"]);
    CHECK(docked["panX"] == zoomed["panX"]);
    CHECK(docked["panY"] == zoomed["panY"]);
    toggle->setToggleState(false, sendNotificationSync);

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
    String source;
    REQUIRE(workspace->addNodeForAutomation("modulationSource", { 200.f, 300.f }, source));
    REQUIRE(workspace->setNodeParameterForAutomation(source, "source", "Source", "constant"));
    Thread::sleep(150);
    Timer::callPendingTimersSynchronously();
    automation = findChild<AutomationPanel>(*editor);
    REQUIRE(automation);
    toggle = dynamic_cast<TextButton*>(editor->findChildWithID("plugin.automation"));
    REQUIRE(toggle);
    toggle->setToggleState(true, sendNotificationSync);
    auto* viewport = findChild<Viewport>(*automation);
    auto* last = controlFor(*automation, "mod.utility20");
    REQUIRE(viewport);
    REQUIRE(last);
    auto* utility = last->getParentComponent();
    REQUIRE(utility->isVisible());
    viewport->setViewPosition(0, viewport->getViewedComponent()->getHeight());
    CHECK(viewport->getViewArea().contains(utility->getBounds()));
    auto* menu = findChild<ComboBox>(*utility);
    REQUIRE(menu);
    CHECK(menu->getBounds().getCentreY() == last->getBounds().getCentreY());
    REQUIRE(menu->getNumItems() == 2);
    menu->setSelectedId(2, sendNotificationSync);
    MemoryBlock assigned;
    plugin->getStateInformation(assigned);
    CHECK(JSON::parse(assigned.toString())["utilities"][19].toString() == source);
    editor.reset();
    plugin->releaseResources();
}
