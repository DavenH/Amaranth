#pragma once

#include "GuideMeshChooserSession.h"
#include "MeshChooserSaveFacts.h"

class SingletonRepo;

// Guide-only mesh edits. Clipboard, XML and twin topology remain mature owners;
// these commands retain the original selected Single/local/global distinctions.
class GuideMeshCommands final {
public:
    using Token = GuideMeshChooserSession::Token;
    using Target = GuideMeshChooserSession::Target;
    using Result = GuideMeshChooserSession::Result;
    using Before = GuideMeshChooserSession::Before;
    using Prepared = GuideMeshChooserSession::Prepared;
    using Finished = GuideMeshChooserSession::Finished;
    using SaveFacts = MeshChooserSaveFacts;
    using SaveResult = MeshPresetSaveFile::Outcome;

    GuideMeshCommands(SingletonRepo& repo, GuideMeshChooserSession& chooser);

    bool canPaste(Token token) const;
    bool canPaste(const Target& target) const;
    bool copy(Token token);
    SaveFacts saveFacts(Token token, const juce::String& folder, const juce::String& name) const;
    SaveResult save(Token token, const juce::String& folder, const juce::String& name);
    Result paste(Token token, const Before& before = {}, const Prepared& prepared = {}, const Finished& finished = {});
    Result doubleMesh(Token token, const Before& before = {}, const Prepared& prepared = {}, const Finished& finished = {});

private:
    SingletonRepo& repo;
    GuideMeshChooserSession& chooser;
};
