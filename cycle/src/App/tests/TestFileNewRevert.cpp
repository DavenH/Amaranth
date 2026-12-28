#include <array>
#include <cstring>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include <App/Doc/Document.h>
#include <App/EditWatcher.h>
#include <App/MeshLibrary.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/CycleTestHarness.h"
#include "../CycleEffectsDocument.h"
#include "../CyclePresetFileCommands.h"
#include "../Directories.h"
#include "../FileManager.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../Util/CycleEnums.h"

namespace {

void settle() {
    for (int iteration = 0; iteration < 8; ++iteration) {
        REQUIRE(juce::MessageManager::getInstance()->runDispatchLoopUntil(1));
    }
}

void receipt(const char* name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_FILE_NEW_REVERT_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_FILE_NEW_REVERT_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalFileNewRevert " << name << " bytes=" << bytes << '\n';
}

struct Fixture final : Document::Listener {
    Fixture() : repo(harness.getRepo()), directory(juce::File::getSpecialLocation(juce::File::tempDirectory)
            .getNonexistentChildFile("cycle-file-new-revert", {}, false)) {
        document().registerSavable(&repo.get<CycleEffectsDocument>("CycleEffectsDocument"));
        REQUIRE(directory.createDirectory().wasOk());
        preset = directory.getChildFile("Session.cyc");
        REQUIRE(juce::File(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/SimpleBass.cyc").copyFileTo(preset));
        REQUIRE(files().openPreset(preset));
        settle();
        document().addListener(this);
        REQUIRE_FALSE(watch().getHaveEdited());
    }
    ~Fixture() {
        for (int remaining = 0; remaining < 4; ++remaining) {
            auto* modal = juce::Component::getCurrentlyModalComponent();
            if (modal == nullptr) {
                break;
            }
            modal->exitModalState(0);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(1);
        }
        document().removeListener(this);
        directory.deleteRecursively();
    }
    Document& document() { return repo.get<Document>("Document"); }
    EditWatcher& watch() { return repo.get<EditWatcher>("EditWatcher"); }
    FileManager& files() { return repo.get<FileManager>("FileManager"); }
    Directories& directories() { return repo.get<Directories>("Directories"); }
    SynthMenuBarModel& menus() { return repo.get<SynthMenuBarModel>("SynthMenuBarModel"); }
    double feedback() { return repo.get<CycDelay>("Delay").parameters().commandValue(CycDelay::Feedback); }
    int rows() { return watch().getUndoManager().getUndoDescriptions().size(); }
    void documentAboutToLoad() override { ++began; }
    void documentHasLoaded() override { ++loaded; }

    void newCommand() {
        auto& manager = repo.get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager();
        const juce::ApplicationCommandTarget::InvocationInfo command(KeyboardInputHandler::CommandNewFile);
        REQUIRE(manager.invoke(command, false));
    }
    void revert() { menus().menuItemSelected(SynthMenuBarModel::RevertToSaved, SynthMenuBarModel::FileMenu); }
    void edit() {
        auto& group = repo.get<DelayUI>("DelayUI").getParamGroup();
        auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
        REQUIRE(knob != nullptr);
        group.sliderDragStarted(knob);
        knob->setValue(0.31, juce::sendNotificationSync);
        knob->setValue(0.73, juce::sendNotificationSync);
        group.sliderDragEnded(knob);
        settle();
        REQUIRE(feedback() == 0.73);
        REQUIRE(watch().getHaveEdited());
        REQUIRE(watch().getUndoManager().canUndo());
    }
    juce::var prompt(const char* title, const juce::StringArray& names) {
        auto* alert = dynamic_cast<juce::AlertWindow*>(juce::Component::getCurrentlyModalComponent());
        REQUIRE(alert != nullptr);
        REQUIRE(alert->getName() == title);
        REQUIRE(alert->getNumButtons() == names.size());
        for (int index = 0; index < names.size(); ++index) {
            REQUIRE(alert->getButton(index)->getButtonText() == names[index]);
        }
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("title", alert->getName());
        result->setProperty("buttons", names);
        return juce::var(result.get());
    }
    void choose(const char* name) {
        auto* alert = dynamic_cast<juce::AlertWindow*>(juce::Component::getCurrentlyModalComponent());
        REQUIRE(alert != nullptr);
        REQUIRE(alert->getButton(name) != nullptr);
        alert->triggerButtonClick(name);
        settle();
        REQUIRE(juce::Component::getCurrentlyModalComponent() == nullptr);
    }
    juce::var state() {
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("file", document().currentFile().getFileName());
        result->setProperty("title", document().getDocumentName());
        result->setProperty("dirty", watch().getHaveEdited());
        result->setProperty("undoRows", rows());
        result->setProperty("canRedo", watch().getUndoManager().canRedo());
        result->setProperty("feedback", feedback());
        result->setProperty("began", began);
        result->setProperty("loaded", loaded);
        return juce::var(result.get());
    }
    void installFactoryAsset() {
        // Explicit fixture installation, after recording unmodified search results.
        // Use the real factory bytes through the actual configured directory.
        const juce::File target(directories().getPresetDir() + "Empty.cyc");
        REQUIRE(target.isAChildOf(juce::File::getSpecialLocation(juce::File::userHomeDirectory)));
        REQUIRE(juce::File(juce::String(CYCLE_SOURCE_DIR) + "/content/presets/empty.cyc").copyFileTo(target));
        REQUIRE(files().findFactoryPresetFile("Empty") == target);
    }

    ColdBootstrapProof::PrivateHome home;
    CycleTestSupport::CycleTestHarness harness;
    SingletonRepo& repo;
    juce::File directory;
    juce::File preset;
    int began {};
    int loaded {};
};

}

TEST_CASE("Original File menu and New command expose actual rows keys and configured factory resolution",
          "[cycle][original-file-new-revert][file-menu]") {
    Fixture fixture;
    const auto context = fixture.document().captureFileContext();
    const auto menu = fixture.menus().getMenuForIndex(SynthMenuBarModel::FileMenu, "File");
    constexpr std::array<int, 13> ids { 0x2000, 0x2001, 0, 0x2002, 0x2003, 0, 5, 0, 6, 7, 8, 0, 10 };
    const std::array<const char*, 13> labels { "New", "Open", "", "Save", "Save as...", "",
            "Revert to saved", "", "Load reference sample...", "Load multisample...", "Unload sample", "", "Exit" };
    juce::Array<juce::var> rows;
    juce::PopupMenu::MenuItemIterator iterator(menu, false);
    std::size_t index {};
    while (iterator.next()) {
        REQUIRE(index < ids.size());
        const auto& item = iterator.getItem();
        REQUIRE(item.itemID == ids[index]);
        REQUIRE(item.text == labels[index]);
        REQUIRE(item.isSeparator == (ids[index] == 0));
        REQUIRE_FALSE(item.isTicked);
        REQUIRE(item.subMenu == nullptr);
        juce::DynamicObject::Ptr row = new juce::DynamicObject();
        row->setProperty("id", item.itemID);
        row->setProperty("text", item.text);
        row->setProperty("separator", item.isSeparator);
        row->setProperty("enabled", item.isEnabled);
        row->setProperty("command", item.commandManager != nullptr);
        rows.add(juce::var(row.get()));
        ++index;
    }
    REQUIRE(index == ids.size());
    auto& keyboard = fixture.repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    juce::ApplicationCommandInfo commandFacts(KeyboardInputHandler::CommandNewFile);
    keyboard.getCommandInfo(commandFacts.commandID, commandFacts);
    REQUIRE(commandFacts.commandID == 0x2000);
    REQUIRE(commandFacts.shortName == "New");
    REQUIRE(commandFacts.description == "Create a new preset.");
    REQUIRE(commandFacts.categoryName == "File");
    REQUIRE(commandFacts.flags == 0);
    REQUIRE(commandFacts.defaultKeypresses.size() == 1);
    REQUIRE(commandFacts.defaultKeypresses[0] == juce::KeyPress('n', juce::ModifierKeys::commandModifier, 0));
    REQUIRE(keyboard.getCommandManager().getKeyMappings()->findCommandForKeyPress(commandFacts.defaultKeypresses[0]) == commandFacts.commandID);
    juce::Array<juce::var> locations;
    for (const auto& directory : fixture.directories().getPresetSearchDirs()) {
        juce::DynamicObject::Ptr item = new juce::DynamicObject();
        item->setProperty("role", directory == fixture.directories().getRepoPresetDir() ? "repository"
                : directory == fixture.directories().getUserPresetDir() ? "user" : "content");
        item->setProperty("upperExists", juce::File(directory + "Empty.cyc").existsAsFile());
        item->setProperty("lowerExists", juce::File(directory + "empty.cyc").existsAsFile());
        locations.add(juce::var(item.get()));
        std::cout << "OriginalFile configured preset directory: " << directory << '\n';
    }
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalFileMenu.v1");
    result->setProperty("rows", rows);
    result->setProperty("newDescription", commandFacts.description);
    result->setProperty("newCategory", commandFacts.categoryName);
    result->setProperty("newKey", commandFacts.defaultKeypresses[0].getKeyCode());
    result->setProperty("newModifiers", commandFacts.defaultKeypresses[0].getModifiers().getRawFlags());
    result->setProperty("locations", locations);
    result->setProperty("upperResolved", fixture.files().findFactoryPresetFile("Empty").getFileName());
    result->setProperty("lowerResolved", fixture.files().findFactoryPresetFile("empty").getFileName());
    fixture.newCommand();
    const bool resolved = fixture.files().findFactoryPresetFile("Empty").existsAsFile();
    REQUIRE(fixture.document().isCurrentFileContext(context) == !resolved);
    result->setProperty("configuredNewLoaded", fixture.loaded != 0);
    result->setProperty("configuredNewPreservedIdentity", fixture.document().isCurrentFileContext(context));
    receipt("file-menu-v1.json", juce::var(result.get()));
}

TEST_CASE("Original New runs real Cancel Discard and Save continuations over the installed factory asset",
          "[cycle][original-file-new-revert][file-new]") {
    Fixture fixture;
    fixture.installFactoryAsset();
    const auto originalFeedback = fixture.feedback();
    fixture.edit();
    const auto dirty = fixture.document().captureFileContext();
    const int rows = fixture.rows();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalFileNew.v1");
    fixture.newCommand();
    result->setProperty("prompt", fixture.prompt("Save Current Preset", { "Save", "Don't Save", "Cancel" }));
    fixture.choose("Cancel");
    REQUIRE(fixture.document().isCurrentFileContext(dirty));
    REQUIRE(fixture.feedback() == 0.73);
    REQUIRE(fixture.rows() == rows);
    REQUIRE(fixture.watch().getHaveEdited());
    result->setProperty("cancel", fixture.state());
    fixture.newCommand();
    fixture.choose("Don't Save");
    REQUIRE_FALSE(fixture.document().isCurrentFileContext(dirty));
    REQUIRE(fixture.document().currentFile().getFileName() == "Empty.cyc");
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    REQUIRE(fixture.rows() == 0);
    REQUIRE_FALSE(fixture.repo.get<CyclePresetFileCommands>("CyclePresetFileCommands").canSaveOverCurrent());
    result->setProperty("discard", fixture.state());
    REQUIRE(fixture.files().openPreset(fixture.preset));
    settle();
    REQUIRE(fixture.feedback() == originalFeedback);
    fixture.edit();
    const auto beforeSave = fixture.document().captureFileContext();
    fixture.newCommand();
    fixture.choose("Save");
    REQUIRE_FALSE(fixture.document().isCurrentFileContext(beforeSave));
    REQUIRE(fixture.document().currentFile().getFileName() == "Empty.cyc");
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    result->setProperty("saveThenNew", fixture.state());
    REQUIRE(fixture.files().openPreset(fixture.preset));
    settle();
    REQUIRE(fixture.feedback() == 0.73);
    result->setProperty("savedFileReload", fixture.state());
    fixture.newCommand();
    settle();
    REQUIRE(juce::Component::getCurrentlyModalComponent() == nullptr);
    REQUIRE(fixture.document().currentFile().getFileName() == "Empty.cyc");
    result->setProperty("cleanNew", fixture.state());
    receipt("file-new-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Revert keeps its dedicated confirmation and reloads the saved current preset",
          "[cycle][original-file-new-revert][file-revert]") {
    Fixture fixture;
    const auto clean = fixture.document().captureFileContext();
    const auto originalFeedback = fixture.feedback();
    fixture.revert();
    REQUIRE(juce::Component::getCurrentlyModalComponent() == nullptr);
    REQUIRE(fixture.document().isCurrentFileContext(clean));
    fixture.edit();
    const auto dirty = fixture.document().captureFileContext();
    const int rows = fixture.rows();
    fixture.revert();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalFileRevert.v1");
    result->setProperty("prompt", fixture.prompt("Revert Current Preset", { "Cancel", "Revert" }));
    fixture.choose("Cancel");
    REQUIRE(fixture.document().isCurrentFileContext(dirty));
    REQUIRE(fixture.feedback() == 0.73);
    REQUIRE(fixture.rows() == rows);
    REQUIRE(fixture.watch().getHaveEdited());
    result->setProperty("cancel", fixture.state());
    fixture.revert();
    fixture.choose("Revert");
    REQUIRE_FALSE(fixture.document().isCurrentFileContext(dirty));
    REQUIRE(fixture.document().currentFile() == fixture.preset);
    REQUIRE(fixture.feedback() == originalFeedback);
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    REQUIRE(fixture.rows() == 0);
    REQUIRE(fixture.began == 1);
    REQUIRE(fixture.loaded == 1);
    result->setProperty("reverted", fixture.state());
    receipt("file-revert-v1.json", juce::var(result.get()));
}
