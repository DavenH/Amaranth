#pragma once

#include <functional>
#include <memory>

#include "MeshPreviewLease.h"

class SingletonRepo;

// Waveshaper-only source phases over the shared chooser lease. The caller owns
// its catalog until every borrowed preview has retired synchronously.
class WaveshaperMeshChooserSession final {
public:
    using Token = MeshPreviewLease::Token;
    using Target = MeshPreviewLease::Target;
    using RevertTicket = MeshPreviewLease::RevertTicket;
    using OwnedMesh = MeshPreviewLease::OwnedMesh;
    using Mutation = MeshPreviewLease::Mutation;
    using Finished = MeshPreviewLease::Finished;

    struct Result {
        bool accepted {};
        Target currentTarget;
        bool retainVertices {};
        bool bindingPrepared {};
        bool canonicalRefresh {};
        bool originalMarkEdited {};
        explicit operator bool() const { return accepted; }
    };

    struct MutationFacts {
        bool retainVertices {};
        bool originalMarkEdited {};
    };

    // Called before storage changes, under audio exclusion and outside the
    // model gate, with the old durable mesh even for replacement. False rejects
    // the write; retained vertices survive Double.
    using Before = std::function<bool(const Target&, const Mesh&, bool retainVertices)>;
    using Observer = std::function<void(const Result&, const Mesh&)>;

    // Copied per command before any foreign callout; never stored by the owner.
    // Written: storage/stamp accepted, before source/selection completion.
    // Selection: Paste before conditional raw; replacement after raw Content.
    // Prepared: after the original shared postUpdate source/global decisions.
    struct Callbacks {
        Before before;
        Observer written;
        Observer selection;
        Observer prepared;
        Finished finished;
    };

    static constexpr int revertDelayMs = MeshPreviewLease::revertDelayMs;

    explicit WaveshaperMeshChooserSession(SingletonRepo& repo);
    ~WaveshaperMeshChooserSession();
    WaveshaperMeshChooserSession(const WaveshaperMeshChooserSession&) = delete;
    WaveshaperMeshChooserSession& operator=(const WaveshaperMeshChooserSession&) = delete;

    static bool canOpen(SingletonRepo& repo, const Target& target);
    bool canOpen(const Target& target) const;
    Token open(const Target& target);
    bool valid(Token token) const;
    Target target(Token token) const;
    bool preview(Token token, Mesh* borrowedMesh);
    RevertTicket leave(Token token);
    bool revert(RevertTicket ticket);
    bool cancel(Token token);
    Result replace(Token token, OwnedMesh mesh, const Callbacks& callbacks = {});
    Result mutatePrepared(Token token, const Mutation& mutation, MutationFacts facts,
                          const Callbacks& callbacks = {});

private:
    struct State;
    std::shared_ptr<State> state;
};
