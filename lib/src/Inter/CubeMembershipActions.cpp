#include <algorithm>
#include <array>
#include <functional>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

#include <App/EditWatcher.h>
#include <App/SingletonRepo.h>
#include <Curve/Mesh/MeshCubeInsertion.h>
#include <Definitions.h>
#include <Design/Updating/Updater.h>
#include <Util/CommonEnums.h>
#include <UI/Panels/Panel.h>
#include <UI/Presentation/UndoHistoryPresentation.h>

#include "CubeMembershipActions.h"
#include "Interactor.h"
#include "MeshMembershipPreparation.h"
#include "MeshRemovalOperation.h"
#include "UndoableActions.h"

namespace CubeMembershipActions {
namespace {

class WriteExclusion final {
public:
    explicit WriteExclusion(Interactor& interactor) {
        std::array<Interactor*, 2> owners { &interactor, interactor.getOppositeInteractor() };
        std::sort(owners.begin(), owners.end(), std::less<Interactor*>());
        std::array<Panel*, 2> panels {};
        for (std::size_t index = 0; index < owners.size(); ++index) {
            panels[index] = owners[index] != nullptr ? owners[index]->panel.get() : nullptr;
        }
        std::sort(panels.begin(), panels.end(), std::less<Panel*>());
        for (std::size_t index = 0; index < panels.size(); ++index) {
            if (panels[index] != nullptr) {
                render[index].emplace(panels[index]->getRenderLock());
            }
        }
        for (std::size_t index = 0; index < owners.size(); ++index) {
            if (owners[index] != nullptr) {
                vertices[index].emplace(owners[index]->getLock());
            }
        }
    }

private:
    std::array<std::optional<ScopedLock>, 2> render;
    std::array<std::optional<ScopedLock>, 2> vertices;
};

struct Context {
    Interactor* interactor;
    MeshMembershipTarget target;
    Mesh* mesh;
    MeshMembershipChange change;

    bool applied() const { return change.isApplied(*mesh); }

    bool admitted() const {
        return target.resolve && target.resolve() == mesh;
    }

    bool current() const {
        return admitted() && target.current && target.current();
    }

    bool write(bool forward) const {
        if (!admitted()) {
            return true;
        }
        const WriteExclusion exclusion(*interactor);
        if (!admitted()) {
            return true;
        }
        if (!change.canWrite(*mesh, forward)) {
            return false;
        }
        const MeshBeforeDetaching detaching = [this](const auto& detachedCubes, const auto& detachedVertices) {
            interactor->retireMeshElements(*mesh, detachedCubes, detachedVertices);
        };
        return change.write(*mesh, forward, detaching);
    }

    void prepare(MeshMembershipPreparation::Role role, bool haveUndone) const {
        MeshMembershipPreparation::prepare(role, change.historyFacts().vertexRemoval, {
            [this] { return admitted(); },
            [this] { return current(); },
            [this] { interactor->clearSelectedAndRepaint(); },
            [this] { interactor->updateDspSync(); },
            [this] { interactor->validateMesh(); },
            [this] { mesh->validate(); }
        }, change.historyFacts().preserveInitialSelection, haveUndone);
    }
};

void completePreparation(std::shared_ptr<Context> context, SingletonRepo* repo, int updateCode,
                         MeshMembershipPreparation::Role role, bool haveUndone) {
    context->prepare(role, haveUndone);
    if (context->admitted()) {
        repo->get<Updater>("Updater").update(updateCode, Update);
    }
}

class VertexPreparation final : public ResponsiveUndoableAction {
public:
    explicit VertexPreparation(std::shared_ptr<Context> context) :
            ResponsiveUndoableAction (context->interactor->getSingletonRepo(),
                    context->change.historyFacts().vertexPublication
                            ? context->interactor->getUpdateSource() : CommonEnums::Null)
        ,   context                  (std::move(context)) {
        description = UndoHistoryPresentation::vertexChange(this->context->change.historyFacts().vertexDifference,
                this->context->interactor->getSelected().size());
    }

