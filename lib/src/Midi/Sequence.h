#pragma once

#include <JuceHeader.h>

#include <vector>

#include "Automation/ControlBend.h"
#include "Midi/NoteExpression.h"

namespace Amaranth {

struct PresetMidiNote {
    int pitch { 60 };
    int velocity { 100 };
    double startSeconds {};
    double durationSeconds { 0.5 };
    juce::String eventId;
    NoteExpression expression;
};

struct PresetMidiControl {
    int controller { 1 };
    int value {};
    double timeSeconds {};
    ControlBend bend;
    juce::String eventId;
};

struct PresetMidiSequence {
    static constexpr size_t maximumPlaybackEvents = 2048;
    static constexpr size_t maximumControls = 512;
    static constexpr double maximumDurationSeconds = 120.0;
    static constexpr double defaultTempoBpm = 120.0;
    static constexpr double minimumTempoBpm = 20.0;
    static constexpr double maximumTempoBpm = 300.0;

    double durationSeconds { 4.0 };
    std::vector<PresetMidiNote> notes;
    std::vector<PresetMidiControl> controls;

    double tempoBpm { defaultTempoBpm };

    static constexpr bool isValidTempo(double bpm) {
        return bpm >= minimumTempoBpm && bpm <= maximumTempoBpm;
    }

    static constexpr bool fitsEventBudget(size_t noteCount, size_t controlCount) {
        return controlCount <= maximumControls
                && noteCount <= (maximumPlaybackEvents - controlCount) / 2;
    }

    bool canAddNote() const { return fitsEventBudget(notes.size() + 1, controls.size()); }
    bool canAddControl() const { return fitsEventBudget(notes.size(), controls.size() + 1); }
    bool empty() const { return notes.empty() && controls.empty(); }
};
}
