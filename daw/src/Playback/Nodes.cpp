#include <random>

#include "Playback/Nodes.h"
#include "Algo/StreamingStft.h"
#include "Project/Kit.h"

namespace Daw {

using namespace juce;
using namespace Amaranth;

void ChannelRevision::advance() {
    ++value;
    if (downstream) {
        ++*downstream;
    }
}

void ChannelRevision::audioProcessorParameterChangeGestureEnd(AudioProcessor*, int) {
    advance();
}

void ChannelRevision::audioProcessorChanged(AudioProcessor*, const ChangeDetails& details) {
    if (details.parameterInfoChanged && parameterInfoChanged) {
        *parameterInfoChanged = true;
    }
    if (details.latencyChanged && latencyChanged) {
        *latencyChanged = true;
    }
    if (details.programChanged || details.nonParameterStateChanged) {
        advance();
    }
}

Level::Level(const Timeline* timeline, bool detector) :
        InternalNode(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                .withOutput("Output", detector ? AudioChannelSet::discreteChannels(4) : AudioChannelSet::stereo(), true))
    ,   clock(timeline) {}

void Level::set(Tree track, bool silenced) {
    const bool wasMuted = muted;
    const bool soloChanged = soloMuted.exchange(silenced) != silenced;
    muted = track["mute"];
    setMix(track["gain"], track["pan"]);
    if (muted != wasMuted || soloChanged) {
        revision.advance();
    }
}

static std::array<float, 2> stereoGain(float gain, float pan) {
    return { gain * jmin(1.f, 1.f - pan), gain * jmin(1.f, 1.f + pan) };
}

void Level::setMix(float gainDb, float pan) {
    const float gain = muted ? 0.f : Decibels::decibelsToGain(gainDb);
    const auto gains = stereoGain(gain, pan);
    scale[0] = gains[0];
    scale[1] = gains[1];
}

void Level::scheduleMix(Tree track, SpinLock& lock) {
    Mix prepared;
    prepared.volume.bind(track, trackVolume);
    prepared.pan.bind(track, trackPan);
    const SpinLock::ScopedLockType guard(lock);
    std::swap(mix, prepared);
}

void Level::monitorMix(int controller, int value, int second, int otherValue) {
    auto axis = [&](int lane) {
        return controller == lane ? value : second == lane ? otherValue : -1;
    };
    touch.store({ axis(trackVolume), axis(trackPan) });
}

void Level::applyMix(AudioBuffer<float>& buffer, Touch live) const {
    const float left = scale[0].load();
    const float right = scale[1].load();
    const int frames = buffer.getNumSamples();
    if (live.volume < 0 && live.pan < 0 && mix.volume.regions().empty() && mix.pan.regions().empty()) {
        buffer.applyGain(0, 0, frames, left);
        buffer.applyGain(1, 0, frames, right);
        return;
    }

    const double rate = getSampleRate();
    struct Gains {
        float left, right;
        double next;
    };
    const auto gains = [&](int offset) {
        const double time = (clock->sample + (clock->playing ? offset : 0)) / rate;
        const auto volume = mix.volume.read(time);
        const auto balance = mix.pan.read(time);
        const float gain = (float) (live.volume >= 0 ? live.volume : volume.value) / 127.f;
        const float pan = (float) (live.pan >= 0 ? live.pan : balance.value) - 64.f;
        const double next = clock->playing ? jmin(volume.nextStart, balance.nextStart) * rate - clock->sample : frames + 1.;
        const auto automation = stereoGain(gain, pan / (pan < 0.f ? 64.f : 63.f));
        return Gains { left * automation[0], right * automation[1], next };
    };
    // Keep ramps short on bends and never interpolate into the next clip.
    auto from = gains(0);
    for (int offset = 0; offset < frames;) {
        int count = jmin(16, frames - offset);
        if (from.next <= offset + count) {
            count = jmax(1, (int) std::ceil(from.next - offset) - 1);
        }
        const auto to = gains(offset + count);
        const auto end = count == 1 ? from : to;
        buffer.applyGainRamp(0, offset, count, from.left, end.left);
        buffer.applyGainRamp(1, offset, count, from.right, end.right);
        offset += count;
        from = to;
    }
}

void Level::processBlock(AudioBuffer<float>& buffer, MidiBuffer&) {
    applyMix(buffer, touch.load());
    // Solo affects the audible sum, but a soloed destination still needs its detector.
    if (buffer.getNumChannels() == 4) {
        for (int ch = 0; ch < 2; ++ch) {
            buffer.copyFrom(ch + 2, 0, buffer, ch, 0, buffer.getNumSamples());
        }
    }
    if (soloMuted) {
        buffer.clear(0, 0, buffer.getNumSamples());
        buffer.clear(1, 0, buffer.getNumSamples());
    }
    for (int ch = 0; ch < 2; ++ch) {
        peak[ch] = buffer.getMagnitude(ch, 0, buffer.getNumSamples());
    }
    if (spectrum && clock && clock->playing) {
        spectrum->push(buffer, clock->sample, clock->reset, revision.value.load(), clock->outputPass);
    }
}

SequenceNode::SequenceNode(const Timeline& timeline, int midiChannel) :
        InternalNode(BusesProperties())
    ,   clock(timeline)
    ,   channel(midiChannel) {
    trackValues.fill(-1);
}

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

bool SequenceNode::ClipEvents::matches(Tree clip, double bpm) const {
    return tempo == bpm && swing == (int) clip["swing"] && humanize == (int) clip["humanize"]
            && timingSeed == (int) clip["timingSeed"] && offset == (double) clip["offset"]
            && length == (double) clip["lengthBeats"]
            && notes.getArray() == clip["notes"].getArray() && controls.getArray() == clip["cc"].getArray();
}

// Key each draw independently so inserting a hit cannot move the other parts.
static double timingOffset(int seed, int pitch, int step, int milliseconds) {
    std::seed_seq key { seed, pitch, step };
    std::minstd_rand generator(key);
    const double draw = std::normal_distribution<double>()(generator);
    return jlimit(-3., 3., draw) * milliseconds * .001;
}

static SequenceNode::ClipEvents expandClip(Tree clip, double tempo) {
    auto sequence = phrase(clip, tempo);
    const int swing = clip["swing"];
    const int humanize = clip["humanize"];
    const int seed = clip["timingSeed"];
    if (swing > 50 || humanize > 0) {
        const double offset = clip["offset"];
        const double scale = 60. / tempo;
        auto warp = [&](double time) {
            const double beat = Kit::swingBeat(offset + time / scale, jmax(50, swing));
            return jmin(sequence.durationSeconds, (beat - offset) * scale);
        };
        for (auto& note : sequence.notes) {
            const auto timeBeforeSwing = note.startSeconds;
            const auto end = warp(note.startSeconds + note.durationSeconds);
            note.startSeconds = warp(note.startSeconds);
            note.durationSeconds = end - note.startSeconds;
            if (humanize && note.durationSeconds > 0.) {
                const int step = roundToInt((offset + timeBeforeSwing / scale) * 4.);
                const double delta = timingOffset(seed, note.pitch, step, humanize);
                const double latest = sequence.durationSeconds - note.durationSeconds;
                note.startSeconds = jlimit(0., jmax(0., latest), note.startSeconds + delta);
            }
        }
        // A right trim can exclude a delayed onset entirely.
        auto& notes = sequence.notes;
        notes.erase(std::remove_if(notes.begin(), notes.end(), [](const auto& note) {
            return note.durationSeconds <= 0.;
        }), notes.end());
    }
    std::vector<PresetMidiNote> expressive;
    auto first = std::stable_partition(sequence.notes.begin(), sequence.notes.end(),
            [](const auto& note) { return !note.expression.hasExpression(); });
    std::move(first, sequence.notes.end(), std::back_inserter(expressive));
    sequence.notes.erase(first, sequence.notes.end());
    auto pattern = PatternPlaybackSchedule::prepare(sequence);
    ControlEvents queue;
    queue.events = std::move(pattern.notes);
    for (auto& lane : pattern.controls) {
        lane.scheduleUntil(sequence.durationSeconds, 0., queue);
    }
    return { clip["notes"], clip["cc"], clip["offset"], clip["lengthBeats"], tempo, swing,
            humanize, seed, std::move(queue.events), std::move(expressive), {} };
}

static MidiMessage voiceValue(int channel, int target, int value) {
    if (target < VoiceModulation::firstUtility) {
        return MidiMessage::controllerEvent(channel, target, value);
    }
    return VoiceModulation::packet(channel, target - VoiceModulation::firstUtility, value);
}

static int neutral(int target) {
    return target < VoiceModulation::firstUtility ? controllerDefault(target) : 64;
}

static void scheduleModulation(std::vector<SequenceNode::Event>& events, const NoteExpression& shape,
        int member, int64 start, int64 end, int steps) {
    for (const auto& [target, curve] : shape.modulation) {
        int previous = -1;
        for (int i = 0; i <= steps; ++i) {
            const float level = curve.pitchAt(shape.source((float) i / steps));
            const int value = jlimit(0, 127, 64 + roundToInt(level * (level < 0.f ? 64.f : 63.f)));
            if (value != previous) {
                const int64 at = start + (end - start - 1) * i / steps;
                events.push_back({ at, voiceValue(member, target, value), true });
                previous = value;
            }
        }
    }
}

static void scheduleVoice(std::vector<SequenceNode::Event>& result, const PresetMidiNote& note,
        int member, int range, int64 at, int64 end) {
    const auto& shape = note.expression;
    // Sample at 4 ms and bound storage for long sustained notes.
    const int steps = (int) jlimit(1., 16384., std::ceil(note.durationSeconds * 250.));
    scheduleModulation(result, shape, member, at, end, steps);
    int previous = 8192;
    for (int i = 0; i <= steps; ++i) {
        const float t = (float) i / steps;
        const int wheel = jlimit(0, 16383, 8192 + roundToInt(shape.pitchAt(shape.source(t)) * 8192 / range));
        if (wheel != previous) {
            result.push_back({ at + (end - at - 1) * i / steps, MidiMessage::pitchWheel(member, wheel), true });
            previous = wheel;
        }
        if (i == 0) {
            result.push_back({ at, MidiMessage::noteOn(member, note.pitch, (uint8) note.velocity), true });
        }
    }
    result.push_back({ end, MidiMessage::noteOff(member, note.pitch), true });
    result.push_back({ end, MidiMessage::pitchWheel(member, 8192), true });
    for (const auto& lane : shape.modulation) {
        if (lane.first >= VoiceModulation::firstUtility) {
            result.push_back({ end, voiceValue(member, lane.first, neutral(lane.first)), true });
        }
    }
}

struct PendingExpression {
    PresetMidiNote note;
    SequenceNode::ClipEvents* clip;
};

// Keep the track channel free for unbent notes. Member channels are
// monophonic so that pitch wheels never leak into another held note.
static void scheduleExpression(std::vector<SequenceNode::Event>& result, std::vector<PendingExpression>& notes,
        std::vector<PatternPlaybackEvent>& ordinary, int channel, double rate, const Kit& kit,
        const ExpressionChannels& channels) {
    if (notes.empty()) {
        return;
    }
    std::stable_sort(notes.begin(), notes.end(), [](const auto& a, const auto& b) {
        return a.note.startSeconds < b.note.startSeconds;
    });
    std::array<int64, 16> available {};
    for (const auto& pending : notes) {
        const auto& note = pending.note;
        const int lane = Kit::lane(note.pitch);
        if (lane >= 0 && kit.silent(lane)) {
            continue;
        }
        const auto at = std::llround(note.startSeconds * rate);
        const auto end = jmax(at + 1, std::llround((note.startSeconds + note.durationSeconds) * rate));
        const auto& shape = note.expression;
        const bool flat = channels.limited && shape.modulation.empty()
                && std::all_of(shape.points.begin(), shape.points.end(), [](const auto& p) { return p.pitch == 0.f; });
        int member = 1;
        while (member <= 16 && (member == channel || available[member - 1] > at
                || (channels.limited && !channels.ranges[member - 1]))) {
            ++member;
        }
        if (pending.clip && !flat) {
            pending.clip->expressionChannels[note.eventId] = member > 16 ? channel : member;
        }
        if (flat || member > 16) {
            // Use the normal gate merge so a fallback release cannot cut
            // short another note of the same pitch on the track channel.
            ordinary.push_back({ note.startSeconds, MidiMessage::noteOn(channel, note.pitch, (uint8) note.velocity) });
            ordinary.push_back({ note.startSeconds + note.durationSeconds, MidiMessage::noteOff(channel, note.pitch) });
            continue;
        }
        available[member - 1] = end;
        const int range = channels.limited ? channels.ranges[member - 1] : shape.range;
        scheduleVoice(result, note, member, range, at, end);
    }
}

std::vector<SequenceNode::Event> SequenceNode::prepare(Tree track, double tempo, double rate, ClipCache* cache,
        bool utilities, const ExpressionChannels& channels) {
    std::vector<PatternPlaybackEvent> events;
    ClipCache next;
    std::vector<PendingExpression> expressive;
    std::vector<Tree> clips;
    for (auto clip : track) {
        if (clip.hasType("clip") && laneOf(clip) < trackVolume) {
            clips.push_back(clip);
        }
    }
    // At a shared endpoint the new clip's initial CC must follow the previous clip's final CC.
    std::stable_sort(clips.begin(), clips.end(), [](const Tree& a, const Tree& b) {
        return (double) a["startBeat"] < (double) b["startBeat"];
    });
    for (auto clip : clips) {
        // Arrays are immutable. Moving a placement only shifts its local
        // events, while trim, tempo or an edited pattern require expansion.
        const String id = clip["id"];
        auto cached = cache ? cache->extract(id) : ClipCache::node_type();
        auto local = cached && cached.mapped().matches(clip, tempo)
                ? std::move(cached.mapped()) : expandClip(clip, tempo);
        const auto start = (double) clip["startBeat"] * 60 / tempo;
        for (const auto& event : local.events) {
            events.push_back({ event.timeSeconds + start, event.message });
        }
        // Moving another clip can change which channels are free even on a cache hit.
        auto& placement = cache ? next.emplace(id, std::move(local)).first->second : local;
        placement.expressionChannels.clear();
        for (auto note : placement.expressive) {
            note.startSeconds += start;
            if (!utilities) {
                auto& lanes = note.expression.modulation;
                lanes.erase(lanes.lower_bound(VoiceModulation::firstUtility), lanes.end());
                if (!note.expression.hasExpression()) {
                    events.push_back({ note.startSeconds, MidiMessage::noteOn(1, note.pitch, (uint8) note.velocity) });
                    events.push_back({ note.startSeconds + note.durationSeconds, MidiMessage::noteOff(1, note.pitch) });
                    continue;
                }
            }
            expressive.push_back({ std::move(note), cache ? &placement : nullptr });
        }
    }
    if (cache) {
        cache->swap(next);
    }
    std::vector<Event> result;
    result.reserve(events.size());
    const int channel = track.getProperty("channel", 1);
    const Kit kit(track);
    scheduleExpression(result, expressive, events, channel, rate, kit, channels);
    std::stable_sort(events.begin(), events.end(), PatternPlaybackSchedule::precedes);
    struct Pitch {
        int held = 0;
        int64 onset = -1;
    };
    std::array<Pitch, 128> pitches {};
    for (const auto& event : events) {
        const auto& m = event.message;
        if ((kit.muted || kit.solo) && m.isNoteOnOrOff()) {
            const int lane = Kit::lane(m.getNoteNumber());
            if (lane >= 0 && kit.silent(lane)) {
                continue;
            }
        }
        const auto at = std::llround(event.timeSeconds * rate);
        if (m.isNoteOn()) {
            auto& pitch = pitches[m.getNoteNumber()];
            // A touching release can sort just after this attack in floating-point seconds.
            // Retrigger once per sample and let the final overlapping release close the gate.
            if (pitch.held++ > 0) {
                if (pitch.onset == at) {
                    continue;
                }
                result.push_back({ at, MidiMessage::noteOff(channel, m.getNoteNumber()) });
            }
            pitch.onset = at;
        } else if (m.isNoteOff() && --pitches[m.getNoteNumber()].held > 0) {
            continue;
        }
        auto mapped = m;
        mapped.setChannel(channel);
        result.push_back({ at, mapped });
    }
    if (!expressive.empty()) {
        std::stable_sort(result.begin(), result.end(), [](const auto& a, const auto& b) {
            return std::tie(a.at, a.expressive) < std::tie(b.at, b.expressive);
        });
    }
    return result;
}

void SequenceNode::State::apply(const MidiMessage& message, bool expressive) {
    if (expressive) {
        if (VoiceModulation::matches(message)) {
            const int target = VoiceModulation::firstUtility + VoiceModulation::slotOf(message);
            voices[message.getChannel() - 1].values[target] = (signed char) message.getAfterTouchValue();
            return;
        }
        auto& voice = voices[message.getChannel() - 1];
        if (message.isController()) {
            voice.values[message.getControllerNumber()] = (signed char) message.getControllerValue();
        } else if (message.isPitchWheel()) {
            voice.wheel = message.getPitchWheelValue();
        } else if (message.isNoteOnOrOff()) {
            if (message.isNoteOff()) {
                voice.values.fill(-1);
            }
            voice.pitch = message.getNoteNumber();
            voice.velocity = message.isNoteOn() ? message.getVelocity() : 0;
        }
    } else if (message.isController()) {
        controls[message.getControllerNumber()] = (short) message.getControllerValue();
    } else {
        notes[message.getNoteNumber()] = message.isNoteOn() ? message.getVelocity() : 0;
    }
}

SequenceNode::Schedule::Schedule(std::vector<Event> prepared) : events(std::move(prepared)) {
    State state;
    checkpoints.reserve(events.size() / interval);
    for (size_t i = 0; i < events.size(); ++i) {
        state.apply(events[i].message, events[i].expressive);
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
        state.apply(events[i].message, events[i].expressive);
    }
    return state;
}

void SequenceNode::replace(Schedule& prepared, bool controllersOnly) {
    std::swap(schedule, prepared);
    changed = true;
    resetNotes = resetNotes || !controllersOnly;
}

void SequenceNode::monitor(int controller, int value, int second, int otherValue) {
    // Publish both axes together at the next block boundary.
    Pair nextTouch {};
    if (value >= 0) {
        if (isPositiveAndBelow(controller, 128)) {
            nextTouch[0] = { (short) controller, (short) value };
        }
        if (isPositiveAndBelow(second, 128)) {
            nextTouch[nextTouch[0].cc < 0 ? 0 : 1] = { (short) second, (short) otherValue };
        }
    }
    touch.store(nextTouch);
}

void SequenceNode::trackControl(MidiBuffer& midi, int target, int value, int offset) {
    midi.addEvent(MidiMessage::controllerEvent(channel, target, value), offset);
    if (!VoiceModulation::validTarget(target)) {
        return;
    }
    trackValues[target] = (short) value;
    for (int i = 0; i < 16; ++i) {
        // Keep release tails and held pedals in sync after note-off.
        if (usedMembers[i] && sounding[i].values[target] < 0) {
            midi.addEvent(MidiMessage::controllerEvent(i + 1, target, value), offset);
        }
    }
}

void SequenceNode::memberGate(MidiBuffer& midi, const MidiMessage& message, int offset) {
    const int member = message.getChannel();
    auto& voice = sounding[member - 1];
    const bool attack = message.isNoteOn();
    voice.pitch = attack ? message.getNoteNumber() : -1;
    if (attack && usedMembers[member - 1]) {
        return;
    }
    usedMembers[member - 1] = true;
    // Note CCs precede attack and override the track until this channel is released.
    for (int target = 1; target < 120; ++target) {
        const bool local = voice.values[target] >= 0;
        const int shared = trackValues[target];
        if (attack ? !local && shared >= 0 : local) {
            const int value = shared >= 0 ? shared : controllerDefault(target);
            midi.addEvent(MidiMessage::controllerEvent(member, target, value), offset);
        }
    }
    if (!attack) {
        voice.values.fill(-1);
    }
}

void SequenceNode::emit(MidiBuffer& midi, MidiMessage message, int offset) {
    if (VoiceModulation::matches(message)) {
        if (!acceptsUtilities) {
            return;
        }
        const int target = VoiceModulation::firstUtility + VoiceModulation::slotOf(message);
        sounding[message.getChannel() - 1].values[target] = (signed char) message.getAfterTouchValue();
    } else if (message.isController()) {
        if (message.getChannel() == channel) {
            trackControl(midi, message.getControllerNumber(), message.getControllerValue(), offset);
            return;
        }
        sounding[message.getChannel() - 1].values[message.getControllerNumber()] = (signed char) message.getControllerValue();
    } else if (message.isNoteOnOrOff()) {
        const int pitch = message.getNoteNumber() + semitones;
        if (!isPositiveAndBelow(pitch, 128)) {
            return;
        }
        message.setNoteNumber(pitch);
        if (message.getChannel() != channel) {
            memberGate(midi, message, offset);
        }
    }
    midi.addEvent(message, offset);
}

void SequenceNode::chase(MidiBuffer& midi, bool restart, const Pair& live, int offset) {
    next = 0;
    const auto state = schedule.before(clock.sample, next);
    if (offset != semitones) {
        // VST3 instruments may have no mapping for All Notes Off.
        for (int i = 0; i < 128; ++i) {
            if (i == preview || (clock.playing && state.notes[i] > 0)) {
                emit(midi, MidiMessage::noteOff(channel, i), 0);
            }
        }
        semitones = offset;
    }
    if (restart) {
        midi.addEvent(MidiMessage::controllerEvent(channel, 64, 0), 0);
        midi.addEvent(MidiMessage::allNotesOff(channel), 0);
        preview = -1;
        for (int i = 0; i < 16; ++i) {
            if (usedMembers[i]) {
                midi.addEvent(MidiMessage::controllerEvent(i + 1, 64, 0), 0);
            }
        }
        usedMembers.fill(false);
        trackValues = state.controls;
        for (const auto& axis : live) {
            if (axis.cc >= 0) {
                trackValues[axis.cc] = axis.value;
            }
        }
        for (int i = 0; i < 16; ++i) {
            if (sounding[i].pitch >= 0) {
                midi.addEvent(MidiMessage::noteOff(i + 1, sounding[i].pitch), 0);
                midi.addEvent(MidiMessage::pitchWheel(i + 1, 8192), 0);
                for (int target = 0; target < VoiceModulation::count; ++target) {
                    if (sounding[i].values[target] >= 0) {
                        midi.addEvent(voiceValue(i + 1, target, neutral(target)), 0);
                    }
                }
                sounding[i] = {};
            }
            const auto& voice = state.voices[i];
            if (clock.playing && voice.velocity) {
                for (int target = 0; target < VoiceModulation::count; ++target) {
                    if (voice.values[target] >= 0) {
                        emit(midi, voiceValue(i + 1, target, voice.values[target]), 0);
                    }
                }
                midi.addEvent(MidiMessage::pitchWheel(i + 1, voice.wheel), 0);
                emit(midi, MidiMessage::noteOn(i + 1, voice.pitch, voice.velocity), 0);
            }
        }
    }
    for (const auto& previous : lastTouch) {
        if (previous.cc >= 0 && previous.cc != live[0].cc && previous.cc != live[1].cc) {
            const int saved = state.controls[previous.cc];
            if (!clock.playing || saved < 0) {
                const int value = saved < 0 ? controllerDefault(previous.cc) : saved;
                trackControl(midi, previous.cc, value, 0);
            }
        }
    }
    if (!clock.playing) {
        return;
    }
    for (int i = 0; i < 128; ++i) {
        if (state.controls[i] >= 0 && i != live[0].cc && i != live[1].cc) {
            if (restart) {
                midi.addEvent(MidiMessage::controllerEvent(channel, i, state.controls[i]), 0);
            } else {
                trackControl(midi, i, state.controls[i], 0);
            }
        }
    }
    if (restart) {
        for (int i = 0; i < 128; ++i) {
            if (state.notes[i] > 0) {
                emit(midi, MidiMessage::noteOn(channel, i, state.notes[i]), 0);
            }
        }
    }
}

void SequenceNode::processBlock(AudioBuffer<float>&, MidiBuffer& midi) {
    midi.clear();
    const auto live = touch.load();
    const bool released = lastTouch[0].cc >= 0 && (live[0].cc != lastTouch[0].cc || live[1].cc != lastTouch[1].cc);
    const int offset = followsPitch.load() ? clock.pitchOffset : 0;
    const bool restart = clock.reset || resetNotes || offset != semitones;
    if (restart || changed || released) {
        chase(midi, restart, live, offset);
        changed = resetNotes = false;
    }
    for (size_t i = 0; i < live.size(); ++i) {
        const auto axis = live[i];
        if (axis.cc >= 0 && (restart || axis.cc != lastTouch[i].cc || axis.value != lastTouch[i].value)) {
            trackControl(midi, axis.cc, axis.value, 0);
        }
    }
    lastTouch = live;
    const int key = audition.load();
    if (preview != key) {
        if (preview >= 0) {
            emit(midi, MidiMessage::noteOff(channel, preview), 0);
        }
        if (key >= 0) {
            emit(midi, MidiMessage::noteOn(channel, key, (uint8) 96), 0);
        }
        preview = key;
    }
    const auto& events = schedule.events;
    while (clock.playing && next < events.size() && events[next].at < clock.sample + clock.frames) {
        const auto& event = events[next++];
        if (event.expressive || !event.message.isController() || (event.message.getControllerNumber() != live[0].cc
                && event.message.getControllerNumber() != live[1].cc)) {
            emit(midi, event.message, (int) (event.at - clock.sample));
        }
    }
}

}
