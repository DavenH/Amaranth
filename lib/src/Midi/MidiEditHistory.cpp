#include "Midi/MidiEditHistory.h"

namespace Amaranth {

namespace {

bool equal(const PresetMidiNote& a, const PresetMidiNote& b) {
    return a.pitch == b.pitch && a.velocity == b.velocity
            && a.startSeconds == b.startSeconds && a.durationSeconds == b.durationSeconds;
}

bool equal(const PresetMidiControl& a, const PresetMidiControl& b) {
    return a.controller == b.controller && a.value == b.value && a.timeSeconds == b.timeSeconds
            && a.curve == b.curve && a.skew == b.skew && a.bend == b.bend;
}

template<class Event>
struct Change {
    size_t start {};
    std::vector<Event> before;
    std::vector<Event> after;

    Change(const std::vector<Event>& previous, const std::vector<Event>& next) {
        while (start < previous.size() && start < next.size()
                && equal(previous[start], next[start])) {
            ++start;
        }
        size_t tail = 0;
        while (tail < previous.size() - start && tail < next.size() - start
                && equal(previous[previous.size() - tail - 1], next[next.size() - tail - 1])) {
            ++tail;
        }
        before.assign(previous.begin() + start, previous.end() - tail);
        after.assign(next.begin() + start, next.end() - tail);
    }

    void apply(std::vector<Event>& events, bool forward) const {
        const auto& removed = forward ? before : after;
        const auto& inserted = forward ? after : before;
        events.erase(events.begin() + start, events.begin() + start + removed.size());
        events.insert(events.begin() + start, inserted.begin(), inserted.end());
    }
};

}

struct MidiEditHistory::Edit final : juce::UndoableAction {
    MidiEditHistory& history;
    Change<PresetMidiNote> notes;
    Change<PresetMidiControl> controls;
    double oldDuration, newDuration, oldTempo, newTempo;

    Edit(MidiEditHistory& owner, const PresetMidiSequence& before, const PresetMidiSequence& after) :
            history(owner)
        ,   notes(before.notes, after.notes)
        ,   controls(before.controls, after.controls)
        ,   oldDuration(before.durationSeconds)
        ,   newDuration(after.durationSeconds)
        ,   oldTempo(before.tempoBpm)
        ,   newTempo(after.tempoBpm) {}

    bool changed() const {
        return !notes.before.empty() || !notes.after.empty()
                || !controls.before.empty() || !controls.after.empty()
                || oldDuration != newDuration || oldTempo != newTempo;
    }

    bool apply(bool forward) {
        if (auto* sequence = history.target) {
            notes.apply(sequence->notes, forward);
            controls.apply(sequence->controls, forward);
            sequence->durationSeconds = forward ? newDuration : oldDuration;
            sequence->tempoBpm = forward ? newTempo : oldTempo;
        }
        return true;
    }

    bool perform() override { return apply(true); }
    bool undo() override { return apply(false); }
    int getSizeInUnits() override {
        return 1 + (int) (notes.before.size() + notes.after.size()
                + controls.before.size() + controls.after.size());
    }
};


MidiEditHistory::MidiEditHistory(const PresetMidiSequence& initial) : committed(initial) {}

bool MidiEditHistory::commit(const PresetMidiSequence& next) {
    auto action = std::make_unique<Edit>(*this, committed, next);
    if (!action->changed()) {
        return false;
    }
    manager.beginNewTransaction();
    manager.perform(action.release());
    committed = next;
    return true;
}

bool MidiEditHistory::restore(PresetMidiSequence& sequence, bool redo) {
    target = &sequence;
    const bool restored = redo ? manager.redo() : manager.undo();
    target = nullptr;
    if (restored) {
        committed = sequence;
    }
    return restored;
}

}
