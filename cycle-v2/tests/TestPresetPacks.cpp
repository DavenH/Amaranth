#include <catch2/catch_test_macros.hpp>

#include "UI/PresetBrowserPage.h"

using namespace CycleV2;
using namespace juce;

namespace {

struct PackFixture {
    ScopedJuceInitialiser_GUI gui;
    const File directory = File::getSpecialLocation(File::tempDirectory).getChildFile(Uuid().toString());
    const File lead = directory.getChildFile("lead.cyclegraph");
    PropertySet settings;

    PackFixture() {
        REQUIRE(directory.createDirectory().wasOk());
        REQUIRE(lead.replaceWithText(R"({"graph":42,"presetPresentation":{"version":1,"tags":["Bright"],"extra":77}})"));
    }

    ~PackFixture() {
        directory.deleteRecursively();
    }

    template <typename Predicate>
    void waitFor(Predicate ready) {
        for (int attempt = 0; attempt < 100 && !ready(); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(25);
        }
        REQUIRE(ready());
    }
};

}

TEST_CASE_METHOD(PackFixture, "Pack edits follow nested paths and preserve preset data",
        "[cycle-v2][preset][packs]") {
    const File pad = directory.getChildFile("pad.cyclegraph");
    REQUIRE(pad.replaceWithText("{}"));
    std::vector<PresetLibraryRecord> library;
    PresetLibraryIndex index({ directory }, [&](const auto& records, const auto&) { library = records; });
    index.start();
    waitFor([&] { return library.size() == 2 && library.back().metadataReady; });

    PresetPacks packs(library, &settings);
    String error;
    packs.onError = [&](const String& message) { error = message; };
    packs.onSaved = [&](const auto& edit) { index.applyPackChanges(edit.changes); };
    auto settle = [&] {
        waitFor([&] { return !packs.busy(); });
        REQUIRE(error.isEmpty());
    };
    REQUIRE(packs.create("User", "Night Drive Extended").wasOk());
    REQUIRE(packs.create("User", "Night Drive").wasOk());
    REQUIRE(PresetPacks(library, &settings).paths().contains("User/Night Drive"));
    REQUIRE(packs.create("User", "night drive").failed());
    REQUIRE(packs.create("User", "One/Two").failed());
    REQUIRE(packs.create("User/Night Drive", "Keys", lead).wasOk());
    settle();
    REQUIRE(library.front().searchText.contains("night drive/keys"));
    const auto paths = packs.paths();
    REQUIRE(paths.indexOf("User/Night Drive/Keys") == paths.indexOf("User/Night Drive") + 1);
    REQUIRE_FALSE(packs.canRemove("User/Night Drive"));
    REQUIRE(packs.relocate("User/Night Drive", "User/Night Drive/Keys", "Recursive").failed());
    REQUIRE(packs.assign(pad, "User/Night Drive").wasOk());
    settle();
    REQUIRE(packs.relocate("User/Night Drive", "Factory", "Live").wasOk());
    settle();
    REQUIRE(library.front().presentation.pack == "Factory/Live/Keys");
    REQUIRE(library.back().presentation.pack == "Factory/Live");
    REQUIRE_FALSE(packs.paths().contains("User/Night Drive"));
    const auto saved = JSON::parse(lead);
    REQUIRE((int) saved["graph"] == 42);
    REQUIRE((int) saved["presetPresentation"]["extra"] == 77);
    REQUIRE(saved["presetPresentation"]["tags"][0].toString() == "Bright");
    REQUIRE(saved["presetPresentation"]["pack"].toString() == "Factory/Live/Keys");
    REQUIRE(packs.undo().wasOk());
    settle();
    REQUIRE(library.back().presentation.pack == "User/Night Drive");
    REQUIRE_FALSE(packs.canUndo());

    const auto before = lead.loadFileAsString();
    REQUIRE(pad.replaceWithText(R"({"presetPresentation":{"version":1,"pack":"External"}})"));
    REQUIRE(packs.relocate("User/Night Drive", "User", "Changed").wasOk());
    waitFor([&] { return !packs.busy(); });
    REQUIRE(error.contains("pad.cyclegraph"));
    REQUIRE(lead.loadFileAsString() == before);
    REQUIRE(packs.paths().contains("User/Night Drive/Keys"));
}

