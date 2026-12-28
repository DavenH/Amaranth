#include <algorithm>
#include <utility>

#include <App/AppConstants.h>
#include <App/Settings.h>
#include <App/SingletonRepo.h>
#include <Audio/SynthAudioSource.h>
#include <Curve/Mesh/CollisionDetector.h>
#include <Curve/Mesh/Mesh.h>
#include <Curve/Mesh/MeshCubeConstruction.h>
#include <Curve/Mesh/MeshCubeInsertion.h>
#include <Curve/Mesh/MeshCubeRemoval.h>
#include <Curve/Mesh/MeshCubeRemovalPlan.h>
#include <Curve/Mesh/MeshCubeReplacement.h>
#include <Inter/HiddenPencilCreate.h>
#include <Inter/MeshRemovalOperation.h>
#include <Inter/MeshPointCreation.h>
#include <Inter/MorphPositioner.h>
#include <Inter/SurfaceAxeOperation.h>

#include "MeshPointMembership.h"

namespace CycleQt {

struct MeshPointMembership::Lifetime {
    MeshPointMembership* owner {};
};

class MeshPointMembership::Action final : public SessionHistory::Action {
public:
    Action(std::shared_ptr<Lifetime> lifetime, Binding binding, MeshMembershipChange change,
           std::shared_ptr<CollisionDetector> collision) :
            lifetime  (std::move(lifetime))
        ,   binding   (binding)
        ,   change    (std::move(change))
        ,   collision (std::move(collision)) {
    }

    bool isApplied() const override {
        const auto* owner = lifetime->owner;
        const auto* mesh = owner != nullptr ? owner->resolve(binding) : nullptr;
        return mesh != nullptr && change.isApplied(*mesh);
    }

    bool perform() override { return replay(true); }
    bool undo() override { return replay(false); }

private:
    bool replay(bool forward) {
        const auto held = lifetime;
        auto* owner = held->owner;
        if (owner == nullptr) {
            return true;
        }
        const auto operation = owner->history.operation();
        if (!admitted(held, operation, binding)) {
            return true;
        }
        owner = held->owner;
        auto* mesh = owner->resolve(binding);
        if (!change.canWrite(*mesh, forward)) {
            // Independent no-undo changes can retire this inverse. Returning
            // false to JUCE would also discard unrelated, earlier history.
            return true;
        }
        if (!owner->prepareMutation(binding, false)) {
            return !admitted(held, operation, binding);
        }
        if (!admitted(held, operation, binding)) {
            return true;
        }
        owner = held->owner;
        const juce::ScopedLock gate(owner->audio.getLock());
        mesh = owner->resolve(binding);
        if (!change.write(*mesh, forward, owner->detaching(binding, collision), &owner->counts)) {
            // Membership packets reject before a write or restore every stage.
            // Consume only this unchanged row, as for a failed preflight above.
            return true;
        }
        owner->completeStorage(binding);
        owner->replayed = Replay { binding, change.replayFacts().removal, forward, change.replayFacts().replacement };
        ++owner->counts.replays;
        return true;
    }

