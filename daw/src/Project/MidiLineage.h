#pragma once

#include "Project/Project.h"

namespace Daw {

struct MidiLineage {
    juce::String ancestor;
    juce::Array<juce::var> accepted;

    static MidiLineage trace(const juce::var& revisions, const juce::String& destination,
            const juce::String& source, Tree clip);
};

}
