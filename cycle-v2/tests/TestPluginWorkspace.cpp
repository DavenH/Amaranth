#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "UI/NodeWorkspace.h"
#include "UI/PresetBrowserPage.h"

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

TEST_CASE("Plugin toolbar opens panels and presets in the full editor",
        "[cycle-v2][sidebar][plugin-workspace]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace != nullptr);
    REQUIRE(workspace->getBounds() == editor->getLocalBounds());
    auto* sidebar = findChild<WorkspaceSidebar>(workspace->getCanvas());
    REQUIRE(sidebar != nullptr);
    const int rail = sidebar->getWidth();
    REQUIRE(rail > 0);
    REQUIRE(rail == WorkspaceSidebar::navigationWidth);
    REQUIRE(workspace->getCanvas().getWidth() == editor->getWidth());
    auto& panel = workspace->performanceKeyboardForAutomation();
    const auto chooser = workspace->getLocalArea(&panel.patternPicker(), panel.patternPicker().getLocalBounds());
    REQUIRE(chooser.getCentreY() == sidebar->getHeight() / 2);
    REQUIRE(workspace->getComponentAt(chooser.getCentre()) == &panel.patternPicker());
    const auto keyboard = workspace->performanceKeyboardForAutomation().getBounds();
    auto click = [sidebar](const String& action) {
        auto* button = dynamic_cast<Button*>(sidebar->findChildWithID("workspace.sidebar." + action));
        REQUIRE(button != nullptr);
        REQUIRE(button->isVisible());
        REQUIRE(sidebar->getComponentAt(button->getBounds().getCentre()) == button);
        button->onClick();
    };

    click("nodes");
    REQUIRE(sidebar->getWidth() > rail);
    REQUIRE(workspace->performanceKeyboardForAutomation().getBounds() == keyboard);
    REQUIRE(workspace->getLocalArea(&panel.patternPicker(), panel.patternPicker().getLocalBounds()) == chooser);
    REQUIRE(workspace->getComponentAt(chooser.getCentre()) == &panel.patternPicker());
    REQUIRE(sidebar->activeTab() == WorkspaceSidebarTab::Nodes);
    click("nodes");
    REQUIRE(sidebar->getWidth() == rail);
    REQUIRE(workspace->performanceKeyboardForAutomation().getBounds() == keyboard);
    click("presets");
    auto* browser = findChild<PresetBrowserPage>(*editor);
    REQUIRE(browser != nullptr);
    REQUIRE(browser->isVisible());
    auto* samples = dynamic_cast<Button*>(browser->findChildWithID("presetBrowser.samples"));
    REQUIRE(samples != nullptr);
    samples->onClick();
    REQUIRE(findChild<ReferenceAssetBrowser>(*browser)->isVisible());
    REQUIRE_FALSE(browser->findChildWithID("presetBrowser.viewport")->isVisible());
    REQUIRE_FALSE(sidebar->findChildWithID("workspace.sidebar.patterns"));
    REQUIRE_FALSE(workspace->isVisible());
    editor->setSize(900, 600);
    REQUIRE(browser->getBounds() == editor->getLocalBounds());
    auto* close = browser->findChildWithID("presetBrowser.close");
    REQUIRE(close != nullptr);
    REQUIRE(browser->getComponentAt(close->getBounds().getCentre()) == close);
    auto* favorites = browser->findChildWithID("presetBrowser.favoritesOnly");
    REQUIRE(favorites != nullptr);
    REQUIRE_FALSE(favorites->isVisible());
    REQUIRE(browser->keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE(workspace->isVisible());
    REQUIRE(sidebar->getWidth() == rail);
    click("curves");
    REQUIRE(sidebar->getWidth() > rail);
    REQUIRE(sidebar->activeTab() == WorkspaceSidebarTab::Curves);

    click("nodes");
    auto* bar = dynamic_cast<ScrollBar*>(sidebar->findChildWithID("workspace.sidebar.nodeScroll"));
    REQUIRE(bar != nullptr);
    REQUIRE(bar->isVisible());
    auto& canvas = workspace->getCanvas();
    const auto before = workspace->exportAutomationState();
    const Point<float> position { 100.f, 120.f };
    const Time now = Time::getCurrentTime();
    const MouseEvent wheel(Desktop::getInstance().getMainMouseSource(), position, {},
            1.f, 0.f, 0.f, 0.f, 0.f, &canvas, &canvas, now, position, now, 1, false);
    canvas.mouseWheelMove(wheel, { 0.f, -1.f, false, true, false });
    REQUIRE(bar->getCurrentRangeStart() > 0.);
    REQUIRE(workspace->exportAutomationState()["panY"] == before["panY"]);
    editor->setSize(1240, 800);
    REQUIRE_FALSE(bar->isVisible());
    REQUIRE(bar->getCurrentRangeStart() == 0.);
}

TEST_CASE("The reference toggle stays in the console when the comparison tray opens",
        "[cycle-v2][plugin-workspace][utility-dock]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace != nullptr);
    auto& canvas = workspace->getCanvas();
    auto* tray = findChild<ReferenceTrayBar>(canvas);
    REQUIRE(tray != nullptr);
    auto button = [tray](const String& id) {
        return dynamic_cast<Button*>(tray->findChildWithID("comparison." + id));
    };
    auto* toggle = button("toggle");
    REQUIRE(toggle != nullptr);
    for (const auto size : { Point<int>(1240, 800), Point<int>(900, 600) }) {
        editor->setSize(size.x, size.y);
        const auto closed = tray->getBounds();
        const int x = canvas.getLocalArea(toggle, toggle->getLocalBounds()).getCentreX();
        REQUIRE(canvas.utilityDockLayout().footer.contains(closed.toFloat()));
        REQUIRE(closed.getRight() == canvas.getWidth() - CanvasUtilityDock::margin);
        toggle->onClick();
        REQUIRE(canvas.getHeight() < size.y);
        REQUIRE(tray->getBounds() == canvas.utilityDockLayout().referenceTray.toNearestInt());
        REQUIRE(canvas.getLocalArea(toggle, toggle->getLocalBounds()).getCentreX() == x);
        for (const auto* id : { "assets", "import", "toggle" }) {
            auto* action = button(id);
            REQUIRE(action != nullptr);
            REQUIRE(action->isVisible());
            REQUIRE(canvas.getComponentAt(canvas.getLocalPoint(action,
                    action->getLocalBounds().getCentre())) == action);
        }
        toggle->onClick();
        REQUIRE(tray->getBounds() == closed);
        REQUIRE_FALSE(button("assets")->isVisible());
        REQUIRE_FALSE(button("import")->isVisible());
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
    const auto overview = workspace->exportAutomationState();
    editor->setSize(900, 600);
    CHECK(workspace->isVisible());
    CHECK(workspace->getWidth() == editor->getWidth());
    CHECK((double) workspace->exportAutomationState()["zoom"] < (double) overview["zoom"]);
    editor->setSize(1240, 800);
    CHECK(workspace->exportAutomationState()["zoom"] == overview["zoom"]);

    auto& canvas = workspace->getCanvas();
    const Point<float> anchor { 510.f, 280.f };
    const Time now = Time::getCurrentTime();
    const MouseEvent pinch(Desktop::getInstance().getMainMouseSource(), anchor, {},
            1.f, 0.f, 0.f, 0.f, 0.f, &canvas, &canvas, now, anchor, now, 1, false);
    canvas.mouseMagnify(pinch, 1.5f);
    const auto zoomed = workspace->exportAutomationState();
    REQUIRE((double) zoomed["zoom"] > (double) overview["zoom"]);
    editor->setSize(900, 600);
    const auto resized = workspace->exportAutomationState();
    CHECK(resized["zoom"] == zoomed["zoom"]);
    CHECK(resized["panX"] == zoomed["panX"]);
    CHECK(resized["panY"] == zoomed["panY"]);
    editor->setSize(1240, 800);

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

TEST_CASE("Cycle 2 binds new nodes automatically and recalls existing utility lanes",
        "[cycle-v2][host-automation][plugin-workspace]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    parameter(*plugin, "reverb.width").setValue(0.2f);
    String reverb;
    REQUIRE(workspace->addNodeForAutomation("reverb", { 400.f, 300.f }, reverb));
    REQUIRE(workspace->connectPortsForAutomation("delay", "time", reverb, "time"));
    REQUIRE(workspace->connectPortsForAutomation(reverb, "time", "globalOutput", "time"));
    CHECK(parameter(*plugin, "reverb.width").getValue() == Catch::Approx(1.f));
    REQUIRE(workspace->setNodeParameterForAutomation(reverb, "wet", "Wet", "0.72"));
    CHECK(parameter(*plugin, "reverb.wet").getValue() == Catch::Approx(0.72f));

    String source;
    REQUIRE(workspace->addNodeForAutomation("modulationSource", { 200.f, 300.f }, source));
    REQUIRE(workspace->setNodeParameterForAutomation(source, "source", "Source", "constant"));
    REQUIRE(workspace->setNodeParameterForAutomation(source, "constant", "Constant", "0.61"));
    CHECK(parameter(*plugin, "mod.utility01").getValue() == Catch::Approx(0.61f));
    MemoryBlock assigned;
    plugin->getStateInformation(assigned);
    auto state = JSON::parse(assigned.toString());
    CHECK(state["reverb"].toString() == reverb);
    auto* utilities = state["utilities"].getArray();
    REQUIRE(utilities);
    REQUIRE(utilities->size() == 20);
    REQUIRE((*utilities)[0].toString() == source);
    utilities->swap(0, 19);
    state["values"].getDynamicObject()->setProperty("mod.utility20", 0.87f);
    const auto saved = JSON::toString(state);
    editor.reset();
    plugin->setStateInformation(saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
    CHECK(parameter(*plugin, "mod.utility20").getValue() == Catch::Approx(0.87f));
    editor.reset(plugin->createEditor());
    workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    REQUIRE(workspace->setNodeParameterForAutomation(source, "constant", "Constant", "0.31"));
    CHECK(parameter(*plugin, "mod.utility20").getValue() == Catch::Approx(0.31f));
    CHECK(parameter(*plugin, "mod.utility01").getValue() == Catch::Approx(0.61f));
}

TEST_CASE("Cycle 2 binds a delay by kind when the saved session had no target",
        "[cycle-v2][host-automation][plugin-workspace]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    MemoryBlock original;
    plugin->getStateInformation(original);
    auto state = JSON::parse(original.toString());
    auto patch = JSON::parse(state["patch"].toString());
    for (auto& node : *patch["nodes"].getArray()) {
        if (node["id"].toString() == "delay") {
            node.getDynamicObject()->setProperty("id", "echo");
            node["parameters"].getDynamicObject()->setProperty("wet", 0.74);
        }
    }
    for (auto& edge : *patch["edges"].getArray()) {
        for (const auto* key : { "sourceNodeId", "destNodeId" }) {
            if (edge[key].toString() == "delay") {
                edge.getDynamicObject()->setProperty(key, "echo");
            }
        }
    }
    state.getDynamicObject()->setProperty("patch", JSON::toString(patch));
    state.getDynamicObject()->setProperty("delay", "");
    state["values"].getDynamicObject()->setProperty("delay.wet", 0.12);
    const auto saved = JSON::toString(state);
    plugin->setStateInformation(saved.toRawUTF8(), (int) saved.getNumBytesAsUTF8());
    CHECK(parameter(*plugin, "delay.wet").getValue() == Catch::Approx(0.74f));
    MemoryBlock rebound;
    plugin->getStateInformation(rebound);
    CHECK(JSON::parse(rebound.toString())["delay"].toString() == "echo");
}

TEST_CASE("Workspace Space auditions a note and command Space toggles the chosen pattern",
        "[cycle-v2][keyboard][plugin-workspace]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace != nullptr);
    workspace->configurePatternLibrary(File(CYCLE_V2_SOURCE_DIR).getChildFile("content/patterns"), {});
    auto& panel = workspace->performanceKeyboardForAutomation();
    auto& picker = panel.patternPicker();
    REQUIRE(picker.getNumItems() > 1);
    const auto before = workspace->exportGraphJson();
    REQUIRE(panel.baseNote() == 48);
    picker.setSelectedItemIndex(1, sendNotificationSync);
    REQUIRE(picker.getTooltip().contains(picker.getItemText(1)));
    REQUIRE(panel.baseNote() == 48);
    const KeyPress pattern(KeyPress::spaceKey, ModifierKeys::commandModifier, 0);
    const KeyPress note(KeyPress::spaceKey);
    REQUIRE(workspace->getCanvas().keyPressed(note));
    REQUIRE(panel.isPlaying());
    REQUIRE_FALSE(panel.playingPattern());
    REQUIRE(workspace->getCanvas().keyPressed(pattern));
    REQUIRE(panel.playingPattern());
    REQUIRE(workspace->keyPressed(pattern));
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(workspace->keyPressed(note));
    REQUIRE_FALSE(panel.playingPattern());
    REQUIRE(workspace->keyPressed(note));
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(picker.getSelectedItemIndex() == 1);
    REQUIRE(workspace->exportGraphJson() == before);
}

TEST_CASE("Plug-in toolbar steps to adjacent patches and survives editor recreation",
        "[cycle-v2][plugin-workspace][preset-stepper]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto step = [&](const String& id) {
        auto* workspace = findChild<NodeWorkspace>(*editor);
        REQUIRE(workspace);
        auto* stepper = findChild<PresetStepper>(workspace->getCanvas());
        REQUIRE(stepper);
        auto* button = dynamic_cast<Button*>(stepper->findChildWithID(id));
        REQUIRE(button);
        for (int tries = 0; tries < 50 && !button->isEnabled(); ++tries) {
            MessageManager::getInstance()->runDispatchLoopUntil(20);
        }
        REQUIRE(button->isEnabled());
        button->onClick();
    };
    step("preset.next");
    const auto first = plugin->getProgramName(0);
    editor.reset(plugin->createEditor());
    step("preset.next");
    REQUIRE(plugin->getProgramName(0) != first);
    editor.reset(plugin->createEditor());
    step("preset.previous");
    REQUIRE(plugin->getProgramName(0) == first);
}
