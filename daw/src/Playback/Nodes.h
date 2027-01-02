#pragma once

#include "Hosting/VoiceTargets.h"
#include "Midi/PatternPlaybackSchedule.h"
#include "Midi/VoiceModulation.h"
#include "Project/AutomationLane.h"

namespace Amaranth {
class StftInput;
}

namespace Daw {

struct Timeline;

class InternalNode : public juce::AudioProcessor {
public:
    explicit InternalNode(const BusesProperties& buses) : AudioProcessor(buses) {}
    const juce::String getName() const override { return "Channel"; }
    void prepareToPlay(double, int) override {}
    void releaseResources() override {}
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    juce::AudioProcessorEditor* createEditor() override { return nullptr; }
    bool hasEditor() const override { return false; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override {}
    void setStateInformation(const void*, int) override {}
};

// Plugin notifications can arrive on the audio thread. Count committed gestures,
// not the stream of parameter values produced by playback automation.
class ChannelRevision final : public juce::AudioProcessorListener {
public:
    void audioProcessorParameterChanged(juce::AudioProcessor*, int, float) override {}
    void audioProcessorParameterChangeGestureEnd(juce::AudioProcessor*, int) override;
    void audioProcessorChanged(juce::AudioProcessor*, const ChangeDetails&) override;

    void advance();
    std::atomic<juce::uint64> value { 0 };
    std::atomic<bool>* parameterInfoChanged = nullptr;
    std::atomic<bool>* latencyChanged = nullptr;
    std::atomic<juce::uint64>* downstream = nullptr;
};

class Level final : public InternalNode {
public:
    explicit Level(const Timeline* timeline = nullptr, bool detector = false);
    std::shared_ptr<Amaranth::StftInput> spectrum;
    ChannelRevision revision;
    void set(Tree track, bool silenced);
    void setMix(float gainDb, float pan);
    void scheduleMix(Tree track, juce::SpinLock& lock);
    void monitorMix(int controller, int value, int second, int otherValue);
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    std::atomic<float> peak[2] {};

private:
    struct Mix {
        AutomationLane volume, pan;
    };
    struct Touch {
        int volume = -1;
        int pan = -1;
    };
    static_assert(std::atomic<Touch>::is_always_lock_free);
    void applyMix(juce::AudioBuffer<float>& buffer, Touch live) const;

    Mix mix;
    std::atomic<Touch> touch { Touch {} };
    const Timeline* clock;
    bool muted = false;
    std::atomic<bool> soloMuted { false };
    std::atomic<float> scale[2] {};
};

struct Timeline {
    juce::int64 sample {};
    int frames {};
    bool playing {};
    bool reset {};
    juce::uint64 outputPass {};
    int pitchOffset = 0;
};

class SequenceNode final : public InternalNode {
public:
    struct Event {
        juce::int64 at;
        juce::MidiMessage message;
        bool expressive = false;
    };

    SequenceNode(const Timeline& clock, int midiChannel);

    // Prepared on the message thread. The audio callback only sees Schedule.
    struct ClipEvents {
        bool matches(Tree clip, double bpm) const;

        juce::var notes;
        juce::var controls;
        double offset;
        double length;
        double tempo;
        int swing;
        int humanize;
        int timingSeed;
        std::vector<Amaranth::PatternPlaybackEvent> events;
        std::vector<Amaranth::PresetMidiNote> expressive;
        // Event ID to scheduled MIDI channel. A track-channel entry means the bend fell back.
        std::map<juce::String, int> expressionChannels;
    };
    using ClipCache = std::map<juce::String, ClipEvents>;
    static std::vector<Event> prepare(Tree track, double tempo, double rate, ClipCache* cache = nullptr,
            bool utilities = true, const ExpressionChannels& channels = {});
    ClipCache clips;
    bool acceptsUtilities = false;
    ExpressionChannels expressionChannels;

    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return true; }

    struct Voice {
        Voice() { values.fill(-1); }
        std::array<signed char, Amaranth::VoiceModulation::count> values;
        int pitch = -1;
        int wheel = 8192;
        juce::uint8 velocity = 0;
    };

    struct State {
        State() { controls.fill(-1); }
        void apply(const juce::MidiMessage& message, bool expressive = false);
        std::array<Voice, 16> voices {};
        std::array<juce::uint8, 128> notes {};
        std::array<short, 128> controls {};
    };

    struct Schedule {
        explicit Schedule(std::vector<Event> prepared = {});
        State before(juce::int64 sample, size_t& index) const;
        std::vector<Event> events;
    private:
        static constexpr size_t interval = 256;
        std::vector<State> checkpoints;
    };

    void replace(Schedule& prepared, bool controllersOnly);
    void monitor(int controller, int value, int second = -1, int otherValue = -1);

    std::atomic<bool> followsPitch { true };
    std::atomic<int> audition { -1 };

private:
    struct Touch {
        short cc = -1;
        short value = -1;
    };
    using Pair = std::array<Touch, 2>;
    static_assert(std::atomic<Pair>::is_always_lock_free);

    void emit(juce::MidiBuffer& midi, juce::MidiMessage message, int offset);
    void trackControl(juce::MidiBuffer& midi, int target, int value, int offset);
    void memberGate(juce::MidiBuffer& midi, const juce::MidiMessage& message, int offset);
    void chase(juce::MidiBuffer& midi, bool restart, const Pair& live, int offset);
    Schedule schedule;
    bool changed = true;
    bool resetNotes = true;
    std::atomic<Pair> touch { Pair {} };
    Pair lastTouch {};
    const Timeline& clock;
    const int channel;
    size_t next = 0;
    std::array<Voice, 16> sounding {};
    std::array<short, 128> trackValues;
    std::array<bool, 16> usedMembers {};
    int preview = -1;
    int semitones = 0;
};

}
