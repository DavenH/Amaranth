#pragma once

#include "Playback/Engine.h"

namespace Daw {

struct Changes {
    bool topology = false;
    bool sequence = false;
    bool controllersOnly = true;
    juce::String track;
    juce::String id;
};

juce::Result edit(Tree project, const juce::var& command, juce::UndoManager& undo,
        Catalog& catalog, Changes& changes);
juce::String action(const juce::var& command);
Tree locate(Tree project, const juce::String& id);

}
