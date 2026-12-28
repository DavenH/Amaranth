#include <array>
#include <cstring>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include <App/EditWatcher.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshOperationDiagnostics.h>
#include <Design/Updating/Updater.h>
#include <UI/Panels/PanelDirtyState.h>
#include <UI/Panels/ScalarSurfaceMaterial.h>

#include "Support/ColdBootstrapTestHome.h"
#include "Support/CycleTestHarness.h"
#include "../KeyboardInputHandler.h"
#include "../../Audio/Effects/Delay.h"
#include "../../UI/Effects/DelayUI.h"
#include "../../UI/Panels/SynthMenuBarModel.h"
#include "../../UI/VertexPanels/Waveform3D.h"
#include "../../Util/CycleEnums.h"

namespace {

void receipt(const char* name, const juce::var& facts) {
    const auto content = juce::JSON::toString(facts, false) + "\n";
    const auto bytes = std::size_t(content.getNumBytesAsUTF8());
    const auto original = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_SURFACE_COLOUR_ORIGINAL_DIR", {});
    if (original.isNotEmpty()) {
        juce::MemoryBlock expected;
        REQUIRE(juce::File(original).getChildFile(name).loadFileAsData(expected));
        REQUIRE(expected.getSize() == bytes);
        REQUIRE(std::memcmp(expected.getData(), content.toRawUTF8(), bytes) == 0);
    }
    const auto output = juce::SystemStats::getEnvironmentVariable("CYCLE_TIME_SURFACE_COLOUR_EVIDENCE_DIR", {});
    if (output.isNotEmpty()) {
        const juce::File directory(output);
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(directory.getChildFile(name).replaceWithData(content.toRawUTF8(), bytes));
    }
    std::cout << "OriginalTimeSurfaceColour " << name << " bytes=" << bytes << '\n';
}

struct Row {
    int id;
    const char* label;
};

struct Fixture {
    Fixture() {
        repo().get<Updater>("Updater").setThrottling(false, 0);
        watch().reset();
        REQUIRE(savedStyle() == 2);
        REQUIRE(int(ScalarSurfaceMaterial::timeSurfaceStyle()) == 2);
    }

    SingletonRepo& repo() { return harness.getRepo(); }
    Settings& settings() { return repo().get<Settings>("Settings"); }
    EditWatcher& watch() { return repo().get<EditWatcher>("EditWatcher"); }
    Waveform3D& surface() { return repo().get<Waveform3D>("Waveform3D"); }
    SynthMenuBarModel& menus() { return repo().get<SynthMenuBarModel>("SynthMenuBarModel"); }
    int savedStyle() { return settings().getDocumentSettingValue(DocSettings::TimeSurfaceStyle); }

    void choose(int saved) { menus().menuItemSelected(2000 + saved, SynthMenuBarModel::ViewMenu); }

    void invoke(int id) {
        const juce::ApplicationCommandTarget::InvocationInfo command(id);
        REQUIRE(repo().get<KeyboardInputHandler>("KeyboardInputHandler").getCommandManager().invoke(command, false));
    }

    void acknowledgeBakeRequest() {
        // Observe subsequent original invalidation requests without pretending
        // the headless fixture performed an OpenGL surface bake.
        surface().getDirtyState().clear(PanelDirtyState::Flag::SurfaceCache);
    }

