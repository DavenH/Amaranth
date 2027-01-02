#include "UI/Workspace.h"
#include "UI/DialogLookAndFeel.h"
#include "UI/PluginMenu.h"

namespace Daw {

using namespace juce;

void Workspace::notice(const String& text) {
    message = text;
    expires = Time::getMillisecondCounter() + 3400;
    repaint();
}

var Workspace::send(var command) {
    auto response = session.dispatch(command);
    if (!(bool) response["ok"]) {
        notice(response["message"]);
    }
    return response["data"];
}

void Workspace::simple(const String& op) {
    const auto result = send(object({ { "type", op } }));
    if ((op == "undo" || op == "redo") && result.hasProperty("action")) {
        notice((op == "undo" ? "Undid " : "Redid ") + result["action"].toString());
        expires = Time::getMillisecondCounter() + 1300;
    }
}

void Workspace::configurePitch() {
    addAndMakeVisible(pitchSlider);
    pitchSlider.setName("Global pitch");
    pitchSlider.setSliderStyle(Slider::LinearHorizontal);
    pitchSlider.setTooltip("Global pitch (semitones)");
    pitchSlider.textFromValueFunction = [](double value) {
        return (value > 0 ? "+" : "") + String((int) value);
    };
    pitchSlider.setRange(-pitchOffsetLimit, pitchOffsetLimit, 1.);
    pitchSlider.setTextBoxStyle(Slider::TextBoxLeft, true, 32, 24);
    pitchSlider.setDoubleClickReturnValue(true, 0.);
    pitchSlider.setScrollWheelEnabled(false);
    pitchSlider.setMouseClickGrabsKeyboardFocus(false);
    pitchSlider.onValueChange = [this] {
        if (pitchSlider.getThumbBeingDragged() >= 0) {
            session.audio().previewPitch((int) pitchSlider.getValue());
        } else {
            commitPitch();
        }
    };
    pitchSlider.onDragEnd = [this] { commitPitch(); };
}

void Workspace::commitPitch() {
    const int value = (int) pitchSlider.getValue();
    const int saved = session.project().getProperty("pitchOffset", 0);
    if (value != saved && !send(object({ { "type", "setPitchOffset" }, { "pitchOffset", value } })).isObject()) {
        session.audio().previewPitch(saved);
        pitchSlider.setValue(saved, dontSendNotification);
    }
}

void Workspace::togglePlay() {
    simple(session.playRequested() ? "stop" : "play");
}

void Workspace::toggleLoop() {
    auto root = session.project();
    if ((bool) root["loop"]) {
        send(object({ { "type", "setLoop" }, { "enabled", false } }));
        return;
    }
    loopClip(locate(root, session.selection()));
}

void Workspace::loopClip(Tree clip) {
    const double start = clip["startBeat"];
    const double end = clip.isValid() ? start + (double) clip["lengthBeats"] : jmax(4., endBeat(session.project()));
    send(object({ { "type", "setLoop" }, { "enabled", true }, { "startBeat", start }, { "endBeat", jmax(start + 0.0625, end) } }));
    seekTimeline(start);
}

void Workspace::menu(PopupMenu& items, Point<int> at) {
    items.setLookAndFeel(&style);
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(Area(1, 1).withPosition(localPointToGlobal(at))).withDeletionCheck(*this));
}

AlertWindow* Workspace::prompt(const String& title, const String& body) {
    return new Amaranth::StyledAlertWindow(title, body, this, {
            palette.surface, palette.insetBackground, palette.text, palette.border,
            palette.copper, palette.areaSelection, palette.raisedSurface });
}

void Workspace::showReport(const String& title, const String& body) {
    auto* dialog = prompt(title, body);
    dialog->addButton("OK", 1, KeyPress(KeyPress::returnKey), KeyPress(KeyPress::escapeKey));
    dialog->enterModalState(true, nullptr, true);
}

