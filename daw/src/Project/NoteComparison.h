#pragma once

#include "Project/Project.h"

namespace Daw {

struct NoteComparison {
    enum class Side { Current, Shared, Incoming };
    struct Mark {
        double beat;
        double duration;
        int pitch;
        int velocity;
        Side side;
        juce::String id;
        bool velocityChanged = false;
        int otherPitch = -1;
        Amaranth::NoteExpression expression;
        bool pitchCurveChanged = false;
    };
    struct Passage {
        int firstBar;
        int lastBar;
        std::vector<Mark> marks;
        juce::Range<int> changedBars;
    };

    struct Summary {
        juce::String field, event;
        juce::var before, after;
        int count = 0;
    };

    static Summary summarize(const juce::var& before, const juce::var& after);
    static constexpr size_t maximumMarks = 64;
    static std::vector<NoteComparison> compare(const juce::var& current, const juce::var& incoming);

    static NoteComparison comparePattern(const juce::var& track, const juce::var& clip, const juce::var& incoming,
            const juce::var& placements, bool copy);
    bool hasClip(bool before) const { return !(before ? currentClips : incomingClips).empty(); }
    double patternBeat(double projectBeat, bool before) const;

    juce::String track;
    juce::String pattern;
    juce::StringArray placements;
    int bars = 0;
    int added = 0;
    int removed = 0;
    int modified = 0;
    std::vector<Passage> passages;

private:
    void compareNotes(const juce::var& before, const juce::var& after);
    struct Placement {
        double start, length, offset;
    };
    std::vector<Placement> currentClips, incomingClips;
};

}
