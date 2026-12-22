#include <catch2/catch_test_macros.hpp>

#include "Graph/GraphNodeFactory.h"
#include "Graph/GraphSerializer.h"
#include "UI/PatternBrowser.h"
#include "UI/PatternPlaybackSchedule.h"
#include "UI/NodeCanvasPresentation.h"
#include "UI/SidebarMediaRow.h"
#include "Graph/PatternLibrary.h"
#include "UI/SidebarTagCloud.h"

using namespace CycleV2;
using namespace juce;

namespace {

Component* findChild(Component& parent, const String& id) {
    for (int index = 0; index < parent.getNumChildComponents(); ++index) {
        auto* child = parent.getChildComponent(index);
        if (child->getComponentID() == id) {
            return child;
        }
        if (auto* found = findChild(*child, id)) {
            return found;
        }
    }
    return nullptr;
}

bool clickTarget(SidebarTagCloud& cloud, const String& target) {
    for (const auto& [id, bounds] : cloud.pointerTargetsForAutomation()) {
        if (id != target) {
            continue;
        }
        const auto position = bounds.getCentre();
        const Time now = Time::getCurrentTime();
        const MouseEvent click(Desktop::getInstance().getMainMouseSource(),
                position, ModifierKeys::leftButtonModifier,
                1.f, 0.f, 0.f, 0.f, 0.f, &cloud, &cloud,
                now, position, now, 1, false);
        cloud.mouseUp(click);
        return true;
    }
    return false;
}

}

TEST_CASE("Pattern IDs round trip without embedding MIDI events",
        "[cycle-v2][pattern][serialization]") {
    NodeGraph graph;
    graph.addNode(GraphNodeFactory().createNode(NodeKind::GlobalOutput, "output", {}));
    PresetPresentation presentation;
    presentation.patternId = "factory-basic-sustained";
    PresetMidiSequence legacy;
    legacy.notes.push_back({ 60, 90, 0.0, 0.5 });
    presentation.sequence = legacy;
    const String json = GraphSerializer().toJsonString(graph, presentation);
    const auto loaded = GraphSerializer().loadJsonString(json);
    REQUIRE(loaded.succeeded());
    REQUIRE(loaded.presentation.patternId == presentation.patternId);
    REQUIRE_FALSE(loaded.presentation.sequence.has_value());
    REQUIRE(json.contains("patternId"));
    REQUIRE_FALSE(json.contains("\"sequence\""));
}

TEST_CASE("Pattern library validates and updates a stable user ID",
        "[cycle-v2][pattern][library]") {
    const File temporary = File::getSpecialLocation(File::tempDirectory)
            .getChildFile("cycle-v2-pattern-test-" + Uuid().toString());
    const File factory = temporary.getChildFile("factory");
    const File user = temporary.getChildFile("user");
    REQUIRE(factory.createDirectory().wasOk());
    PatternLibrary library(factory, user);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 6.0;
    phrase.notes.push_back({ 55, 72, 0.0, 1.0 });
    phrase.controls.push_back({ 1, 95, 2.0 });
    const String id = library.newUserId();
    const auto created = library.saveUserPattern(id, "Jazz Phrase", phrase,
            "Keys", { "Keys", "Chords" });
    REQUIRE(created.has_value());
    REQUIRE(created->name == "Jazz Phrase");
    REQUIRE(created->sequence.controls.size() == 1);
    REQUIRE(created->tag == "Keys");
    REQUIRE(created->tags.contains("Keys"));
    REQUIRE(created->tags.contains("Chords"));

    phrase.notes[0].velocity = 109;
    const auto updated = library.saveUserPattern(id, "Jazz Phrase", phrase);
    REQUIRE(updated.has_value());
    library.reload();
    REQUIRE(library.records().size() == 1);
    REQUIRE(library.find(id)->sequence.notes[0].velocity == 109);
    REQUIRE(library.find(id)->tag == "Keys");
    REQUIRE(library.find(id)->tags.contains("Keys"));
    REQUIRE(library.find(id)->tags.contains("Chords"));

    const auto renamed = library.renameUserPattern(id, "Blue Keys");
    REQUIRE(renamed.has_value());
    REQUIRE(renamed->id == id);
    REQUIRE(renamed->name == "Blue Keys");
    REQUIRE(renamed->sequence.notes[0].velocity == 109);
    REQUIRE(renamed->tags.contains("Chords"));
    library.reload();
    REQUIRE(library.find(id)->name == "Blue Keys");

    user.getChildFile("invalid.cyclepattern").replaceWithText("{ bad json");
    library.reload();
    REQUIRE(library.records().size() == 1);
    REQUIRE_FALSE(library.renameUserPattern("missing", "Unknown").has_value());
    REQUIRE_FALSE(library.deleteUserPattern("missing"));
    REQUIRE(library.deleteUserPattern(id));
    REQUIRE(library.find(id) == nullptr);
    REQUIRE_FALSE(user.getChildFile(id + ".cyclepattern").existsAsFile());
    REQUIRE(temporary.deleteRecursively());
}