void Workspace::confirmDiscard(std::function<void()> proceed) {
    if (!session.dirty()) {
        proceed();
        return;
    }
    const auto revision = session.revision();
    auto* dialog = prompt("Save changes?", "Save changes to " + session.project()["name"].toString() + " before continuing?");
    dialog->addButton("Save", 1, KeyPress(KeyPress::returnKey));
    dialog->addButton("Discard", 2);
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    dialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = SafePointer<Workspace>(this), proceed = std::move(proceed), revision](int choice) {
        if (!safe || safe->session.revision() != revision) {
            return;
        }
        if (choice == 1) {
            safe->save(proceed);
        } else if (choice == 2) {
            proceed();
        }
    }), true);
}

void Workspace::confirmClear() {
    if (!roll) {
        return;
    }
    const auto revision = session.revision();
    const auto title = laneOf(boundClip) < 0 ? "Clear notes?" : "Clear automation?";
    String messageText = "Clear events throughout " + clipLabel(boundClip) + "?";
    if (boundClip.hasProperty("patternId")) {
        messageText += " This also affects linked copies.";
    }
    auto* dialog = prompt(title, messageText);
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    dialog->addButton("Clear", 1);
    dialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = SafePointer<Workspace>(this), clip = boundClip, revision](int choice) {
        if (safe && choice == 1 && safe->roll && safe->boundClip == clip
                && safe->session.selection() == clip["id"].toString() && safe->session.revision() == revision) {
            safe->roll->clearEvents();
        }
    }), true);
}

void Workspace::updateProjectTitle() {
    showingDirty = session.dirty();
    const auto name = session.project()["name"].toString();
    const auto active = session.project().getProperty("variation", "Main").toString();
    variation.setButtonText(active + String::fromUTF8("  ▾"));
    variation.setEnabled(!session.busy());
    project.setButtonText(showingDirty ? String::fromUTF8("●  ") + name : name);
}

void Workspace::remember(const File& file) {
    activeFile = file;
    updateProjectTitle();
    if (file != File()) {
        recent.addFile(file);
        recentFile.getParentDirectory().createDirectory();
        recentFile.replaceWithText(recent.toString());
    }
}

void Workspace::newProjectPrompt() {
    confirmDiscard([this] { simple("newProject"); });
}

void Workspace::save(std::function<void()> afterSave) {
    if (activeFile == File()) {
        choose("saveProject", std::move(afterSave));
    } else {
        saveTo(activeFile, afterSave);
    }
}

void Workspace::saveTo(const File& file, const std::function<void()>& afterSave) {
    if (send(object({ { "type", "saveProject" }, { "path", file.getFullPathName() } })).isString()) {
        notice("Project saved");
        if (afterSave) {
            afterSave();
        }
    }
}

void Workspace::scanPlugins(const String& path) {
    const auto result = send(object({ { "type", "scanPlugins" }, { "path", path } }));
    if (result.isObject()) {
        scan = result["jobId"].toString();
        notice(path.isEmpty() ? "Scanning VST3 plugins..." : "Scanning plugin...");
    }
}

