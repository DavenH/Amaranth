#include "Playback/Nodes.h"
#include "Midi/PatternPlaybackSchedule.h"

namespace Daw {

using namespace juce;
using namespace Amaranth;

Level::Level() :
        InternalNode(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                .withOutput("Output", AudioChannelSet::stereo(), true)) {}

void Level::set(Tree track, bool silenced) {
    muted = silenced || (bool) track["mute"];
    setMix(track["gain"], track["pan"]);
}

void Level::setMix(float gainDb, float pan) {
    const float gain = muted ? 0.f : Decibels::decibelsToGain(gainDb);
    scale[0] = gain * jmin(1.f, 1.f - pan);
    scale[1] = gain * jmin(1.f, 1.f + pan);
}

void Level::processBlock(AudioBuffer<float>& buffer, MidiBuffer&) {
    for (int ch = 0; ch < 2; ++ch) {
        buffer.applyGain(ch, 0, buffer.getNumSamples(), scale[ch].load());
        peak[ch] = buffer.getMagnitude(ch, 0, buffer.getNumSamples());
    }
}

SequenceNode::SequenceNode(const Timeline& timeline, int midiChannel) :
        InternalNode(BusesProperties())
    ,   clock(timeline)
    ,   channel(midiChannel) {}

class ControlEvents final : public MidiEventSink {
public:
    bool enqueueMidiMessage(const MidiMessage& message, MidiEventSource source) override {
        return enqueueMidiMessageAt(message, source, 0);
    }

    bool enqueueMidiMessageAt(const MidiMessage& message, MidiEventSource, double time) override {
        events.push_back({ time, message });
        return true;
    }

    void releaseMidiSource(MidiEventSource) override {}
    std::vector<PatternPlaybackEvent> events;
};

std::vector<SequenceNode::Event> SequenceNode::prepare(Tree track, double tempo, double rate) {
    ControlEvents queue;
    std::vector<Tree> clips;
    for (auto clip : track) {
        if (clip.hasType("clip")) {
            clips.push_back(clip);
        }
    }
    // At a shared endpoint the new clip's initial CC must follow the previous clip's final CC.
    std::stable_sort(clips.begin(), clips.end(), [](const Tree& a, const Tree& b) {
        return (double) a["startBeat"] < (double) b["startBeat"];
    });
    for (auto clip : clips) {
        const auto sequence = phrase(clip, tempo);
        const auto start = (double) clip["startBeat"] * 60 / tempo;
        auto pattern = PatternPlaybackSchedule::prepare(sequence);
        for (auto event : pattern.notes) {
            event.timeSeconds += start;
            queue.events.push_back(event);
        }
        for (auto& lane : pattern.controls) {
            lane.scheduleUntil(sequence.durationSeconds, start, queue);
        }
    }
    std::stable_sort(queue.events.begin(), queue.events.end(), PatternPlaybackSchedule::precedes);
    std::vector<Event> result;
    std::array<int, 128> held {};
    for (const auto& event : queue.events) {
        const auto& m = event.message;
        if ((m.isNoteOn() && held[m.getNoteNumber()]++ > 0)
                || (m.isNoteOff() && --held[m.getNoteNumber()] > 0)) {
            continue;
        }
        auto mapped = m;
        mapped.setChannel(track.getProperty("channel", 1));
        result.push_back({ std::llround(event.timeSeconds * rate), mapped });
    }
    return result;
}

void SequenceNode::chase(MidiBuffer& midi) {
    midi.addEvent(MidiMessage::controllerEvent(channel, 64, 0), 0);
    midi.addEvent(MidiMessage::allNotesOff(channel), 0);
    next = 0;
    if (!clock.playing) {
        return;
    }
    std::array<int, 128> notes {}, controls {};
    controls.fill(-1);
    while (next < events.size() && events[next].at < clock.sample) {
        const auto& message = events[next++].message;
        if (message.isController()) {
            controls[message.getControllerNumber()] = message.getControllerValue();
        } else {
            notes[message.getNoteNumber()] = message.isNoteOn() ? message.getVelocity() : 0;
        }
    }
    for (int i = 0; i < 128; ++i) {
        if (controls[i] >= 0) {
            midi.addEvent(MidiMessage::controllerEvent(channel, i, controls[i]), 0);
        }
    }
    for (int i = 0; i < 128; ++i) {
        if (notes[i] > 0) {
            midi.addEvent(MidiMessage::noteOn(channel, i, (uint8) notes[i]), 0);
        }
    }
}

void SequenceNode::processBlock(AudioBuffer<float>&, MidiBuffer& midi) {
    midi.clear();
    if (clock.reset || changed) {
        chase(midi);
        changed = false;
    }
    const int key = audition.load();
    if (preview != key) {
        if (preview >= 0) {
            midi.addEvent(MidiMessage::noteOff(channel, preview), 0);
        }
        if (key >= 0) {
            midi.addEvent(MidiMessage::noteOn(channel, key, (uint8) 96), 0);
        }
        preview = key;
    }
    while (clock.playing && next < events.size() && events[next].at < clock.sample + clock.frames) {
        const auto& event = events[next++];
        midi.addEvent(event.message, (int) (event.at - clock.sample));
    }
}

}