TEST_CASE_METHOD(PackFixture, "Browser folder button, pack creation, drag and undo share the same library",
        "[cycle-v2][preset][browser][packs]") {
    PresetBrowserPage page({ directory }, [](const File&) { return false; },
            [] {}, [] {}, [] {}, [](const File&, const StringArray&) {}, nullptr, &settings);
    page.setBounds(0, 0, 1180, 760);
    auto* viewport = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.viewport"));
    auto* filters = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.filters"));
    auto* menu = page.findChildWithID("presetBrowser.packMenu");
    REQUIRE(viewport != nullptr);
    REQUIRE(filters != nullptr);
    REQUIRE(menu != nullptr);
    auto* sidebar = dynamic_cast<PresetBrowserSidebar*>(filters->getViewedComponent());
    auto* grid = dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
    REQUIRE(sidebar != nullptr);
    REQUIRE(grid != nullptr);
    waitFor([&] { return grid->selectedRecord() && grid->selectedRecord()->metadataReady; });
    const auto initial = grid->selectedRecord()->presentation.pack;
    auto click = [](Component* target, Point<float> position) {
        const auto now = Time::getCurrentTime();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(), position,
                ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                target, target, now, position, now, 1, false);
    };
    grid->mouseDown(click(grid, grid->selectedBounds().getBottomRight().toFloat().translated(-20.f, -16.f)));
    REQUIRE(menu->isVisible());
    REQUIRE(page.keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE_FALSE(menu->isVisible());

    sidebar->mouseUp(click(sidebar, { sidebar->getWidth() - 20.f, 13.f }));
    auto* name = dynamic_cast<TextEditor*>(menu->findChildWithID("presetBrowser.packName"));
    auto* save = dynamic_cast<Button*>(menu->findChildWithID("presetBrowser.packSave"));
    REQUIRE(name != nullptr);
    REQUIRE(save != nullptr);
    REQUIRE(name->isVisible());
    name->setText("Live Set");
    save->triggerClick();
    waitFor([&] { return !menu->isVisible(); });
    int notifications {};
    page.onPackChanges = [&](const auto&) { ++notifications; };
    sidebar->itemDropped({ lead.getFullPathName(), grid, { 60, 4 * 26 + 13 } });
    waitFor([&] { return notifications == 1; });
    REQUIRE(grid->selectedRecord()->presentation.pack == "User/Live Set");
    REQUIRE(page.keyPressed(KeyPress('z', ModifierKeys::commandModifier, 0)));
    waitFor([&] { return notifications == 2; });
    REQUIRE(grid->selectedRecord()->presentation.pack == initial);
    REQUIRE_FALSE(JSON::parse(lead)["presetPresentation"].hasProperty("pack"));
}

TEST_CASE_METHOD(PackFixture, "Pack names preserve user text across save, reload and empty pack deletion",
        "[cycle-v2][preset][packs]") {
    const auto name = String::fromUTF8("Caf\xc3\xa9");
    const auto path = "User/" + name;
    std::vector<PresetLibraryRecord> library;
    auto update = [&](const auto& records, const auto&) { library = records; };
    {
        PresetLibraryIndex index({ directory }, update);
        index.start();
        waitFor([&] { return !library.empty() && library.front().metadataReady; });
        PresetPacks packs(library, &settings);
        REQUIRE(packs.create("User", name, lead).wasOk());
        waitFor([&] { return !packs.busy(); });
    }
    library.clear();
    PresetLibraryIndex reopened({ directory }, update);
    reopened.start();
    waitFor([&] { return !library.empty() && library.front().metadataReady; });
    REQUIRE(library.front().presentation.pack == path);
    PresetPacks packs(library, &settings);
    packs.onSaved = [&](const auto& edit) { reopened.applyPackChanges(edit.changes); };
    REQUIRE(packs.remove(path).failed());
    REQUIRE(packs.assign(lead, "Factory").wasOk());
    waitFor([&] { return !packs.busy(); });
    REQUIRE(packs.remove(path).wasOk());
    REQUIRE_FALSE(PresetPacks(library, &settings).paths().contains(path));
    REQUIRE(packs.undo().wasOk());
    REQUIRE(PresetPacks(library, &settings).paths().contains(path));
}

TEST_CASE_METHOD(PackFixture, "A concurrent preset save cancels the staged pack edit",
        "[cycle-v2][preset][packs]") {
    PresetMetadataStore::PackBatch batch;
    REQUIRE(batch.prepare({ { lead, {}, "User/Live" } }).wasOk());
    const auto modified = lead.getLastModificationTime();
    REQUIRE(lead.replaceWithText(R"({"changed":true})"));
    REQUIRE(lead.setLastModificationTime(modified + RelativeTime::seconds(5)));
    REQUIRE(batch.commit().failed());
    REQUIRE((bool) JSON::parse(lead)["changed"]);
    REQUIRE(lead.replaceWithText(R"({"presetPresentation":{"version":999}})"));
    REQUIRE(batch.prepare({ { lead, {}, "User/Live" } }).failed());
}