PopupMenu Workspace::fileMenu() {
    PopupMenu items;
    items.addItem("New project", [this] { newProjectPrompt(); });
    items.addItem("Open...", [this] { choose("openProject"); });
    PopupMenu list;
    recent.removeNonExistentFiles();
    StringArray names, filenames;
    for (int i = 0; i < recent.getNumFiles(); ++i) {
        names.add(recent.getFile(i).getFileNameWithoutExtension());
        filenames.add(recent.getFile(i).getFileName());
    }
    for (int i = 0; i < recent.getNumFiles(); ++i) {
        const File file = recent.getFile(i);
        PopupMenu::Item item(names[i]);
        if (std::count(filenames.begin(), filenames.end(), filenames[i]) > 1) {
            item.shortcutKeyDescription = file.getParentDirectory().getFileName();
        } else if (std::count(names.begin(), names.end(), names[i]) > 1) {
            item.text = filenames[i];
        }
        item.action = [this, file] { filesDropped({ file.getFullPathName() }, 0, 0); };
        list.addItem(std::move(item));
    }
    if (list.getNumItems() > 0) {
        list.addSeparator();
        list.addItem("Clear recent projects", [this] {
            recent.clear();
            recentFile.replaceWithText({});
        });
    }
    items.addSubMenu("Open Recent", list, recent.getNumFiles() > 0);
    items.addItem("Open from history...", [this] { openHistory(); });
    items.addSeparator();
    items.addItem("Save", [this] { save(); });
    items.addItem("Save as...", [this] { choose("saveProject"); });
    items.addSubMenu("Versions and variations", versionMenu(), !session.busy());
    items.addSeparator();
    items.addItem("Sample browser", true, samples.getToggleState(), [this] { toggleSamples(); });
    items.addItem("Import audio...", [this] { choose("createAudioClip"); });
    items.addItem("Scan VST3...", [this] { scanPlugins(); });
  #if JUCE_MAC
    for (auto* format : session.catalog.formats.getFormats()) {
        if (format->getName() != "AudioUnit") {
            continue;
        }
        PopupMenu units;
        auto ids = format->searchPathsForPlugins({}, false, false);
        for (auto id : ids) {
            units.addItem(format->getNameOfPluginFromIdentifier(id), [this, id] {
                scanPlugins(id);
            });
        }
        if (units.getNumItems() > 0) {
            items.addSubMenu("Scan Audio Unit", units);
        }
    }
  #endif
    items.addSeparator();
    items.addItem("Audio settings...", [this] { audioSettings(); });
    items.addItem("Low-latency monitoring", true, session.audio().lowLatency(), [this] {
        auto& audio = session.audio();
        audio.setLowLatency(!audio.lowLatency());
        notice(audio.lowLatency() ? "Low-latency monitoring on" : "Full insert chain restored");
    });
    items.addSeparator();
    PopupMenu themes;
    for (bool light : { false, true }) {
        themes.addItem(light ? "Mesa (light)" : "Fold (dark)", true, palette.mesa == light, [this, light] {
            applyTheme(light);
            recentFile.getParentDirectory().createDirectory();
            recentFile.withFileExtension("theme").replaceWithText(light ? "Mesa" : "Fold");
        });
    }
    items.addSubMenu("Appearance", themes);
    items.addItem("Keyboard shortcuts...", [this] { shortcuts(); });
    return items;
}

void Workspace::addRelinkMenu(PopupMenu& items, Tree slot) {
    if (!slot.isValid()) {
        return;
    }
    const auto current = session.catalog.resolve(slot);
    if (!current || current->pluginFormatName != "VST3") {
        return;
    }
    PopupMenu copies;
    const auto path = current->fileOrIdentifier;
    const auto disk = PluginBuild::read(path);
    const auto loaded = session.audio().loadedBuild(slot["id"]);
    const auto displayed = loaded.isObject() ? loaded : disk;
    const bool pinned = slot.hasProperty("pinnedBuild");
    copies.addSectionHeader(current->name);
    const auto addBuild = [&](const String& label, const var& build, bool ticked = false) {
        PopupMenu::Item item(label);
        item.shortcutKeyDescription = PluginBuild::label(build);
        copies.addItem(item.setEnabled(false).setTicked(ticked));
    };
    if (displayed.isObject()) {
        addBuild(loaded.isObject() ? "Loaded" : "On disk", displayed, loaded.isObject());
    }
    copies.addItem(path, false, !displayed.isObject(), [] {});
    if (PluginBuild::differs(slot["savedBuild"], displayed)) {
        addBuild("Saved", slot["savedBuild"]);
    }
    if (PluginBuild::differs(loaded, disk)) {
        if (disk.isObject()) {
            addBuild("On disk", disk);
        } else {
            copies.addItem("Missing on disk", false, false, [] {});
        }
    }
    for (const auto& [type, build] : session.catalog.choices()) {
        if (Catalog::canRelink(*current, type)) {
            auto command = object({ { "type", "relinkPlugin" }, { "trackId", pluginTrack(slot)["id"] },
                    { "slotId", slot["id"] }, { "plugin", type.createIdentifierString() } });
            copies.addItem(build.isObject() ? PluginBuild::label(build) : type.fileOrIdentifier,
                    [this, command] { send(command); });
        }
    }
    copies.addSeparator();
    if (pinned || (disk.isObject() && !(bool) disk["published"] && !PluginBuild::differs(loaded, disk))) {
        auto command = object({ { "type", "pinPlugin" }, { "trackId", pluginTrack(slot)["id"] },
                { "slotId", slot["id"] }, { "pinned", !pinned } });
        copies.addItem("Pin development build", true, pinned, [this, command] { send(command); });
    }
    if (File::isAbsolutePath(path) && File(path).exists()) {
        copies.addItem("Show in Finder", [path] { File(path).revealToUser(); });
    }
    copies.addItem("Scan VST3...", [this] { scanPlugins(); });
    items.addSubMenu(slot.hasType("instrument") ? "Relink instrument" : "Relink effect", copies);
}

