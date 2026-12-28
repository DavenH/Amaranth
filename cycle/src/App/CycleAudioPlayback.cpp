#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/AudioHub.h>

#include "CycleAudioPlayback.h"
#include "CyclePresetPreparation.h"
#include "../Audio/AudioSourceRepo.h"
#include "../Audio/SynthAudioSource.h"

CycleAudioPlayback::CycleAudioPlayback(SingletonRepo& repository) :
        SingletonAccessor (&repository, "CycleAudioPlayback")
    ,   document          (repository.get<Document>("Document")) {
    load = { 1, document.captureFileContext().identity, false };
    document.addListener(this);
}

CycleAudioPlayback::~CycleAudioPlayback() {
    document.removeListener(this);
}

AudioHub& CycleAudioPlayback::hub() {
    return repo->get<AudioHub>("AudioHub");
}

const AudioHub& CycleAudioPlayback::hub() const {
    return repo->get<AudioHub>("AudioHub");
}

SynthAudioSource& CycleAudioPlayback::source() {
    return repo->get<SynthAudioSource>("SynthAudioSource");
}

const SynthAudioSource& CycleAudioPlayback::source() const {
    return repo->get<SynthAudioSource>("SynthAudioSource");
}

bool CycleAudioPlayback::canReplacePreset() const {
    auto* selected = hub().getAudioSourceProcessor();
    return !closed && (selected == nullptr || selected == &source());
}

void CycleAudioPlayback::resetPhases() {
    began = false;
    effectsPrepared = false;
    samplesPrepared = false;
    resumed = false;
}

void CycleAudioPlayback::pause() {
  #if !PLUGIN_MODE
    // Removal waits for callbacks; taking the source lock first can deadlock.
    hub().suspendAudio();
    source().allNotesOff();
    paused = true;
    hub().discardPendingKeyboardEvents();
  #endif
}

void CycleAudioPlayback::requestPresetLoad(Intent intent) {
    if (closed) {
        return;
    }
    pause();
    nextIntent = intent;
    ++load.serial;
    load.documentIdentity = document.captureFileContext().identity;
    load.playSynth = intent == Intent::SelectSynth
            || hub().getAudioSourceProcessor() == &source();
    loadReady = true;
    resetPhases();
}

void CycleAudioPlayback::documentAboutToLoad() {
    if (closed) {
        return;
    }
    pause();
    ++load.serial;
    load.documentIdentity = document.captureFileContext().identity;
    load.playSynth = nextIntent == Intent::SelectSynth
            || hub().getAudioSourceProcessor() == &source();
    nextIntent = Intent::PreserveSynth;
    loadReady = false;
    resetPhases();
}

void CycleAudioPlayback::documentHasLoaded() {
    if (closed) {
        return;
    }
    const auto context = document.captureFileContext();
    loadReady = context.identity == load.documentIdentity && document.isCurrentFileContext(context);
}

bool CycleAudioPlayback::isCurrent(const LoadTicket& ticket) const {
    const auto context = document.captureFileContext();
    return !closed && loadReady && ticket.serial == load.serial
            && ticket.documentIdentity == load.documentIdentity
            && ticket.playSynth == load.playSynth
            && context.identity == ticket.documentIdentity
            && document.isCurrentFileContext(context);
}

bool CycleAudioPlayback::beginPostLoad(const LoadTicket& ticket) {
    if (!isCurrent(ticket)) {
        return false;
    }
    if (began) {
        return true;
    }
    CyclePresetPreparation preparation(*repo);
    preparation.migrateEffectMeshPadding();
    if (!isCurrent(ticket)) {
        return false;
    }
    if (ticket.playSynth) {
        preparation.prepareVoices();
    }
    if (!isCurrent(ticket)) {
        return false;
    }
    began = true;
    return true;
}

bool CycleAudioPlayback::prepareEffects(const LoadTicket& ticket) {
    if (!isCurrent(ticket) || !began) {
        return false;
    }
    if (!effectsPrepared) {
        CyclePresetPreparation(*repo).prepareEffectMeshes();
        if (!isCurrent(ticket)) {
            return false;
        }
        effectsPrepared = true;
    }
    return true;
}

bool CycleAudioPlayback::prepareSamples(const LoadTicket& ticket) {
    if (!isCurrent(ticket) || !effectsPrepared) {
        return false;
    }
    if (!samplesPrepared) {
        if (ticket.playSynth) {
            CyclePresetPreparation(*repo).prepareSamplePitchPeriods();
        }
        if (!isCurrent(ticket)) {
            return false;
        }
        samplesPrepared = true;
    }
    return true;
}

bool CycleAudioPlayback::resumePrepared(const LoadTicket& ticket) {
    if (!isCurrent(ticket) || !samplesPrepared) {
        return false;
    }
    if (!resumed && ticket.playSynth) {
        repo->get<AudioSourceRepo>("AudioSourceRepo").setAudioProcessor(AudioSourceRepo::SynthSource);
        if (!isCurrent(ticket)) {
            return false;
        }
        hub().resumeAudio();
        if (!isCurrent(ticket)) {
            return false;
        }
    }
    paused = false;
    resumed = true;
    return isCurrent(ticket);
}

CycleAudioPlayback::Result CycleAudioPlayback::startOutput() {
    if (closed) {
        return { false, "Audio playback has shut down" };
    }
    if (!canReplacePreset()) {
        return { false, "Another audio source is selected" };
    }
    if (resumed && !paused && hub().isOutputRunning()
            && hub().getAudioSourceProcessor() == &source()) {
        return { true, {} };
    }
    failedDeviceStart.reset();
    requestPresetLoad(Intent::SelectSynth);
    nextIntent = Intent::PreserveSynth;
    const auto ticket = currentLoad();
    const auto error = hub().ensureConfiguredOutput(
            repo->get<Settings>("Settings").getMidiSettingsElement(), false);
    if (!isCurrent(ticket) || !canReplacePreset()) {
        return { false, "Preset changed during audio preparation" };
    }
    if (error.isNotEmpty()) {
        failedDeviceStart = ticket.serial;
        return { false, error };
    }
    if (!beginPostLoad(ticket) || !prepareEffects(ticket)
            || !prepareSamples(ticket) || !resumePrepared(ticket)) {
        return { false, "Preset changed during audio preparation" };
    }
    if (!hub().isOutputRunning()) {
        return { false, "Audio output stopped during preparation" };
    }
    return { true, {} };
}

CycleAudioPlayback::Result CycleAudioPlayback::retryConfiguredOutput() {
    if (closed || !failedDeviceStart || !loadReady || (!resumed && *failedDeviceStart != load.serial)
            || !hub().hasOutputDevice()) {
        return { hub().isOutputRunning(), {} };
    }
    // Consume the intent before backend callbacks can request another retry.
    failedDeviceStart.reset();
    return startOutput();
}

void CycleAudioPlayback::stopOutput() {
    failedDeviceStart.reset();
    pause();
    if (hub().getAudioSourceProcessor() == &source()) {
        repo->get<AudioSourceRepo>("AudioSourceRepo").setAudioProcessor(AudioSourceRepo::NullSource);
    }
    ++load.serial;
    load.playSynth = false;
    nextIntent = Intent::PreserveSynth;
    resetPhases();
    // The device notification may start a successor. Retire this operation first.
    hub().stopAudio();
}

void CycleAudioPlayback::shutdown() {
    if (!closed) {
        closed = true;
        stopOutput();
    }
}
