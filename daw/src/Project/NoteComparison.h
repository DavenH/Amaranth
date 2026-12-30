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
    };
    struct Passage {
        int firstBar;
        int lastBar;
        std::vector<Mark> marks;
        juce::Range<int> changedBars;
    };

    static constexpr size_t maximumMarks = 64;
    static std::vector<NoteComparison> compare(const juce::var& current, const juce::var& incoming);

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
    struct Placement {
        double start, length, offset;
    };
    std::vector<Placement> currentClips, incomingClips;
};

}
