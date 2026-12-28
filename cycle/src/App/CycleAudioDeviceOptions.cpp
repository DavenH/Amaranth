#include <algorithm>
#include <utility>

#include <Audio/AudioHub.h>

#include "CycleAudioDeviceOptions.h"
#include "CycleAudioPlayback.h"

static_assert(juce::AudioDeviceChannelSelection::apiVersion == 1,
              "Apply the reviewed JUCE 8.0.4 AudioDeviceChannelSelection patch");

CycleAudioDeviceOptions::CycleAudioDeviceOptions(AudioHub& hub, CycleAudioPlayback& playback, Notice changed) :
        m_hub      (hub)
    ,   m_playback (playback)
    ,   m_changed  (std::move(changed)) {
}

CycleAudioDeviceOptions::~CycleAudioDeviceOptions() {
    *m_alive = false;
    if (m_manager != nullptr) {
        m_manager->removeChangeListener(this);
    }
}

void CycleAudioDeviceOptions::observe() {
    if (m_manager == nullptr) {
        m_manager = m_hub.getAudioDeviceManager();
        m_manager->addChangeListener(this);
    }
}

CycleAudioDeviceOptions::State CycleAudioDeviceOptions::state() const {
    State result;
    if (m_manager == nullptr) {
        return result;
    }
    const auto& types = m_manager->getAvailableDeviceTypes();
    result.context.type = m_manager->getCurrentAudioDeviceType();
    const auto setup = m_manager->getAudioDeviceSetup();
    result.context.output = setup.outputDeviceName;
    for (const auto* type : types) {
        result.types.add(type->getTypeName());
    }
    if (const auto* type = m_manager->getCurrentDeviceTypeObject()) {
        result.backendAvailable = true;
        result.outputs = type->getDeviceNames(false);
        result.separateOutputs = type->hasSeparateInputsAndOutputs();
        result.testAvailable = result.outputs.contains(setup.outputDeviceName);
    }
    const auto selector = standaloneSelectorFacts();
    if (auto* device = m_manager->getCurrentAudioDevice()) {
        result.currentDevice = true;
        result.context.channelNames = device->getOutputChannelNames();
        if (result.context.channelNames.size() > selector.maxOutputs) {
            const auto names = juce::AudioDeviceChannelSelection::getDisplayNames(
                    result.context.channelNames, selector.stereoPairs);
            for (int row = 0; row < names.size(); ++row) {
                result.channels.push_back({ juce::String(row), names[row],
                        juce::AudioDeviceChannelSelection::isEnabled(setup.outputChannels, row, selector.stereoPairs) });
            }
        }
        result.selectedRate = juce::roundToInt(device->getCurrentSampleRate());
        result.selectedBuffer = device->getCurrentBufferSizeSamples();
        for (const auto rate : device->getAvailableSampleRates()) {
            const int value = juce::roundToInt(rate);
            result.rates.push_back({ value, juce::String(value) + " Hz" });
        }
        const double rate = juce::exactlyEqual(device->getCurrentSampleRate(), 0.0)
                ? 48000.0 : device->getCurrentSampleRate();
        for (const auto size : device->getAvailableBufferSizes()) {
            result.buffers.push_back({ size, juce::String(size) + " samples ("
                    + juce::String(size * 1000.0 / rate, 1) + " ms)" });
        }
        result.controlPanel = device->hasControlPanel();
    }
    for (const auto& device : juce::MidiInput::getAvailableDevices()) {
        result.midi.push_back({ device.identifier, device.name, m_manager->isMidiInputDeviceEnabled(device.identifier) });
    }
    result.bluetooth = juce::BluetoothMidiDevicePairingDialogue::isAvailable();
    result.outputRunning = m_hub.isOutputRunning();
    return result;
}

void CycleAudioDeviceOptions::scanCurrentType() {
    if (m_manager == nullptr) {
        return;
    }
    m_manager->getAvailableDeviceTypes();
    if (auto* type = m_manager->getCurrentDeviceTypeObject()) {
        type->scanForDevices();
    }
}

