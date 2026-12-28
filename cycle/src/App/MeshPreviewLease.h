#pragma once

#include <cstdint>
#include <functional>
#include <memory>

#include <App/MeshLibrary.h>

#include "MeshPresetCatalog.h"

// The serialized chooser's borrowed-preview lifetime. Domain owners supply
// admission and synchronous role binding; the lease owns storage/token ordering.
class MeshPreviewLease final {
public:
    using Token = std::uint64_t;
    using Target = MeshLibrary::LayerTarget;
    using OwnedMesh = MeshPresetCatalog<Mesh>::OwnedMesh;

    struct RevertTicket {
        Token session {};
        std::uint64_t revision {};
    };

    struct Retirement {
        bool ended {};
        bool unchanged {};
    };

    using Before = std::function<bool(const Target&, const Mesh&)>;
    using Finished = std::function<void()>;
    // Synchronous domain preparation before raw publication. Finish the caller's
    // gate before its own Prepared observer; neither reference may be retained.
    using PreparedReplacement = std::function<void(const Target&, Mesh&, const Finished&)>;
    // Quiet/nonthrowing local write under the model gate. Source policy and
    // preparation remain with the caller; this callback must not notify observers.
    using Mutation = std::function<bool(Mesh&)>;

    using Admission = std::function<bool(const Target&)>;
    // Bind the durable current mesh without publishing or preparing samples.
    using BindDurable = std::function<void(const Target&)>;
    // Called after expected-preview retirement. A newer revision owns any
    // successor's preparation; cleanup must never disturb that successor.
    using Retired = std::function<void(const Target&, Mesh*, Retirement)>;

    static constexpr int revertDelayMs = 50;

    // Source owners add their domain/group restriction to this shared durable
    // chooser admission. Preview availability does not require sampleability.
    static bool canOpenCurrent(MeshLibrary& library, const Target& target);

    MeshPreviewLease(MeshLibrary& library, Admission admission, BindDurable bindDurable, Retired retired);
    ~MeshPreviewLease();
    MeshPreviewLease(const MeshPreviewLease&) = delete;
    MeshPreviewLease& operator=(const MeshPreviewLease&) = delete;

    bool canOpen(const Target& target) const;
    bool hasPreview() const;
    Token open(Target target);
    bool valid(Token token) const;
    Target target(Token token) const;
    bool preview(Token token, Mesh* borrowedMesh);
    RevertTicket leave(Token token);
    bool revert(RevertTicket ticket);
    bool cancel(Token token);
    void retire();
    // Consume immediately before the domain's prebind/atomic replacement.
    // Storage still holds the preview until replacement clears it; no callback
    // may publish between this consumption and the incoming binding.
    Target releaseForReplacement(Token token);
    // Both callbacks and detached storage remain owned across foreign observers.
    // The caller holds its source's required exclusion for this complete command.
    bool replacePrepared(Token token, OwnedMesh mesh, const Before& before = {},
                         const PreparedReplacement& prepared = {}, const Finished& finished = {});
    // Consume and retire the expected preview, then recheck the captured lease
    // revision and durable target across Before. Accepted content is stamped and
    // completed outside the model gate. Source/publication policy stays with
    // the per-call completion; the lease does not publish content notifications.
    bool mutatePrepared(Token token, const Mutation& mutation, const Before& before = {},
                        const PreparedReplacement& prepared = {}, const Finished& finished = {});

private:
    struct State;
    std::shared_ptr<State> state;
};
