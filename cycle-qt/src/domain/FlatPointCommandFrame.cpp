#include <utility>

#include "FlatPointCommandFrame.h"
#include "FlatPointEditor.h"
#include "VertexInspector.h"

namespace CycleQt {

struct FlatPointCommandFrame::Lifetime {
    FlatPointCommandFrame* owner {};
};

FlatPointCommandFrame::Receipt::Receipt(std::shared_ptr<Lifetime> lifetime, SessionHistory& history) :
        lifetime  (std::move(lifetime))
    ,   operation (history.operation()) {
}

bool FlatPointCommandFrame::Receipt::alive() const { return lifetime->owner != nullptr; }
bool FlatPointCommandFrame::Receipt::valid() const { return alive() && operation.valid(); }

FlatPointCommandFrame* FlatPointCommandFrame::Receipt::owner() const {
    return valid() ? lifetime->owner : nullptr;
}

bool FlatPointCommandFrame::Receipt::current(const Target& target) const {
    const auto* frame = owner();
    return frame != nullptr && frame->editor != nullptr && target.group == frame->editor->group()
            && frame->library.isCurrentLayerTarget(target);
}

bool FlatPointCommandFrame::Receipt::finishInput() {
    auto* frame = owner();
    if (frame == nullptr || frame->editor == nullptr || !frame->editor->finishInput()) {
        return false;
    }
    frame = owner();
    return frame != nullptr && frame->inspector.finishInput() && valid();
}

bool FlatPointCommandFrame::Receipt::before(const Target& target, const Mesh& mesh, bool retainVertices) {
    auto* frame = owner();
    if (!current(target) || frame->library.getCurrentMesh(target.group) != &mesh) {
        return false;
    }
    inputTicket = frame->editor->beginMeshChange(retainVertices);
    return inputTicket != 0 && current(target);
}

void FlatPointCommandFrame::Receipt::written(const Target& target, const Mesh& mesh) {
    if (!current(target)) {
        return;
    }
    owner()->history.markModified();
    if (auto* frame = owner(); current(target)) {
        frame->editor->meshWritten(inputTicket, target, mesh);
    }
}

void FlatPointCommandFrame::Receipt::selection(const Target& target) {
    if (current(target)) {
        owner()->editor->notifyMeshSelection(inputTicket);
    }
}

bool FlatPointCommandFrame::Receipt::finish(const Target& target, bool adoptPrepared) {
    if (!current(target)) {
        return false;
    }
    auto* editor = owner()->editor;
    const bool completed = adoptPrepared ? editor->finishMeshChange(inputTicket)
                                        : editor->finishMeshBinding(inputTicket);
    if (completed) {
        inputTicket = 0;
    }
    // A retired input ticket must not suppress an accepted source publication.
    return current(target);
}

bool FlatPointCommandFrame::Receipt::prepared(const Target& target) { return finish(target, true); }
bool FlatPointCommandFrame::Receipt::bound(const Target& target) { return finish(target, false); }

void FlatPointCommandFrame::Receipt::abort() {
    if (auto* frame = lifetime->owner) {
        if (frame->editor != nullptr && frame->editor->abortMeshChange(inputTicket)) {
            if ((frame = lifetime->owner) != nullptr) {
                frame->editor->refresh();
            }
        }
    }
    inputTicket = 0;
}

FlatPointCommandFrame::FlatPointCommandFrame(MeshLibrary& library, SessionHistory& history,
        VertexInspector& inspector) :
        library   (library)
    ,   history   (history)
    ,   inspector (inspector)
    ,   lifetime  (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

FlatPointCommandFrame::~FlatPointCommandFrame() { shutdown(); }

void FlatPointCommandFrame::bindEditor(FlatPointEditor& value) {
    jassert(editor == nullptr);
    editor = &value;
}

void FlatPointCommandFrame::shutdown() { lifetime->owner = nullptr; }

std::function<bool()> FlatPointCommandFrame::captureLifetime() const {
    return [held = lifetime] { return held->owner != nullptr; };
}

FlatPointCommandFrame::Changed FlatPointCommandFrame::guardChanges(Changed changed) const {
    return [held = lifetime, changed = std::move(changed)](const auto& change) {
        if (held->owner != nullptr && held->owner->editor != nullptr && changed) {
            changed(change);
        }
    };
}

std::shared_ptr<FlatPointCommandFrame::Receipt> FlatPointCommandFrame::begin() {
    const auto receipt = std::shared_ptr<Receipt>(new Receipt(lifetime, history));
    return receipt->finishInput() ? receipt : nullptr;
}

}
