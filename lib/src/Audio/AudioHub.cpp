#include <memory>

#include "AudioHub.h"
#include "AudioSourceProcessor.h"
#include "PluginProcessor.h"
#include "../Algo/AutoModeller.h"
#include "../App/SingletonRepo.h"
#include "../App/MeshLibrary.h"
#include "../App/Settings.h"
#include "../Definitions.h"
#include "../UI/IConsole.h"
#include "../Util/NumberUtils.h"
#include "../Util/Util.h"

AudioHub::AudioHub(SingletonRepo* repo) :
        SingletonAccessor(repo, "AudioHub")
    ,   sampleRate  (44100)
    ,   bufferSize  (1)
    ,   deviceError (String())
    ,   currentProcessor(nullptr) {
}

AudioHub::~AudioHub() {
  #if !PLUGIN_MODE
    if (audioDeviceManager != nullptr) {
        audioDeviceManager->removeAudioCallback(this);
        audioDeviceManager->removeMidiInputDeviceCallback(String(), &midiCollector);
    }
  #endif

    currentProcessor = nullptr;
    audioSourcePlayer.setSource(nullptr);
    if (audioDeviceManager != nullptr) {
        audioDeviceManager->closeAudioDevice();
    }
}

AudioDeviceManager& AudioHub::ensureAudioDeviceManager() {
    if (audioDeviceManager == nullptr) {
        audioDeviceManager = std::make_unique<AudioDeviceManager>();
    }

    return *audioDeviceManager;
}

String AudioHub::initialiseAudioDevice(XmlElement* midiSettings, bool startCallbacks) {
  #if !PLUGIN_MODE
    suspendAudio();
    auto& deviceManager = ensureAudioDeviceManager();
    const String error(deviceManager.initialise(0, 2, midiSettings, true));

    if (error.isNotEmpty() || !hasOutputDevice()) {
        deviceError = error.isNotEmpty()
                ? error
                : "No audio output device is available";
    } else {
        AudioDeviceManager::AudioDeviceSetup setup;
        deviceManager.getAudioDeviceSetup(setup);
        bufferSize = setup.bufferSize;
        sampleRate = setup.sampleRate;
        settingListeners.call(&SettingListener::samplerateChanged, sampleRate);
        settingListeners.call(&SettingListener::bufferSizeChanged, bufferSize);
        deviceError.clear();
        audioSourcePlayer.setSource(this);
        if (startCallbacks) {
            resumeAudio();
        }
    }

    const String result = deviceError;
    deviceListeners.call(&DeviceListener::audioDeviceIsReady);
    return result;
  #else
    ignoreUnused(midiSettings, startCallbacks);
    return {};
  #endif
}

String AudioHub::ensureConfiguredOutput(XmlElement* settings, bool startCallbacks) {
  #if !PLUGIN_MODE
    if (!hasOutputDevice()) {
        const auto error = initialiseAudioDevice(settings, startCallbacks);
        if (error.isNotEmpty()) {
            return error;
        }
    } else if (startCallbacks) {
        resumeAudio();
    }
    return hasOutputDevice() ? String() : "No valid audio output device is available";
  #else
    ignoreUnused(settings, startCallbacks);
    return "Standalone audio output is unavailable in a plugin";
  #endif
}

bool AudioHub::hasOutputDevice() const {
    auto* device = audioDeviceManager == nullptr
            ? nullptr : audioDeviceManager->getCurrentAudioDevice();
    return device != nullptr && device->isOpen()
            && !device->getActiveOutputChannels().isZero()
            && device->getCurrentSampleRate() > 0.0 && device->getCurrentBufferSizeSamples() > 0;
}

void AudioHub::discardPendingKeyboardEvents() {
    MidiBuffer discarded;
    keyboardState.processNextMidiBuffer(discarded, 0, 0, false);
}

void AudioHub::suspendAudio() {
#if !PLUGIN_MODE
    liveCapture.cancel();
    if (audioDeviceManager == nullptr || !callbacksAttached) {
        return;
    }

    audioDeviceManager->removeAudioCallback(this);
    audioDeviceManager->removeMidiInputDeviceCallback(String(), &midiCollector);
    callbacksAttached = false;
#endif
}