static File findInlay(const Catalog& catalog) {
    for (const auto& type : catalog.plugins.getTypes()) {
        if (type.isInstrument && type.pluginFormatName == "VST3" && type.name == "Inlay"
                && (type.manufacturerName == "Amaranth Audio Inc" || type.manufacturerName == "Amaranth")) {
            return {};
        }
    }
    for (auto* format : catalog.formats.getFormats()) {
        if (format->getName() == "VST3") {
            return inlayBundle(File::getSpecialLocation(File::currentApplicationFile), format->getDefaultLocationsToSearch());
        }
    }
    return {};
}

void Workspace::pluginMenu(Tree track, bool effect, Point<int> at, int insert) {
    PopupMenu items;
    if (effect) {
        addConnections(items, track, insert);
    }
    const auto choose = [this, track, effect, insert](String plugin) {
        auto cmd = object({ { "type", effect ? "addEffect" : "loadInstrument" }, { "trackId", track["id"] },
                { "plugin", plugin } });
        if (insert >= 0) {
            cmd.getDynamicObject()->setProperty("insertIndex", insert);
        }
        send(cmd);
    };
    const auto inlay = effect ? File() : findInlay(session.catalog);
    const auto select = [this, track, choose, inlay](String plugin) {
        if (inlay == File() || plugin != inlay.getFullPathName()) {
            choose(plugin);
            return;
        }
        const auto previous = instrumentSlot(track);
        session.catalog.scan(plugin, [safe = SafePointer<Workspace>(this), track, previous, choose, plugin](Catalog::ScanResult result) {
            if (!safe || track.getParent() != safe->session.project() || instrumentSlot(track) != previous) {
                return;
            }
            if (result.error.isNotEmpty()) {
                safe->notice(result.error);
                return;
            }
            choose(plugin);
        });
    };
    addPluginChoices(items, session.catalog.choices(), !effect, select, inlay);
    items.addSeparator();
    items.addItem("Scan VST3...", [this] { scanPlugins(); });
    menu(items, at);
}

static const std::map<int, String> commonControllers {
    { 1, "Modulation" }, { 7, "Volume" }, { 10, "Pan" }, { 11, "Expression" },
    { 64, "Sustain" }, { 74, "Brightness" }
};

String controllerLabel(int controller, bool compact, Tree track) {
    if (isParameterLane(controller)) {
        return clipLabel(track.getChildWithProperty("controller", controller));
    }
    if (isMixLane(controller)) {
        return controllerName(controller);
    }
    const String number = "CC " + String(controller);
    const auto it = commonControllers.find(controller);
    if (it != commonControllers.end()) {
        return compact ? it->second : it->second + String::fromUTF8("  ·  ") + number;
    }
    if (compact) {
        return number;
    }
    if (const auto* name = MidiMessage::getControllerName(controller)) {
        return number + String::fromUTF8("  ·  ") + String(name);
    }
    return number;
}

