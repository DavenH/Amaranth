#pragma once

#include "Playback/Engine.h"

namespace Daw {

struct EditResult {
    bool topology = false;
    juce::String id;
};

juce::Result edit(Tree project, const juce::var& command, juce::UndoManager& undo,
        Catalog& catalog, EditResult& changes);
juce::String action(const juce::var& command);
Tree locate(Tree project, const juce::String& id);

}
