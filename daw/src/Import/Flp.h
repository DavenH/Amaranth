#pragma once

#include "Hosting/VoiceTargets.h"
#include "Project/Project.h"

namespace Daw {
class Catalog;

namespace Flp {

struct Channel {
    juce::String name, generator, sample;
    int root = 60;
    int kind = -1;
    int insert = 0;
    bool enabled = true;
    juce::MemoryBlock state, sytrusWrapper, directWave;
    int pitchRange = 2;
    int pitchVoices = 0;
};

using MixerSlot = std::pair<int, int>; // Insert and effect slot.

struct Effect {
    int insert;
    int slot;
    juce::String name;
};

struct Event {
    juce::int64 tick;
    juce::int64 length;
    int key;
    int value;
    int colour = 0;
    bool slide = false;
    Amaranth::NoteCurve pitch;
};

using Lane = std::pair<int, int>; // Rack channel, then controller (-1 for notes).

struct Pattern {
    juce::String name;
    std::map<Lane, std::vector<Event>> lanes;
};

struct Placement {
    int pattern;
    juce::int64 start;
    juce::int64 length;
    juce::int64 offset;
};

struct Song {
    juce::MemoryBlock versionText;
    bool unicode = false;
    int ppq = 0;
    int selected = 0;
    double tempo = 0;
    std::map<int, Channel> rack;
    std::map<int, Pattern> patterns;
    std::vector<Placement> playlist;
    std::vector<Effect> effects;
    std::set<MixerSlot> bypassed;
    std::map<MixerSlot, std::set<MixerSlot>> duckSources;
    juce::StringArray warnings;
};

ExpressionChannels sytrusChannels(juce::Span<const juce::uint8> project);
void resolveSlides(Song& song);
juce::MemoryBlock sytrusProject(const Song& song, const Channel& channel);
Song read(const juce::File& file);
juce::String replacement(const juce::String& name);
juce::MemoryBlock unwrapPlugin(const juce::MemoryBlock& wrapper, juce::String& name);
juce::MemoryBlock vst3State(const juce::MemoryBlock& component);
juce::var prepareSamples(Song& song, const std::map<int, Tree>& tracks, const juce::File& projectFolder,
        const juce::File& sampleFolder);
void installPlugins(Song& song, Catalog& catalog, const std::map<int, Tree>& tracks, Tree project);
juce::var importProject(const juce::File& file, Catalog& catalog, Tree& project,
        const juce::File& sampleFolder = {});

}
}
