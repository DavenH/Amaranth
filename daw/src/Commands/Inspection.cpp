#include "Commands/Session.h"
#include "Hosting/Automation.h"
#include "Project/NoteComparison.h"

namespace Daw {

using namespace juce;

var Session::editScore(const String& id) const {
    auto score = journal.score(id);
    if (score.isVoid()) {
        throw String("Unknown or expired edit");
    }
    return score;
}

var Session::inspect(const var& command) {
    const auto op = action(command);
    if (op == "capabilities") {
        return object({ { "commands", StringArray::fromTokens(
                "ping newProject renameProject openProject importFlp saveProject inspectSession inspectProject batch undo redo scanPlugins getScanStatus "
                "listHistories openVersion exportHistory inspectScore inspectHistory createVersion restoreVersion createVariation switchVariation "
                "inspectEditHistory inspectEditScore inspectEditNotes previewMidiTransfer applyMidiTransfer "
                "auditionMidiTransfer stopMidiAudition "
                "listPlugins loadInstrument routeInstrument relinkPlugin pinPlugin addConnection setConnection addEffect removeEffect moveEffect bypassEffect inspectPlugin "
                "listParameters setParameter listPrograms selectProgram openPluginEditor closePluginEditor "
                "addTrack deleteTrack setSteps setSwing setHumanize setKitMix setKitSample renameTrack setTrackColour setTrackGain setPan setMute setSolo inspectTrack readMeters "
                "createAudioClip setAudioClip createClip createAutomationClip selectClip inspectClip moveClip resizeClip splitClip duplicateClip makeClipUnique deleteClip "
                "setNotes editNotes setCCLane editCCPoints inspectCCLane setPitchOffset setTempo setLoop play stop seek audition "
                "renderAudio getRenderStatus cancelRender screenshot quit", false) } });
    }
    if (op == "inspectEditHistory") {
        auto data = journal.inspect((bool) command["review"]);
        if (const auto error = journalError(); error.isNotEmpty()) {
            data.getDynamicObject()->setProperty("error", error);
        }
        return data;
    }
    if (op == "inspectEditScore") {
        return editScore(command["editId"]);
    }
    if (op == "inspectEditNotes") {
        const auto from = editScore(command["fromId"]);
        const auto to = editScore(command["toId"]);
        Array<var> patterns;
        for (const auto& item : NoteComparison::compare(from, to)) {
            patterns.add(object({ { "track", item.track }, { "pattern", item.pattern }, { "placements", item.placements },
                    { "added", item.added }, { "removed", item.removed }, { "modified", item.modified } }));
        }
        return patterns;
    }
    if (op == "listPlugins") {
        Array<var> list;
        for (const auto& [type, build] : catalog.choices()) {
            list.add(object({ { "name", type.name }, { "id", type.createIdentifierString() },
                    { "format", type.pluginFormatName }, { "path", type.fileOrIdentifier },
                    { "instrument", type.isInstrument }, { "build", build } }));
        }
        return object({ { "plugins", list }, { "failed", catalog.plugins.getBlacklistedFiles() } });
    }
    if (op == "inspectSession") {
        return object({ { "project", root["name"] }, { "modified", dirty() },
                { "undo", nextEdit(true) }, { "redo", nextEdit(false) },
                { "playing", transport().playing.load() }, { "loading", busy() },
                { "midiTransfer", midiTransferStatus() },
                { "automaticRecovery", recovery.status() }, { "editHistoryError", journalError() },
                { "executable", File::getSpecialLocation(File::currentExecutableFile).getFullPathName() } });
    }
    if (op == "inspectProject") {
        auto errors = live->errors;
        if (auto failure = live->failedHelper(); failure.isNotEmpty()) {
            errors.add(failure);
        }
        return object({ { "project", describe(root) }, { "beat", transport().position.load() },
                { "playing", transport().playing.load() }, { "loading", busy() }, { "errors", errors },
                { "selected", selected }, { "modified", dirty() } });
    }
    if (op == "readMeters") {
        Array<var> meters;
        for (auto track : root) {
            const String id = track["id"];
            if (track.hasType("instruments")) {
                continue;
            }
            meters.add(object({ { "trackId", id }, { "left", live->peak(id, 0) }, { "right", live->peak(id, 1) } }));
        }
        return meters;
    }
    if (op == "inspectPlugin") {
        return pluginCommand(command);
    }
    auto node = op == "inspectTrack" ? find(root, command["trackId"]) : locate(root, command["clipId"]);
    if (!node.isValid()) {
        throw String("Unknown project object");
    }
    if (op == "inspectCCLane") {
        if (laneOf(node) < 0) {
            throw String("Expected an automation clip ID");
        }
        return node["cc"];
    }
    return describe(node);
}

void Session::setEditorTheme(bool light) {
    lightEditors = light;
    for (auto& [id, window] : windows) {
        window->setTheme(light);
    }
}

var Session::pluginCommand(const var& command) {
    const auto op = action(command);
    String id = command["slotId"];
    if (id.isEmpty()) {
        id = instrumentSlot(find(root, command["trackId"]))["id"].toString();
    }
    auto* instance = live->plugin(id);
    if (!instance) {
        throw String("Plugin unavailable");
    }
    auto* isolated = IsolatedPlugin::from(instance);
    const auto& parameters = instance->getParameters();
    if (op == "inspectPlugin") {
        const auto slot = locate(root, id);
        const auto type = catalog.resolve(slot);
        return object({ { "slotId", id }, { "name", instance->getName() },
                { "savedBuild", slot["savedBuild"] }, { "loadedBuild", live->loadedBuild(id) },
                { "diskBuild", type ? PluginBuild::read(type->fileOrIdentifier) : var() },
                { "helperPid", isolated ? isolated->processId() : 0 },
                { "helperFailed", isolated && isolated->failed() },
                { "helperUnderruns", isolated ? isolated->underruns() : 0 },
                { "parameters", parameters.size() }, { "programs", instance->getNumPrograms() },
                { "currentProgram", instance->getCurrentProgram() },
                { "sampleRate", instance->getSampleRate() }, { "blockSize", instance->getBlockSize() },
                { "outputChannels", instance->getTotalNumOutputChannels() }, { "latency", instance->getLatencySamples() } });
    }
    if (isolated && (op == "openPluginEditor" || op == "closePluginEditor")) {
        const bool open = op == "openPluginEditor";
        mayHavePluginEdits |= open;
        isolated->showEditor(open);
        return id;
    }
    if (op == "openPluginEditor") {
        // A native editor may change opaque state without notifying the host.
        mayHavePluginEdits = true;
        watchPlugin(id);
        auto& window = windows[id];
        if (!window) {
            const auto store = outputPreferences == File() ? File() : outputPreferences.getSiblingFile("editors.xml");
            EditorWindow::Menu automation;
            if (parameterMenu) {
                automation = [this, id] {
                    return parameterMenu ? parameterMenu(locate(root, id)) : PopupMenu();
                };
            }
            window = std::make_unique<EditorWindow>(*instance, store, lightEditors, [this] {
                mayHavePluginEdits = true;
            }, std::move(automation));
        }
        window->setVisible(true);
        window->toFront(true);
        return id;
    }
    if (op == "closePluginEditor") {
        windows.erase(id);
        flushPluginEdits();
        watches.erase(id);
        return id;
    }
    if (op == "listPrograms") {
        StringArray names;
        for (int i = 0; i < instance->getNumPrograms(); ++i) {
            names.add(instance->getProgramName(i));
        }
        return names;
    }
    if (op == "listParameters") {
        Array<var> result;
        for (auto* parameter : parameters) {
            result.add(object({ { "index", parameter->getParameterIndex() }, { "name", parameter->getName(100) },
                    { "value", parameter->getValue() }, { "parameterId", automationId(*parameter) } }));
        }
        return result;
    }
    const int index = command.getProperty("index", -1);
    if (op == "selectProgram" && isPositiveAndBelow(index, instance->getNumPrograms())) {
        watchPlugin(id);
        instance->setCurrentProgram(index);
        live->programChanged(id);
    } else if (op == "setParameter" && isPositiveAndBelow(index, parameters.size())
            && isPositiveAndNotGreaterThan((float) command.getProperty("value", -1), 1.f)) {
        watchPlugin(id);
        auto* parameter = parameters[index];
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(command["value"]);
        parameter->endChangeGesture();
    } else {
        throw String("Invalid program or parameter");
    }
    recordPlugin(id, op == "setParameter" ? index : -1, op);
    if (!windows.count(id)) {
        watches.erase(id);
    }
    return index;
}

}
