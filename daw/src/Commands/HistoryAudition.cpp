#include "Commands/Session.h"

namespace Daw {

using namespace juce;

void Session::auditionHistory(const var& point, std::function<void(String)> ready) {
    previewStatus = std::move(ready);
    if (busy()) {
        failPreview("Wait for plug-ins to finish loading");
        return;
    }
    String id;
    if (point.hasProperty("proposalId")) {
        if (!proposal || proposal->id != point["proposalId"].toString()
                || point.hasProperty("editId") || point.hasProperty("revisionId")) {
            failPreview("Preview this MIDI transfer again");
            return;
        }
        id = "midi:" + proposal->id;
    } else if (point.hasProperty("revisionId")) {
        id = "version:" + point["revisionId"].toString();
    } else {
        id = "edit:" + point["editId"].toString();
    }
    if (preview && preview->id == id) {
        if (alternate && !alternate->ready) {
            alternate.reset();
        }
        previewStatus({});
        return;
    }
    if (alternate && alternate->id == id) {
        if (alternate->ready) {
            activatePreview();
        }
        return;
    }

    if (alternate && !alternate->ready) {
        alternate.reset();
    }
    Tree project;
    try {
        project = historyProject(point);
    } catch (const String& error) {
        failPreview(error);
        return;
    }
    Prepared buffers;
    if (!prepareAudio(project, live->sampleRate(), buffers)) {
        failPreview(AudioAsset::memoryError);
        return;
    }
    // Only the inactive side is detached from the device. Saved versions
    // always get their own processor state, even when routing matches.
    if (alternate && point.hasProperty("editId") && alternate->id.startsWith("edit:")
            && alternate->engine->sampleRate() == live->sampleRate()
            && alternate->engine->refreshDetachedPreview(project)) {
        alternate->id = id;
        alternate->project = project;
        activatePreview();
        return;
    }
    alternate.reset();
    auto engine = std::make_shared<Engine>(live->sampleRate(), live->blockSize(), false);
    alternate = std::make_unique<HistoryPreview>(HistoryPreview { id, project, engine });
    engine->load(project, catalog, [this, active = alive, source = engine.get(), buffers = std::move(buffers)] {
        if (!*active || !alternate || alternate->engine.get() != source) {
            return;
        }
        if (!source->errors.isEmpty()) {
            failPreview(source->errors.joinIntoString("    "));
            return;
        }
        alternate->ready = true;
        activatePreview();
    });
}

void Session::activatePreview() {
    auto& next = *alternate->engine;
    if (auto error = next.failedHelper(); error.isNotEmpty()) {
        failPreview(error);
        return;
    }
    // The device may have changed while the loader or the other side was active.
    if (!alternate->matchOutput(*live)) {
        failPreview(AudioAsset::memoryError);
        return;
    }
    next.setLowLatency(live->lowLatency());
    {
        const SpinLock::ScopedLockType guard(lock);
        auto& previous = transport();
        next.seek(previous.position.load(), previous.playing.load());
        preview.swap(alternate);
    }
    previewStatus({});
}

bool Session::HistoryPreview::matchOutput(const Engine& live) {
    Prepared buffers;
    if (engine->sampleRate() != live.sampleRate() && !prepareAudio(project, live.sampleRate(), buffers)) {
        return false;
    }
    engine->outputClock.reset(engine->transportPass.load());
    engine->prepareOutput(project, live.sampleRate(), live.blockSize());
    return !engine->errors.contains(AudioAsset::memoryError);
}

void Session::failPreview(const String& error) {
    auto report = std::move(previewStatus);
    endHistoryAudition();
    report(error);
}

void Session::endHistoryAudition() {
    if (preview) {
        // Retire the graph outside the lock and always on the control thread.
        std::unique_ptr<HistoryPreview> retired;
        const SpinLock::ScopedLockType guard(lock);
        live->seek(preview->engine->position.load(), preview->engine->playing.load());
        retired.swap(preview);
    }
    alternate.reset();
    previewStatus = {};
}

}
