#pragma once

#include "Project/Project.h"

namespace Daw {

// Immutable objects. Only the history index publishes a completed snapshot.
class RevisionStore {
public:
    explicit RevisionStore(const juce::File& directory);

    juce::Result capture(Tree project, const juce::String& selection, juce::String& snapshot);
    juce::Result manifest(const juce::String& snapshot, juce::var& document) const;
    juce::Result read(const juce::String& snapshot, Tree& project) const;

private:
    juce::Result store(const void* data, size_t size, juce::String& digest) const;
    juce::Result load(const juce::String& digest, int limit, juce::MemoryBlock& data) const;
    juce::Result collect(Tree project, ProjectSnapshot::Recordings& paths);
    juce::Result resolve(juce::var& document) const;

    struct ProtectedAudio {
        juce::String name;
        juce::Time modified;
        juce::int64 bytes;
    };

    std::map<juce::Uuid, ProtectedAudio> protectedAudio;
    juce::File objects;
    juce::File media;
};

}