    juce::var rows(const juce::PopupMenu& menu, int group) {
        constexpr std::array<Row, 7> canonical {{
            { 2007, "Greyscale" }, { 2005, "Icy Hot" }, { 2002, "Blues" }, { 2013, "Bullion" },
            { 0, "" }, { 0, "Experimental" }, { 0, "Legacy" }
        }};
        constexpr std::array<Row, 5> experimental {{
            { 2012, "Recipe 19" }, { 2011, "Recipe 18" }, { 2010, "Recipe 17" },
            { 2009, "Recipe 16" }, { 2008, "Recipe 15" }
        }};
        constexpr std::array<Row, 5> legacy {{
            { 2006, "Icy-hot 14" }, { 2000, "Bipolar + Detail" }, { 2003, "Bipolar (Colour Only)" },
            { 2004, "Bipolar Shaded" }, { 2001, "Blue Depth + Directional Detail" }
        }};
        const std::size_t count = group == 0 ? canonical.size() : experimental.size();
        juce::Array<juce::var> result;
        juce::PopupMenu::MenuItemIterator iterator(menu, false);
        std::size_t index {};
        while (iterator.next()) {
            CAPTURE(group, index);
            REQUIRE(index < count);
            const auto& expected = group == 0 ? canonical[index] : group == 1 ? experimental[index] : legacy[index];
            const auto& item = iterator.getItem();
            REQUIRE(item.itemID == expected.id);
            REQUIRE(item.text == expected.label);
            REQUIRE(item.isSeparator == (group == 0 && index == 4));
            REQUIRE(item.commandManager == nullptr);
            REQUIRE(item.shortcutKeyDescription.isEmpty());
            const bool nested = group == 0 && index >= 5;
            REQUIRE(bool(item.subMenu) == nested);
            if (!item.isSeparator) {
                REQUIRE(item.isEnabled);
            }
            REQUIRE(item.isTicked == (item.itemID >= 2000
                    && item.itemID - 2000 == int(ScalarSurfaceMaterial::timeSurfaceStyle())));
            juce::DynamicObject::Ptr row = new juce::DynamicObject();
            row->setProperty("id", item.itemID);
            row->setProperty("label", item.text);
            row->setProperty("separator", item.isSeparator);
            row->setProperty("enabled", item.isEnabled);
            row->setProperty("checked", item.isTicked);
            row->setProperty("shortcut", item.shortcutKeyDescription);
            if (nested) {
                row->setProperty("children", rows(*item.subMenu, index == 5 ? 1 : 2));
            }
            result.add(juce::var(row.get()));
            ++index;
        }
        REQUIRE(index == count);
        return result;
    }