PopupMenu controllerMenu(std::function<void(int)> choose, int current, int disabled, bool mixOnly) {
    PopupMenu lanes;
    auto addLane = [&](PopupMenu& parent, int controller, const String& label, const String& detail = {}) {
        PopupMenu::Item item(label);
        item.shortcutKeyDescription = detail;
        item.isEnabled = controller != disabled;
        item.isTicked = controller == current;
        item.action = [choose, controller] { choose(controller); };
        parent.addItem(std::move(item));
    };
    for (int lane : { trackVolume, trackPan }) {
        addLane(lanes, lane, controllerName(lane));
    }
    if (mixOnly) {
        return lanes;
    }
    lanes.addSeparator();
    for (const auto& entry : commonControllers) {
        addLane(lanes, entry.first, entry.second, "CC " + String(entry.first));
    }
    lanes.addSeparator();
    PopupMenu other;
    for (int first = 0; first < 128; first += 16) {
        PopupMenu group;
        for (int controller = first; controller < first + 16; ++controller) {
            if (!commonControllers.count(controller)) {
                addLane(group, controller, "CC " + String(controller), MidiMessage::getControllerName(controller));
            }
        }
        other.addSubMenu("CC " + String(first) + String::fromUTF8(" – ") + String(first + 15), group);
    }
    lanes.addSubMenu("Other CC", other);
    return lanes;
}

PopupMenu Workspace::automationAtSelection(Tree target) {
    const bool plugin = target.hasProperty("plugin");
    const auto clip = locate(session.project(), session.selection());
    const auto track = plugin ? pluginTrack(target, clip.getParent()) : target;
    const bool sameTrack = clip.getParent() == track;
    const double start = sameTrack ? (double) clip["startBeat"] : session.audibleBeat();
    const double length = sameTrack ? (double) clip["lengthBeats"] : 16.;
    return plugin ? pluginAutomationMenu(track, target, start, length) : automationMenu(track, start, length);
}

void Workspace::automate(Tree track, Area button) {
    auto items = session.parameterMenu(track);
    items.setLookAndFeel(&style);
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(localAreaToGlobal(button)).withDeletionCheck(*this));
}

void Workspace::createStepsTrack() {
    const auto id = Uuid().toString();
    Array<var> commands {
        object({ { "type", "addTrack" }, { "trackId", id }, { "name", "Percussion" } }),
        object({ { "type", "setSteps" }, { "trackId", id }, { "steps", true } }),
        object({ { "type", "createClip" }, { "trackId", id }, { "name", "Beat 1" },
                { "startBeat", 4. * std::floor(firstBeat / 4.) }, { "lengthBeats", 4. } })
    };
    if (send(object({ { "type", "batch" }, { "commands", commands } })).isObject()) {
        xy.setToggleState(false, dontSendNotification);
        samples.setToggleState(false, dontSendNotification);
        firstBeat = 4. * std::floor(firstBeat / 4.);
        span = jmin(span, 20.);
        revealLastTrack();
    }
}

void Workspace::revealLastTrack() {
    handleUpdateNowIfNeeded();
    if (firstRow != lastFirstRow) {
        firstRow = lastFirstRow;
        resized();
    }
}

void Workspace::toggleSteps(Tree track) {
    const bool enabled = !(bool) track["steps"];
    send(object({ { "type", "setSteps" }, { "trackId", track["id"] }, { "steps", enabled } }));
}

