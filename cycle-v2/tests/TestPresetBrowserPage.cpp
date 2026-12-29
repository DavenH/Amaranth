#include <catch2/catch_test_macros.hpp>

#include "Graph/PresetMetadataStore.h"
#include "UI/LibrarySearchField.h"
#include "UI/PresetBrowserPage.h"

using namespace CycleV2;
using namespace juce;

TEST_CASE("Preset browser coalesces search and opens the highlighted card",
        "[cycle-v2][preset][browser]") {
    ScopedJuceInitialiser_GUI juce;
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File directory = File(CYCLE_V2_SOURCE_DIR)
            .getChildFile("content")
            .getChildFile("presets");
    REQUIRE(directory.getChildFile("kicker.cyclegraph").existsAsFile());
    File opened;
    int browseCount {};
    int closeCount {};
    int playbackToggles {};
    PresetBrowserPage page(
            { directory },
            [&](const File& file) {
                opened = file;
                return true;
            },
            [&] { ++browseCount; },
            [&] { ++closeCount; },
            [&] { ++playbackToggles; },
            [](const File&, const StringArray&) {});
    page.setBounds(0, 0, 1000, 700);
    auto* search = dynamic_cast<TextEditor*>(page.findChildWithID("presetBrowser.search"));
    auto* viewport = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.viewport"));
    auto* grid = viewport == nullptr
            ? nullptr
            : dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
    auto* detail = page.findChildWithID("presetBrowser.detail");
    auto* sidebar = page.findChildWithID("presetBrowser.sidebar");
    auto* open = dynamic_cast<Button*>(page.findChildWithID("presetBrowser.open"));
    auto* editTags = dynamic_cast<Button*>(page.findChildWithID("presetBrowser.editTags"));
    auto* browse = dynamic_cast<Button*>(page.findChildWithID("presetBrowser.browse"));
    auto* close = dynamic_cast<Button*>(page.findChildWithID("presetBrowser.close"));
    REQUIRE(search != nullptr);
    REQUIRE(dynamic_cast<LibrarySearchField*>(search) != nullptr);
    REQUIRE(search->keyPressed(KeyPress(' ', ModifierKeys::noModifiers, ' ')));
    REQUIRE(search->getText().isEmpty());
    REQUIRE(playbackToggles == 1);
    REQUIRE(page.keyPressed(KeyPress(KeyPress::spaceKey)));
    REQUIRE(playbackToggles == 2);
    REQUIRE(grid != nullptr);
    REQUIRE(viewport != nullptr);
    REQUIRE(detail != nullptr);
    REQUIRE(sidebar != nullptr);
    REQUIRE(open != nullptr);
    REQUIRE(editTags != nullptr);
    REQUIRE(browse != nullptr);
    REQUIRE(close != nullptr);
    for (int attempt = 0; attempt < 100 && !editTags->isEnabled(); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->visibleCount() > 1);
    REQUIRE(editTags->isEnabled());
    REQUIRE(viewport->getWidth() > sidebar->getWidth());
    REQUIRE(detail->getWidth() > 200);
    REQUIRE(detail->getBounds().contains(open->getBounds()));
    REQUIRE(detail->getBounds().contains(editTags->getBounds()));
    REQUIRE(browse->getY() == close->getY());
    REQUIRE(browse->getBottom() == close->getBottom());

    search->setText("kicker", true);
    search->setText("acid-stab", true);
    for (int attempt = 0; attempt < 10 && grid->visibleCount() < 2; ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->visibleCount() >= 2);
    REQUIRE(grid->selectedRecord() != nullptr);
    const File first = grid->selectedRecord()->file;
    REQUIRE(page.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(grid->selectedVisibleIndex() == 1);
    REQUIRE(grid->selectedRecord()->file != first);
    const File highlighted = grid->selectedRecord()->file;

    REQUIRE(page.keyPressed(KeyPress(KeyPress::returnKey)));
    REQUIRE(opened == highlighted);
    REQUIRE(closeCount == 1);
    REQUIRE(browseCount == 0);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("A failed preset open leaves the browser responsive",
        "[cycle-v2][preset][browser][regression]") {
    ScopedJuceInitialiser_GUI juce;
    const File directory = File::getSpecialLocation(File::tempDirectory)
            .getChildFile("cycle-v2-failed-preset-" + Uuid().toString());
    REQUIRE(directory.createDirectory().wasOk());
    REQUIRE(directory.getChildFile("invalid.cyclegraph").replaceWithText("{}"));

    int attempts {};
    int closes {};
    {
        PresetBrowserPage page({ directory },
                [&](const File&) {
                    ++attempts;
                    return false;
                },
                [] {}, [&] { ++closes; }, [] {},
                [](const File&, const StringArray&) {});
        page.setBounds(0, 0, 1000, 700);
        auto* open = dynamic_cast<Button*>(page.findChildWithID("presetBrowser.open"));
        auto* status = dynamic_cast<Label*>(page.findChildWithID("presetBrowser.status"));
        REQUIRE(open != nullptr);
        REQUIRE(status != nullptr);
        for (int attempt = 0; attempt < 40 && !open->isEnabled(); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(50);
        }
        REQUIRE(open->isEnabled());

        REQUIRE(page.keyPressed(KeyPress(KeyPress::returnKey)));
        REQUIRE(attempts == 1);
        REQUIRE(status->getText() == "COULD NOT LOAD INVALID");
        REQUIRE(page.keyPressed(KeyPress(KeyPress::escapeKey)));
        REQUIRE(closes == 1);
    }
    REQUIRE(directory.deleteRecursively());
}

TEST_CASE("Expanded preset browser shares favorites and filters its cards",
        "[cycle-v2][preset][browser][favorites]") {
    ScopedJuceInitialiser_GUI gui;
  #if defined(CYCLE_V2_SOURCE_DIR)
    PropertiesFile::Options options;
    options.applicationName = "CycleV2ExpandedFavoriteInteraction";
    options.doNotSave = true;
    options.osxLibrarySubFolder = "Application Support";
    PropertiesFile properties(options);
    const File directory = File(CYCLE_V2_SOURCE_DIR)
            .getChildFile("content").getChildFile("presets");
    LibraryFavorites favorites(properties, directory);
    File opened;
    PresetBrowserPage page(
            { directory },
            [&](const File& file) { opened = file; return true; },
            [] {}, [] {}, [] {},
            [](const File&, const StringArray&) {}, &favorites);
    page.setBounds(0, 0, 1000, 700);
    auto* search = dynamic_cast<TextEditor*>(page.findChildWithID("presetBrowser.search"));
    auto* filter = dynamic_cast<Button*>(page.findChildWithID("presetBrowser.favoritesOnly"));
    auto* viewport = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.viewport"));
    auto* grid = viewport == nullptr
            ? nullptr : dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
    REQUIRE(search != nullptr);
    REQUIRE(filter != nullptr);
    REQUIRE(grid != nullptr);
    search->setText("kicker", true);
    for (int attempt = 0; attempt < 30 && grid->visibleCount() != 1; ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->visibleCount() == 1);
    const Point<float> position { 34.f, 143.f };
    const Time now = Time::getCurrentTime();
    const MouseEvent click(Desktop::getInstance().getMainMouseSource(),
            position, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, grid, grid,
            now, position, now, 1, false);
    grid->mouseDown(click);
    REQUIRE(favorites.isPresetFavorite(directory.getChildFile("kicker.cyclegraph")));
    REQUIRE(opened == File());
    filter->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(grid->visibleCount() == 1);
    grid->mouseDown(click);
    REQUIRE(grid->visibleCount() == 0);
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("Preset browser edits tags and title without loading the selection",
        "[cycle-v2][preset][browser][actions]") {
    ScopedJuceInitialiser_GUI gui;
    const File directory = File::getSpecialLocation(File::tempDirectory)
            .getChildFile("cycle-v2-browser-actions-" + Uuid().toString());
    REQUIRE(directory.createDirectory().wasOk());
    const File file = directory.getChildFile("seed.cyclegraph");
    REQUIRE(file.replaceWithText(R"({
        "presetPresentation": { "version": 1, "tags": ["Lead"] },
        "other": "keep"
    })"));

    int opened {};
    String savedTitle;
    StringArray savedTags;
    PresetBrowserPage browser({ directory },
            [&](const File&) {
                ++opened;
                return true;
            },
            [] {}, [] {}, [] {},
            [&](const File& changedFile, const StringArray& tags) {
                REQUIRE(changedFile == file);
                savedTags = tags;
            });
    browser.onTitleChanged = [&](const File& changedFile, const String& title) {
        REQUIRE(changedFile == file);
        savedTitle = title;
    };
    browser.setBounds(0, 0, 900, 600);
    auto* edit = dynamic_cast<Button*>(browser.findChildWithID("presetBrowser.editTags"));
    auto* rename = dynamic_cast<Button*>(browser.findChildWithID("presetBrowser.rename"));
    REQUIRE(edit != nullptr);
    REQUIRE(rename != nullptr);
    for (int attempt = 0; attempt < 30 && !edit->isEnabled(); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(edit->isEnabled());
    REQUIRE(rename->isEnabled());

    edit->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    auto* prompt = dynamic_cast<AlertWindow*>(
            ModalComponentManager::getInstance()->getModalComponent(0));
    REQUIRE(prompt != nullptr);
    prompt->getTextEditor("tags")->setText("Brass, Expressive");
    prompt->exitModalState(1);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(savedTags == StringArray { "Brass", "Expressive" });

    rename->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    prompt = dynamic_cast<AlertWindow*>(
            ModalComponentManager::getInstance()->getModalComponent(0));
    REQUIRE(prompt != nullptr);
    prompt->getTextEditor("title")->setText("Brass Hall");
    prompt->exitModalState(1);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(savedTitle == "Brass Hall");
    REQUIRE(file.existsAsFile());
    REQUIRE(JSON::parse(file.loadFileAsString()).getDynamicObject()
            ->getProperty("other").toString() == "keep");
    REQUIRE(opened == 0);
    REQUIRE(directory.deleteRecursively());
}

TEST_CASE("Preset tag edits preserve other JSON fields",
        "[cycle-v2][preset][tags]") {
    ScopedJuceInitialiser_GUI juce;
    TemporaryFile temporary(File::getSpecialLocation(File::tempDirectory)
            .getChildFile("cycle-v2-tag-edit.cyclegraph"));
    const File file = temporary.getFile();
    REQUIRE(file.replaceWithText(R"({
        "graph": { "id": "keep" },
        "presetPresentation": {
            "version": 1,
            "author": "Daven",
            "tags": ["Lead"],
            "unknown": "keep"
        },
        "other": "keep"
    })"));

    String error;
    REQUIRE(PresetMetadataStore::save(file,
            { " Brass ", "Sustained", "brass", "" }, error));
    juce::var root;
    REQUIRE(JSON::parse(file.loadFileAsString(), root).wasOk());
    const auto* object = root.getDynamicObject();
    REQUIRE(object != nullptr);
    REQUIRE(object->getProperty("other").toString() == "keep");
    REQUIRE(object->getProperty("graph").getDynamicObject()
            ->getProperty("id").toString() == "keep");
    const auto metadata = object->getProperty("presetPresentation");
    REQUIRE(metadata.getDynamicObject()->getProperty("unknown").toString() == "keep");
    REQUIRE(PresetPresentationCodec::readMetadataJSON(metadata).presentation.tags
            == StringArray { "Brass", "Sustained" });

    REQUIRE(PresetMetadataStore::saveTitle(file, "Copper Horn", error));
    REQUIRE(JSON::parse(file.loadFileAsString(), root).wasOk());
    const auto renamedMetadata = root.getDynamicObject()
            ->getProperty("presetPresentation");
    REQUIRE(PresetPresentationCodec::readMetadataJSON(renamedMetadata)
            .presentation.title == "Copper Horn");
    REQUIRE(PresetPresentationCodec::readMetadataJSON(renamedMetadata)
            .presentation.tags == StringArray { "Brass", "Sustained" });
    REQUIRE(PresetPresentationCodec::readJSON(
            PresetPresentationCodec::writeJSON(
                    PresetPresentationCodec::readJSON(renamedMetadata).presentation))
            .presentation.title == "Copper Horn");

    REQUIRE(PresetMetadataStore::save(file, { "  " }, error));
    REQUIRE(error.isEmpty());
    const auto emptyMetadata = PresetPresentationCodec::readMetadataJSON(
            JSON::parse(file.loadFileAsString())["presetPresentation"]).presentation;
    REQUIRE(emptyMetadata.tagsSpecified);
    REQUIRE(emptyMetadata.tags.isEmpty());
    REQUIRE_FALSE(PresetMetadataStore::saveTitle(file, "  ", error));
}

TEST_CASE("Curated preset families and distorted trait match saved metadata",
        "[cycle-v2][preset][tags]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File directory = File(CYCLE_V2_SOURCE_DIR)
            .getChildFile("content").getChildFile("presets");
    Array<File> files;
    directory.findChildFiles(files, File::findFiles, false, "*.cyclegraph");
    int saxCount {};
    StringArray distortedNames;
    for (const auto& file : files) {
        const auto name = file.getFileNameWithoutExtension();
        juce::var root;
        REQUIRE(JSON::parse(file.loadFileAsString(), root).wasOk());
        const auto metadata = root.getDynamicObject()
                ->getProperty("presetPresentation");
        const auto tags = PresetPresentationCodec::readMetadataJSON(metadata)
                .presentation.tags;
        StringArray rawTags;
        const auto encodedTagsValue = metadata.getDynamicObject()
                ->getProperty("tags");
        const auto* encodedTags = encodedTagsValue.getArray();
        REQUIRE(encodedTags != nullptr);
        for (const auto& encoded : *encodedTags) {
            rawTags.add(encoded.toString());
        }
        auto uniqueTags = rawTags;
        uniqueTags.removeDuplicates(true);
        REQUIRE(rawTags == uniqueTags);
        REQUIRE_FALSE(tags.contains("Sustained"));
        if (tags.contains("Distorted")) {
            distortedNames.add(name);
        }
        if (name == "i") {
            REQUIRE(tags == StringArray { "Vocal" });
        }
        if (name == "satisfaction") {
            REQUIRE(tags == StringArray { "Vocal" });
        }
        if (!name.containsIgnoreCase("sax")
                && name != "kicker" && name != "stomper") {
            continue;
        }
        REQUIRE(tags[0] == (name.containsIgnoreCase("sax") ? "Brass" : "Bass"));
        if (name.containsIgnoreCase("sax")) {
            ++saxCount;
        }
    }
    REQUIRE(saxCount == 7);
    distortedNames.sortNatural();
    REQUIRE(distortedNames == StringArray {
            "fuzz-bass", "fuzz-square", "thrash-guitar", "thrash-guitar-3" });
  #else
    SUCCEED("CYCLE_V2_SOURCE_DIR is not defined");
  #endif
}

TEST_CASE("A tag edit refreshes indexed search metadata",
        "[cycle-v2][preset][tags]") {
    ScopedJuceInitialiser_GUI juce;
    const File directory = File::getSpecialLocation(File::tempDirectory)
            .getChildFile("cycle-v2-tag-index-" + Uuid().toString());
    REQUIRE(directory.createDirectory().wasOk());
    const File file = directory.getChildFile("tag-fixture.cyclegraph");
    REQUIRE(file.replaceWithText(
            R"({"presetPresentation":{"version":1,"tags":["Lead"]}})"));

    std::vector<PresetLibraryRecord> records;
    std::vector<int> visible;
    {
        PresetLibraryIndex index({ directory }, [&](const auto& next,
                const auto& matching) {
            records = next;
            visible = matching;
        });
        index.start();
        for (int attempt = 0; attempt < 20
                && (records.empty() || !records.front().metadataReady); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(100);
        }
        REQUIRE(records.size() == 1);
        REQUIRE(records.front().presentation.tags == StringArray { "Lead" });

        String error;
        REQUIRE(PresetMetadataStore::save(file, { "Brass" }, error));
        index.refreshRecord(file);
        REQUIRE(records.front().presentation.tags == StringArray { "Brass" });
        REQUIRE(records.front().searchText.contains("brass"));
        index.setQuery("brass");
        for (int attempt = 0; attempt < 10 && visible.empty(); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(100);
        }
        REQUIRE(visible == std::vector<int> { 0 });
    }
    REQUIRE(directory.deleteRecursively());
}
