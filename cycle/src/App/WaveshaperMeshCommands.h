#pragma once

#include "MeshChooserSaveFacts.h"
#include "WaveshaperMeshChooserSession.h"

class SingletonRepo;

// Durable Waveshaper Copy/Save and in-place Paste/Double. Mature mesh/file
// owners retain all serialization, clipboard and twin behavior.
class WaveshaperMeshCommands final {
public:
    using Token = WaveshaperMeshChooserSession::Token;
    using Target = WaveshaperMeshChooserSession::Target;
    using Result = WaveshaperMeshChooserSession::Result;
    using Callbacks = WaveshaperMeshChooserSession::Callbacks;
    using SaveFacts = MeshChooserSaveFacts;
    using SaveResult = MeshPresetSaveFile::Outcome;

    WaveshaperMeshCommands(SingletonRepo& repo, WaveshaperMeshChooserSession& chooser);

    bool canPaste(Token token) const;
    bool canPaste(const Target& target) const;
    // Copy and successful Save retain the active token and borrowed preview.
    bool copy(Token token);
    SaveFacts saveFacts(Token token, const juce::String& folder, const juce::String& name) const;
    SaveResult save(Token token, const juce::String& folder, const juce::String& name);
    Result paste(Token token, const Callbacks& callbacks = {});
    Result doubleMesh(Token token, const Callbacks& callbacks = {});

private:
    SingletonRepo& repo;
    WaveshaperMeshChooserSession& chooser;
};
