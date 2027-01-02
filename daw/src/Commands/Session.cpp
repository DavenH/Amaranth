#include "Commands/Session.h"
#include "Import/Flp.h"
#include "Project/History.h"
#include "Project/JournalFile.h"

namespace Daw {

using namespace juce;

Session::Session(Catalog& registry, File preferences, File library) :
        catalog(registry)
    ,   historyLibrary(std::move(library))
    ,   outputPreferences(std::move(preferences))
    ,   live(std::make_shared<Engine>(outputRate, outputBlock, false)) {
    if (historyLibrary != File()) {
        journalFile = std::make_shared<JournalFile>(historyLibrary, root, journal);
    }
    live->load(root, catalog, [] {});
}

Session::~Session() {
    flushPluginEdits();
    *alive = false;
    saveJournal();
    if (device) {
        device->removeAudioCallback(&player);
        player.setSource(nullptr);
        renderPool.reset();
        device->closeAudioDevice();
    }
}

void Session::saveJournal(ThreadPool* writer) {
    if (journalFile) {
        journalFile->save(journal, writer);
    }
}

String Session::journalError() const {
    return journalFile ? journalFile->error() : String();
}

void Session::beginJournal() {
    previous = {};
    redoAnchor = {};
    journal.reset(root);
    if (journalFile) {
        journalFile = std::make_shared<JournalFile>(historyLibrary, root, journal);
    }
}

String Session::startDevice() {
    if (!device) {
        device = std::make_unique<AudioDeviceManager>();
        player.setSource(this);
        device->addAudioCallback(&player);
    }
    if (device->getCurrentAudioDevice()) {
        // Retry a device-rate conversion after the user has released audio.
        matchOutput();
        return live->errors.contains(AudioAsset::memoryError) ? AudioAsset::memoryError : String();
    }
    AudioDeviceManager::AudioDeviceSetup setup;
    auto saved = outputPreferences.existsAsFile() ? parseXML(outputPreferences) : nullptr;
    if (outputPreferences != File()) {
        setup.bufferSize = 128;
    }
    auto error = device->initialise(0, 2, saved.get(), true, {}, &setup);
    if (error.isNotEmpty()) {
        error = device->initialiseWithDefaultDevices(0, 2);
    }
    const auto name = device->getAudioDeviceSetup().outputDeviceName;
    displayDelayMs = saved && saved->getStringAttribute("audioOutputDeviceName") == name
            ? jlimit(-500, 500, saved->getIntAttribute("displayDelayMs")) : 0;
    return error.isEmpty() && live->errors.contains(AudioAsset::memoryError) ? AudioAsset::memoryError : error;
}

String Session::configureOutput(const AudioDeviceManager::AudioDeviceSetup& setup, int delayMs) {
    Prepared buffers;
    if (setup.sampleRate > 0. && setup.sampleRate != live->sampleRate()
            && !prepareAudio(root, setup.sampleRate, buffers)) {
        return AudioAsset::memoryError;
    }
    const auto previous = device->getAudioDeviceSetup();
    auto error = device->setAudioDeviceSetup(setup, true);
    if (error.isNotEmpty() || !device->getCurrentAudioDevice()) {
        if (previous.outputDeviceName.isNotEmpty()) {
            device->setAudioDeviceSetup(previous, false);
        }
        return error.isEmpty() ? "Output unavailable" : error;
    }
    displayDelayMs = jlimit(-500, 500, delayMs);
    if (outputPreferences != File()) {
        const auto active = device->getAudioDeviceSetup();
        XmlElement saved("DEVICESETUP");
        saved.setAttribute("deviceType", device->getCurrentAudioDeviceType());
        saved.setAttribute("audioOutputDeviceName", active.outputDeviceName);
        saved.setAttribute("audioDeviceRate", active.sampleRate);
        saved.setAttribute("audioDeviceBufferSize", active.bufferSize);
        saved.setAttribute("displayDelayMs", displayDelayMs);
        outputPreferences.getParentDirectory().createDirectory();
        if (!saved.writeTo(outputPreferences)) {
            return "Could not save audio preferences";
        }
    }
    return {};
}

double Session::displayTime(double frameSeconds) const {
    const double now = Time::getMillisecondCounterHiRes() * 0.001;
    // Some display backends use a different epoch from the audio clock.
    const double display = std::abs(frameSeconds - now) < 0.05 ? frameSeconds : now;
    return display - displayDelayMs * 0.001;
}

OutputClock::Position Session::audiblePosition(double frameSeconds) const {
    return transport().outputClock.positionAt(displayTime(frameSeconds), transport().position.load());
}

void Session::prepareToPlay(int size, double rate) {
    {
        const SpinLock::ScopedLockType guard(lock);
        outputReady = false;
        outputRate = rate;
        outputBlock = size;
    }
    if (MessageManager::getInstance()->isThisTheMessageThread()) {
        matchOutput();
    } else {
        MessageManager::callAsync([this, active = alive] {
            if (*active) {
                matchOutput();
            }
        });
    }
}

void Session::matchOutput() {
    double rate;
    int size;
    {
        const SpinLock::ScopedLockType guard(lock);
        if (busy() || outputReady) {
            return;
        }
        rate = outputRate;
        size = outputBlock;
    }
    // The callback stays silent while plugins prepare, without holding the device lock.
    Prepared buffers;
    if (rate != live->sampleRate() && !prepareAudio(root, rate, buffers)) {
        live->errors.addIfNotAlreadyThere(AudioAsset::memoryError);
        if (changed) {
            changed();
        }
        return;
    }
    live->errors.removeString(AudioAsset::memoryError);
    live->outputClock.reset(live->transportPass.load());
    live->prepareOutput(root, rate, size);
    if (preview && !preview->matchOutput(*live)) {
        failPreview(AudioAsset::memoryError);
    }
    auto nextPool = makeRenderPool(device ? device->getCurrentAudioDevice() : nullptr);
    const SpinLock::ScopedLockType guard(lock);
    renderPool.swap(nextPool);
    outputReady = rate == outputRate && size == outputBlock;
}

void Session::getNextAudioBlock(const AudioSourceChannelInfo& info) {
    const SpinLock::ScopedTryLockType guard(lock);
    if (!guard.isLocked() || !outputReady || info.buffer->getNumChannels() < 2) {
        info.clearActiveBufferRegion();
        return;
    }
    AudioBuffer<float> view(info.buffer->getArrayOfWritePointers(), 2, info.startSample, info.numSamples);
    transport().process(view, player.presentationTime(), renderPool.get());
    audition.mix(view, outputRate, player.presentationTime());
}

// Keep conversions alive until the new schedule owns them, including asynchronous plugin loads.
bool Session::prepareAudio(Tree project, double rate, Prepared& buffers, const ProjectChanges* changes) {
    auto prepare = [&](Tree track) {
        if (!(bool) track["audio"] && !(bool) track["studioKit"]) {
            return true;
        }
        for (auto clip : track) {
            if (auto asset = AudioAsset::from(clip); asset && asset->rate != rate) {
                auto audio = asset->atRate(rate);
                if (!audio) {
                    return false;
                }
                buffers.push_back(std::move(audio));
            }
        }
        return true;
    };
    if (changes) {
        for (const auto& [id, track] : changes->tracks) {
            if ((track.samples || (track.sequence && (bool) track.node["audio"]))
                    && track.node.getParent() == project && !prepare(track.node)) {
                return false;
            }
        }
    } else {
        for (auto track : project) {
            if (!prepare(track)) {
                return false;
            }
        }
    }
    return true;
}

void Session::reload(Prepared buffers) {
    watches.clear();
    endHistoryAudition();
    pending = std::make_shared<Engine>(live->sampleRate(), live->blockSize(), false);
    // Hand the existing graph to the loader while the device runs a silent
    // transport. Do not construct a second copy of a shared instrument.
    if (live->hasInstruments()) {
        windows.clear();
        pending->load(newProject(), catalog, [] {});
        pending->setLowLatency(live->lowLatency());
        const SpinLock::ScopedLockType guard(lock);
        pending->seek(live->position.load(), live->playing.load());
        live.swap(pending);
    }
    pending->load(root, catalog, [this, buffers = std::move(buffers)] {
        windows.clear();
        pending->setLowLatency(live->lowLatency());
        {
            const SpinLock::ScopedLockType guard(lock);
            pending->seek(queuedPlay.value_or(live->position.load()), playRequested());
            queuedPlay.reset();
            live.swap(pending);
        }
        pending.reset();
        matchOutput();
        if (changed) {
            changed();
        }
    });
}

void Session::publish() {
    proposal.reset();
    endHistoryAudition();
    ++version;
    if (changed) {
        changed();
    }
}

var Session::apply(const var& command, const String& label) {
    Prepared buffers;
    EditJournal::Transaction transaction(root);
    ProjectChanges scope(root);
    var response;
    const auto op = label.isEmpty() ? action(command) : label;
    String description;
    if (op == "undo" || op == "redo") {
        const bool undo = op == "undo";
        const auto target = nextEdit(undo);
        description = (undo ? "Undo " : "Redo ") + target;
        response = object({ { "action", target } });
        if (undo ? !history.canUndo() : !previous.redo.empty() || !history.canRedo()) {
            travelJournal(undo);
            return response;
        }
        const auto operation = undo ? history.getUndoDescription() : history.getRedoDescription();
        const bool topology = operation.startsWith("Routing\t");
        const auto slot = operation.startsWith("Plugin\t")
                ? locate(root, operation.fromFirstOccurrenceOf("\t", false, false).upToFirstOccurrenceOf("\t", false, false))
                : Tree();
        if (operation.startsWith("Plugin\t") && (!slot.isValid() || !live->plugin(slot["id"]))) {
            throw String("Plug-in unavailable");
        }
        if (topology) {
            live->capture(root);
        }
        if (!(undo ? history.undo() : history.redo())) {
            throw String("Cannot apply this edit");
        }
        if (!prepareAudio(root, live->sampleRate(), buffers, topology ? nullptr : &scope)) {
            if (undo) {
                history.redo();
            } else {
                history.undo();
            }
            throw String(AudioAsset::memoryError);
        }
        if (slot.isValid()) {
            restorePlugin(slot);
        }
        if (topology) {
            reload(std::move(buffers));
        } else {
            live->refresh(root, &scope);
        }
    } else {
        description = EditJournal::describeOperation(op);
        const auto track = command.hasProperty("trackId") ? find(root, command["trackId"])
                : command.hasProperty("clipId") ? locate(root, command["clipId"]).getParent() : Tree();
        if (track.isValid() && track["name"].toString().isNotEmpty()) {
            description += " - " + track["name"].toString();
        }
        description = description.replaceCharacter('\t', ' ');
        history.beginNewTransaction(description);
        EditResult changes;
        auto result = edit(root, command, history, catalog, changes);
        if (result.wasOk()) {
            result = scope.validate();
        }
        if (result.wasOk() && !prepareAudio(root, live->sampleRate(), buffers, &scope)) {
            result = Result::fail(AudioAsset::memoryError);
        }
        if (result.failed()) {
            history.undoCurrentTransactionOnly();
            throw result.getErrorMessage();
        }
        if (changes.topology) {
            history.setCurrentTransactionName("Routing\t" + description);
            // The undo transaction still owns these tracks, but capture(root) cannot reach them.
            for (auto track : scope.removedTracks) {
                live->captureTrack(track);
            }
            for (auto slot : scope.removedSlots) {
                if (!slot.isAChildOf(root)) {
                    live->captureSlot(slot);
                }
            }
            live->capture(root);
            reload(std::move(buffers));
        } else {
            live->refresh(root, &scope);
        }
        if (!(bool) command["keepSelection"] && changes.id.isNotEmpty() && locate(root, changes.id).hasType("clip")) {
            selected = changes.id;
        }
        response = object({ { "id", changes.id }, { "loading", busy() } });
    }
    if (!scope.removedTracks.empty() && selected.isNotEmpty() && !locate(root, selected).hasType("clip")) {
        selected.clear();
    }
    if (op != "undo" && op != "redo" && history.getNumActionsInCurrentTransaction() > 0) {
        discardFuture();
    }
    transaction.commit(journal, op, Time::getCurrentTime(), description);
    publish();
    return response;
}

var Session::files(const var& command) {
    const auto op = action(command);
    Tree next = newProject();
    var report;
    if (op == "importFlp") {
        const String path = command["path"];
        if (!File::isAbsolutePath(path) || !File(path).hasFileExtension("flp")) {
            throw String("Expected an absolute .flp project path");
        }
        const String folder = command["sampleFolder"];
        if (folder.isNotEmpty() && (!File::isAbsolutePath(folder) || !File(folder).isDirectory())) {
            throw String("Expected an absolute sample folder path");
        }
        report = Flp::importProject(File(path), catalog, next, folder.isEmpty() ? File() : File(folder));
    } else if (op != "newProject") {
        const String path = command["path"];
        if (!File::isAbsolutePath(path) || !isProjectFile(File(path))) {
            throw String("Expected an absolute .amr project path");
        }
        if (op == "saveProject") {
            live->capture(root);
            live->rememberBuilds(root);
            auto saved = saveProject(root, File(path), selected);
            if (saved.failed()) {
                throw saved.getErrorMessage();
            }
            saveJournal();
            savedVersion = version;
            recovery.protectedThrough(version);
            mayHavePluginEdits = false;
            if (fileChanged) {
                fileChanged(File(path));
            }
            return path;
        }
        auto read = readProject(File(path), next);
        if (read.failed()) {
            throw read.getErrorMessage();
        }
        catalog.recoverMissing(next);
    }
    Prepared buffers;
    if (!prepareAudio(next, live->sampleRate(), buffers)) {
        throw String(AudioAsset::memoryError);
    }
    const auto file = op == "openProject" ? File(command["path"].toString()) : File();
    versions.reset();
    if (op == "importFlp") {
        if (fileChanged) {
            fileChanged({});
        }
        installProject(next, std::move(buffers), nullptr);
        report.getDynamicObject()->setProperty("loading", busy());
        return report;
    }
    installProject(next, std::move(buffers), &file);
    return object({ { "loading", busy() } });
}

void Session::installProject(Tree next, Prepared buffers, const File* opened) {
    endHistoryAudition();
    saveJournal();
    audition.stop();
    live->seek(0, false);
    root = next;
    if (opened && fileChanged) {
        fileChanged(*opened);
    }
    selected = root["selectedClip"].toString();
    root.removeProperty("selectedClip", nullptr);
    if (!locate(root, selected).hasType("clip")) {
        selected.clear();
    }
    savedVersion = opened ? version + 1 : -1;
    recovery.protectedThrough(version + 1);
    mayHavePluginEdits = false;
    history.clearUndoHistory();
    beginJournal();
    if (opened && *opened != File()) {
        previous = journal.cursor();
    }
    reload(std::move(buffers));
    publish();
}

var Session::jobs(const var& command) {
    const auto op = action(command);
    if (op == "scanPlugins") {
        if (scanStatus == "running") {
            throw String("Plugin scan already running");
        }
        scanId = Uuid().toString();
        scanStatus = "running";
        scanResult = {};
        catalog.scan(command["path"].toString(), [this, active = alive](Catalog::ScanResult result) {
            if (*active) {
                scanResult = result;
                scanStatus = result.error.isEmpty() ? "done" : "failed";
                if (changed) {
                    changed();
                }
            }
        });
        return object({ { "jobId", scanId } });
    }
    if (op == "getScanStatus" && scanId.isNotEmpty() && scanId == command["jobId"].toString()) {
        return object({ { "status", scanStatus }, { "error", scanResult.error },
                { "found", scanResult.found }, { "failed", scanResult.failed } });
    }
    if (op == "renderAudio") {
        if (busy() || (render && !render->finished()) || !File::isAbsolutePath(command["path"].toString())) {
            throw String("Busy or missing absolute output path");
        }
        live->capture(root);
        job = Uuid().toString();
        render = std::make_unique<Render>(root.createCopy(), command);
        render->begin(catalog, renderDirectory);
        return object({ { "jobId", job } });
    }
    if (job.isEmpty() || command["jobId"].toString() != job) {
        throw String("Unknown job");
    }
    if (!render) {
        return lastRender;
    }
    if (op == "cancelRender" && !render->finished()) {
        render->cancel();
    }
    return render->status();
}

var Session::dispatch(const var& command) {
    // Keep the report, release the offline graph and its sample buffers on the message thread.
    if (render && render->finished()) {
        lastRender = render->status();
        render.reset();
    }
    try {
        flushPluginEdits();
        auto data = execute(command);
        return object({ { "ok", true }, { "revision", version }, { "data", data } });
    } catch (const String& error) {
        return object({ { "ok", false }, { "revision", version }, { "message", error },
                { "type", action(command) } });
    }
}

var Session::execute(const var& command) {
    const auto op = action(command);
    if (op == "ping" || op == "quit") {
        return "Strata";
    }
    if (op == "inspectHistory" || op == "listHistories" || op == "inspectScore") {
        return versionCommand(command);
    }
    if (op.startsWith("inspect") || op == "readMeters" || op == "capabilities" || op == "listPlugins") {
        return inspect(command);
    }
    if (op == "scanPlugins" || op == "getScanStatus" || op == "renderAudio"
            || op == "getRenderStatus" || op == "cancelRender") {
        return jobs(command);
    }
    if (op == "screenshot" && screenshot && File::isAbsolutePath(command["path"].toString())) {
        return screenshot(File(command["path"].toString()));
    }
    if (op == "stop") {
        queuedPlay.reset();
        transport().seek(audibleBeat(), false);
        return {};
    }
    if (busy() && op != "play" && op != "seek") {
        throw String("Plugin loading in progress");
    }
    if (op == "auditionMidiTransfer") {
        return auditionMidiTransfer(command);
    }
    if (op == "stopMidiAudition") {
        stopMidiAudition();
        return {};
    }
    if (op == "previewMidiTransfer") {
        return previewMidiTransfer(command);
    }
    if (op == "applyMidiTransfer") {
        return applyMidiTransfer(command);
    }
    if (op == "importFlp" || op == "newProject" || op == "saveProject" || op == "openProject") {
        return files(command);
    }
    if (op == "openVersion" || op == "createVersion" || op == "restoreVersion" || op == "exportHistory"
            || op == "createVariation" || op == "switchVariation") {
        return versionCommand(command);
    }
    if (op == "selectClip") {
        const String id = command["clipId"];
        if (id.isNotEmpty() && !locate(root, id).hasType("clip")) {
            throw String("Unknown clip");
        }
        selected = id;
        if (changed) {
            changed();
        }
        return selected;
    }
    if (op == "play" || op == "seek" || op == "audition") {
        if (op != "seek") {
            auto error = startDevice();
            if (error.isNotEmpty()) {
                throw error;
            }
        }
        if (op == "audition") {
            live->audition(command["trackId"], jlimit(-1, 127, (int) command["pitch"]));
            return {};
        }
        const double beat = command.getProperty("beat", transport().position.load());
        if (!(beat >= 0 && beat <= 1000000)) {
            throw String("Invalid beat");
        }
        if (busy() && (op == "play" || queuedPlay)) {
            // Never start the previous project's graph while the new one is loading.
            queuedPlay = beat;
        } else {
            transport().seek(beat, op == "play" || transport().playing);
        }
        return {};
    }
    if (op == "openPluginEditor" || op == "closePluginEditor" || op == "setParameter" || op == "selectProgram"
            || op == "listPrograms" || op == "listParameters") {
        return pluginCommand(command);
    }
    return apply(command);
}

}
