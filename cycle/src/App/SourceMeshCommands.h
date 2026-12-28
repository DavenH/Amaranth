#pragma once

#include <functional>

#include "MeshChooserSaveFacts.h"
#include "SourceMeshChooserSession.h"

class SingletonRepo;

// Source-only mesh actions. Catalog ownership and preview session admission stay
// with the chooser; clipboard/serialization/topology algorithms stay mature.
class SourceMeshCommands final {
public:
    using Token = SourceMeshChooserSession::Token;
    using Target = SourceMeshChooserSession::Target;

    struct Result {
        bool accepted {};
        Target currentTarget;
        bool canonicalRefresh {};
        explicit operator bool() const { return accepted; }
    };

    using SaveFacts = MeshChooserSaveFacts;
    using SaveResult = MeshPresetSaveFile::Outcome;

    // Before runs under audio exclusion, outside the model gate, while old
    // scalar/vertex targets exist. Prepared runs after the one mutation/stamp,
    // outside that gate and before effective publication. Neither is retained.
    using Before = std::function<void(const Target&, const Mesh&)>;
    using Prepared = std::function<void(const Result&, const Mesh&)>;
    // Balance a toolkit gate entered by Before on every later exit, before
    // Paste's original enablement and Time voice work. Callbacks do not throw.
    using Finished = std::function<void()>;

    SourceMeshCommands(SingletonRepo& repo, SourceMeshChooserSession& chooser);

    bool canPaste(Token token) const;
    bool canPaste(const Target& target) const;
    bool copy(Token token);
    SaveFacts saveFacts(Token token, const juce::String& folder, const juce::String& name) const;
    SaveResult save(Token token, const juce::String& folder, const juce::String& name);
    Result paste(Token token, const Before& before = {}, const Prepared& prepared = {}, const Finished& finished = {});
    Result doubleMesh(Token token, const Before& before = {}, const Prepared& prepared = {}, const Finished& finished = {});

private:
    SingletonRepo& repo;
    SourceMeshChooserSession& chooser;
};
