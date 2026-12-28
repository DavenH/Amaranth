#include <array>
#include <cstring>
#include <iostream>
#include <utility>

#include <catch2/catch_test_macros.hpp>

#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/CycleTestHarness.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../Util/CycleEnums.h"

namespace {

void receipt(const char* name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_AUDIO_MENU_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_AUDIO_MENU_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalAudioMenu " << name << " bytes=" << bytes << '\n';
}

struct Row {
    int id;
    const char* text;
    bool separator;
};

struct Fixture {
    Fixture() {
        watch().reset();
        REQUIRE(settings().getDocumentSettingValue(DocSettings::Declick) == 1);
        REQUIRE(settings().getDocumentSettingValue(DocSettings::PitchBendRange) == 2);
    }

    SingletonRepo& repo() { return harness.getRepo(); }
    Settings& settings() { return repo().get<Settings>("Settings"); }
    EditWatcher& watch() { return repo().get<EditWatcher>("EditWatcher"); }
    SynthMenuBarModel& menus() { return repo().get<SynthMenuBarModel>("SynthMenuBarModel"); }
    KeyboardInputHandler& keyboard() { return repo().get<KeyboardInputHandler>("KeyboardInputHandler"); }

    void choose(int id) { menus().menuItemSelected(id, SynthMenuBarModel::AudioMenu); }

    void invoke(int id) {
        const juce::ApplicationCommandTarget::InvocationInfo command(id);
        REQUIRE(keyboard().getCommandManager().invoke(command, false));
    }

    juce::var rows(const juce::PopupMenu& menu, bool submenu = false) {
        constexpr std::array<Row, 4> root {{
            { 2, "Declick", false }, { 0, "", true },
            { 0, "Pitch Bend Range", false }, { 1, "Modulation Matrix...", false }
        }};
        constexpr std::array<Row, 3> ranges {{
            { 3, "+- 2", false }, { 4, "+- 6", false }, { 5, "+- 12", false }
        }};
        constexpr std::array<int, 3> rangeValues { 2, 6, 12 };
        juce::Array<juce::var> result;
        juce::PopupMenu::MenuItemIterator iterator(menu, false);
        std::size_t index {};
        while (iterator.next()) {
            CAPTURE(submenu, index);
            REQUIRE(index < (submenu ? ranges.size() : root.size()));
            const auto& expected = submenu ? ranges[index] : root[index];
            const auto& item = iterator.getItem();
            REQUIRE(item.itemID == expected.id);
            REQUIRE(item.text == expected.text);
            REQUIRE(item.isSeparator == expected.separator);
            REQUIRE(item.commandManager == nullptr);
            REQUIRE(item.shortcutKeyDescription.isEmpty());
            if (!item.isSeparator) {
                REQUIRE(item.isEnabled);
            }
            const bool hasSubmenu = !submenu && index == 2;
            REQUIRE(bool(item.subMenu) == hasSubmenu);
            const bool checked = submenu
                    ? settings().getDocumentSettingValue(DocSettings::PitchBendRange) == rangeValues[index]
                    : index == 0 && settings().getDocumentSettingValue(DocSettings::Declick) == 1;
            REQUIRE(item.isTicked == checked);
            if (item.itemID != 0) {
                REQUIRE(keyboard().getCommandManager().getCommandForID(item.itemID) == nullptr);
            }
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("id", item.itemID);
            row->setProperty("label", item.text);
            row->setProperty("separator", item.isSeparator);
            row->setProperty("enabled", item.isEnabled);
            row->setProperty("checked", item.isTicked);
            row->setProperty("shortcut", item.shortcutKeyDescription);
            if (hasSubmenu) {
                row->setProperty("children", rows(*item.subMenu, true));
            }
            result.add(juce::var(row.get()));
            ++index;
        }
        REQUIRE(index == (submenu ? ranges.size() : root.size()));
        return result;
    }

    juce::var capture() {
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("rows", rows(menus().getMenuForIndex(SynthMenuBarModel::AudioMenu, "Audio")));
        result->setProperty("declick", settings().getDocumentSettingValue(DocSettings::Declick));
        result->setProperty("range", settings().getDocumentSettingValue(DocSettings::PitchBendRange));
        result->setProperty("dirty", watch().getHaveEdited());
        result->setProperty("canUndo", watch().getUndoManager().canUndo());
        result->setProperty("canRedo", watch().getUndoManager().canRedo());
        result->setProperty("undo", watch().getUndoManager().getUndoDescription());
        result->setProperty("redo", watch().getUndoManager().getRedoDescription());
        result->setProperty("transactions", watch().getUndoManager().getUndoDescriptions());
        return juce::var(result.get());
    }

    CycleTestSupport::CycleTestHarness harness;
};

}

