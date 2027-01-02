#pragma once

#include <map>
#include <set>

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
bool isDefaultMixValue(const juce::Identifier& key, const juce::var& value);
bool isScoreProperty(const juce::Identifier& key);
juce::var describe(Tree node);
Tree newProject();
Tree instrumentSlot(Tree track);
Tree pluginSlot(Tree track, const juce::String& id);
Tree pluginTrack(Tree slot, Tree preferred = {});
Tree find(Tree parent, const juce::String& id);
double endBeat(Tree project);
int laneOf(Tree clip);
inline juce::String clipLabel(const Tree& clip) { return clip.getProperty("parameterLabel", clip["name"]).toString(); }

// Track automation shares the editor's value range but never enters MIDI.
inline constexpr int trackVolume = 128;
inline constexpr int trackPan = 129;
inline bool isMixLane(int lane) { return lane == trackVolume || lane == trackPan; }

inline bool isParameterLane(int lane) { return lane > trackPan; }
int parameterLane(Tree track, const juce::String& slot, const juce::String& parameter);

inline constexpr int pitchOffsetLimit = 12;
inline constexpr int effectSlotCount = 5;
std::vector<Tree> effectSlots(Tree track);
void reorderEffects(juce::Span<Tree> slots, int source, int target);
int controllerDefault(int controller);
juce::String controllerName(int controller);
Tree automationClip(int controller, double start, double length);
juce::var identifyEvents(const juce::var& events);
void separateControllers(Tree clip, juce::UndoManager* undo);
Phrase phrase(Tree clip, double tempo);
Amaranth::NoteExpression readExpression(const juce::var& data);
juce::var writeExpression(const Amaranth::NoteExpression& shape);
Amaranth::ControlBend readBend(const juce::var& value);
juce::var writeBend(const Amaranth::ControlBend& bend);
juce::var controlEvent(const Amaranth::PresetMidiControl& point, double beat);
juce::var events(const Phrase& sequence);
juce::Result validate(Tree project);

// Observe the actual mutations, including linked patterns and undo/redo.
// Lives only for the duration of one command on the message thread.
class ProjectChanges final : private Tree::Listener {
public:
    struct Track {
        Tree node;
        bool sequence = false;
        bool mixAutomation = false;
        std::set<int> parameters;
        bool mix = false;
        bool samples = false;
        bool controllersOnly = true;
    };

    explicit ProjectChanges(Tree root);
    ~ProjectChanges() override;
    juce::Result validate() const;

    std::map<juce::String, Track> tracks;
    std::vector<Tree> removedTracks;
    std::vector<Tree> removedSlots;
    bool tempo = false;
    bool pitch = false;
    bool solo = false;

private:
    void valueTreePropertyChanged(Tree& node, const juce::Identifier& key) override;
    void valueTreeChildAdded(Tree& parent, Tree& child) override;
    void valueTreeChildRemoved(Tree& parent, Tree& child, int) override;
    void childChanged(Tree parent, Tree child);
    void changedClip(Tree track, Tree clip);

    Tree project;
    bool structural = false;
    std::vector<Tree> events;

    JUCE_DECLARE_NON_COPYABLE(ProjectChanges)
};

class ProjectSnapshot {
public:
    ProjectSnapshot(Tree project, const juce::String& selection, bool managed = false);
    juce::Result write(const juce::File& file) const;
    const juce::String& json() const { return manifest; }
    const auto& pluginStates() const { return states; }

    using LoadState = std::function<juce::Result(Tree, const juce::String&)>;
    static juce::Result restore(const juce::var& document, Tree& project, const LoadState& loadState);
    static constexpr int manifestLimit = 64000000;
    static constexpr int stateLimit = 256000000;

private:
    juce::String manifest;
    std::map<juce::String, juce::MemoryBlock> states;
};

juce::Result saveProject(Tree project, const juce::File& file, const juce::String& selection);
juce::Result readProject(const juce::File& file, Tree& project);

}