    std::shared_ptr<Lifetime> lifetime;
    const Binding binding;
    MeshMembershipChange change;
    std::shared_ptr<CollisionDetector> collision;
};

MeshPointMembership::MeshPointMembership(SingletonRepo& repo, SessionHistory& history, Before before,
        AdjustCreatedCube adjustCreatedCube, PostStorage postStorage, BeforeDetaching beforeDetaching) :
        library           (repo.get<MeshLibrary>("MeshLibrary"))
    ,   settings          (repo.get<Settings>("Settings"))
    ,   audio             (repo.get<SynthAudioSource>("SynthAudioSource"))
    ,   constants         (repo.get<AppConstants>("AppConstants"))
    ,   positioner        (repo.getMorphPosition())
    ,   history           (history)
    ,   before            (std::move(before))
    ,   adjustCreatedCube (std::move(adjustCreatedCube))
    ,   postStorage       (std::move(postStorage))
    ,   beforeDetaching   (std::move(beforeDetaching))
    ,   lifetime          (std::make_shared<Lifetime>()) {
    lifetime->owner = this;
}

MeshPointMembership::~MeshPointMembership() {
    lifetime->owner = nullptr;
    history.clear();
}

bool MeshPointMembership::admitted(const std::shared_ptr<Lifetime>& lifetime,
        const SessionHistory::Operation& operation, const Binding& binding) {
    return operation.valid() && lifetime->owner != nullptr && lifetime->owner->resolve(binding) != nullptr;
}

Mesh* MeshPointMembership::resolve(const Binding& binding) const {
    if (binding.mesh == nullptr || !library.isLayerTarget(binding.target)) {
        return nullptr;
    }
    return library.getMesh(binding.target.group, binding.target.layer) == binding.mesh ? binding.mesh : nullptr;
}

bool MeshPointMembership::current(const Binding& binding) const {
    return library.isCurrentEditableMesh(binding.target, binding.mesh);
}

void MeshPointMembership::completeStorage(const Binding& binding) {
    if (postStorage) {
        postStorage(binding);
    }
    binding.mesh->validate();
}

MeshBeforeDetaching MeshPointMembership::detaching(
        const Binding& binding, std::shared_ptr<CollisionDetector> collision) const {
    return [callback = beforeDetaching, binding, collision = std::move(collision)](
            const auto& cubes, const auto& vertices) {
        for (auto* cube : cubes) {
            collision->retireCube(cube);
        }
        if (callback) {
            callback(binding, cubes, vertices);
        }
    };
}

bool MeshPointMembership::prepareMutation(const Binding& binding, bool interactive,
                                          const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || (stillCurrent && !stillCurrent())) {
        return false;
    }
    const auto callback = before;
    const auto preparation = callback ? callback(binding, interactive) : Preparation { true, true };
    if (!preparation.accepted) {
        return false;
    }
    if (!admitted(held, operation, binding) || (stillCurrent && !stillCurrent())
            || (interactive && history.active())) {
        return false;
    }
    if (preparation.clearSelection && library.isCurrentLayerTarget(binding.target)) {
        library.getSelectedByType(binding.selectedGroup).clear();
    }
    return true;
}

bool MeshPointMembership::record(const Binding& binding, MeshMembershipChange change,
                                 std::shared_ptr<CollisionDetector> collision,
                                 const SessionHistory::Operation& operation) {
    const auto held = lifetime;
    if (!admitted(held, operation, binding) || !history.begin(*this)) {
        return false;
    }
    pending = true;
    const auto* description = change.description();
    const bool accepted = history.commit(*this,
            std::make_unique<Action>(held, binding, std::move(change), std::move(collision)), description);
    auto* owner = held->owner;
    if (owner == nullptr || !operation.valid()) {
        return false;
    }
    owner->pending = false;
    if (!accepted) {
        owner->history.end(*owner);
    }
    return accepted && owner->resolve(binding) != nullptr;
}

std::optional<MeshPointMembership::Created> MeshPointMembership::create(
        const Binding& binding, const Context& context, const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || !current(binding) || history.active()
            || !context.collision || !prepareMutation(binding, true, stillCurrent)
            || !admitted(held, operation, binding) || !current(binding)) {
        return std::nullopt;
    }

    const juce::ScopedLock gate(audio.getLock());
    if (!operation.valid() || !current(binding) || (stillCurrent && !stillCurrent())) {
        return std::nullopt;
    }

    const auto box = MeshCubeConstruction::constrainInsertionBox(positioner.getOffsetPosition(true),
            constants.getRealAppConstant(Constants::MinLineLength));
    const auto& intercepts = context.prepared.intercepts();
    auto insertion = MeshPointCreation::apply(*binding.mesh, { *binding.mesh, intercepts, context.point.outerInterceptCount,
            context.interactionMorph, box, context.point.phase, context.point.amplitude, context.point.curve,
            context.dimensions.y, context.prepared.wrapsVertices(), context.point.is3D },
            positioner.getMorphPosition(), context.dimensions.x, MeshPointCreation::Order::Sorted,
            adjustCreatedCube, &counts.normalizationCubeVisits);
    if (!insertion) {
        return std::nullopt;
    }
    auto delta = std::make_shared<MeshCubeInsertion>(std::move(*insertion));
    auto* cube = delta->cube();
    if (settings.getGlobalSettingValue(AppSettings::CollisionDetection) == 1) {
        ++counts.collisionChecks;
        context.collision->setCurrentSelection(binding.mesh, cube);
        if (!context.collision->validate()) {
            const bool restored = delta->undo(*binding.mesh, detaching(binding, context.collision));
            jassert(restored);
            return std::nullopt;
        }
    }
    if (!record(binding, delta, context.collision, operation)) {
        if (admitted(held, operation, binding)) {
            const bool restored = delta->undo(*binding.mesh, detaching(binding, context.collision));
            jassert(restored);
        }
        return std::nullopt;
    }
    if (!admitted(held, operation, binding)) {
        return std::nullopt;
    }
    completeStorage(binding);
    auto* vertex = MeshSelectionGeometry::closestCorner(*cube, context.dimensions, context.world,
            context.interactionMorph, context.viewport);
    const auto& entries = delta->vertices();
    const auto found = std::find_if(entries.begin(), entries.end(),
            [vertex](const auto& entry) { return entry.vertex == vertex; });
    ++counts.insertions;
    return Created { vertex, cube, found != entries.end() ? int(found->index) : -1 };
}