TEST_CASE("Factory preset references resolve through the curated pattern library",
        "[cycle-v2][pattern][factory]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File content = File(CYCLE_V2_SOURCE_DIR).getChildFile("content");
    PatternLibrary library(content.getChildFile("patterns"), {});
    REQUIRE(library.records().size() >= 6);
    REQUIRE(library.find("factory-sax-blue-hour") != nullptr);
    REQUIRE(library.find("factory-sax-blue-hour")->id == "factory-basic-sustained");
    REQUIRE(library.find("factory-acid-turn")->id == "factory-basic-bass");
    REQUIRE(library.find("factory-skyward-arc")->id == "factory-basic-lead");
    REQUIRE(library.find("factory-suspended-cloud")->id == "factory-basic-pad");
    REQUIRE(library.find("factory-swing-comp")->id == "factory-basic-keys");
    REQUIRE(library.find("factory-tom-steps")->id == "factory-basic-rhythm");
    REQUIRE_FALSE(library.renameUserPattern(
            "factory-basic-rhythm", "Renamed").has_value());
    REQUIRE_FALSE(library.deleteUserPattern("factory-basic-rhythm"));
    int curatedCount = 0;
    StringArray referencedIds;
    int references = 0;
    for (const auto& file : content.getChildFile("presets").findChildFiles(
            File::findFiles, false, "*.cyclegraph")) {
        INFO(file.getFileName());
        const var root = JSON::parse(file);
        const auto* object = root.getDynamicObject();
        REQUIRE(object != nullptr);
        const auto presentation = PresetPresentationCodec::readMetadataJSON(
                object->getProperty("presetPresentation")).presentation;
        if (presentation.patternId.startsWith("factory-")) {
            REQUIRE(library.find(presentation.patternId) != nullptr);
            REQUIRE_FALSE(presentation.sequence.has_value());
        }
        if (library.find(presentation.patternId) != nullptr) {
            referencedIds.addIfNotAlreadyThere(presentation.patternId);
            ++references;
        }
        REQUIRE_FALSE(presentation.tags.isEmpty());
    }
    REQUIRE(references > 0);
    for (const auto& record : library.records()) {
        if (record.id.startsWith("factory-basic-")) {
            REQUIRE(record.tag.isNotEmpty());
            REQUIRE_FALSE(record.tags.isEmpty());
            REQUIRE(record.sequence.notes.size() >= 4);
            ++curatedCount;
        } else if (!record.id.startsWith("factory-midi-")) {
            REQUIRE(referencedIds.contains(record.id));
        }
    }
    REQUIRE(curatedCount == 6);
  #endif
}

TEST_CASE("Factory MIDI patterns include every playable performance and fit the playback queue",
        "[cycle-v2][pattern][factory][midi-import]") {
  #if defined(CYCLE_V2_SOURCE_DIR)
    const File content = File(CYCLE_V2_SOURCE_DIR).getChildFile("content");
    PatternLibrary library(content.getChildFile("patterns"), {});
    StringArray midiIds;
    for (const auto& file : content.getChildFile("midi").findChildFiles(
            File::findFiles, false, "*.mid")) {
        INFO(file.getFileName().toStdString());
        FileInputStream input(file);
        MidiFile midi;
        REQUIRE(midi.readFrom(input, false));
        size_t notes = 0;
        size_t controls = 0;
        for (int track = 0; track < midi.getNumTracks(); ++track) {
            for (const auto* event : *midi.getTrack(track)) {
                notes += event->message.isNoteOn();
                controls += event->message.isController();
            }
        }
        const auto id = "factory-midi-" + file.getFileNameWithoutExtension();
        const auto* pattern = library.find(id);
        if (notes == 0) {
            REQUIRE(pattern == nullptr);
            continue;
        }
        REQUIRE(pattern != nullptr);
        REQUIRE(pattern->factory);
        REQUIRE_FALSE(pattern->tags.isEmpty());
        REQUIRE(pattern->sequence.notes.size() == notes);
        REQUIRE(pattern->sequence.controls.size() == controls);
        String error;
        const auto schedule = PatternPlaybackSchedule::expand(pattern->sequence, error);
        INFO(error.toStdString());
        REQUIRE(schedule.has_value());
        size_t scheduledNotes = 0;
        for (const auto& event : *schedule) {
            scheduledNotes += event.message.isNoteOn();
        }
        REQUIRE(scheduledNotes == notes);
        midiIds.add(id);
    }
    REQUIRE_FALSE(midiIds.isEmpty());
    for (const auto& record : library.records()) {
        if (record.id.startsWith("factory-midi-")) {
            REQUIRE(midiIds.contains(record.id));
        }
    }
  #endif
}

