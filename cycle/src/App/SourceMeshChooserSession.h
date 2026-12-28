#pragma once

#include <functional>
#include <memory>

#include <App/MeshLibrary.h>

#include "MeshPresetCatalog.h"
#include "MeshPreviewLease.h"

class SingletonRepo;

// Source chooser lifetime on the serialized control path. The caller retains its
// owning catalog until cancel/replace has retired every borrowed preview binding.
// Original graphical services must exist before previewing source meshes.
class SourceMeshChooserSession final {
public:
    using Token = MeshPreviewLease::Token;
    using Target = MeshPreviewLease::Target;
    using RevertTicket = MeshPreviewLease::RevertTicket;
    using OwnedMesh = MeshPresetCatalog<Mesh>::OwnedMesh;
    using Accepted = std::function<void(const Target&, const Mesh&)>;

    struct Result {
        bool accepted {};
        Target currentTarget;
        explicit operator bool() const { return accepted; }
    };

    static constexpr int revertDelayMs = MeshPreviewLease::revertDelayMs;

    explicit SourceMeshChooserSession(SingletonRepo& repo);
    ~SourceMeshChooserSession();
    SourceMeshChooserSession(const SourceMeshChooserSession&) = delete;
    SourceMeshChooserSession& operator=(const SourceMeshChooserSession&) = delete;

    bool canOpen(const Target& target) const;
    static bool canOpen(SingletonRepo& repo, const Target& target);
    Token open(const Target& target);
    bool valid(Token token) const;
    Target target(Token token) const;
    bool preview(Token token, Mesh* borrowedMesh);
    RevertTicket leave(Token token);
    bool revert(RevertTicket ticket);
    bool cancel(Token token);
    // Completion balances a toolkit render gate entered by onAccepted. It runs
    // under the audio gate on every later exit, before shared voice preparation.
    Result replace(Token token, OwnedMesh mesh, const Accepted& onAccepted = {},
                   const std::function<void()>& onFinished = {});

private:
    struct State;
    std::shared_ptr<State> state;
};