bool CycleAudioDeviceOptions::currentType(const Context& opening) const {
    return m_manager != nullptr && m_manager->getCurrentAudioDeviceType() == opening.type;
}

bool CycleAudioDeviceOptions::currentDevice(const Context& opening) const {
    return currentType(opening) && m_manager->getAudioDeviceSetup().outputDeviceName == opening.output
            && m_manager->getCurrentAudioDevice() != nullptr;
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::finishSetup(
        const juce::String& error, const Current& current) {
    if (error.isNotEmpty()) {
        return { false, error };
    }
    if (!current || !current()) {
        return {};
    }
    const auto alive = m_alive;
    const auto result = m_hub.hasOutputDevice() ? m_playback.retryConfiguredOutput() : CycleAudioPlayback::Result {};
    return *alive && current() ? Result { true, result.error } : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::selectType(
        const Context& opening, const juce::String& name, Current current) {
    if (!currentType(opening)) {
        return {};
    }
    bool available = false;
    for (const auto* type : m_manager->getAvailableDeviceTypes()) {
        available |= type->getTypeName() == name;
    }
    if (!available) {
        return {};
    }
    if (m_manager->getCurrentAudioDeviceType() == name) {
        return { true, {}, true };
    }
    const auto alive = m_alive;
    const auto stillCurrent = std::move(current);
    m_manager->setCurrentAudioDeviceType(name, true);
    return *alive ? finishSetup({}, stillCurrent) : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::selectOutput(
        const Context& opening, const juce::String& name, Current current) {
    if (!currentType(opening)) {
        return {};
    }
    auto* type = m_manager->getCurrentDeviceTypeObject();
    if (type == nullptr) {
        return {};
    }
    const auto names = type->getDeviceNames(false);
    if (name.isNotEmpty() && !names.contains(name)) {
        return {};
    }
    auto setup = m_manager->getAudioDeviceSetup();
    if (setup.outputDeviceName == name || (name.isEmpty() && !names.contains(setup.outputDeviceName))) {
        return { true, {}, true };
    }
    setup.outputDeviceName = name;
    if (!type->hasSeparateInputsAndOutputs()) {
        setup.inputDeviceName = setup.outputDeviceName;
    }
    setup.useDefaultOutputChannels = true;
    const auto alive = m_alive;
    const auto stillCurrent = std::move(current);
    const auto error = m_manager->setAudioDeviceSetup(setup, true);
    return *alive ? finishSetup(error, stillCurrent) : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::selectRate(
        const Context& opening, int rate, Current current) {
    if (!currentDevice(opening) || rate <= 0) {
        return {};
    }
    bool available = false;
    for (const auto value : m_manager->getCurrentAudioDevice()->getAvailableSampleRates()) {
        available |= juce::roundToInt(value) == rate;
    }
    if (!available) {
        return {};
    }
    if (juce::roundToInt(m_manager->getCurrentAudioDevice()->getCurrentSampleRate()) == rate) {
        return { true, {}, true };
    }
    auto setup = m_manager->getAudioDeviceSetup();
    setup.sampleRate = rate;
    const auto alive = m_alive;
    const auto stillCurrent = std::move(current);
    const auto error = m_manager->setAudioDeviceSetup(setup, true);
    return *alive ? finishSetup(error, stillCurrent) : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::selectBuffer(
        const Context& opening, int size, Current current) {
    if (!currentDevice(opening) || size <= 0
            || !m_manager->getCurrentAudioDevice()->getAvailableBufferSizes().contains(size)) {
        return {};
    }
    if (m_manager->getCurrentAudioDevice()->getCurrentBufferSizeSamples() == size) {
        return { true, {}, true };
    }
    auto setup = m_manager->getAudioDeviceSetup();
    setup.bufferSize = size;
    const auto alive = m_alive;
    const auto stillCurrent = std::move(current);
    const auto error = m_manager->setAudioDeviceSetup(setup, true);
    return *alive ? finishSetup(error, stillCurrent) : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::toggleOutput(
        const Context& opening, int row, Current current) {
    if (!currentDevice(opening)
            || m_manager->getCurrentAudioDevice()->getOutputChannelNames() != opening.channelNames) {
        return {};
    }
    const auto facts = standaloneSelectorFacts();
    const auto names = juce::AudioDeviceChannelSelection::getDisplayNames(opening.channelNames, facts.stereoPairs);
    if (!juce::isPositiveAndBelow(row, names.size())) {
        return {};
    }
    auto setup = m_manager->getAudioDeviceSetup();
    setup.useDefaultOutputChannels = false;
    juce::AudioDeviceChannelSelection::flipEnablement(
            setup.outputChannels, row, facts.minOutputs, facts.maxOutputs, facts.stereoPairs);
    const auto alive = m_alive;
    const auto stillCurrent = std::move(current);
    const auto error = m_manager->setAudioDeviceSetup(setup, true);
    return *alive ? finishSetup(error, stillCurrent) : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::toggleMidi(
        const Context& opening, const juce::String& identifier, Current current) {
    const auto stillCurrent = std::move(current);
    if (!currentType(opening) || !stillCurrent || !stillCurrent()) {
        return {};
    }
    const auto devices = juce::MidiInput::getAvailableDevices();
    const auto found = std::find_if(devices.begin(), devices.end(), [&](const auto& device) {
        return device.identifier == identifier;
    });
    if (found == devices.end()) {
        return {};
    }
    m_manager->setMidiInputDeviceEnabled(identifier, !m_manager->isMidiInputDeviceEnabled(identifier));
    return { true, {} };
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::test(const Context& opening) {
    if (!currentDevice(opening)) {
        return {};
    }
    const auto* type = m_manager->getCurrentDeviceTypeObject();
    if (type == nullptr || !type->getDeviceNames(false).contains(opening.output)) {
        return {};
    }
    m_manager->playTestSound();
    return { true, {} };
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::controlPanel(const Context& opening, Current current) {
    if (!currentDevice(opening) || !m_manager->getCurrentAudioDevice()->hasControlPanel()) {
        return {};
    }
    const auto alive = m_alive;
    const bool shown = m_manager->getCurrentAudioDevice()->showControlPanel();
    if (!*alive || !current || !current() || !currentDevice(opening)) {
        return {};
    }
    return shown ? restartDevice(opening, std::move(current)) : Result { true, {} };
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::reset(const Context& opening, Current current) {
    if (!currentDevice(opening) || !m_manager->getCurrentAudioDevice()->hasControlPanel()) {
        return {};
    }
    return restartDevice(opening, std::move(current));
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::restartDevice(const Context& opening, Current current) {
    const auto alive = m_alive;
    const auto stillCurrent = std::move(current);
    m_manager->closeAudioDevice();
    if (!*alive || !stillCurrent || !stillCurrent() || !currentType(opening)) {
        return {};
    }
    m_manager->restartLastAudioDevice();
    return *alive ? finishSetup({}, stillCurrent) : Result {};
}

CycleAudioDeviceOptions::Result CycleAudioDeviceOptions::bluetooth(Current current) {
    if (!juce::BluetoothMidiDevicePairingDialogue::isAvailable() || !current || !current()) {
        return {};
    }
    if (juce::RuntimePermissions::isGranted(juce::RuntimePermissions::bluetoothMidi)) {
        return { juce::BluetoothMidiDevicePairingDialogue::open(), {} };
    }
    const auto alive = m_alive;
    juce::RuntimePermissions::request(juce::RuntimePermissions::bluetoothMidi,
            [alive, current = std::move(current)](bool granted) {
        if (*alive && granted && current && current()) {
            juce::BluetoothMidiDevicePairingDialogue::open();
        }
    });
    return { true, {} };
}

void CycleAudioDeviceOptions::changeListenerCallback(juce::ChangeBroadcaster*) {
    const auto alive = m_alive;
    const auto changed = m_changed;
    const auto result = m_hub.hasOutputDevice() ? m_playback.retryConfiguredOutput() : CycleAudioPlayback::Result {};
    if (*alive && changed) {
        changed(result.error);
    }
}
