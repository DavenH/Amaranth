#pragma once

#include <functional>
#include <memory>

#include "MeshPreviewLease.h"

class SingletonRepo;

// Guide-specific admission, selected FX preparation and owning replacement.
// The caller retains its catalog until every borrowed preview is retired.
class GuideMeshChooserSession final {
public:
    using Token = MeshPreviewLease::Token;
    using Target = MeshPreviewLease::Target;
    using RevertTicket = MeshPreviewLease::RevertTicket;
    using OwnedMesh = MeshPreviewLease::OwnedMesh;

    struct Result {
        bool accepted {};
        Target currentTarget;
        bool canonicalRefresh {};
        explicit operator bool() const { return accepted; }
    };

    // Before is synchronous/nonthrowing under audio exclusion, while old vertex
    // targets exist. Return false if input retirement also retired the caller.
    using Before = MeshPreviewLease::Before;
    // Owns the new slot facts after the selected Single table is ready and before
    // raw observers. No caller may retain the borrowed mesh reference.
    using Prepared = std::function<void(const Result&, const Mesh&)>;
    // Balance a toolkit gate before raw publication, on every later exit.
    using Finished = MeshPreviewLease::Finished;
    using Mutation = MeshPreviewLease::Mutation;
    using PreparedMutation = MeshPreviewLease::PreparedReplacement;

    static constexpr int revertDelayMs = MeshPreviewLease::revertDelayMs;

    explicit GuideMeshChooserSession(SingletonRepo& repo);
    ~GuideMeshChooserSession();
    GuideMeshChooserSession(const GuideMeshChooserSession&) = delete;
    GuideMeshChooserSession& operator=(const GuideMeshChooserSession&) = delete;

    bool canOpen(const Target& target) const;
    static bool canOpen(SingletonRepo& repo, const Target& target);
    Token open(const Target& target);
    bool valid(Token token) const;
    Target target(Token token) const;
    bool preview(Token token, Mesh* borrowedMesh);
    RevertTicket leave(Token token);
    bool revert(RevertTicket ticket);
    bool cancel(Token token);
    Result replace(Token token, OwnedMesh mesh, const Before& before = {},
                   const Prepared& prepared = {}, const Finished& finished = {});
    // Commands retain their existing local write and selected-Single policy;
    // this boundary retains the session/audio owner while the shared lease runs.
    bool mutatePrepared(Token token, const Mutation& mutation, const Before& before = {},
                        const PreparedMutation& prepared = {}, const Finished& finished = {});

private:
    struct State;
    std::shared_ptr<State> state;
};
