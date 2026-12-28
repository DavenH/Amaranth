#include <memory>
#include <utility>

#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Definitions.h>
#include <Design/Updating/Updater.h>
#include <UI/Presentation/UndoHistoryPresentation.h>

#include "Interactor.h"
#include "PointListMutationAction.h"
#include "PointListInteraction.h"

PointListMutationAction::PointListMutationAction(Interactor& interactor, Mesh& mesh, PointListMutation mutation) :
        ResponsiveUndoableAction (interactor.getSingletonRepo(), interactor.getUpdateSource())
    ,   context                  { &interactor,
                                   interactor.captureMeshMembershipTarget(),
                                   &mesh, interactor.captureTransformReplay(), interactor.getSingletonRepo(),
                                   interactor.getUpdateSource() }
    ,   mutation                 (std::move(mutation)) {
    description = UndoHistoryPresentation::pointList(this->mutation.kind(), this->mutation.affected().size());
}

bool PointListMutationAction::Context::admitted() const {
    return target.resolve && target.resolve() == mesh && replay.admitted();
}

bool PointListMutationAction::Context::current() const {
    return admitted() && target.current && target.current();
}

void PointListMutationAction::Context::clearSelection() const {
    if (!current()) {
        return;
    }
    {
        const ScopedLock lock(interactor->getLock());
        interactor->clearSelectedAndCurrent({}, false);
        interactor->resetFinalSelection();
        interactor->state.resetActionState();
        interactor->flag(DidMeshChange) = false;
        interactor->flag(DidIncrementalMeshChange) = false;
        interactor->flag(LoweredRes) = false;
        interactor->mouseFlag(FirstMove) = true;
    }
}

void PointListMutationAction::Context::prepare() const {
    if (!admitted()) {
        return;
    }
    if (replay.prepare) {
        replay.prepare();
    } else if (current()) {
        interactor->updateDspSync();
    }
}

void PointListMutationAction::Context::complete(bool repaint) const {
    prepare();
    if (current()) {
        interactor->updateSelectionFrames();
    }
    if (repaint && current()) {
        interactor->requestPanelRepaint();
    }
}

bool PointListMutationAction::write(bool forward) {
    if (!context.admitted()) {
        return false;
    }
    if (!(forward ? mutation.canRedo(*context.mesh) : mutation.canUndo(*context.mesh))) {
        return false;
    }
    if (PointListInteraction::resetsSelectionBeforeMembership(mutation.kind(), forward)) {
        context.clearSelection();
    }
    const ScopedLock lock(context.interactor->getLock());
    return forward ? mutation.redo(*context.mesh) : mutation.undo(*context.mesh);
}

bool PointListMutationAction::apply(Interactor& interactor, PointListMutation mutation) {
    auto* mesh = interactor.getMesh();
    if (mesh == nullptr) {
        return false;
    }
    auto action = std::unique_ptr<PointListMutationAction>(
            new PointListMutationAction(interactor, *mesh, std::move(mutation)));
    if (!action->write(true)) {
        return false;
    }
    const auto context = action->context;
    const bool prepareNow = action->mutation.kind() != PointListMutation::Kind::Append;
    action->prepareAsynchronously = !prepareNow;
    auto& watcher = interactor.getSingletonRepo()->get<EditWatcher>("EditWatcher");
    if (!watcher.addAction(action.release())) {
        return false;
    }
    if (prepareNow) {
        context.complete(true);
    }
    return true;
}

bool PointListMutationAction::perform() {
    if (haveUndone) {
        return replay(true);
    }
    if (!context.admitted() || !mutation.isApplied(*context.mesh)) {
        return false;
    }
    performExtra();
    return true;
}

bool PointListMutationAction::undo() {
    haveUndone = true;
    return replay(false);
}

bool PointListMutationAction::replay(bool forward) {
    if (!context.admitted()) {
        return true;
    }
    if (!write(forward)) {
        return false;
    }
    prepareAsynchronously = false;
    const auto completed = context;
    const bool repaint = mutation.kind() != PointListMutation::Kind::Append || !forward;
    if (forward) {
        performExtra();
    } else {
        undoExtra();
    }
    // Preparation/selection observers may retire this history action. Keep all
    // completion facts local and access no action members after publication.
    completed.complete(repaint);
    return true;
}

void PointListMutationAction::performDelegate() {
    replay(true);
}

void PointListMutationAction::undoDelegate() {
    replay(false);
}

void PointListMutationAction::handleAsyncUpdate() {
    const auto completed = context;
    const bool prepare = prepareAsynchronously;
    prepareAsynchronously = false;
    if (prepare) {
        completed.prepare();
    }
    if (completed.admitted()) {
        completed.repo->get<Updater>("Updater").update(completed.updateSource, Update);
    }
}
