#include <array>
#include <cstddef>
#include <cstring>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>

#include "Support/CycleTestHarness.h"
#include "../KeyboardInputHandler.h"
#include "../../UI/Panels/SynthMenuBarModel.h"

namespace {

struct CommandFact {
    int id;
    const char* label;
    const char* description;
    const char* category;
    std::array<int, 2> keys;
    int keyCount;
};

// Literal original outputs, independent of the proposed shared descriptors.
const std::array<CommandFact, 6> commands {{
    { 0x2008, "Toggle playback", "Start or stop playback.", "Transport", { ' ', juce::KeyPress::returnKey }, 2 },
    { 0x2009, "Start", "Move transport to start.", "Transport", { juce::KeyPress::homeKey, 0 }, 1 },
    { 0x200a, "End", "Move transport to end.", "Transport", { juce::KeyPress::endKey, 0 }, 1 },
    { 0x2011, "Previous preset", "Select the previous preset.", "Navigation", { juce::KeyPress::rewindKey, 0 }, 1 },
    { 0x2010, "Next preset", "Select the next preset.", "Navigation", { juce::KeyPress::fastForwardKey, 0 }, 1 },
    { 0x2018, "Preset browser", "Show the preset browser.", "File", { 'p', 0 }, 1 }
}};

void receipt(const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto byteCount = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_TRANSPORT_MENU_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile("transport-menu-v1.json").loadFileAsData(expected));
        REQUIRE(expected.getSize() == byteCount);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), byteCount) == 0);
    }
    const auto evidence = juce::SystemStats::getEnvironmentVariable("CYCLE_TRANSPORT_MENU_EVIDENCE_DIR", {});
    if (evidence.isNotEmpty()) {
        const juce::File directory(evidence);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile("transport-menu-v1.json").replaceWithData(content.toRawUTF8(), byteCount));
    }
    std::cout << "OriginalTransportMenu rows=8 commands=6 bytes=" << byteCount << '\n';
}

}