TEST_CASE("Original Audio menu retains literal options ticks and untracked no-op behavior",
          "[cycle][original-audio-menu][options]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalAudioMenu.options.v1");
    result->setProperty("default", fixture.capture());
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    const auto copies = MeshOperationDiagnostics::counts();
    fixture.choose(SynthMenuBarModel::BendRange2);
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    result->setProperty("unchangedDefaultRange", fixture.capture());
    fixture.choose(SynthMenuBarModel::Declick);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 0);
    REQUIRE(fixture.watch().getHaveEdited());
    result->setProperty("declickOff", fixture.capture());
    fixture.choose(SynthMenuBarModel::Declick);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 1);
    result->setProperty("declickOn", fixture.capture());
    const std::array<std::pair<int, int>, 3> ranges {{
        { SynthMenuBarModel::BendRange6, 6 }, { SynthMenuBarModel::BendRange12, 12 },
        { SynthMenuBarModel::BendRange2, 2 }
    }};
    juce::Array<juce::var> selected;
    for (const auto& [id, range] : ranges) {
        fixture.watch().reset();
        fixture.choose(id);
        REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::PitchBendRange) == range);
        REQUIRE(fixture.watch().getHaveEdited());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canRedo());
        selected.add(fixture.capture());
        fixture.watch().reset();
        fixture.choose(id);
        REQUIRE_FALSE(fixture.watch().getHaveEdited());
        selected.add(fixture.capture());
    }
    result->setProperty("rangesAndRepeatedNoops", selected);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    receipt("audio-menu-options-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Audio options survive real Delay Undo Redo and existing Settings codecs",
          "[cycle][original-audio-menu][history][persistence]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    auto& group = fixture.repo().get<DelayUI>("DelayUI").getParamGroup();
    auto* knob = group.getKnob<juce::Slider>(CycDelay::Feedback);
    REQUIRE(knob != nullptr);
    const double original = knob->getValue();
    group.sliderDragStarted(knob);
    knob->setValue(0.31, juce::sendNotificationSync);
    knob->setValue(0.73, juce::sendNotificationSync);
    group.sliderDragEnded(knob);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == 1);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalAudioMenu.historyCodec.v1");
    result->setProperty("delayGesture", fixture.capture());
    fixture.choose(SynthMenuBarModel::Declick);
    fixture.choose(SynthMenuBarModel::BendRange12);
    result->setProperty("optionsEdited", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == original);
    REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
    REQUIRE(fixture.watch().getUndoManager().canRedo());
    REQUIRE(fixture.watch().getHaveEdited());
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 0);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::PitchBendRange) == 12);
    result->setProperty("delayUndone", fixture.capture());
    const auto redo = fixture.watch().getUndoManager().getRedoDescription();
    fixture.choose(SynthMenuBarModel::BendRange12);
    REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
    result->setProperty("repeatDuringRedo", fixture.capture());
    fixture.choose(SynthMenuBarModel::BendRange6);
    fixture.choose(SynthMenuBarModel::Declick);
    REQUIRE(fixture.watch().getUndoManager().canRedo());
    REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
    result->setProperty("optionsChangedDuringRedo", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 1);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::PitchBendRange) == 6);
    result->setProperty("delayRedone", fixture.capture());

    const auto json = fixture.settings().writeJSON();
    juce::XmlElement xml("Preset");
    fixture.settings().writeXML(&xml);
    result->setProperty("savedSettingsJSON", json);
    result->setProperty("savedSettingsXML", xml.toString());
    for (const bool useXML : { false, true }) {
        fixture.choose(SynthMenuBarModel::Declick);
        fixture.choose(SynthMenuBarModel::BendRange2);
        REQUIRE((useXML ? fixture.settings().readXML(&xml) : fixture.settings().readJSON(json)));
        REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 1);
        REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::PitchBendRange) == 6);
        result->setProperty(useXML ? "xmlRestored" : "jsonRestored", fixture.capture());
    }
    juce::DynamicObject::Ptr custom = new juce::DynamicObject();
    custom->setProperty("Declick", 3);
    custom->setProperty("PitchBendRange", 7);
    REQUIRE(fixture.settings().readJSON(juce::var(custom.get())));
    fixture.watch().reset();
    result->setProperty("nonstandardLoadedRange", fixture.capture());
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 3);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::PitchBendRange) == 7);
    REQUIRE_FALSE(fixture.watch().getHaveEdited());
    fixture.choose(SynthMenuBarModel::Declick);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 2);
    REQUIRE(fixture.watch().getHaveEdited());
    result->setProperty("nonstandardDeclickXor", fixture.capture());
    juce::DynamicObject::Ptr missing = new juce::DynamicObject();
    REQUIRE(fixture.settings().readJSON(juce::var(missing.get())));
    const juce::XmlElement absent("Preset");
    REQUIRE_FALSE(fixture.settings().readXML(&absent));
    fixture.settings().readMissingJSON();
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::Declick) == 2);
    REQUIRE(fixture.settings().getDocumentSettingValue(DocSettings::PitchBendRange) == 7);
    result->setProperty("missingSettingsRetainLoadedValues", fixture.capture());
    receipt("audio-menu-history-codec-v1.json", juce::var(result.get()));
}
