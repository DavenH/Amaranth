#include <utility>

#include <Util/ScopedFunction.h>

#include "MeshPreviewLease.h"

struct MeshPreviewLease::State {
    State(MeshLibrary& library, Admission admission, BindDurable bindDurable, Retired onRetired) :
            library     (library)
        ,   admission   (std::move(admission))
        ,   bindDurable (std::move(bindDurable))
        ,   onRetired   (std::move(onRetired)) {
    }

    bool canOpen(const Target& candidate) const {
        return !retired && admission(candidate);
    }

    bool valid(Token token) const {
        return token != 0 && token == active && canOpen(binding);
    }

    void restorePreview() {
        auto* previous = std::exchange(preview, nullptr);
        const auto original = binding;
        const auto restoring = ++revision;
        if (previous == nullptr) {
            return;
        }
        bool ownsPreview {};
        {
            const juce::ScopedLock model(library.getLock());
            ownsPreview = original.generation == library.getLoadGeneration()
                    && library.getLayerGroup(original.group).previewMesh == previous;
        }
        if (ownsPreview) {
            // A closing observer may release its catalog during publication.
            bindDurable(original);
        }
        const bool ended = library.endPreviewMesh(original, previous);
        onRetired(original, previous, { ended, revision == restoring });
    }

    bool cancel(Token token) {
        if (token == 0 || token != active) {
            return false;
        }
        active = 0;
        restorePreview();
        return true;
    }

    Target releaseForReplacement(Token token) {
        if (!valid(token)) {
            return {};
        }
        const auto target = binding;
        active = 0;
        preview = nullptr;
        ++revision;
        return target;
    }

    MeshLibrary& library;
    Admission admission;
    BindDurable bindDurable;
    Retired onRetired;
    Target binding;
    Token serial {};
    Token active {};
    std::uint64_t revision {};
    Mesh* preview {};
    bool retired {};
};

bool MeshPreviewLease::canOpenCurrent(MeshLibrary& library, const Target& target) {
    return library.isCurrentLayerTarget(target) && library.canMutateLayers(target.group)
            && library.getCurrentMesh(target.group) != nullptr;
}

MeshPreviewLease::MeshPreviewLease(MeshLibrary& library, Admission admission,
        BindDurable bindDurable, Retired retired) :
        state(std::make_shared<State>(library, std::move(admission), std::move(bindDurable), std::move(retired))) {
}

MeshPreviewLease::~MeshPreviewLease() {
    retire();
}

bool MeshPreviewLease::canOpen(const Target& target) const {
    return state->canOpen(target);
}

bool MeshPreviewLease::hasPreview() const {
    return state->preview != nullptr;
}

MeshPreviewLease::Token MeshPreviewLease::open(Target target) {
    const auto owner = state;
    owner->cancel(owner->active);
    if (!owner->canOpen(target)) {
        return 0;
    }
    owner->binding = target;
    owner->active = ++owner->serial;
    ++owner->revision;
    return owner->active;
}

bool MeshPreviewLease::valid(Token token) const {
    return state->valid(token);
}

MeshPreviewLease::Target MeshPreviewLease::target(Token token) const {
    const auto owner = state;
    return owner->valid(token) ? owner->binding : Target {};
}

bool MeshPreviewLease::preview(Token token, Mesh* borrowedMesh) {
    const auto owner = state;
    if (!owner->valid(token) || borrowedMesh == nullptr) {
        owner->cancel(token);
        return false;
    }
    ++owner->revision;
    owner->preview = borrowedMesh;
    const bool accepted = owner->library.beginPreviewMesh(owner->binding, borrowedMesh);
    if (!owner->valid(token)) {
        owner->cancel(token);
        return false;
    }
    return accepted;
}

MeshPreviewLease::RevertTicket MeshPreviewLease::leave(Token token) {
    const auto owner = state;
    if (!owner->valid(token)) {
        owner->cancel(token);
        return {};
    }
    return { token, ++owner->revision };
}

bool MeshPreviewLease::revert(RevertTicket ticket) {
    const auto owner = state;
    if (ticket.session == 0 || ticket.session != owner->active || ticket.revision != owner->revision) {
        return false;
    }
    owner->restorePreview();
    return true;
}

bool MeshPreviewLease::cancel(Token token) {
    const auto owner = state;
    return owner->cancel(token);
}

void MeshPreviewLease::retire() {
    const auto owner = state;
    owner->retired = true;
    owner->active = 0;
    owner->restorePreview();
}

MeshPreviewLease::Target MeshPreviewLease::releaseForReplacement(Token token) {
    return state->releaseForReplacement(token);
}

bool MeshPreviewLease::replacePrepared(Token token, OwnedMesh mesh, const Before& before,
        const PreparedReplacement& prepared, const Finished& finished) {
    const auto owner = state;
    const Before accepting = before;
    const PreparedReplacement preparing = prepared;
    const Finished completing = finished;
    if (!owner->valid(token) || mesh == nullptr) {
        return false;
    }
    const auto binding = owner->binding;
    bool entered {};
    const Finished finish = [&] {
        if (std::exchange(entered, false) && completing) {
            completing();
        }
    };
    const ScopedLambda completion([] {}, finish);
    if (accepting) {
        entered = true;
        if (!accepting(binding, *mesh)) {
            return false;
        }
    }
    if (!owner->valid(token)) {
        return false;
    }
    owner->releaseForReplacement(token);
    OwnedMesh retired;
    auto* incoming = mesh.get();
    return owner->library.replaceCurrentMesh(binding, incoming, [&](const auto& change) {
        mesh.release();
        retired.reset(change.retired);
        if (preparing) {
            preparing(change.currentTarget, *incoming, finish);
        }
        finish();
    }).accepted;
}

bool MeshPreviewLease::mutatePrepared(Token token, const Mutation& mutation, const Before& before,
        const PreparedReplacement& prepared, const Finished& finished) {
    const auto owner = state;
    const Mutation mutating = mutation;
    const Before accepting = before;
    const PreparedReplacement preparing = prepared;
    const Finished completing = finished;
    const bool admitted = owner->valid(token);
    const auto binding = admitted ? owner->binding : Target {};
    const auto released = owner->revision + 1;
    owner->cancel(token);
    if (!admitted || !mutating) {
        return false;
    }
    const auto valid = [&] {
        return owner->revision == released && owner->active == 0 && owner->canOpen(binding)
                && owner->library.isCurrentLayerTarget(binding)
                && owner->library.getLayerGroup(binding.group).previewMesh == nullptr;
    };
    bool entered {};
    const Finished finish = [&] {
        if (std::exchange(entered, false) && completing) {
            completing();
        }
    };
    const ScopedLambda completion([] {}, finish);
    Mesh* mesh = nullptr;
    {
        const juce::ScopedLock model(owner->library.getLock());
        if (!valid()) {
            return false;
        }
        mesh = owner->library.getCurrentMesh(binding.group);
    }
    if (mesh == nullptr) {
        return false;
    }
    if (accepting) {
        entered = true;
        if (!accepting(binding, *mesh)) {
            return false;
        }
    }
    Target current;
    {
        const juce::ScopedLock model(owner->library.getLock());
        if (!valid() || !mutating(*mesh)) {
            return false;
        }
        current = owner->library.stampCurrentMesh(binding);
    }
    if (current.group < 0) {
        return false;
    }
    if (preparing) {
        preparing(current, *mesh, finish);
    }
    finish();
    return true;
}
