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

void SequenceNode::State::apply(const MidiMessage& message) {
    if (message.isController()) {
        controls[message.getControllerNumber()] = (short) message.getControllerValue();
    } else {
        notes[message.getNoteNumber()] = message.isNoteOn() ? message.getVelocity() : 0;
    }
}

SequenceNode::Schedule::Schedule(std::vector<Event> prepared) : events(std::move(prepared)) {
    State state;
    checkpoints.reserve(events.size() / interval);
    for (size_t i = 0; i < events.size(); ++i) {
        state.apply(events[i].message);
        if ((i + 1) % interval == 0) {
            checkpoints.push_back(state);
        }
    }
}

SequenceNode::State SequenceNode::Schedule::before(int64 sample, size_t& index) const {
    const auto it = std::lower_bound(events.begin(), events.end(), sample,
            [](const Event& event, int64 at) { return event.at < at; });
    index = (size_t) (it - events.begin());
    const auto block = index / interval;
    State state = block == 0 ? State() : checkpoints[block - 1];
    for (size_t i = block * interval; i < index; ++i) {
        state.apply(events[i].message);
    }
    return state;
}

void SequenceNode::replace(Schedule& prepared, bool controllersOnly) {
    std::swap(schedule, prepared);
    changed = true;
    resetNotes = resetNotes || !controllersOnly;
}

void SequenceNode::monitor(int controller, int value) {
    // Publish the controller and its value together at the next block boundary.
    touch = value < 0 ? -1 : (controller << 7) | value;
}

void SequenceNode::chase(MidiBuffer& midi, bool restart, int overridden) {
    if (restart) {
        midi.addEvent(MidiMessage::controllerEvent(channel, 64, 0), 0);
        midi.addEvent(MidiMessage::allNotesOff(channel), 0);
    }
    next = 0;
    if (!clock.playing) {
        return;
    }
    const auto state = schedule.before(clock.sample, next);
    for (int i = 0; i < 128; ++i) {
        if (state.controls[i] >= 0 && i != overridden) {
            midi.addEvent(MidiMessage::controllerEvent(channel, i, state.controls[i]), 0);
        }
    }
    if (restart) {
        for (int i = 0; i < 128; ++i) {
            if (state.notes[i] > 0) {
                midi.addEvent(MidiMessage::noteOn(channel, i, state.notes[i]), 0);
            }
        }
    }
}

void SequenceNode::processBlock(AudioBuffer<float>&, MidiBuffer& midi) {
    midi.clear();
    const int live = clock.playing ? touch.load() : -1;
    const int overridden = live < 0 ? -1 : live >> 7;
    if (clock.reset || changed || (lastTouch >= 0 && live < 0)) {
        chase(midi, clock.reset || resetNotes, overridden);
        changed = resetNotes = false;
    }
    if (live >= 0 && (live != lastTouch || clock.reset)) {
        midi.addEvent(MidiMessage::controllerEvent(channel, overridden, live & 127), 0);
    }
    lastTouch = live;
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
    const auto& events = schedule.events;
    while (clock.playing && next < events.size() && events[next].at < clock.sample + clock.frames) {
        const auto& event = events[next++];
        if (overridden < 0 || !event.message.isControllerOfType(overridden)) {
            midi.addEvent(event.message, (int) (event.at - clock.sample));
        }
    }
}

}
