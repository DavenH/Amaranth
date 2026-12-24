#include "UI/Workspace.h"
#include "UI/DialogLookAndFeel.h"
#include "UI/GradientMenuItem.h"

namespace Daw {

using namespace juce;

Palette::Scheme::Scheme(const Amaranth::WaveformGradients::Entry& entry) :
        id(entry.id)
    ,   name(entry.label)
    ,   gradient(Amaranth::WaveformGradients::gradient(entry.style)) {
    for (size_t i = 0; i < stops.size(); ++i) {
        const auto t = (i + 0.5) / stops.size();
        const auto sample = gradient.getPixelAt(roundToInt(t * (gradient.getWidth() - 1)), 0);
        // Lift only the darkest samples for small labels on the navy surface.
        const float light = sample.getPerceivedBrightness();
        stops[i] = light < 0.45f ? sample.interpolatedWith(Colours::white, (0.45f - light) / (1.f - light)) : sample;
    }
    accent = stops[4];
    selection = Palette::surface.interpolatedWith(stops[4], 0.6f);
    meterTop = stops.back();
    meterBase = stops[3];
}

const std::vector<Palette::Scheme>& Palette::schemes() {
    static const auto options = [] {
        std::vector<Scheme> result;
        for (const auto& entry : Amaranth::WaveformGradients::entries) {
            result.emplace_back(entry);
        }
        return result;
    }();
    return options;
}

void Workspace::applyScheme(const Palette::Scheme& option) {
    scheme = &option;
    style.setColour(TextButton::buttonOnColourId, option.selection);
    render.setColour(TextButton::buttonColourId, option.selection);
    const auto strip = option.gradient;
    schemePicker.setImages(false, true, false, strip, 0.9f, {}, strip, 1.f, {}, strip, 0.7f, {});
    schemePicker.setTooltip("Colour scheme: " + String(option.name));
    repaint();
}

void Workspace::chooseScheme() {
    using namespace Amaranth::GradientMenu;
    PopupMenu items;
    int index = 1;
    for (const auto& option : Palette::schemes()) {
        Choice choice { option.id, option.name, option.gradient };
        items.addCustomItem(index++, std::make_unique<GradientMenuItem>(choice, scheme == &option), nullptr, choice.label);
    }
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(&schemePicker)
            .withTargetScreenArea(schemePicker.getScreenBounds()).withDeletionCheck(*this),
            [safe = SafePointer<Workspace>(this)](int id) {
                if (safe && id > 0 && id <= (int) std::size(Palette::schemes())) {
                    safe->applyScheme(Palette::schemes()[id - 1]);
                    auto file = safe->recentFile.withFileExtension("colours");
                    file.getParentDirectory().createDirectory();
                    file.replaceWithText(safe->scheme->id);
                }
            });
}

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
    send(object({ { "type", op } }));
}

void Workspace::togglePlay() {
    simple(session.audio().playing ? "stop" : "play");
}

void Workspace::toggleLoop() {
    auto root = session.project();
    const bool enabled = !(bool) root["loop"];
    const double start = boundClip.isValid() ? (double) boundClip["startBeat"] : 0;
    const double end = boundClip.isValid() ? start + (double) boundClip["lengthBeats"] : jmax(4., endBeat(root));
    send(object({ { "type", "setLoop" }, { "enabled", enabled }, { "startBeat", start }, { "endBeat", end } }));
    if (enabled) {
        send(object({ { "type", "seek" }, { "beat", start } }));
    }
}

void Workspace::menu(PopupMenu& items, Point<int> at) {
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(Area(1, 1).withPosition(localPointToGlobal(at))).withDeletionCheck(*this));
}

AlertWindow* Workspace::prompt(const String& title, const String& body) {
    return new Amaranth::StyledAlertWindow(title, body, this, scheme->selection);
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
    auto* dialog = prompt("Discard changes?", "Unsaved changes to " + project.getButtonText() + " will be lost.");
    dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
    dialog->addButton("Discard", 1);
    dialog->enterModalState(true, ModalCallbackFunction::create(
            [safe = SafePointer<Workspace>(this), proceed = std::move(proceed), revision](int ok) {
        if (safe && ok == 1 && safe->session.revision() == revision) {
            proceed();
        }
    }), true);
}

void Workspace::remember(const File& file) {
    activeFile = file;
    if (file != File()) {
        recent.addFile(file);
        recentFile.getParentDirectory().createDirectory();
        recentFile.replaceWithText(recent.toString());
    }
}