void Workspace::addRoutingMenu(PopupMenu& items, Tree track) {
    const auto current = instrumentSlot(track);
    const int channel = track.getProperty("channel", 1);
    const auto route = [this, track](Tree slot, int midi, int pair) {
        send(object({ { "type", "routeInstrument" }, { "trackId", track["id"] },
                { "slotId", slot["id"] }, { "channel", midi }, { "outputPair", pair } }));
    };
    if (current.isValid()) {
        PopupMenu channels;
        const int pair = track.getProperty("outputPair", 1);
        for (int i = 1; i <= 16; ++i) {
            channels.addItem(String(i), i != channel, i == channel, [=] { route(current, i, pair); });
        }
        items.addSubMenu("MIDI channel", channels);
    }
    PopupMenu instruments;
    std::set<String> seen;
    for (auto source : session.project()) {
        auto slot = instrumentSlot(source);
        if (!slot.isValid() || !seen.insert(slot["id"].toString()).second) {
            continue;
        }
        auto* instance = session.audio().plugin(slot["id"]);
        if (!instance) {
            continue;
        }
        std::set<int> used;
        for (auto other : session.project()) {
            if (other != track && instrumentSlot(other) == slot) {
                used.insert(other.getProperty("outputPair", 1));
            }
        }
        PopupMenu outputs;
        int count = 0;
        for (int i = 0; i < instance->getBusCount(false); ++i) {
            count += instance->getBus(false, i)->getLastEnabledLayout().size();
        }
        for (int i = 1; i <= count / 2; ++i) {
            const bool selected = current == slot && (int) track.getProperty("outputPair", 1) == i;
            outputs.addItem(String(i * 2 - 1) + " / " + String(i * 2), !used.count(i) && !selected, selected,
                    [=] { route(slot, channel, i); });
        }
        instruments.addSubMenu(slot["name"].toString() + " (" + source["name"].toString() + ")", outputs);
    }
    if (instruments.getNumItems()) {
        items.addSubMenu("Instrument and return", instruments);
    }
}

namespace {
struct TrackSwatch final : PopupMenu::CustomComponent {
    void getIdealSize(int& width, int& height) override {
        width = 40;
        height = 34;
    }

    void paint(Graphics& g) override {
        if (isItemHighlighted()) {
            g.fillAll(findColour(PopupMenu::highlightedBackgroundColourId));
        }
        const auto square = getLocalBounds().withSizeKeepingCentre(24, 24);
        g.setColour(getItem()->colour);
        g.fillRect(square);
        if (getItem()->isTicked) {
            g.setColour(findColour(PopupMenu::textColourId));
            g.drawRect(square.expanded(3), 2);
        }
    }
};
}

void Workspace::trackMenu(Tree track, Point<int> at) {
    PopupMenu items;
    if ((bool) track["audio"]) {
        items.addItem("Import audio...", [this] { choose("createAudioClip"); });
    } else if (!(bool) track["room"]) {
        items.addItem("Steps", true, (bool) track["steps"], [this, track] { toggleSteps(track); });
        auto instrument = instrumentSlot(track);
        addRoutingMenu(items, track);
        addRelinkMenu(items, instrument);
        items.addItem(instrument.isValid() ? "Replace instrument..." : "Instrument...", [this, track, at] {
            pluginMenu(track, false, at);
        });
    }
    items.addSubMenu("Automation clip", automationMenu(track, session.audibleBeat(), 16.));
    items.addItem("Rename...", [this, track] {
        auto* dialog = prompt("Track name", {});
        dialog->addTextEditor("name", track["name"]);
        dialog->addButton("Rename", 1, KeyPress(KeyPress::returnKey));
        dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        dialog->setBounds(dialog->getBounds().withSizeKeepingCentre(272, dialog->getHeight()));
        dialog->enterModalState(true, ModalCallbackFunction::create([safe = SafePointer<Workspace>(this), dialog, track](int ok) {
            if (safe && ok) {
                safe->send(object({ { "type", "renameTrack" }, { "trackId", track["id"] },
                        { "name", dialog->getTextEditorContents("name") } }));
            }
        }), true);
        dialog->getTextEditor("name")->grabKeyboardFocus();
    });
    PopupMenu colours;
    const StringArray names { "Copper", "Blue", "Gold", palette.mesa ? "Brown" : "Teal",
            palette.mesa ? "Plum" : "Pink", palette.mesa ? "Teal" : "Sage" };
    const auto current = colour(track);
    for (int i = 0; i < (int) palette.tracks.size(); ++i) {
        const auto tint = palette.tracks[i];
        colours.addItem(PopupMenu::Item(names[i]).setID(i + 1).setColour(tint)
                .setTicked(tint == current).setCustomComponent(new TrackSwatch()));
    }
    items.addSubMenu("Colour", colours);
    items.addSeparator();
    items.addItem("Delete Track", [this, track] {
        if (track.getParent() == session.project()) {
            send(object({ { "type", "deleteTrack" }, { "trackId", track["id"] } }));
        }
    });
    items.setLookAndFeel(&style);
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(Area(1, 1).withPosition(localPointToGlobal(at))).withDeletionCheck(*this),
            [safe = SafePointer<Workspace>(this), track](int choice) {
                if (safe && choice >= 1 && choice <= (int) std::size(safe->palette.tracks)) {
                    safe->send(object({ { "type", "setTrackColour" }, { "trackId", track["id"] },
                            { "colour", safe->palette.tracks[choice - 1].toString() } }));
                }
            });
}

