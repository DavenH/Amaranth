#pragma once

#include "Project/AudioAsset.h"

namespace Daw {

// Immutable objects. Only the history index publishes a completed snapshot.
class RevisionStore {
public:
    struct Capture {
        Capture(Tree project, const juce::String& selection);

        struct Recording {
            juce::Uuid id;
            AudioAsset::Source source;
        };

        ProjectSnapshot score;
        std::map<juce::String, Recording> recordings;
        juce::String projectId;
        juce::String name;
        juce::String variation;
        juce::String error;
    };

    explicit RevisionStore(const juce::File& directory, bool automatic = false);
    juce::Result write(const Capture&, juce::String& snapshot, juce::StringArray& objects);
    juce::int64 objectBytes(const juce::String& digest) const;
    void pruneAutomatic(const std::set<juce::String>& retained) const;

    juce::Result capture(Tree project, const juce::String& selection, juce::String& snapshot);
    juce::Result manifest(const juce::String& snapshot, juce::var& document) const;
    juce::Result copySnapshot(const juce::String& snapshot, const juce::String& projectId,
            const RevisionStore& destination) const;
    juce::Result read(const juce::String& snapshot, Tree& project) const;

private:
    juce::Result store(const void* data, size_t size, juce::String& digest) const;
    juce::Result load(const juce::String& digest, int limit, juce::MemoryBlock& data) const;
    juce::Result collect(const Capture&, juce::String& manifest);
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
