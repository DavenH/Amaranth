#include "App/StandaloneAudioEngine.h"

#include <algorithm>

namespace CycleV2 {

using namespace juce;

namespace {

std::unique_ptr<PropertiesFile> createDeviceProperties() {
    PropertiesFile::Options options;
    options.applicationName = "CycleV2Audio";
    options.folderName = "Amaranth Audio/Cycle V2";
    options.filenameSuffix = ".settings";
    options.osxLibrarySubFolder = "Application Support";
    options.storageFormat = PropertiesFile::storeAsXML;
    return std::make_unique<PropertiesFile>(options);
}

}

StandaloneAudioEngine::StandaloneAudioEngine() :
        deviceProperties(createDeviceProperties()) {
    startTimerHz(30);
}

StandaloneAudioEngine::~StandaloneAudioEngine() {
    stopTimer();
    stop();
}

bool StandaloneAudioEngine::start() {
    if (ready.load(std::memory_order_acquire)) {
        return true;
    }

    std::unique_ptr<XmlElement> savedState;
    if (deviceProperties != nullptr) {
        savedState = parseXML(deviceProperties->getValue("audioDeviceState"));
    }
    deviceError = deviceManager.initialise(0, 2, savedState.get(), true);
    AudioIODevice* device = deviceManager.getCurrentAudioDevice();
    if (deviceError.isNotEmpty() || device == nullptr) {
        if (deviceError.isEmpty()) {
            deviceError = "No audio output device is available";
        }
        ready.store(false, std::memory_order_release);
        return false;
    }

    for (const auto& input : MidiInput::getAvailableDevices()) {
        deviceManager.setMidiInputDeviceEnabled(input.identifier, true);
    }
    currentDeviceName = device->getName();
    deviceError = {};
    deviceManager.addMidiInputDeviceCallback({}, this);
    deviceManager.addAudioCallback(this);
    return true;
}

void StandaloneAudioEngine::stop() {
    releaseMidiSource(MidiEventSource::PerformanceKeyboard);
    releaseMidiSource(MidiEventSource::Hardware);
    releaseMidiSource(MidiEventSource::PatternPlayback);
    releaseMidiSource(MidiEventSource::EditorAudition);
    deviceManager.removeMidiInputDeviceCallback({}, this);
    deviceManager.removeAudioCallback(this);
    if (deviceProperties != nullptr) {
        if (auto state = deviceManager.createStateXml()) {
            deviceProperties->setValue("audioDeviceState", state->toString());
            deviceProperties->saveIfNeeded();
        }
    }
    deviceManager.closeAudioDevice();
    ready.store(false, std::memory_order_release);
    renderer.setPreparedGraph(nullptr);
    activeGraph = nullptr;
    pendingGraph.store(nullptr, std::memory_order_release);
    retiredGraph.store(nullptr, std::memory_order_release);
    graphOwners.clear();
    resetReferences();
}

bool StandaloneAudioEngine::publishGraph(
        GraphExecutionPlan plan,
        uint64_t revision) {
    AudioExecutionSpec spec;
    spec.maximumFrameCount = (size_t) jmax(1, currentBlockSize.load(std::memory_order_acquire));
    spec.sampleRate = currentSampleRate.load(std::memory_order_acquire);
    spec.channelLayout = ChannelLayout::LinkedStereo;
    spec.bpm = playbackTempo;
    auto graph = RealtimeGraphRenderer::prepareGraph(
            std::move(plan),
            revision,
            spec);
    PreparedGraph* graphPointer = graph.get();
    graphOwners.push_back(std::move(graph));

    PreparedGraph* superseded = pendingGraph.exchange(
            graphPointer,
            std::memory_order_acq_rel);
    reclaimGraph(superseded);
    return true;
}

void StandaloneAudioEngine::setPlaybackTempo(double bpm) {
    if (bpm == playbackTempo || !PresetMidiSequence::isValidTempo(bpm)) {
        return;
    }
    playbackTempo = bpm;
    for (const auto& graph : graphOwners) {
        graph->executor.prepareTempo(bpm);
    }
}

void StandaloneAudioEngine::audioDeviceIOCallbackWithContext(
        const float* const*,
        int,
        float* const* outputChannelData,
        int outputChannelCount,
        int frameCount,
        const AudioIODeviceCallbackContext&) {
    renderBlock(outputChannelData, outputChannelCount, frameCount, currentTimeSeconds());
}

void StandaloneAudioEngine::audioDeviceAboutToStart(AudioIODevice* device) {
    if (device == nullptr) {
        return;
    }
    setPlaybackFormat(device->getCurrentSampleRate(), device->getCurrentBufferSizeSamples());
    ready.store(true, std::memory_order_release);
}

void StandaloneAudioEngine::audioDeviceStopped() {
    ready.store(false, std::memory_order_release);
    renderer.resetVoices(true);
}

void StandaloneAudioEngine::handleIncomingMidiMessage(
        MidiInput*,
        const MidiMessage& message) {
    enqueueHardwareMidi(message, currentTimeSeconds(), 0.);
}

void StandaloneAudioEngine::timerCallback() {
    audioPerformanceMetrics.serviceNonRealtime();
    PreparedGraph* retired = retiredGraph.exchange(nullptr, std::memory_order_acq_rel);
    reclaimGraph(retired);
    for (const auto& graph : graphOwners) {
        graph->executor.serviceNonRealtimePreparation();
    }
}

void StandaloneAudioEngine::adoptPendingGraph() {
    if (retiredGraph.load(std::memory_order_acquire) != nullptr) {
        return;
    }

    PreparedGraph* pending = pendingGraph.exchange(nullptr, std::memory_order_acq_rel);
    if (pending == nullptr) {
        return;
    }

    PreparedGraph* previous = activeGraph;
    activeGraph = pending;
    renderer.setPreparedGraph(activeGraph);
    if (previous != nullptr) {
        retiredGraph.store(previous, std::memory_order_release);
    }
}

void StandaloneAudioEngine::reclaimGraph(PreparedGraph* graph) {
    if (graph == nullptr) {
        return;
    }
    const auto found = std::find_if(
            graphOwners.begin(),
            graphOwners.end(),
            [&](const auto& owner) { return owner.get() == graph; });
    if (found != graphOwners.end()) {
        graphOwners.erase(found);
    }
}

}
