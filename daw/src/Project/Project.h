#pragma once

#include <JuceHeader.h>

#include "Midi/Sequence.h"

namespace Daw {

using Tree = juce::ValueTree;
using Phrase = Amaranth::PresetMidiSequence;

inline constexpr auto projectExtension = ".amr";
inline constexpr auto legacyExtension = ".amaranthdaw";

inline bool isProjectFile(const juce::File& file) {
    return file.hasFileExtension(projectExtension) || file.hasFileExtension(legacyExtension);
}

juce::var object(std::initializer_list<std::pair<juce::Identifier, juce::var>> fields);
juce::var describe(Tree node);
Tree newProject();
Tree find(Tree parent, const juce::String& id);
double endBeat(Tree project);
int laneOf(Tree clip);
int controllerDefault(int controller);
juce::String controllerName(int controller);
Tree automationClip(int controller, double start, double length);
void separateControllers(Tree clip, juce::UndoManager* undo);
Phrase phrase(Tree clip, double tempo);
juce::var events(const Phrase& sequence);
juce::Result validate(Tree project);
juce::Result saveProject(Tree project, const juce::File& file, const juce::String& selection);
juce::Result readProject(const juce::File& file, Tree& project);

}
