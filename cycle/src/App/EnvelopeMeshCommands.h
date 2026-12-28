#pragma once

#include "EnvelopeMeshChooserSession.h"
#include "MeshChooserSaveFacts.h"

class SingletonRepo;

// Selected Envelope commands reuse the typed clipboard/codec and captured
// replacement owner. They add no chooser history row or cross-group paste.
class EnvelopeMeshCommands final {
public:
    using Token = EnvelopeMeshChooserSession::Token;
    using Target = EnvelopeMeshChooserSession::Target;
    using Result = EnvelopeMeshChooserSession::Result;
    using Before = EnvelopeMeshChooserSession::Before;
    using Prepared = EnvelopeMeshChooserSession::Prepared;
    using Finished = EnvelopeMeshChooserSession::Finished;
    using SaveFacts = MeshChooserSaveFacts;
    using SaveResult = MeshPresetSaveFile::Outcome;

    EnvelopeMeshCommands(SingletonRepo& repo, EnvelopeMeshChooserSession& chooser);

    static juce::String defaultFolder(int group);
    bool canPaste(Token token) const;
    bool canPaste(const Target& target) const;
    bool copy(Token token);
    SaveFacts saveFacts(Token token, const juce::String& folder, const juce::String& name) const;
    SaveResult save(Token token, const juce::String& folder, const juce::String& name);
    Result paste(Token token, const Before& before = {}, const Prepared& prepared = {}, const Finished& finished = {});

private:
    SingletonRepo& repo;
    EnvelopeMeshChooserSession& chooser;
};