void Workspace::newProjectPrompt() {
    confirmDiscard([this] { simple("newProject"); });
}

void Workspace::save() {
    if (activeFile == File()) {
        choose("saveProject");
    } else if (send(object({ { "type", "saveProject" }, { "path", activeFile.getFullPathName() } })).isString()) {
        notice("Project saved");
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
        String label = names[i];
        if (std::count(filenames.begin(), filenames.end(), filenames[i]) > 1) {
            label += " — " + file.getParentDirectory().getFileName();
        } else if (std::count(names.begin(), names.end(), names[i]) > 1) {
            label = filenames[i];
        }
        list.addItem(label, [this, file] { filesDropped({ file.getFullPathName() }, 0, 0); });
    }
    if (list.getNumItems() > 0) {
        list.addSeparator();
        list.addItem("Clear recent projects", [this] {
            recent.clear();
            recentFile.replaceWithText({});
        });
    }
    items.addSubMenu("Open Recent", list, recent.getNumFiles() > 0);
    items.addSeparator();
    items.addItem("Save", [this] { save(); });
    items.addItem("Save as...", [this] { choose("saveProject"); });
    items.addSeparator();
    items.addItem("Scan VST3...", [this] { choose("scanPlugins"); });
  #if JUCE_MAC
    for (auto* format : session.catalog.formats.getFormats()) {
        if (format->getName() != "AudioUnit") {
            continue;
        }
        PopupMenu units;
        auto ids = format->searchPathsForPlugins({}, false, false);
        for (auto id : ids) {
            units.addItem(format->getNameOfPluginFromIdentifier(id), [this, id] {
                scan = send(object({ { "type", "scanPlugins" }, { "path", id } }))["jobId"].toString();
            });
        }
        if (units.getNumItems() > 0) {
            items.addSubMenu("Scan Audio Unit", units);
        }
    }
  #endif
    items.addSeparator();
    items.addItem("Keyboard shortcuts...", [this] { shortcuts(); });
    return items;
}

void Workspace::pluginMenu(Tree track, bool effect, Point<int> at) {
    PopupMenu items;
    for (const auto& plugin : session.catalog.plugins.getTypes()) {
        if (plugin.isInstrument != effect) {
            items.addItem(plugin.name + "   /   " + plugin.pluginFormatName, [this, track, plugin, effect] {
                send(object({ { "type", effect ? "addEffect" : "loadInstrument" }, { "trackId", track["id"] },
                        { "plugin", plugin.createIdentifierString() } }));
            });
        }
    }
    items.addSeparator();
    items.addItem("Scan VST3...", [this] { choose("scanPlugins"); });
    menu(items, at);
}

PopupMenu Workspace::automationMenu(Tree track, double start, double length) {
    PopupMenu lanes;
    auto addLane = [&](PopupMenu& parent, int controller, const String& label) {
        parent.addItem(label, [this, track, controller, start, length] {
            insertClip(track, controller, start, length);
        });
    };
    const std::map<int, String> common {
        { 1, "Modulation" }, { 7, "Volume" }, { 10, "Pan" }, { 11, "Expression" },
        { 64, "Sustain" }, { 74, "Brightness" }
    };
    for (const auto& [controller, name] : common) {
        addLane(lanes, controller, name + "   /   CC " + String(controller));
    }
    lanes.addSeparator();
    PopupMenu other;
    for (int first = 0; first < 128; first += 16) {
        PopupMenu group;
        for (int controller = first; controller < first + 16; ++controller) {
            if (!common.count(controller)) {
                auto label = controllerName(controller);
                if (const auto* name = MidiMessage::getControllerName(controller)) {
                    label += "   /   " + String(name);
                }
                addLane(group, controller, label);
            }
        }
        other.addSubMenu("CC " + String(first) + " – " + String(first + 15), group);
    }
    lanes.addSubMenu("Other CC", other);
    return lanes;
}

void Workspace::automate(Tree track, Area button) {
    const auto clip = locate(session.project(), session.selection());
    const bool sameTrack = clip.getParent() == track;
    auto items = automationMenu(track, sameTrack ? (double) clip["startBeat"] : session.audio().position.load(),
            sameTrack ? (double) clip["lengthBeats"] : 16.);
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(localAreaToGlobal(button)).withDeletionCheck(*this));
}

