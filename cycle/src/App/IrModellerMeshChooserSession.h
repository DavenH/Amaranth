#pragma once

#include <functional>
#include <memory>

#include "MeshPreviewLease.h"

class SingletonRepo;

// IR source phases over the shared borrowed-preview and storage lease. The
// caller retains its catalog until synchronous preview retirement completes.
class IrModellerMeshChooserSession final {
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
        // Both owner bindings and their initial resource request completed.
        // This does not certify authored raw readiness or audio settlement.
        bool bindingPrepared {};
        bool sourceIrRequested {};
        bool originalMarkEdited {};
        explicit operator bool() const { return accepted; }
    };

    struct MutationFacts {
        bool retainVertices {};
        bool originalMarkEdited {};
    };

    using Before = std::function<bool(const Target&, const Mesh&, bool retainVertices)>;
    using Observer = std::function<void(const Result&, const Mesh&)>;

    // Per-command copies survive foreign callouts. Selection preserves its
    // original source phase; Prepared carries the queued SourceIr intent.
    struct Callbacks {
        Before before;
        Observer written;
        Observer selection;
        Observer prepared;
        Finished finished;
    };

    static constexpr int revertDelayMs = MeshPreviewLease::revertDelayMs;

    explicit IrModellerMeshChooserSession(SingletonRepo& repo);
    ~IrModellerMeshChooserSession();
    IrModellerMeshChooserSession(const IrModellerMeshChooserSession&) = delete;
    IrModellerMeshChooserSession& operator=(const IrModellerMeshChooserSession&) = delete;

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