    juce::var capture() {
        const auto view = menus().getMenuForIndex(SynthMenuBarModel::ViewMenu, "View");
        juce::PopupMenu::MenuItemIterator iterator(view, false);
        juce::var colourRows;
        int found {};
        while (iterator.next()) {
            if (iterator.getItem().text == "Time Surface Colour") {
                REQUIRE(iterator.getItem().subMenu != nullptr);
                colourRows = rows(*iterator.getItem().subMenu, 0);
                ++found;
            }
        }
        REQUIRE(found == 1);
        juce::DynamicObject::Ptr result = new juce::DynamicObject();
        result->setProperty("rows", colourRows);
        result->setProperty("savedStyle", savedStyle());
        result->setProperty("effectiveStyle", int(ScalarSurfaceMaterial::timeSurfaceStyle()));
        result->setProperty("bakeRequested", surface().isDirty(PanelDirtyState::Flag::SurfaceCache));
        result->setProperty("gradientSize", int(surface().getGradientColours().size()));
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

TEST_CASE("Original Time Surface Colour exposes all fourteen grouped choices and same-style dirty semantics",
          "[cycle][original-time-surface-colour][menu]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    fixture.acknowledgeBakeRequest();
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalTimeSurfaceColour.menu.v1");
    result->setProperty("default", fixture.capture());
    const auto copies = MeshOperationDiagnostics::counts();
    constexpr std::array<int, 14> styles { 7, 5, 2, 13, 12, 11, 10, 9, 8, 6, 0, 3, 4, 1 };
    juce::Array<juce::var> choices;
    for (const int style : styles) {
        fixture.watch().reset();
        fixture.acknowledgeBakeRequest();
        fixture.choose(style);
        REQUIRE(fixture.savedStyle() == style);
        REQUIRE(int(ScalarSurfaceMaterial::timeSurfaceStyle()) == style);
        REQUIRE(fixture.surface().isDirty(PanelDirtyState::Flag::SurfaceCache));
        REQUIRE(fixture.watch().getHaveEdited());
        REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
        choices.add(fixture.capture());
        fixture.watch().reset();
        fixture.acknowledgeBakeRequest();
        const auto gradient = fixture.surface().getGradientColours();
        fixture.choose(style);
        REQUIRE(fixture.watch().getHaveEdited());
        REQUIRE_FALSE(fixture.surface().isDirty(PanelDirtyState::Flag::SurfaceCache));
        REQUIRE(fixture.surface().getGradientColours() == gradient);
        choices.add(fixture.capture());
    }
    result->setProperty("choicesAndRepeats", choices);
    const auto after = MeshOperationDiagnostics::counts();
    REQUIRE(after.deepMeshCopies == copies.deepMeshCopies);
    REQUIRE(after.ownerEntriesCopied == copies.ownerEntriesCopied);
    REQUIRE(after.xmlWrites == copies.xmlWrites);
    REQUIRE(after.jsonWrites == copies.jsonWrites);
    receipt("time-surface-colour-menu-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Time Surface Colour retains real Delay Undo Redo and its redo branch",
          "[cycle][original-time-surface-colour][history]") {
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
    REQUIRE(fixture.watch().getUndoManager().getUndoDescriptions().size() == 1);
    fixture.choose(7);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalTimeSurfaceColour.history.v1");
    result->setProperty("delayAndStyle", fixture.capture());
    fixture.invoke(KeyboardInputHandler::CommandUndo);
    REQUIRE(knob->getValue() == original);
    REQUIRE_FALSE(fixture.watch().getUndoManager().canUndo());
    REQUIRE(fixture.watch().getHaveEdited());
    REQUIRE(fixture.savedStyle() == 7);
    result->setProperty("delayUndone", fixture.capture());
    const auto redo = fixture.watch().getUndoManager().getRedoDescription();
    fixture.acknowledgeBakeRequest();
    fixture.choose(7);
    REQUIRE_FALSE(fixture.surface().isDirty(PanelDirtyState::Flag::SurfaceCache));
    REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
    result->setProperty("sameStyleDuringRedo", fixture.capture());
    fixture.choose(13);
    REQUIRE(fixture.watch().getUndoManager().getRedoDescription() == redo);
    fixture.invoke(KeyboardInputHandler::CommandRedo);
    REQUIRE(knob->getValue() == 0.73);
    REQUIRE(fixture.savedStyle() == 13);
    result->setProperty("delayRedone", fixture.capture());
    receipt("time-surface-colour-history-v1.json", juce::var(result.get()));
}

TEST_CASE("Original Time Surface Colour codecs reset missing style and expose effective unknown-value fallback",
          "[cycle][original-time-surface-colour][persistence][fallback]") {
    ColdBootstrapProof::PrivateHome home;
    Fixture fixture;
    fixture.choose(13);
    const auto json = fixture.settings().writeJSON();
    juce::XmlElement xml("Preset");
    fixture.settings().writeXML(&xml);
    juce::DynamicObject::Ptr result = new juce::DynamicObject();
    result->setProperty("schema", "OriginalTimeSurfaceColour.codec.v1");
    result->setProperty("savedJSON", json);
    for (const bool useXML : { false, true }) {
        fixture.choose(7);
        REQUIRE((useXML ? fixture.settings().readXML(&xml) : fixture.settings().readJSON(json)));
        fixture.surface().documentHasLoaded();
        REQUIRE(fixture.savedStyle() == 13);
        REQUIRE(int(ScalarSurfaceMaterial::timeSurfaceStyle()) == 13);
        result->setProperty(useXML ? "xmlRestored" : "jsonRestored", fixture.capture());
    }
    juce::DynamicObject::Ptr unknown = new juce::DynamicObject();
    unknown->setProperty("TimeSurfaceStyle", 99);
    REQUIRE(fixture.settings().readJSON(juce::var(unknown.get())));
    REQUIRE(fixture.savedStyle() == 99);
    result->setProperty("unknownBeforeDocumentNotification", fixture.capture());
    fixture.surface().documentHasLoaded();
    REQUIRE(fixture.savedStyle() == 99);
    REQUIRE(int(ScalarSurfaceMaterial::timeSurfaceStyle()) == 2);
    result->setProperty("unknownEffectiveFallback", fixture.capture());
    fixture.watch().reset();
    fixture.acknowledgeBakeRequest();
    fixture.choose(2);
    REQUIRE(fixture.savedStyle() == 2);
    REQUIRE(fixture.watch().getHaveEdited());
    REQUIRE_FALSE(fixture.surface().isDirty(PanelDirtyState::Flag::SurfaceCache));
    result->setProperty("fallbackToBluesNoMaterialChange", fixture.capture());
    for (int format = 0; format < 3; ++format) {
        fixture.choose(13);
        if (format == 0) {
            REQUIRE(fixture.settings().readJSON(juce::var(new juce::DynamicObject())));
        } else if (format == 1) {
            const juce::XmlElement absent("Preset");
            REQUIRE_FALSE(fixture.settings().readXML(&absent));
        } else {
            fixture.settings().readMissingJSON();
        }
        fixture.surface().documentHasLoaded();
        REQUIRE(fixture.savedStyle() == 2);
        result->setProperty("missingFormat" + juce::String(format), fixture.capture());
    }
    receipt("time-surface-colour-codec-v1.json", juce::var(result.get()));
}