bool MeshPointMembership::recordApplied(
        const Binding& binding, MeshMembershipChange change, std::shared_ptr<CollisionDetector> collision,
        const SessionHistory::Operation& operation) {
    const auto held = lifetime;
    const auto beforeDetaching = detaching(binding, collision);
    if (!record(binding, change, std::move(collision), operation)) {
        if (admitted(held, operation, binding)) {
            const bool restored = change.write(*binding.mesh, false, beforeDetaching, &counts);
            jassert(restored);
        }
        return false;
    }
    if (!admitted(held, operation, binding)) {
        return false;
    }
    completeStorage(binding);
    return true;
}

std::optional<MeshPointMembership::AxeOutcome> MeshPointMembership::axe(const Binding& binding,
        const Dimensions& dimensions, const MorphPosition& morph, MeshSurfaceCut::Segment segment,
        std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || !current(binding) || history.active()
            || !collision || !stillCurrent || !stillCurrent()
            || !prepareMutation(binding, true, stillCurrent)
            || !admitted(held, operation, binding) || !current(binding) || !stillCurrent()) {
        return std::nullopt;
    }
    const juce::ScopedLock gate(audio.getLock());
    if (!operation.valid() || !current(binding) || !stillCurrent()) {
        return std::nullopt;
    }
    auto command = SurfaceAxeOperation::apply(*binding.mesh, dimensions, morph, segment,
            detaching(binding, collision), {}, &counts.cut, &counts.noHit);
    if (!command) {
        return std::nullopt;
    }
    auto delta = std::make_shared<SurfaceAxeOperation>(std::move(*command));
    const MeshMembershipChange change(delta);
    auto selected = delta->selected();
    if (!recordApplied(binding, change, std::move(collision), operation)) {
        return std::nullopt;
    }
    if (delta->hasCut()) {
        ++counts.cuts;
    } else {
        ++counts.noHits;
    }
    return AxeOutcome { std::move(selected), change.replayFacts().removal };
}

bool MeshPointMembership::eraseSelected(const Binding& binding, std::shared_ptr<CollisionDetector> collision,
                                       const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || (stillCurrent && !stillCurrent())
            || !current(binding) || history.active() || !collision) {
        return false;
    }
    std::optional<MeshRemovalOperation> removal;
    {
        const juce::ScopedLock gate(audio.getLock());
        auto plan = MeshCubeRemovalPlan::selected(*binding.mesh, library.getSelectedByType(binding.selectedGroup), &counts.removal);
        if (plan) {
            removal = MeshRemovalOperation::prepare(*binding.mesh, std::move(*plan), binding.is3D, &counts.removal);
        }
    }
    if (!removal || !prepareMutation(binding, true, stillCurrent) || !admitted(held, operation, binding)
            || (stillCurrent && !stillCurrent()) || !current(binding)) {
        return false;
    }
    const juce::ScopedLock gate(audio.getLock());
    if (!operation.valid() || (stillCurrent && !stillCurrent()) || !current(binding)) {
        return false;
    }
    auto delta = std::make_shared<MeshRemovalOperation>(std::move(*removal));
    if (!delta->redo(*binding.mesh, &counts.removal, detaching(binding, collision))) {
        return false;
    }
    if (!record(binding, delta, std::move(collision), operation)) {
        if (admitted(held, operation, binding)) {
            const bool restored = delta->undo(*binding.mesh, &counts.removal);
            jassert(restored);
        }
        return false;
    }
    if (!admitted(held, operation, binding)) {
        return false;
    }
    completeStorage(binding);
    ++counts.removals;
    counts.removedCubes += delta->cubes().size();
    counts.removedVertices += delta->vertices().size();
    return operation.valid();
}