void Workspace::trackMenu(Tree track, Point<int> at) {
    PopupMenu items;
    items.addItem("Instrument...", [this, track, at] { pluginMenu(track, false, at); });
    items.addSubMenu("Automation clip", automationMenu(track, session.audio().position.load(), 16.));
    items.addItem("Rename...", [this, track] {
        auto* dialog = prompt("Track name", {});
        dialog->addTextEditor("name", track["name"]);
        dialog->addButton("Rename", 1, KeyPress(KeyPress::returnKey));
        dialog->addButton("Cancel", 0, KeyPress(KeyPress::escapeKey));
        dialog->enterModalState(true, ModalCallbackFunction::create([safe = SafePointer<Workspace>(this), dialog, track](int ok) {
            if (safe && ok) {
                safe->send(object({ { "type", "renameTrack" }, { "trackId", track["id"] },
                        { "name", dialog->getTextEditorContents("name") } }));
            }
        }), true);
    });
    PopupMenu colours;
    colours.addItem("Use colour scheme", [this, track] {
        send(object({ { "type", "setTrackColour" }, { "trackId", track["id"] }, { "colour", "" } }));
    });
    colours.addSeparator();
    int swatchId = 2;
    for (auto stop : scheme->stops) {
        colours.addColouredItem(swatchId++, juce::String::fromUTF8("━━━━━━━━━━━━"), stop, true, false);
    }
    items.addSubMenu("Colour", colours);
    items.showMenuAsync(PopupMenu::Options().withTargetComponent(this)
            .withTargetScreenArea(Area(1, 1).withPosition(localPointToGlobal(at))).withDeletionCheck(*this),
            [safe = SafePointer<Workspace>(this), track](int choice) {
                if (safe && choice >= 2 && choice <= (int) safe->scheme->stops.size() + 1) {
                    safe->send(object({ { "type", "setTrackColour" }, { "trackId", track["id"] },
                            { "colour", safe->scheme->stops[choice - 2].toString() } }));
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
    items.addItem("Make Unique", clip.hasProperty("patternId"), false, [this, id] {
        send(object({ { "type", "makeClipUnique" }, { "clipId", id } }));
    });
    if (laneOf(clip) < 0) {
        items.addSubMenu("Automation clip", automationMenu(clip.getParent(), clip["startBeat"], clip["lengthBeats"]));
    }
    items.addItem("Split here", [this, id, at] {
        send(object({ { "type", "splitClip" }, { "clipId", id },
                { "startBeat", std::round(beatAt(at.x) * 4) / 4 } }));
    });
    items.addItem("Delete", [this, id] { send(object({ { "type", "deleteClip" }, { "clipId", id } })); });
    menu(items, at);
}

bool Workspace::isInterestedInFileDrag(const StringArray& files) {
    return files.size() == 1 && (isProjectFile(File(files[0])) || File(files[0]).hasFileExtension("vst3"));
}

void Workspace::filesDropped(const StringArray& files, int, int) {
    if (File(files[0]).hasFileExtension("vst3")) {
        scan = send(object({ { "type", "scanPlugins" }, { "path", files[0] } }))["jobId"].toString();
        notice("Scanning plugin...");
    } else {
        confirmDiscard([this, file = files[0]] {
            send(object({ { "type", "openProject" }, { "path", file } }));
        });
    }
}

void Workspace::choose(const String& op) {
    const bool saving = op == "saveProject" || op == "renderAudio";
    const String extension = op == "renderAudio" ? ".wav" : op == "scanPlugins" ? ".vst3" : projectExtension;
    const String filter = op == "openProject" ? "*" + extension + ";*" + legacyExtension : "*" + extension;
    const auto base = File::getSpecialLocation(File::userDocumentsDirectory);
    chooser = std::make_unique<FileChooser>(saving ? "Save" : "Open",
            saving ? base.getChildFile(project.getButtonText() + extension) : base, filter);
    const int flags = saving ? FileBrowserComponent::saveMode | FileBrowserComponent::warnAboutOverwriting
            : FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles;
    chooser->launchAsync(flags, [safe = SafePointer<Workspace>(this), op, extension, saving](const FileChooser& dialog) {
        if (!safe || dialog.getResult() == File()) {
            return;
        }
        auto file = dialog.getResult();
        if (!saving) {
            safe->filesDropped({ file.getFullPathName() }, 0, 0);
            return;
        }
        auto cmd = op == "renderAudio" ? safe->options : object({ { "type", op } });
        cmd.getDynamicObject()->setProperty("path", file.withFileExtension(extension).getFullPathName());
        auto result = safe->send(cmd);
        if (op == "renderAudio" && result.isObject()) {
            safe->job = result["jobId"].toString();
            safe->render.setButtonText("Cancel");
        } else if (result.isString()) {
            safe->notice("Project saved");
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
