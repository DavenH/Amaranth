#pragma once

#include <functional>
#include <memory>

#include "MeshPreviewLease.h"

class SingletonRepo;

// Envelope-only source phases around the shared captured preview/storage lease.
// Catalog owners retain borrowed candidates until synchronous retirement ends.
class EnvelopeMeshChooserSession final {
public:
    using Token = MeshPreviewLease::Token;
    using Target = MeshPreviewLease::Target;
    using RevertTicket = MeshPreviewLease::RevertTicket;
    using OwnedMesh = MeshPreviewLease::OwnedMesh;

    struct Result {
        bool accepted {};
        Target currentTarget;
        bool canonicalRefresh {};
        bool bindingPrepared {};
        explicit operator bool() const { return accepted; }
    };

    // Called under audio exclusion while replaced vertices still exist. Toolkit
    // clients may acquire their render gate and retire input in this callback.
    using Before = MeshPreviewLease::Before;
    using Prepared = std::function<void(const Result&, const Mesh&)>;
    using Finished = MeshPreviewLease::Finished;

    // C1's render lock outlives its selector/session. Only quiet source binding
    // and preparation acquire it; raw observers run after releasing it.
    explicit EnvelopeMeshChooserSession(SingletonRepo& repo, const juce::CriticalSection* renderLock = nullptr);
    ~EnvelopeMeshChooserSession();
    EnvelopeMeshChooserSession(const EnvelopeMeshChooserSession&) = delete;
    EnvelopeMeshChooserSession& operator=(const EnvelopeMeshChooserSession&) = delete;

    static bool canOpen(SingletonRepo& repo, const Target& target);
    bool canOpen(const Target& target) const;
    Token open(const Target& target);
    bool valid(Token token) const;
    Target target(Token token) const;
    bool preview(Token token, Mesh* borrowedMesh);
    RevertTicket leave(Token token);
    bool revert(RevertTicket ticket);
    bool cancel(Token token);
    Result replace(Token token, OwnedMesh mesh, const Before& before = {},
                   const Prepared& prepared = {}, const Finished& finished = {});

private:
    struct State;
    std::shared_ptr<State> state;
};