bool MeshPointMembership::connectSelected(const Binding& binding, const MeshSurfaceConnection::Context& context,
        std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || !current(binding) || history.active()
            || !collision || !stillCurrent || !stillCurrent()) {
        return false;
    }
    Vertex* first {};
    Vertex* second {};
    {
        const juce::ScopedLock gate(audio.getLock());
        const auto& selected = library.getSelectedByType(binding.selectedGroup);
        if (!MeshSurfaceConnection::acceptsSelection(selected.size())) {
            return false;
        }
        first = selected[0];
        second = selected[1];
    }
    if (!prepareMutation(binding, true, stillCurrent) || !admitted(held, operation, binding)
            || !current(binding) || !stillCurrent()) {
        return false;
    }
    const juce::ScopedLock gate(audio.getLock());
    if (!operation.valid() || !current(binding) || !stillCurrent()) {
        return false;
    }
    auto connection = MeshSurfaceConnection::apply(*binding.mesh, first, second, context, *collision,
            detaching(binding, collision), &counts.connection);
    if (!connection) {
        return false;
    }
    auto delta = std::make_shared<MeshSurfaceConnection>(std::move(*connection));
    if (!recordApplied(binding, delta, std::move(collision), operation)) {
        return false;
    }
    ++counts.connections;
    return operation.valid();
}

std::optional<MeshPointMembership::ExtrusionOutcome> MeshPointMembership::extrudeSelected(
        const Binding& binding, const SurfaceExtrusion::Context& context,
        std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || !current(binding) || history.active()
            || !collision || !stillCurrent || !stillCurrent()) {
        return std::nullopt;
    }
    std::vector<Vertex*> selected;
    {
        const juce::ScopedLock gate(audio.getLock());
        selected = library.getSelectedByType(binding.selectedGroup);
    }
    if (!SurfaceExtrusion::acceptsSelection(selected.size())
            || !prepareMutation(binding, true, stillCurrent) || !admitted(held, operation, binding)
            || !current(binding) || !stillCurrent()) {
        return std::nullopt;
    }
    const juce::ScopedLock gate(audio.getLock());
    if (!operation.valid() || !current(binding) || !stillCurrent()) {
        return std::nullopt;
    }
    auto extrusion = SurfaceExtrusion::apply(*binding.mesh, std::move(selected), context, *collision,
            detaching(binding, collision), &counts.extrusion);
    if (!extrusion) {
        return std::nullopt;
    }
    auto delta = std::make_shared<SurfaceExtrusion>(std::move(*extrusion));
    if (!recordApplied(binding, delta, std::move(collision), operation)) {
        return std::nullopt;
    }
    ++counts.extrusions;
    if (!operation.valid()) {
        return std::nullopt;
    }
    return ExtrusionOutcome { delta->selected() };
}

bool MeshPointMembership::replaceRange(const Binding& binding, PencilCreation creation,
        std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent) {
    const auto held = lifetime;
    const auto operation = history.operation();
    if (!admitted(held, operation, binding) || !current(binding) || history.active()
            || !collision || creation.fitted.size() < 2
            || !stillCurrent || !stillCurrent()) {
        return false;
    }
    const auto box = MeshCubeConstruction::constrainInsertionBox(positioner.getOffsetPosition(true),
            constants.getRealAppConstant(Constants::MinLineLength));
    const HiddenPencilCreate::Context context { creation.fitted, creation.prepared.intercepts(),
            creation.interactionMorph, box, creation.dimensions, creation.prepared.wrapsVertices() };
    std::optional<HiddenPencilCreate> command;
    {
        const juce::ScopedLock gate(audio.getLock());
        command = HiddenPencilCreate::prepare(*binding.mesh, context, &counts.removal);
    }
    if (!command) {
        return false;
    }
    if (!prepareMutation(binding, true, stillCurrent) || !admitted(held, operation, binding) || !current(binding)
            || !stillCurrent()) {
        return false;
    }
    const juce::ScopedLock gate(audio.getLock());
    if (!operation.valid() || !current(binding) || !stillCurrent()) {
        return false;
    }
    const auto beforeDetaching = detaching(binding, collision);
    auto replacement = command->apply(*binding.mesh, context, adjustCreatedCube,
            beforeDetaching, &counts.normalizationCubeVisits);
    if (!replacement) {
        return false;
    }
    auto delta = std::make_shared<MeshCubeReplacement>(std::move(*replacement));
    if (!record(binding, delta, collision, operation)) {
        if (admitted(held, operation, binding)) {
            const bool restored = delta->undo(*binding.mesh, beforeDetaching);
            jassert(restored);
        }
        return false;
    }
    if (!admitted(held, operation, binding)) {
        return false;
    }
    completeStorage(binding);
    ++counts.replacements;
    counts.replacedCubes += delta->removed() ? delta->removed()->cubes().size() : 0;
    counts.createdPencilCubes += delta->insertions().size();
    return operation.valid();
}

std::optional<MeshPointMembership::Replay> MeshPointMembership::takeReplayedTarget() {
    return std::exchange(replayed, std::nullopt);
}

bool MeshPointMembership::changed() const { return pending; }
void MeshPointMembership::retire() { pending = false; }

}
