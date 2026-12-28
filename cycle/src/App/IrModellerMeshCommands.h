#pragma once

#include "IrModellerMeshChooserSession.h"
#include "MeshChooserSaveFacts.h"

class SingletonRepo;

// Durable IR Copy/Save and the existing one-mesh Paste/padded twin operations.
class IrModellerMeshCommands final {
public:
    using Token = IrModellerMeshChooserSession::Token;
    using Target = IrModellerMeshChooserSession::Target;
    using Result = IrModellerMeshChooserSession::Result;
    using Callbacks = IrModellerMeshChooserSession::Callbacks;
    using SaveFacts = MeshChooserSaveFacts;
    using SaveResult = MeshPresetSaveFile::Outcome;

    IrModellerMeshCommands(SingletonRepo& repo, IrModellerMeshChooserSession& chooser);

    bool canPaste(Token token) const;
    bool canPaste(const Target& target) const;
    bool copy(Token token);
    SaveFacts saveFacts(Token token, const juce::String& folder, const juce::String& name) const;
    SaveResult save(Token token, const juce::String& folder, const juce::String& name);
    Result paste(Token token, const Callbacks& callbacks = {});
    Result doubleMesh(Token token, const Callbacks& callbacks = {});

private:
    SingletonRepo& repo;
    IrModellerMeshChooserSession& chooser;
};