void Workspace::duplicateClip(const String& id) {
    const auto result = send(object({ { "type", "duplicateClip" }, { "clipId", id } }));
    const auto copy = locate(session.project(), result["id"]);
    if (copy.isValid()) {
        const double start = copy["startBeat"];
        const double end = start + (double) copy["lengthBeats"];
        firstBeat = jlimit(jmin(start, end - span), start, firstBeat);
    }
}

void Workspace::clipMenu(Tree clip, Point<int> at) {
    PopupMenu items;
    const auto id = clip["id"];
    items.addItem("Duplicate", [this, id] { duplicateClip(id); });
    items.addItem("Loop clip", [this, clip] { loopClip(clip); });
    if (isAudioClip(clip)) {
        items.addItem("Edit sample", [this, clip] {
            if (samples.getToggleState()) {
                toggleSamples();
            }
            selectPrimary(clip);
            if (audioEditor.isShowing()) {
                audioEditor.grabKeyboardFocus();
            }
        });
    } else {
        items.addItem("Make Unique", clip.hasProperty("patternId"), false, [this, id] {
            send(object({ { "type", "makeClipUnique" }, { "clipId", id } }));
        });
    }
    if (!isAudioClip(clip) && laneOf(clip) < 0) {
        items.addItem("Trim to last note", [this, clip] { trimToLastNote(clip); });
    }
    if (laneOf(clip) < 0) {
        items.addSubMenu("Automation clip", automationMenu(clip.getParent(), clip["startBeat"], clip["lengthBeats"]));
    }
    const double split = isAudioClip(clip) ? beatAt(at.x) : std::round(beatAt(at.x) * 4) / 4;
    items.addItem("Split here", [this, id, split] {
        send(object({ { "type", "splitClip" }, { "clipId", id }, { "startBeat", split } }));
    });
    items.addItem("Delete", [this, id] { send(object({ { "type", "deleteClip" }, { "clipId", id } })); });
    menu(items, at);
}

bool Workspace::isInterestedInFileDrag(const StringArray& files) {
    if (files.size() != 1) {
        return false;
    }
    const File file(files[0]);
    return isProjectFile(file) || file.hasFileExtension("flp") || file.hasFileExtension("vst3") || AudioAsset::accepts(file);
}

void Workspace::filesDropped(const StringArray& files, int x, int y) {
    if (!isInterestedInFileDrag(files)) {
        return;
    }
    if (AudioAsset::accepts(File(files[0]))) {
        audioDrop(File(files[0]), x, y);
    } else if (File(files[0]).hasFileExtension("vst3")) {
        scanPlugins(files[0]);
    } else {
        const bool flp = File(files[0]).hasFileExtension("flp");
        const auto open = [this, file = files[0], flp] {
            auto result = send(object({ { "type", flp ? "importFlp" : "openProject" }, { "path", file } }));
            if (flp && result.isObject()) {
                showReport("FL Studio import",
                        result["tracks"].toString() + " tracks. Effects use approximate matches at default settings.\n"
                        + result["report"].toString());
            }
        };
        const auto inlay = flp ? findInlay(session.catalog) : File();
        if (inlay == File()) {
            confirmDiscard(open);
            return;
        }
        notice("Scanning Inlay...");
        session.catalog.scan(inlay.getFullPathName(), [safe = SafePointer<Workspace>(this), open,
                revision = session.revision()](Catalog::ScanResult) {
            if (safe && safe->session.revision() == revision) {
                safe->confirmDiscard(open);
            }
        });
    }
}

