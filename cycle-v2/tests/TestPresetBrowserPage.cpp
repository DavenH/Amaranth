#include <catch2/catch_test_macros.hpp>
#include "UI/ReferenceAssetBrowser.h"
#include "App/WorkspaceAudioEngine.h"

#include "Graph/PresetMetadataStore.h"
#include "UI/LibrarySearchField.h"
#include "UI/PresetBrowserPage.h"
#include "UI/PresetStepper.h"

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
    page.setBounds(0, 0, 1180, 760);
    auto* search = dynamic_cast<TextEditor*>(page.findChildWithID("presetBrowser.search"));
    auto* viewport = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.viewport"));
    auto* grid = viewport == nullptr
            ? nullptr
            : dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
    auto* sidebar = page.findChildWithID("presetBrowser.filters");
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
    REQUIRE(sidebar != nullptr);
    REQUIRE(editTags == nullptr);
    REQUIRE(browse != nullptr);
    REQUIRE(close == nullptr);
    for (int attempt = 0; attempt < 100
            && (!grid->selectedRecord() || !grid->selectedRecord()->metadataReady); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->visibleCount() >= 31);
    REQUIRE(grid->selectedRecord()->metadataReady);
    REQUIRE(viewport->getX() == sidebar->getRight());
    REQUIRE(viewport->getRight() == page.getWidth());
    REQUIRE(browse->getBounds().getCentreY() == search->getBounds().getCentreY());
    const auto fifth = Point<float> { grid->getWidth() * 0.9f, 50.f };
    const auto now = Time::getCurrentTime();
    const MouseEvent click(Desktop::getInstance().getMainMouseSource(), fifth,
            ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
            grid, grid, now, fifth, now, 1, false);
    grid->mouseMove(click);
    REQUIRE(grid->selectedVisibleIndex() == 0);
    grid->mouseDown(click);
    REQUIRE(opened == File());
    REQUIRE(grid->selectedVisibleIndex() == 4);
    REQUIRE(grid->getTooltip().contains(grid->selectedRecord()->name));
    REQUIRE(grid->getTooltip().contains("Factory"));
    for (int step = 0; step < 5; ++step) {
        REQUIRE(page.keyPressed(KeyPress(KeyPress::downKey)));
    }
    REQUIRE(grid->selectedVisibleIndex() == 29);
    REQUIRE(viewport->getViewPositionY() == 0);
    REQUIRE(viewport->getViewArea().contains(grid->selectedBounds()));
    REQUIRE(page.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(viewport->getViewPositionY() > 0);

    search->setText("kicker", true);
    search->setText("acid-stab", true);
    for (int attempt = 0; attempt < 20
            && (!grid->selectedRecord() || !grid->selectedRecord()->name.startsWith("acid-stab")); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->visibleCount() >= 2);
    REQUIRE(grid->selectedRecord() != nullptr);
    REQUIRE(grid->selectedRecord()->name.startsWith("acid-stab"));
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
        auto* viewport = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.viewport"));
        REQUIRE(viewport != nullptr);
        auto* grid = dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
        auto* status = dynamic_cast<Label*>(page.findChildWithID("presetBrowser.status"));
        REQUIRE(grid != nullptr);
        REQUIRE(status != nullptr);
        for (int attempt = 0; attempt < 40 && !grid->selectedRecord(); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(50);
        }
        REQUIRE(grid->selectedRecord() != nullptr);
        const auto position = grid->selectedBounds().getCentre().toFloat();
        const auto now = Time::getCurrentTime();
        grid->mouseDoubleClick(MouseEvent(Desktop::getInstance().getMainMouseSource(),
                position, ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                grid, grid, now, position, now, 2, false));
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
    REQUIRE(filter->getRight() < viewport->getX());
    search->setText("kicker", true);
    for (int attempt = 0; attempt < 30 && grid->visibleCount() != 1; ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->visibleCount() == 1);
    const Point<float> position { 24.f, 104.f };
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
    StringArray savedTags { "Lead" };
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
    auto* actions = browser.findChildWithID("presetBrowser.actions");
    auto* viewport = dynamic_cast<Viewport*>(browser.findChildWithID("presetBrowser.viewport"));
    auto* filters = dynamic_cast<Viewport*>(browser.findChildWithID("presetBrowser.filters"));
    REQUIRE(actions != nullptr);
    REQUIRE_FALSE(actions->getBounds().isEmpty());
    REQUIRE(viewport != nullptr);
    REQUIRE(filters != nullptr);
    auto* grid = dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
    auto* sidebar = filters->getViewedComponent();
    REQUIRE(grid != nullptr);
    REQUIRE(sidebar != nullptr);
    for (int attempt = 0; attempt < 30
            && (!grid->selectedRecord() || !grid->selectedRecord()->metadataReady); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(100);
    }
    REQUIRE(grid->selectedRecord() != nullptr);
    REQUIRE(grid->selectedRecord()->metadataReady);
    const Point<float> leadToggle { sidebar->getWidth() - 20.f, 5 * 26.f + 13.f };
    const auto now = Time::getCurrentTime();
    sidebar->mouseUp(MouseEvent(Desktop::getInstance().getMainMouseSource(), leadToggle,
            ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
            sidebar, sidebar, now, leadToggle, now, 1, false));
    REQUIRE(savedTags.isEmpty());
    REQUIRE(grid->selectedRecord()->presentation.tags.isEmpty());

    REQUIRE(browser.keyPressed(KeyPress(KeyPress::F2Key)));
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    auto* prompt = dynamic_cast<AlertWindow*>(
            ModalComponentManager::getInstance()->getModalComponent(0));
    REQUIRE(prompt != nullptr);
    prompt->getTextEditor("title")->setText("Brass Hall");
    prompt->exitModalState(1);
    for (int attempt = 0; attempt < 60 && savedTitle.isEmpty(); ++attempt) {
        MessageManager::getInstance()->runDispatchLoopUntil(25);
    }
    REQUIRE(savedTitle == "Brass Hall");
    REQUIRE(grid->selectedRecord()->name == savedTitle);
    REQUIRE(JSON::parse(file)["presetPresentation"]["title"].toString() == savedTitle);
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
    REQUIRE(saxCount == 8);
    distortedNames.sortNatural();
    REQUIRE(distortedNames == StringArray {
            "electric-1", "electric-2-b", "fuzz-square", "mysterie-2", "mysterie-2b",
            "mysterie-3", "rock-guitar-3-c", "stengah", "stengah-2", "thrash-guitar", "thrash-guitar-3" });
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

TEST_CASE("Expanded browser combines pack and tag clicks and edits only the highlighted file",
        "[cycle-v2][preset][browser][tags]") {
    ScopedJuceInitialiser_GUI gui;
    const auto root = File::getSpecialLocation(File::tempDirectory)
            .getNonexistentChildFile("cycle-pack", {}, false);
    const auto nested = root.getChildFile("Synth/Analog");
    REQUIRE(nested.createDirectory().wasOk());
    const auto lead = root.getChildFile("A.cyclegraph");
    const auto bass = nested.getChildFile("A.cyclegraph");
    REQUIRE(lead.replaceWithText(R"({"presetPresentation":{"version":1,"tags":["Lead"]}})"));
    REQUIRE(bass.replaceWithText(R"({"presetPresentation":{"version":1,"tags":["Bass"]}})"));
    REQUIRE(nested.getChildFile("B.cyclegraph").replaceWithText(lead.loadFileAsString()));

    File changed;
    StringArray saved;
    {
        PresetBrowserPage page({ root }, [](const File&) { return true; },
                [] {}, [] {}, [] {}, [&](const File& file, const StringArray& tags) {
                    changed = file;
                    saved = tags;
                });
        page.setBounds(0, 0, 1180, 760);
        auto* filters = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.filters"));
        auto* viewport = dynamic_cast<Viewport*>(page.findChildWithID("presetBrowser.viewport"));
        REQUIRE(filters != nullptr);
        REQUIRE(viewport != nullptr);
        auto* sidebar = filters->getViewedComponent();
        auto* grid = dynamic_cast<PresetCardGrid*>(viewport->getViewedComponent());
        REQUIRE(grid != nullptr);
        REQUIRE(sidebar != nullptr);
        for (int attempt = 0; attempt < 40
                && (!grid->selectedRecord() || !grid->selectedRecord()->metadataReady); ++attempt) {
            MessageManager::getInstance()->runDispatchLoopUntil(50);
        }
        REQUIRE(grid->visibleCount() == 3);
        const auto click = [&](int row, int x = 70) {
            const Point<float> position { (float) x, (float) (row * 26 + 13) };
            const auto now = Time::getCurrentTime();
            sidebar->mouseUp(MouseEvent(Desktop::getInstance().getMainMouseSource(),
                    position, ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                    sidebar, sidebar, now, position, now, 1, false));
        };
        click(3); // Synth includes Analog
        REQUIRE(grid->visibleCount() == 2);
        click(3, 26); // Collapse Synth
        click(7); // Lead
        REQUIRE(grid->visibleCount() == 1);
        REQUIRE(grid->selectedRecord()->name == "B");
        click(7);
        click(3, 26);
        click(7); // Bass
        REQUIRE(grid->visibleCount() == 1);
        REQUIRE(grid->selectedRecord()->file == bass);
        REQUIRE(changed == File());

        click(8, sidebar->getWidth() - 20);
        REQUIRE(changed == bass);
        REQUIRE(saved == StringArray { "Bass", "Lead" });
        REQUIRE(grid->selectedRecord()->presentation.tags == saved);
        click(8); // Both tags required
        REQUIRE(grid->visibleCount() == 1);
        click(8, sidebar->getWidth() - 20);
        REQUIRE(saved == StringArray { "Bass" });
        REQUIRE(grid->visibleCount() == 0);
        REQUIRE(grid->selectedRecord() == nullptr);
        click(7);
        REQUIRE(grid->visibleCount() == 1);
        click(1); // All packs, still filtered to Lead
        REQUIRE(grid->visibleCount() == 2);
        REQUIRE(PresetPresentationCodec::readMetadataJSON(
                JSON::parse(bass)["presetPresentation"]).presentation.tags == saved);
    }
    REQUIRE(root.deleteRecursively());
}

TEST_CASE("Library search centres its icon, placeholder and query at both field heights",
        "[cycle-v2][preset][browser][search]") {
    ScopedJuceInitialiser_GUI gui;
    PresetBrowserLookAndFeel style;
    const String sample = "Search presets, authors, packs, or tags";
    LibrarySearchField field(sample);
    field.setLookAndFeel(&style);
    for (int height : { 30, 36 }) {
        field.setSize(400, height);
        for (int scale : { 1, 2 }) {
            CAPTURE(height, scale);
            const auto ink = [&](int left, int right) {
                const auto image = field.createComponentSnapshot(field.getLocalBounds(), true, (float) scale);
                Rectangle<int> bounds;
                for (int y = 3 * scale; y < image.getHeight() - 3 * scale; ++y) {
                    for (int x = left * scale; x < right * scale; ++x) {
                        if (image.getPixelAt(x, y).getGreen() > 80) {
                            bounds = bounds.getUnion({ x, y, 1, 1 });
                        }
                    }
                }
                REQUIRE_FALSE(bounds.isEmpty());
                const int imbalance = bounds.getY() - (image.getHeight() - bounds.getBottom());
                CAPTURE(left, imbalance);
                CHECK(std::abs(imbalance) <= 1);
                return bounds;
            };
            field.clear();
            ink(8, 30);
            const auto hint = ink(32, 390);
            field.setText(sample, false);
            const auto query = ink(32, 390);
            CHECK(std::abs(hint.getY() - query.getY()) <= 1);
            CHECK(std::abs(hint.getX() - query.getX()) <= 1);
        }
    }
    field.setLookAndFeel(nullptr);
}

TEST_CASE("Preset card preview work stays within the visible page", "[browser][preview-cost]") {
    ScopedJuceInitialiser_GUI gui;
    for (const int size : { 100, 2000 }) {
        PresetThumbnailCache cache;
        PresetCardGrid grid(cache);
        std::vector<PresetLibraryRecord> records(size);
        std::vector<int> indices;
        for (int i = 0; i < size; ++i) {
            records[(size_t) i].name = "Card " + String(i);
            records[(size_t) i].file = File::getSpecialLocation(File::tempDirectory)
                    .getChildFile("empty-preview-test-" + String(i) + ".cyclegraph");
            indices.push_back(i);
        }
        grid.setResults(records, indices);
        grid.setSize(900, grid.contentHeightForWidth(900));
        REQUIRE(cache.pendingCount() == 0);
        std::vector<double> times;
        for (int trial = 0; trial < 13; ++trial) {
            const double start = Time::getMillisecondCounterHiRes();
            const auto image = grid.createComponentSnapshot({ 0, 0, 900, 460 });
            times.push_back(Time::getMillisecondCounterHiRes() - start);
            REQUIRE(image.isValid());
        }
        std::sort(times.begin() + 1, times.end());
        INFO("Presets " << size << " first " << times[0] << " median " << times[7]
                << " p90 " << times[11] << " ms, requests " << cache.pendingCount());
        REQUIRE(cache.pendingCount() == 20);
        grid.createComponentSnapshot({ 0, 115, 900, 460 });
        REQUIRE(cache.pendingCount() == 25);
    }
}

TEST_CASE("Sample browser queues density plots only for visible cards", "[browser][preview-cost]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile root;
    const auto folder = root.getFile();
    REQUIRE(folder.createDirectory().wasOk());
    for (int i = 0; i < 120; ++i) {
        REQUIRE(folder.getChildFile("Sound " + String(i) + ".wav").create().wasOk());
    }
    ReferenceLibrary library(folder, folder.getChildFile("User"));
    WorkspaceAudioEngine engine;
    {
        ReferenceAssetBrowser browser(library, engine);
        browser.setSize(1100, 640);
        browser.addToDesktop(ComponentPeer::windowIsTemporary);
        REQUIRE((int) browser.previewDiagnostics()["imageBuilds"] == 0);
        browser.setVisible(true);
        const auto snapshot = browser.createComponentSnapshot(browser.getLocalBounds());
        const auto stats = browser.previewDiagnostics();
        INFO("Sample requests " << (int) stats["imageBuilds"] << " visible " << (int) stats["rowVisits"]);
        REQUIRE((int) stats["rowVisits"] > 0);
        REQUIRE((int) stats["imageBuilds"] == (int) stats["rowVisits"]);
        REQUIRE((int) stats["paintDecodes"] == 0);
        browser.createComponentSnapshot(browser.getLocalBounds());
        REQUIRE(browser.previewDiagnostics()["imageBuilds"] == stats["imageBuilds"]);
        auto* view = dynamic_cast<Viewport*>(browser.findChildWithID("presetBrowser.sampleViewport"));
        REQUIRE(view != nullptr);
        view->setViewPosition(0, 115);
        const auto scrolled = browser.previewDiagnostics();
        REQUIRE((int) scrolled["imageBuilds"] == (int) stats["imageBuilds"] + 5);
        view->setViewPosition(0, 0);
        REQUIRE(browser.previewDiagnostics()["imageBuilds"] == scrolled["imageBuilds"]);
    }
    REQUIRE(folder.deleteRecursively());
}

TEST_CASE("Sample folders distinguish identical filenames and keep existing root ids", "[browser][library]") {
    TemporaryFile root;
    const auto folder = root.getFile();
    const auto nested = folder.getChildFile("Drums/Hats");
    REQUIRE(nested.createDirectory().wasOk());
    REQUIRE(nested.getChildFile("Short.wav").create().wasOk());
    REQUIRE(folder.getChildFile("Short.wav").create().wasOk());
    ReferenceLibrary library(folder, folder.getChildFile("User"));
    REQUIRE(library.records().size() == 2);
    for (const auto& record : library.records()) {
        if (record.audioFile.getParentDirectory() == nested) {
            REQUIRE(record.folder == "Factory/Drums/Hats");
            REQUIRE(record.id == "factory:Drums/Hats/Short.wav");
        } else {
            REQUIRE(record.folder == "Factory");
            REQUIRE(record.id == "factory:Short");
        }
    }
    REQUIRE(folder.deleteRecursively());
}

TEST_CASE("Preset navigation wraps in library order and retains the saved title until a load succeeds",
        "[cycle-v2][browser][preset-stepper]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile temporary;
    const auto root = temporary.getFile();
    REQUIRE(root.getChildFile("Pack").createDirectory().wasOk());
    const auto first = root.getChildFile("Pack/Alpha.cyclegraph");
    const auto last = root.getChildFile("Zulu.cyclegraph");
    REQUIRE(last.create().wasOk());
    REQUIRE(first.create().wasOk());
    File requested;
    PresetStepper stepper;
    stepper.configure({ root }, [&](const File& file) { requested = file; }, {});
    stepper.setCurrent(first, "My title", true);
    auto* previous = dynamic_cast<Button*>(stepper.findChildWithID("preset.previous"));
    auto* next = dynamic_cast<Button*>(stepper.findChildWithID("preset.next"));
    auto* name = dynamic_cast<Button*>(stepper.findChildWithID("preset.name"));
    REQUIRE(previous);
    REQUIRE(next);
    REQUIRE(name);
    for (int tries = 0; tries < 50 && !previous->isEnabled(); ++tries) {
        MessageManager::getInstance()->runDispatchLoopUntil(20);
    }
    REQUIRE(previous->isEnabled());
    previous->onClick();
    REQUIRE(requested == last);
    REQUIRE(name->getButtonText() == "My title *");
    stepper.setCurrent(last, {}, false);
    REQUIRE(name->getButtonText() == "Zulu");
    next->onClick();
    REQUIRE(requested == first);
    REQUIRE(root.deleteRecursively());
}