TEST_CASE("Pattern storage counts both note edges against the MIDI queue",
        "[cycle-v2][pattern][serialization]") {
    PresetMidiSequence phrase;
    phrase.notes.resize(RealtimeMidiEventQueue::capacity / 2 - 1);
    phrase.controls = {{ 1, 0, 0.0 }, { 2, 0, 0.0 }};
    const auto roundTrip = [&phrase] {
        return PresetPresentationCodec::readSequenceJSON(
                PresetPresentationCodec::writeSequenceJSON(phrase));
    };
    REQUIRE(roundTrip().has_value());
    REQUIRE_FALSE(phrase.canAddNote());
    REQUIRE_FALSE(phrase.canAddControl());
    phrase.controls.push_back({ 3, 0, 0.0 });
    REQUIRE_FALSE(roundTrip().has_value());
    phrase.controls.clear();
    phrase.notes.emplace_back();
    REQUIRE(roundTrip().has_value());
    phrase.notes.emplace_back();
    REQUIRE_FALSE(roundTrip().has_value());
    phrase.notes.clear();
    phrase.controls.resize(513);
    REQUIRE_FALSE(roundTrip().has_value());
}

TEST_CASE("Pattern browser rows show notes and assign their stable ID",
        "[cycle-v2][pattern][ui]") {
    ScopedJuceInitialiser_GUI gui;
    PresetMidiSequence phrase;
    phrase.durationSeconds = 4.0;
    phrase.notes.push_back({ 48, 80, 0.0, 1.0 });
    phrase.notes.push_back({ 55, 105, 1.5, 0.5 });
    String selected;
    String createdName;
    String edited;
    PatternBrowser browser(
            [&](const String& id) { selected = id; },
            [&](const String& id) { edited = id; },
            [&](const String& name, const StringArray& tags) {
                createdName = name + ":" + tags.joinIntoString(",");
            });
    browser.setSize(310, 240);
    std::vector<PatternRecord> records;
    for (int index = 0; index < 8; ++index) {
        records.push_back({ "factory-" + String(index), "Pattern " + String(index),
                phrase, {}, true, index % 2 == 0 ? "Keys" : "Bass" });
    }
    browser.setRecords(records, {});
    const Image image = browser.createComponentSnapshot(browser.getLocalBounds());
    REQUIRE(image.isValid());
    REQUIRE(image.getWidth() == 310);
    auto* list = findChild(browser, "workspace.sidebar.patternList");
    REQUIRE(list != nullptr);
    auto* viewport = dynamic_cast<Viewport*>(
            findChild(browser, "workspace.sidebar.patternViewport"));
    REQUIRE(viewport != nullptr);
    const int rowHeight = list->getHeight() / (int) records.size();
    viewport->setViewPosition(0, 3 * rowHeight);
    const int scrollBeforeSelection = viewport->getViewPositionY();
    REQUIRE(scrollBeforeSelection > 0);
    const Time now = Time::getCurrentTime();
    const Point<float> rowPosition { 40.f, 3.f * rowHeight + 40.f };
    MouseEvent click(Desktop::getInstance().getMainMouseSource(),
            rowPosition, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, list, list,
            now, rowPosition, now, 1, false);
    list->mouseUp(click);
    REQUIRE(selected == "factory-3");
    REQUIRE(edited.isEmpty());
    browser.setRecords(records, selected);
    REQUIRE(viewport->getViewPositionY() == scrollBeforeSelection);
    auto* filter = dynamic_cast<SidebarTagCloud*>(
            findChild(browser, "workspace.sidebar.patternTags"));
    REQUIRE(filter != nullptr);
    REQUIRE(clickTarget(*filter, "workspace.sidebar.tag.bass"));
    REQUIRE(list->getHeight() == 4 * rowHeight);
    auto* search = dynamic_cast<LibrarySearchField*>(
            findChild(browser, "workspace.sidebar.patternSearch"));
    auto* create = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternNew"));
    auto* edit = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternEdit"));
    auto* rename = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternRename"));
    auto* remove = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternDelete"));
    REQUIRE(search != nullptr);
    REQUIRE(create != nullptr);
    REQUIRE(edit != nullptr);
    REQUIRE(NodeCanvasPresentation::controlHelpText(edit, browser)
            == "Create an editable copy of the selected factory MIDI pattern");
    REQUIRE(rename != nullptr);
    REQUIRE(remove != nullptr);
    REQUIRE(search->getX() == create->getX());
    REQUIRE(create->getHeight() == 28);
    REQUIRE(create->getY() > search->getBottom());
    REQUIRE(create->getX() < edit->getX());
    REQUIRE(edit->getX() < rename->getX());
    REQUIRE(rename->getX() < remove->getX());
    REQUIRE(remove->getRight() == search->getRight());
    search->setText("Pattern 1", true);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(list->getHeight() == rowHeight);
    search->setText({}, true);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    create->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    auto* prompt = dynamic_cast<AlertWindow*>(
            ModalComponentManager::getInstance()->getModalComponent(0));
    REQUIRE(prompt != nullptr);
    prompt->getTextEditor("name")->setText("Swing Variations");
    prompt->getTextEditor("tags")->setText("Bass, Acid");
    prompt->exitModalState(1);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(createdName == "Swing Variations:Bass,Acid");
}