    void performDelegate() override {}
    void undoDelegate() override {}

    void handleAsyncUpdate() override {
        completePreparation(context, getSingletonRepo(), updateCode, MeshMembershipPreparation::Role::Vertices, haveUndone);
    }

private:
    std::shared_ptr<Context> context;
};

class CubePreparation final : public ResponsiveUndoableAction {
public:
    explicit CubePreparation(std::shared_ptr<Context> context) :
            ResponsiveUndoableAction (context->interactor->getSingletonRepo(), context->interactor->getUpdateSource())
        ,   context                  (std::move(context)) {
        description = this->context->change.description();
    }

    bool perform() override {
        if (haveUndone) {
            return replay(true);
        }
        if (!context->admitted()) {
            return true;
        }
        if (!context->applied()) {
            return false;
        }
        performExtra();
        return true;
    }

    bool undo() override {
        haveUndone = true;
        return replay(false);
    }

    void performDelegate() override { replay(true); }
    void undoDelegate() override { replay(false); }

    void handleAsyncUpdate() override {
        completePreparation(context, getSingletonRepo(), updateCode, MeshMembershipPreparation::Role::Cube, haveUndone);
    }

private:
    bool replay(bool forward) {
        const auto completed = context;
        if (!completed->admitted()) {
            return true;
        }
        if (!completed->write(forward)) {
            return false;
        }
        if (forward) {
            performExtra();
        } else {
            undoExtra();
        }
        return true;
    }

    std::shared_ptr<Context> context;
};

bool record(const std::shared_ptr<Context>& context, bool startNewTransaction = true) {
    if (!context->admitted()) {
        return false;
    }
    auto& watcher = context->interactor->getSingletonRepo()->get<EditWatcher>("EditWatcher");
    if (!watcher.addAction(new VertexPreparation(context), startNewTransaction) || !context->admitted()) {
        return false;
    }
    return watcher.addAction(new CubePreparation(context), false) && context->admitted();
}

bool recordApplied(const std::shared_ptr<Context>& context) {
    auto* repo = context->interactor->getSingletonRepo();
    auto& watcher = repo->get<EditWatcher>("EditWatcher");
    watcher.attachDocument(repo->get<Document>("Document"));
    const auto* name = context->change.historyFacts().transaction;
    const String transaction(name != nullptr ? name : "");
    if (transaction.isNotEmpty()) {
        watcher.beginNewTransaction(transaction);
    }
    if (record(context, transaction.isEmpty())) {
        return true;
    }
    if (context->admitted() && context->applied()) {
        const bool restored = context->write(false);
        jassert(restored);
    }
    return false;
}

bool adoptChange(Interactor& interactor, MeshMembershipChange change, bool rollbackRegistration) {
    auto* mesh = interactor.getMesh();
    if (mesh == nullptr || !change.isApplied(*mesh)) {
        return false;
    }
    auto context = std::make_shared<Context>(Context {
            &interactor, interactor.captureMeshMembershipTarget(), mesh, std::move(change) });
    return rollbackRegistration ? recordApplied(context) : record(context);
}

}

bool adopt(Interactor& interactor, MeshMembershipChange change) {
    return adoptChange(interactor, std::move(change), true);
}

bool adopt(Interactor& interactor, std::shared_ptr<MeshCubeInsertion> insertion) {
    return adoptChange(interactor, std::move(insertion), false);
}

bool apply(Interactor& interactor, MeshRemovalOperation removal) {
    auto* mesh = interactor.getMesh();
    if (mesh == nullptr || !removal.canRedo(*mesh)) {
        return false;
    }
    auto delta = std::make_shared<MeshRemovalOperation>(std::move(removal));
    auto context = std::make_shared<Context>(Context {
            &interactor, interactor.captureMeshMembershipTarget(), mesh, delta });
    if (!context->write(true)) {
        return false;
    }
    if (!record(context)) {
        if (context->admitted() && delta->isApplied(*mesh)) {
            context->write(false);
        }
        return false;
    }
    return true;
}

}
