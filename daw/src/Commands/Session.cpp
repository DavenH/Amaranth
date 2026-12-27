#include "Commands/Session.h"

namespace Daw {

using namespace juce;

Session::Session(Catalog& registry, File preferences) :
        catalog(registry)
    ,   outputPreferences(std::move(preferences))
    ,   live(std::make_shared<Engine>(outputRate, outputBlock, false)) {
    live->load(root, catalog, [] {});
}

Session::~Session() {
    *alive = false;
    if (device) {
        device->removeAudioCallback(&player);
        player.setSource(nullptr);
        device->closeAudioDevice();
    }
}

String Session::startDevice() {
    if (!device) {
        device = std::make_unique<AudioDeviceManager>();
        player.setSource(this);
        device->addAudioCallback(&player);
    }
    if (device->getCurrentAudioDevice()) {
        return {};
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
    return error;
}

String Session::configureOutput(const AudioDeviceManager::AudioDeviceSetup& setup, int delayMs) {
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

OutputClock::Position Session::audiblePosition(double frameSeconds) const {
    const double now = Time::getMillisecondCounterHiRes() * 0.001;
    // Some display backends use a different epoch from the audio clock.
    const double display = std::abs(frameSeconds - now) < 0.05 ? frameSeconds : now;
    return live->outputClock.positionAt(display - displayDelayMs * 0.001, live->position.load());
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
    live->outputClock.reset(live->transportPass.load());
    live->prepareOutput(root, rate, size);
    const SpinLock::ScopedLockType guard(lock);
    outputReady = rate == outputRate && size == outputBlock;
}

void Session::getNextAudioBlock(const AudioSourceChannelInfo& info) {
    const SpinLock::ScopedTryLockType guard(lock);
    if (!guard.isLocked() || !outputReady || info.buffer->getNumChannels() < 2) {
        info.clearActiveBufferRegion();
        return;
    }
    AudioBuffer<float> view(info.buffer->getArrayOfWritePointers(), 2, info.startSample, info.numSamples);
    live->process(view, player.presentationTime());
    audition.mix(view, outputRate);
}

void Session::reload() {
    pending = std::make_shared<Engine>(live->sampleRate(), live->blockSize(), false);
    pending->load(root, catalog, [this] {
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
    ++version;
    if (changed) {
        changed();
    }
}

var Session::apply(const var& command) {
    ProjectChanges scope(root);
    const auto op = action(command);
    if (op == "undo" || op == "redo") {
        const bool undo = op == "undo";
        const auto operation = undo ? history.getUndoDescription() : history.getRedoDescription();
        const bool topology = operation == "Routing";
        if (topology) {
            live->capture(root);
        }
        if (!(undo ? history.undo() : history.redo())) {
            throw String("No history");
        }
        if (topology) {
            reload();
        } else {
            live->refresh(root, &scope);
        }
    } else {
        history.beginNewTransaction(op);
        EditResult changes;
        auto result = edit(root, command, history, catalog, changes);
        if (result.wasOk()) {
            result = scope.validate();
        }
        if (result.failed()) {
            history.undoCurrentTransactionOnly();
            throw result.getErrorMessage();
        }
        if (changes.topology) {
            history.setCurrentTransactionName("Routing");
            live->capture(root);
            reload();
        } else {
            live->refresh(root, &scope);
        }
        if (!(bool) command["keepSelection"] && changes.id.isNotEmpty() && locate(root, changes.id).hasType("clip")) {
            selected = changes.id;
        }
        publish();
        return object({ { "id", changes.id }, { "loading", busy() } });
    }
    publish();
    return {};
}

var Session::files(const var& command) {
    const auto op = action(command);
    Tree next = newProject();
    if (op != "newProject") {
        const String path = command["path"];
        if (!File::isAbsolutePath(path) || !isProjectFile(File(path))) {
            throw String("Expected an absolute .amr project path");
        }
        if (op == "saveProject") {
            live->capture(root);
            auto saved = saveProject(root, File(path), selected);
            if (saved.failed()) {
                throw saved.getErrorMessage();
            }
            savedVersion = version;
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
    }
    audition.stop();
    live->seek(0, false);
    root = next;
    if (fileChanged) {
        fileChanged(op == "newProject" ? File() : File(command["path"].toString()));
    }
    selected = root["selectedClip"].toString();
    root.removeProperty("selectedClip", nullptr);
    if (!locate(root, selected).hasType("clip")) {
        selected.clear();
    }
    savedVersion = version + 1;
    mayHavePluginEdits = false;
    history.clearUndoHistory();
    reload();
    publish();
    return object({ { "loading", busy() } });
}

var Session::jobs(const var& command) {
    const auto op = action(command);
    if (op == "scanPlugins") {
        if (scanStatus == "running" || command["path"].toString().isEmpty()) {
            throw String("Scan active or missing path");
        }
        scanId = Uuid().toString();
        scanStatus = "running";
        scanError.clear();
        catalog.scan(command["path"], [this, active = alive](String error) {
            if (*active) {
                scanError = error;
                scanStatus = error.isEmpty() ? "done" : "failed";
                if (changed) {
                    changed();
                }
            }
        });
        return object({ { "jobId", scanId } });
    }
    if (op == "getScanStatus" && scanId.isNotEmpty() && scanId == command["jobId"].toString()) {
        return object({ { "status", scanStatus }, { "error", scanError } });
    }
    if (op == "renderAudio") {
        if (busy() || (render && !render->finished()) || !File::isAbsolutePath(command["path"].toString())) {
            throw String("Busy or missing absolute output path");
        }
        live->capture(root);
        job = Uuid().toString();
        render = std::make_unique<Render>(root.createCopy(), command);
        render->begin(catalog);
        return object({ { "jobId", job } });
    }
    if (!render || command["jobId"].toString() != job) {
        throw String("Unknown job");
    }
    if (op == "cancelRender" && !render->finished()) {
        render->cancel();
    }
    return render->status();
}

var Session::dispatch(const var& command) {
    try {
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
        live->seek(audibleBeat(), false);
        return {};
    }
    if (busy() && op != "play" && op != "seek") {
        throw String("Plugin loading in progress");
    }
    if (op == "newProject" || op == "saveProject" || op == "openProject") {
        return files(command);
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
        const double beat = command.getProperty("beat", live->position.load());
        if (!(beat >= 0 && beat <= 1000000)) {
            throw String("Invalid beat");
        }
        if (busy() && (op == "play" || queuedPlay)) {
            // Never start the previous project's graph while the new one is loading.
            queuedPlay = beat;
        } else {
            live->seek(beat, op == "play" || live->playing);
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