void Workspace::choose(const String& op, std::function<void()> afterSave) {
    const bool saving = op == "saveProject" || op == "renderAudio";
    const String extension = op == "renderAudio" ? ".wav" : projectExtension;
    const String filter = op == "createAudioClip" ? AudioAsset::extensions
            : op == "openProject" ? "*" + extension + ";*" + legacyExtension + ";*.flp" : "*" + extension;
    const bool projectFile = op == "openProject" || op == "saveProject";
    const auto base = projectFile && activeFile != File() && activeFile.getParentDirectory().isDirectory()
            ? activeFile.getParentDirectory() : File::getSpecialLocation(File::userDocumentsDirectory);
    chooser = std::make_unique<FileChooser>(saving ? "Save" : "Open",
            saving ? base.getChildFile(session.project()["name"].toString() + extension) : base, filter);
    const int flags = saving ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
            : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
    chooser->launchAsync(flags, [safe = SafePointer<Workspace>(this), op, extension, saving,
            revision = session.revision(), afterSave = std::move(afterSave)](const FileChooser& dialog) {
        if (!safe || dialog.getResult() == File()) {
            return;
        }
        auto file = dialog.getResult();
        if (!saving) {
            safe->filesDropped({ file.getFullPathName() }, 0, 0);
            return;
        }
        if (op == "saveProject") {
            if (safe->session.revision() == revision) {
                safe->saveTo(file.withFileExtension(extension), afterSave);
            } else {
                safe->notice("Project changed. Please save again.");
            }
            return;
        }
        auto cmd = safe->options;
        cmd.getDynamicObject()->setProperty("path", file.withFileExtension(extension).getFullPathName());
        auto result = safe->send(cmd);
        if (result.isObject()) {
            safe->job = result["jobId"].toString();
            safe->render.setButtonText("Cancel");
        }
    });
}

void Workspace::renderOptions() {
    if (job.isNotEmpty()) {
        send(object({ { "type", "cancelRender" }, { "jobId", job } }));
        return;
    }
    auto* dialog = prompt("Render stereo WAV", "32-bit float");
    dialog->addComboBox("range", { "Project", "Loop" }, "Range");
    dialog->addComboBox("rate", { "48000", "44100", "96000" }, "Sample rate");
    dialog->addComboBox("block", { "512", "128", "256", "1024" }, "Block size");
    dialog->addTextEditor("tail", "2", "Tail in seconds");
    dialog->addButton("Choose file...", 1, KeyPress(KeyPress::returnKey));
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    dialog->enterModalState(true, ModalCallbackFunction::create([safe = SafePointer<Workspace>(this), dialog](int ok) {
        if (!safe || !ok) {
            return;
        }
        auto root = safe->session.project();
        const bool looped = dialog->getComboBoxComponent("range")->getSelectedItemIndex() == 1;
        safe->options = object({ { "type", "renderAudio" },
                { "startBeat", looped ? (double) root["loopStart"] : 0.0 },
                { "endBeat", looped ? (double) root["loopEnd"] : endBeat(root) },
                { "tailSeconds", dialog->getTextEditorContents("tail").getDoubleValue() },
                { "sampleRate", dialog->getComboBoxComponent("rate")->getText().getIntValue() },
                { "blockSize", dialog->getComboBoxComponent("block")->getText().getIntValue() } });
        safe->choose("renderAudio");
    }), true);
}

void Workspace::logEdit(const String& entry) {
    activity.insert(0, entry);
    if (activity.size() > 12) {
        activity.remove(12);
    }
}

void Workspace::showActivity() {
    PopupMenu items;
    items.addSectionHeader("Recent agent commands");
    if (activity.isEmpty()) {
        items.addItem(1, "No edits this session", false);
    }
    for (auto& actionName : activity) {
        items.addItem(1, actionName, false);
    }
    menu(items, agent.getBounds().getBottomLeft());
}

}