TEST_CASE("Original Transport menu retains actual command rows flags and default key mappings",
          "[cycle][original-transport-menu]") {
    CycleTestSupport::CycleTestHarness harness;
    auto& repo = harness.getRepo();
    auto& model = repo.get<SynthMenuBarModel>("SynthMenuBarModel");
    auto& keyboard = repo.get<KeyboardInputHandler>("KeyboardInputHandler");
    auto& manager = keyboard.getCommandManager();
    auto& settings = repo.get<Settings>("Settings");
    auto& watcher = repo.get<EditWatcher>("EditWatcher");
    const bool modified = watcher.getHaveEdited();
    const bool canUndo = watcher.getUndoManager().canUndo();
    const bool canRedo = watcher.getUndoManager().canRedo();
    const auto names = model.getMenuBarNames();
    REQUIRE(names == juce::StringArray { "File", "Edit", "Transport", "View", "Audio", "Help" });
    REQUIRE(SynthMenuBarModel::TransportMenu == 2);
    settings.getGlobalSetting(AppSettings::LastPopupClickedHorz) = 1;
    settings.getGlobalSetting(AppSettings::LastPopupClickedTransp) = 1;
    const auto menu = model.getMenuForIndex(SynthMenuBarModel::TransportMenu, names[2]);
    REQUIRE(settings.getGlobalSettingValue(AppSettings::LastPopupClickedHorz) == 0);
    REQUIRE(settings.getGlobalSettingValue(AppSettings::LastPopupClickedTransp) == 0);
    REQUIRE(menu.getNumItems() == 6);
    REQUIRE(menu.containsAnyActiveItems());
    constexpr std::array<int, 8> rowIds { 0x2008, 0, 0x2009, 0x200a, 0, 0x2011, 0x2010, 0x2018 };
    const std::array<int, 6> declaredIds {
        KeyboardInputHandler::CommandTogglePlayback, KeyboardInputHandler::CommandTransportToStart,
        KeyboardInputHandler::CommandTransportToEnd, KeyboardInputHandler::CommandPreviousPreset,
        KeyboardInputHandler::CommandNextPreset, KeyboardInputHandler::CommandShowPresetBrowser
    };
    juce::DynamicObject::Ptr root = new juce::DynamicObject();
    root->setProperty("schema", "OriginalTransportMenu.v1");
    root->setProperty("menus", names);
    root->setProperty("menuIndex", int(SynthMenuBarModel::TransportMenu));
    root->setProperty("itemCount", menu.getNumItems());
    juce::Array<juce::var> rows;
    juce::PopupMenu::MenuItemIterator iterator(menu, false);
    std::size_t rowIndex = 0;
    std::size_t commandIndex = 0;
    while (iterator.next()) {
        INFO("row=" << rowIndex);
        REQUIRE(rowIndex < rowIds.size());
        const auto& item = iterator.getItem();
        REQUIRE(item.itemID == rowIds[rowIndex]);
        REQUIRE(item.isSeparator == (rowIndex == 1 || rowIndex == 4));
        REQUIRE(item.isEnabled);
        REQUIRE_FALSE(item.isTicked);
        REQUIRE_FALSE(item.isSectionHeader);
        REQUIRE_FALSE(item.shouldBreakAfter);
        REQUIRE(item.subMenu == nullptr);
        REQUIRE(item.image == nullptr);
        REQUIRE(item.customComponent == nullptr);
        REQUIRE(item.customCallback == nullptr);
        REQUIRE_FALSE(bool(item.action));
        juce::DynamicObject::Ptr row = new juce::DynamicObject();
        row->setProperty("id", item.itemID);
        row->setProperty("text", item.text);
        row->setProperty("separator", item.isSeparator);
        row->setProperty("enabled", item.isEnabled);
        row->setProperty("ticked", item.isTicked);
        row->setProperty("sectionHeader", item.isSectionHeader);
        row->setProperty("columnBreak", item.shouldBreakAfter);
        row->setProperty("commandManager", item.commandManager == &manager);
        // Unshown PopupMenu items have not had their display shortcut filled by layout.
        row->setProperty("unshownShortcut", item.shortcutKeyDescription);
        if (item.isSeparator) {
            REQUIRE(item.text.isEmpty());
            REQUIRE(item.commandManager == nullptr);
        } else {
            REQUIRE(commandIndex < commands.size());
            const auto& expected = commands[commandIndex];
            REQUIRE(declaredIds[commandIndex] == expected.id);
            REQUIRE(item.text == expected.label);
            REQUIRE(item.commandManager == &manager);
            juce::ApplicationCommandInfo info(item.itemID);
            keyboard.getCommandInfo(item.itemID, info);
            const auto* registered = manager.getCommandForID(item.itemID);
            REQUIRE(registered != nullptr);
            REQUIRE(info.commandID == expected.id);
            REQUIRE(info.shortName == expected.label);
            REQUIRE(info.description == expected.description);
            REQUIRE(info.categoryName == expected.category);
            REQUIRE(info.flags == 0);
            REQUIRE(registered->shortName == info.shortName);
            REQUIRE(registered->description == info.description);
            REQUIRE(registered->categoryName == info.categoryName);
            REQUIRE(registered->flags == info.flags);
            REQUIRE(registered->defaultKeypresses == info.defaultKeypresses);
            juce::ApplicationCommandInfo targetInfo(item.itemID);
            const auto* target = manager.getTargetForCommand(item.itemID, targetInfo);
            REQUIRE(target == static_cast<juce::ApplicationCommandTarget*>(&keyboard));
            REQUIRE(info.defaultKeypresses.size() == expected.keyCount);
            const auto assigned = manager.getKeyMappings()->getKeyPressesAssignedToCommand(item.itemID);
            REQUIRE(assigned == info.defaultKeypresses);
            row->setProperty("description", info.description);
            row->setProperty("category", info.categoryName);
            row->setProperty("flags", info.flags);
            row->setProperty("keyboardTarget", target == static_cast<juce::ApplicationCommandTarget*>(&keyboard));
            juce::Array<juce::var> keys;
            for (int index = 0; index < info.defaultKeypresses.size(); ++index) {
                const auto key = info.defaultKeypresses[index];
                const juce::KeyPress literal(expected.keys[std::size_t(index)], juce::ModifierKeys(), 0);
                REQUIRE(key == literal);
                REQUIRE(key.getModifiers().getRawFlags() == 0);
                REQUIRE(manager.getKeyMappings()->findCommandForKeyPress(key) == item.itemID);
                juce::DynamicObject::Ptr keyFacts = new juce::DynamicObject();
                keyFacts->setProperty("code", key.getKeyCode());
                keyFacts->setProperty("modifiers", key.getModifiers().getRawFlags());
                keyFacts->setProperty("character", int(key.getTextCharacter()));
                keyFacts->setProperty("description", key.getTextDescription());
                keys.add(juce::var(keyFacts.get()));
            }
            row->setProperty("keys", keys);
            ++commandIndex;
        }
        rows.add(juce::var(row.get()));
        ++rowIndex;
    }
    REQUIRE(rowIndex == rowIds.size());
    REQUIRE(commandIndex == commands.size());
    REQUIRE(watcher.getHaveEdited() == modified);
    REQUIRE(watcher.getUndoManager().canUndo() == canUndo);
    REQUIRE(watcher.getUndoManager().canRedo() == canRedo);
    root->setProperty("rowCount", int(rowIndex));
    root->setProperty("rows", rows);
    receipt(juce::var(root.get()));
}