void AudioHub::resumeAudio() {
#if !PLUGIN_MODE
    if (!hasOutputDevice() || callbacksAttached) {
        return;
    }

    audioDeviceManager->addAudioCallback(this);
    audioDeviceManager->addMidiInputDeviceCallback({}, &midiCollector);
    callbacksAttached = true;
#endif
}

#if !PLUGIN_MODE

void AudioHub::audioDeviceIOCallbackWithContext(
    const float* const* inputChannelData,
    int totalNumInputChannels,
    float* const* outputChannelData,
    int totalNumOutputChannels,
    int numSamples,
    const AudioIODeviceCallbackContext& context) {
    // pass the audio callback on to our player source, and also the waveform display comp
    audioSourcePlayer.audioDeviceIOCallbackWithContext(
        inputChannelData,
        totalNumInputChannels,
        outputChannelData,
        totalNumOutputChannels,
        numSamples,
        context
    );
    liveCapture.append(outputChannelData, totalNumOutputChannels, numSamples);
}

void AudioHub::audioDeviceAboutToStart(AudioIODevice* device) {
    audioSourcePlayer.audioDeviceAboutToStart(device);
}

void AudioHub::audioDeviceStopped() {
    audioSourcePlayer.audioDeviceStopped();
}

#endif

AudioDeviceManager* AudioHub::getAudioDeviceManager() {
    return &ensureAudioDeviceManager();
}

void AudioHub::stopAudio() {
    suspendAudio();
    if (audioDeviceManager == nullptr) {
        return;
    }

    audioDeviceManager->closeAudioDevice();

    deviceListeners.call(&DeviceListener::audioDeviceIsUnready);
}

void AudioHub::prepareToPlay(int newBlockSize, double sampleRate) {
    ScopedLock sl(repo->getInitLock());

    if(Util::assignAndWereDifferent(this->sampleRate, sampleRate)) {
        settingListeners.call(&SettingListener::samplerateChanged, sampleRate);
    }

    if(sampleRate != 44100.0) {
        settingListeners.call(&SettingListener::becameRareSamplerate, sampleRate);
    }

    if(Util::assignAndWereDifferent(bufferSize, newBlockSize)) {
        settingListeners.call(&SettingListener::bufferSizeChanged, bufferSize);
    }

    midiCollector.reset(sampleRate);

    if(currentProcessor != nullptr) {
        currentProcessor->prepareToPlay(newBlockSize, sampleRate);
    }
}

void AudioHub::releaseResources() {
    if (currentProcessor != nullptr) {
        currentProcessor->releaseResources();
    }
}

void AudioHub::processBlock(AudioSampleBuffer& buffer, MidiBuffer& midiMessages) {
    buffer.clear();

    midiCollector.removeNextBlockOfMessages(midiMessages, buffer.getNumSamples());
    keyboardState.processNextMidiBuffer(midiMessages, 0, buffer.getNumSamples(), true);

  #if PLUGIN_MODE
    if(getObj(PluginProcessor).isSuspended()) {
        return;
    }
  #endif

    if(currentProcessor != nullptr) {
        currentProcessor->processBlock(buffer, midiMessages);
    }
}

void AudioHub::setAudioSourceProcessor(AudioSourceProcessor* processor) {
    currentProcessor = processor;

    if (currentProcessor != nullptr && sampleRate > 0 && bufferSize > 0) {
        currentProcessor->prepareToPlay(bufferSize, sampleRate);
    }
}

AudioHub::LiveCapture AudioHub::captureLiveAudio(int durationMs) {
#if !PLUGIN_MODE
    AudioIODevice* device = audioDeviceManager == nullptr
            ? nullptr
            : audioDeviceManager->getCurrentAudioDevice();
    if (device == nullptr || !liveCapture.begin(sampleRate, durationMs)) {
        return {};
    }

    const int timeoutMs = jlimit(100, 5000, durationMs * 2 + 500);
    return liveCapture.waitForCompletion(timeoutMs);
#else
    ignoreUnused(durationMs);
    return {};
#endif
}

String AudioHub::getDeviceErrorAndReset() {
    String copy = deviceError;
    deviceError = String();

    return copy;
}
