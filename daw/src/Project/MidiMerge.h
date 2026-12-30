#pragma once

#include "Project/Project.h"

namespace Daw {

// A proposal is local to one pattern. Placement and transport remain outside the merge.
struct MidiMerge {
    juce::Array<juce::var> notes, conflicts, accepted;
    int unresolved = 0;

    static MidiMerge prepare(const juce::var& base, const juce::var& current,
            const juce::var& incoming, const juce::var& selection, const juce::Array<juce::var>& prior = {});
};

}