TEST_CASE("Pattern favorite star toggles without assigning and combines with the tag filter",
        "[cycle-v2][pattern][ui][favorites]") {
    ScopedJuceInitialiser_GUI gui;
    PropertiesFile::Options options;
    options.applicationName = "CycleV2PatternFavoriteInteraction";
    options.doNotSave = true;
    options.osxLibrarySubFolder = "Application Support";
    PropertiesFile properties(options);
    LibraryFavorites favorites(properties, File("/tmp/factory-presets"));
    String selected;
    PatternBrowser browser(
            [&](const String& id) { selected = id; },
            [](const String&) {},
            [](const String&, const StringArray&) {},
            &favorites);
    browser.setBounds(0, 0, 310, 300);
    PresetMidiSequence phrase;
    phrase.durationSeconds = 2.0;
    phrase.notes.push_back({ 48, 90, 0.0, 0.5 });
    std::vector<PatternRecord> records {
            { "bass-one", "Bass One", phrase, {}, true, "Bass" },
            { "lead-one", "Lead One", phrase, {}, true, "Lead" }
    };
    browser.setRecords(records, {});
    auto* list = findChild(browser, "workspace.sidebar.patternList");
    auto* tagCloud = dynamic_cast<SidebarTagCloud*>(
            findChild(browser, "workspace.sidebar.patternTags"));
    REQUIRE(list != nullptr);
    REQUIRE(tagCloud != nullptr);

    const Point<float> starPosition = SidebarMediaRow::patternFavoriteBounds(
            { 0.f, 0.f, (float) list->getWidth(),
                    (float) SidebarMediaRow::height }).getCentre();
    const Time now = Time::getCurrentTime();
    const MouseEvent starClick(Desktop::getInstance().getMainMouseSource(),
            starPosition, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, list, list,
            now, starPosition, now, 1, false);
    list->mouseUp(starClick);
    REQUIRE(favorites.isPatternFavorite("bass-one"));
    REQUIRE(selected.isEmpty());
    REQUIRE(clickTarget(*tagCloud, "workspace.sidebar.favoriteFilter"));
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(tagCloud->favoritesOnly());
    REQUIRE(list->getHeight() == SidebarMediaRow::height);
    REQUIRE(clickTarget(*tagCloud, "workspace.sidebar.tag.lead"));
    REQUIRE(list->getHeight() == 0);
    REQUIRE(clickTarget(*tagCloud, "workspace.sidebar.tag.lead"));
    REQUIRE(list->getHeight() == SidebarMediaRow::height);
}

