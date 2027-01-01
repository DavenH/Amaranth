#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "UI/NodeWorkspace.h"
#include "UI/PresetBrowserPage.h"

using namespace CycleV2;

namespace {

template <typename Child>
Child* findChild(Component& parent, const String& id = {}) {
    for (auto* component : parent.getChildren()) {
        if (auto* child = dynamic_cast<Child*>(component); child && (id.isEmpty() || component->getComponentID() == id)) {
            return child;
        }
        if (id.isNotEmpty()) {
            if (auto* match = findChild<Child>(*component, id)) {
                return match;
            }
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

TEST_CASE("Plugin toolbar opens the content browser in the full editor",
        "[cycle-v2][sidebar][plugin-workspace]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace != nullptr);
    REQUIRE(workspace->getBounds() == editor->getLocalBounds());
    auto& canvas = workspace->getCanvas();
    auto& panel = workspace->performanceKeyboardForAutomation();
    auto* stepper = findChild<PresetStepper>(canvas);
    REQUIRE(stepper != nullptr);
    const auto checkToolbar = [&] {
        REQUIRE(panel.getWidth() == editor->getWidth());
        const auto chooser = workspace->getLocalArea(&panel.patternPicker(), panel.patternPicker().getLocalBounds());
        REQUIRE(workspace->getComponentAt(chooser.getCentre()) == &panel.patternPicker());
        REQUIRE(stepper->getRight() <= chooser.getX());
        const auto targets = canvas.palettePointerTargetsForAutomation();
        REQUIRE(targets.size() == 6);
        auto* bar = findChild<MenuBarComponent>(canvas);
        REQUIRE(bar != nullptr);
        for (const auto& [id, bounds] : targets) {
            REQUIRE(canvas.getComponentAt(bounds.getCentre().roundToInt()) == bar);
        }
    };
    checkToolbar();
    stepper->onBrowse();
    auto* browser = findChild<PresetBrowserPage>(*editor);
    REQUIRE(browser != nullptr);
    REQUIRE(browser->isVisible());
    auto* samples = dynamic_cast<Button*>(browser->findChildWithID("presetBrowser.samples"));
    REQUIRE(samples != nullptr);
    samples->onClick();
    REQUIRE(findChild<ReferenceAssetBrowser>(*browser)->isVisible());
    REQUIRE_FALSE(browser->findChildWithID("presetBrowser.viewport")->isVisible());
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
    checkToolbar();
    editor->setSize(1240, 800);
    checkToolbar();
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
    auto& utility = parameter(*plugin, "mod.utility01");
    CHECK(utility.getValue() == Catch::Approx(0.61f));
    utility.setValue(0.47f);
    REQUIRE(workspace->openNodeEditorForAutomation(source));
    auto* field = findChild<TextEditor>(*workspace, "modulation.displayName");
    REQUIRE(field);
    REQUIRE_FALSE(field->getBounds().isEmpty());
    field->setText(" Bow Pressure ", false);
    field->onFocusLost();
    CHECK(utility.getName(100) == "Bow Pressure");
    CHECK(utility.getName(3) == "Bow");
    CHECK(utility.getValue() == Catch::Approx(0.47f));
    REQUIRE(workspace->undoForAutomation());
    CHECK(utility.getName(100) == "Modulation Utility 01");
    REQUIRE(workspace->redoForAutomation());
    CHECK(utility.getName(100) == "Bow Pressure");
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
    CHECK(utility.getName(100) == "Modulation Utility 01");
    auto& reassigned = parameter(*plugin, "mod.utility20");
    CHECK(reassigned.getValue() == Catch::Approx(0.87f));
    CHECK(reassigned.getName(100) == "Bow Pressure");
    editor.reset(plugin->createEditor());
    workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    REQUIRE(workspace->setNodeParameterForAutomation(source, "constant", "Constant", "0.31"));
    CHECK(parameter(*plugin, "mod.utility20").getValue() == Catch::Approx(0.31f));
    CHECK(utility.getValue() == Catch::Approx(0.47f));
    REQUIRE(workspace->setNodeParameterForAutomation(source, "displayName", "Display Name", "  "));
    CHECK(reassigned.getName(100) == "Modulation Utility 20");
    REQUIRE(workspace->undoForAutomation());
    REQUIRE(workspace->setNodeParameterForAutomation(source, "source", "Source", "velocity"));
    CHECK(reassigned.getName(100) == "Modulation Utility 20");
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

TEST_CASE("Workspace Space toggles the last audition button through stops and pattern changes",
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
    REQUIRE_FALSE(workspace->getCanvas().keyPressed(pattern));
    REQUIRE_FALSE(panel.playingPattern());
    panel.toggleAudition(true);
    REQUIRE(panel.playingPattern());
    REQUIRE(workspace->keyPressed(note));
    REQUIRE_FALSE(panel.isPlaying());
    picker.setSelectedItemIndex(0, sendNotificationSync);
    REQUIRE(workspace->keyPressed(note));
    REQUIRE(panel.playingPattern());
    panel.toggleAudition(false);
    REQUIRE_FALSE(panel.playingPattern());
    REQUIRE(workspace->keyPressed(note));
    REQUIRE_FALSE(panel.isPlaying());
    REQUIRE(workspace->keyPressed(note));
    REQUIRE(panel.isPlaying());
    REQUIRE_FALSE(panel.playingPattern());
    REQUIRE(picker.getSelectedItemIndex() == 0);
    REQUIRE(workspace->exportGraphJson() == before);
}

TEST_CASE("Canvas history buttons follow shortcuts and divergent edits",
        "[cycle-v2][plugin-workspace][history-buttons]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace != nullptr);
    auto& canvas = workspace->getCanvas();
    auto* undo = dynamic_cast<Button*>(canvas.findChildWithID("history.undo"));
    auto* redo = dynamic_cast<Button*>(canvas.findChildWithID("history.redo"));
    REQUIRE(undo != nullptr);
    REQUIRE(redo != nullptr);
    REQUIRE_FALSE(undo->isEnabled());
    REQUIRE_FALSE(redo->isEnabled());
    String id;
    REQUIRE(workspace->addNodeForAutomation("reverb", { 400.f, 300.f }, id));
    REQUIRE(undo->isEnabled());
    undo->onClick();
    REQUIRE_FALSE(undo->isEnabled());
    REQUIRE(redo->isEnabled());
    redo->onClick();
    REQUIRE(undo->isEnabled());
    REQUIRE_FALSE(redo->isEnabled());
    REQUIRE(canvas.keyPressed(KeyPress('z', ModifierKeys::commandModifier, 'z')));
    REQUIRE(redo->isEnabled());
    REQUIRE(workspace->addNodeForAutomation("compressor", { 320.f, 200.f }, id));
    REQUIRE_FALSE(redo->isEnabled());
}

TEST_CASE("Workspace audition note follows preset changes and survives a save",
        "[cycle-v2][plugin-workspace][audition-note]") {
    ScopedJuceInitialiser_GUI gui;
    std::unique_ptr<AudioProcessor> plugin(createPluginFilter());
    std::unique_ptr<AudioProcessorEditor> editor(plugin->createEditor());
    auto* workspace = findChild<NodeWorkspace>(*editor);
    REQUIRE(workspace);
    auto& keyboard = workspace->performanceKeyboardForAutomation();
    const int original = keyboard.previewNote();
    const int selected = keyboard.baseNote() + (original == keyboard.baseNote() ? 1 : 0);
    TemporaryFile legacy(".cyclegraph");
    TemporaryFile patch(".cyclegraph");
    REQUIRE(workspace->saveGraphToFile(legacy.getFile()));
    REQUIRE(workspace->performanceSelectPreviewNoteForAutomation(selected));
    REQUIRE(workspace->saveGraphToFile(patch.getFile()));
    REQUIRE(workspace->loadGraphFromFile(legacy.getFile()));
    REQUIRE(keyboard.previewNote() == original);
    REQUIRE(workspace->loadGraphFromFile(patch.getFile()));
    REQUIRE(keyboard.previewNote() == selected);
    REQUIRE(workspace->getCanvas().previewMidiNote() == selected);
    REQUIRE(workspace->undoForAutomation());
    REQUIRE(keyboard.previewNote() == original);
    REQUIRE(workspace->redoForAutomation());
    REQUIRE(keyboard.previewNote() == selected);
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
