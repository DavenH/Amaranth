#include "Runtime/MidiControlState.h"

namespace CycleV2 {

void MidiControlState::prepare(size_t maximumEventsPerChannel) {
    eventCapacity = maximumEventsPerChannel;
    for (auto& channel : channels) {
        channel.events.reserve(eventCapacity);
    }
}

void MidiControlState::prepareVoice(AudioVoiceContext& voice) const {
    voice.controlEvents.reserve(eventCapacity);
}

void MidiControlState::setController(int controller, float value) {
    if (juce::isPositiveAndBelow(controller, 128)) {
        for (auto& channel : channels) {
            channel.controllers[(size_t) controller] = juce::jlimit(0.f, 1.f, value);
        }
    }
}

void MidiControlState::beginBlock() {
    droppedEvents = 0;
    for (auto& channel : channels) {
        channel.initialOffsets = channel.offsets;
        channel.blockStartPressure = channel.pressure;
        channel.blockStartControllers = channel.controllers;
        channel.events.clear();
    }
}

void MidiControlState::offsetUtility(int channel, int slot, int value, size_t sampleOffset) {
    if (!isPositiveAndBelow(slot, Amaranth::VoiceModulation::slots)) {
        return;
    }
    auto& state = channels[(size_t) channelIndex(channel)];
    const float delta = (float) (value - 64) / (value < 64 ? 64.f : 63.f);
    state.offsets[(size_t) slot] = delta;
    if (state.events.size() < eventCapacity) {
        state.events.push_back({ ControlEventKind::Utility, sampleOffset, slot, delta });
    } else {
        ++droppedEvents;
    }
}

void MidiControlState::ingest(const MidiMessage& message, size_t sampleOffset) {
    ChannelState& channel = channels[(size_t) channelIndex(message.getChannel())];
    if (message.isController()) {
        const int controller = jlimit(0, 127, message.getControllerNumber());
        const float value = (float) message.getControllerValue() / 127.f;
        channel.controllers[(size_t) controller] = value;
        if (channel.events.size() < eventCapacity) {
            channel.events.push_back({
                    ControlEventKind::Controller,
                    sampleOffset,
                    controller,
                    value
            });
        } else {
            ++droppedEvents;
        }
    } else if (message.isChannelPressure()) {
        const float value = (float) message.getChannelPressureValue() / 127.f;
        channel.pressure = value;
        if (channel.events.size() < eventCapacity) {
            channel.events.push_back({
                    ControlEventKind::ChannelPressure,
                    sampleOffset,
                    0,
                    value
            });
        } else {
            ++droppedEvents;
        }
    }
}

MidiControlState::UtilityRelease MidiControlState::releaseUtilities(int midiChannel) const {
    const auto& channel = channels[(size_t) channelIndex(midiChannel)];
    return { channel.offsets, channel.events.size() };
}

void MidiControlState::populateVoice(
        AudioVoiceContext& voice,
        int midiChannel,
        const UtilityRelease* release) const {
    const ChannelState& channel = channels[(size_t) channelIndex(midiChannel)];
    voice.controls.utilityOffsets = &channel.initialOffsets;
    voice.controls.channelPressure = channel.blockStartPressure;
    voice.controls.controllerSnapshot = &channel.blockStartControllers;
    jassert(voice.controlEvents.capacity() >= eventCapacity);
    if (voice.controlEvents.capacity() < channel.events.size()) {
        voice.controlEvents.clear();
        return;
    }
    if (release == nullptr) {
        voice.controlEvents.assign(channel.events.begin(), channel.events.end());
        return;
    }

    // A member channel can reset and start another note at the very same sample.
    // Replay only the old note's offsets, but keep ordinary MIDI controls live.
    if (release->precedingEvents == 0) {
        voice.controls.utilityOffsets = &release->offsets;
    }
    voice.controlEvents.clear();
    for (size_t i = 0; i < channel.events.size(); ++i) {
        const auto& event = channel.events[i];
        if (i < release->precedingEvents || event.kind != ControlEventKind::Utility) {
            voice.controlEvents.push_back(event);
        }
    }
}

void MidiControlState::reset() {
    droppedEvents = 0;
    for (auto& channel : channels) {
        channel.offsets.fill(0.f);
        channel.initialOffsets.fill(0.f);
        channel.pressure = 0.f;
        channel.blockStartPressure = 0.f;
        channel.controllers.fill(0.f);
        channel.blockStartControllers.fill(0.f);
        channel.events.clear();
    }
}

int MidiControlState::channelIndex(int midiChannel) {
    return jlimit(1, channelCount, midiChannel) - 1;
}

}