TEST_CASE("Pattern card uses the available row width and keeps notes below its header",
        "[cycle-v2][pattern][ui][layout]") {
    const juce::Rectangle<float> row { 0.f, 0.f, 250.f,
            (float) SidebarMediaRow::height };
    const auto card = SidebarMediaRow::cardBounds(row);
    const auto notes = SidebarMediaRow::patternPreviewBounds(row);
    REQUIRE(card.getX() == 2.f);
    REQUIRE(row.getRight() - card.getRight() == 2.f);
    REQUIRE(notes.getY() >= card.getY() + 26.f);
    REQUIRE(notes.getHeight() >= 45.f);
    REQUIRE(notes.getBottom() <= card.getBottom());
}

TEST_CASE("Pattern browser renames and deletes only selected user patterns",
        "[cycle-v2][pattern][ui][management]") {
    ScopedJuceInitialiser_GUI gui;
    String renamedId;
    String renamedTitle;
    String deletedId;
    String editedId;
    String createdTitle;
    int created {};
    PatternBrowser browser(
            [](const String&) {},
            [&](const String& id) { editedId = id; },
            [&](const String& name, const StringArray&) {
                ++created;
                createdTitle = name;
            },
            nullptr,
            [&](const String& id, const String& name) {
                renamedId = id;
                renamedTitle = name;
            },
            [&](const String& id) { deletedId = id; });
    browser.setBounds(0, 0, 310, 300);
    PresetMidiSequence phrase;
    phrase.notes.push_back({ 60, 90, 0.0, 1.0 });
    std::vector<PatternRecord> records {
            { "factory-pad", "Factory Pad", phrase, {}, true, "Pad" },
            { "user-pad", "My Pad", phrase, {}, false, "Pad" }
    };
    auto* edit = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternEdit"));
    auto* rename = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternRename"));
    auto* remove = dynamic_cast<Button*>(
            findChild(browser, "workspace.sidebar.patternDelete"));
    REQUIRE(edit != nullptr);
    REQUIRE(rename != nullptr);
    REQUIRE(remove != nullptr);

    browser.setRecords(records, "factory-pad");
    REQUIRE(edit->isEnabled());
    REQUIRE_FALSE(rename->isEnabled());
    REQUIRE_FALSE(remove->isEnabled());
    edit->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(editedId == "factory-pad");
    REQUIRE(created == 0);

    browser.setRecords(records, "user-pad");
    REQUIRE(rename->isEnabled());
    REQUIRE(remove->isEnabled());
    edit->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(editedId == "user-pad");
    REQUIRE(created == 0);
    rename->triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    auto* renamePrompt = dynamic_cast<AlertWindow*>(
            ModalComponentManager::getInstance()->getModalComponent(0));
    REQUIRE(renamePrompt != nullptr);
    renamePrompt->getTextEditor("name")->setText("Evening Pad");
    renamePrompt->exitModalState(1);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(renamedId == "user-pad");
    REQUIRE(renamedTitle == "Evening Pad");

    browser.setRecords(records, "factory-pad");
    const auto targets = browser.pointerTargetsForAutomation();
    const auto trash = std::find_if(targets.begin(), targets.end(), [](const auto& target) {
        return target.first == "workspace.sidebar.patternTrash.user-pad";
    });
    REQUIRE(trash != targets.end());
    REQUIRE(std::none_of(targets.begin(), targets.end(), [](const auto& target) {
        return target.first == "workspace.sidebar.patternTrash.factory-pad";
    }));
    const auto point = trash->second.getCentre();
    auto* list = findChild(browser, "workspace.sidebar.patternList");
    REQUIRE(list != nullptr);
    const auto local = list->getLocalPoint(&browser, point);
    const auto now = Time::getCurrentTime();
    list->mouseUp(MouseEvent(Desktop::getInstance().getMainMouseSource(), local,
            ModifierKeys::leftButtonModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
            list, list, now, local, now, 1, false));
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    auto* deletePrompt = dynamic_cast<AlertWindow*>(
            ModalComponentManager::getInstance()->getModalComponent(0));
    REQUIRE(deletePrompt != nullptr);
    deletePrompt->exitModalState(1);
    MessageManager::getInstance()->runDispatchLoopUntil(40);
    REQUIRE(deletedId == "user-pad");
    browser.setRecords({ records.front() }, "user-pad");
    REQUIRE_FALSE(edit->isEnabled());
    REQUIRE_FALSE(rename->isEnabled());
    REQUIRE_FALSE(remove->isEnabled());
}
