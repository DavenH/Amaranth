#include <utility>

#include <App/Settings.h>
#include <Curve/Mesh/EnvelopeMesh.h>

#include "EnvelopeTopology.h"

namespace CycleQt {

EnvelopeTopology::EnvelopeTopology(EnvelopeSelectionState& state, MeshPointMembership::Before before,
        MeshPointMembership::BeforeDetaching beforeDetaching) :
        state      (state)
    ,   before     (std::move(before))
    ,   membership (state.repository, state.history,
                    [this](const auto& binding, bool interactive) {
        return beforeMutation(binding, interactive);
    }, [](VertCube& cube) {
        EnvelopeMesh::spanFullTime(cube);
    }, [this](const auto& binding) {
        this->state.source.pruneTopology(binding.target, binding.mesh);
    }, std::move(beforeDetaching)) {
}

bool EnvelopeTopology::commandCurrent(const MeshPointMembership::Binding& binding,
                                      const EnvelopeSelectionState::Turn& turn) const {
    return turn.current() && state.admitted() && state.source.publication().envelope
            && state.source.checked(binding.target, binding.mesh);
}

bool EnvelopeTopology::admitCommand(const MeshPointMembership::Binding& binding,
                                    const EnvelopeSelectionState::Turn& turn) {
    if (!commandCurrent(binding, turn)) {
        return false;
    }
    if (state.history.active() && !state.source.beginTopology(binding.target, binding.mesh)) {
        return false;
    }
    return turn.current() && !state.history.active() && state.source.checked(binding.target, binding.mesh);
}

MeshPointMembership::Preparation EnvelopeTopology::beforeMutation(
        const MeshPointMembership::Binding& binding, bool interactive) {
    const auto turn = state.currentTurn();
    if (!state.prepareTopologyBinding(binding, interactive)) {
        return {};
    }
    const auto callback = before;
    if (!callback) {
        return { true, true };
    }
    const auto operation = state.history.operation();
    auto& library = state.library;
    const bool accepted = callback(binding, interactive).accepted && turn.current() && operation.valid()
            && library.isLayerTarget(binding.target);
    return { accepted, true };
}

std::optional<EnvelopeTopology::Creation> EnvelopeTopology::create(
        const PointInteractionContext& context, const EnvelopeSelectionState::Turn& turn) {
    const auto operation = state.history.operation();
    const MeshPointMembership::Binding binding { state.cache.target(), state.cache.mesh() };
    if (!admitCommand(binding, turn)) {
        return std::nullopt;
    }
    const MeshSelectionGeometry::Viewport viewport { context.bounds, context.zoom,
                                                    context.bounds.width, context.bounds.height };
    const auto world = state.view.pointer().world;
    const auto prepared = state.cache.snapshot();
    const auto created = membership.create(binding,
            { { world.x, world.y, 0.f, prepared.intercepts().size(), false }, state.dimensions,
              prepared, world, state.source.interactionMorph(), viewport, state.source.collider() });
    if (!turn.current() || !operation.valid() || !state.source.checked(binding.target, binding.mesh)) {
        return std::nullopt;
    }
    if (created) {
        state.cache.indexStorage();
        state.cache.current().vertex = created->vertex;
        state.cache.current().cube = created->cube;
        PointListInteraction::applySelection(state.library.getSelectedByType(binding.target.group),
                { PointListInteraction::SelectionDisposition::Replace, created->vertex });
    } else {
        state.view.locate(context, state.source.interactionMorph());
    }
    return Creation { binding, created ? MeshPointDrag::Origin::Created : MeshPointDrag::Origin::RejectedCreation,
                      state.cache.current().vertex, state.cache.current().cube };
}

bool EnvelopeTopology::completeCreation(const Creation& creation, const EnvelopeSelectionState::Turn& turn) {
    if (!turn.current() || !state.source.checked(creation.binding.target, creation.binding.mesh)) {
        return false;
    }
    if (creation.origin == MeshPointDrag::Origin::Created) {
        // C1's queued CubePreparation clears the creation selection after the
        // down focus phase. Native completion coalesces that preparation here.
        state.library.getSelectedByType(creation.binding.target.group).clear();
        if (!state.source.prepareTopology(creation.binding.target, creation.binding.mesh).prepared) {
            return false;
        }
        if (!turn.current()) {
            return false;
        }
        state.copyPreparedGeometry(true);
    }
    return turn.current() && state.admitted();
}

bool EnvelopeTopology::complete(const MeshPointMembership::Binding& binding,
                                const EnvelopeSelectionState::Turn& turn, bool forward) {
    const auto operation = state.history.operation();
    bool prepared {};
    const bool displayed = EnvelopeSelectionState::sameTarget(binding.target, state.cache.target())
            && state.cache.mesh() == binding.mesh && state.source.bound();
    if (displayed) {
        {
            const juce::ScopedLock gate(state.audio);
            state.cache.indexStorage();
            prepared = state.source.prepareTopology(binding.target, binding.mesh).prepared;
        }
        // Prepared observers may destroy the audio owner. Release its lock before
        // publishing the owning scene/context, then fence every continuation.
        if (!turn.current() || !operation.valid() || !state.source.checked(binding.target, binding.mesh)) {
            return false;
        }
        if (prepared) {
            state.copyPreparedGeometry(true);
        }
        if (!turn.current() || !operation.valid() || !state.source.checked(binding.target, binding.mesh)) {
            return false;
        }
        if (forward) {
            state.view.relocate(state.source.interactionMorph());
        }
        if (!turn.current() || !operation.valid()
                || !state.publishContext(state.source.captureContext(), false, turn)) {
            return false;
        }
    }
    const auto callback = state.completed;
    if (turn.current() && operation.valid() && callback) {
        callback({ binding.target, prepared, true, displayed, false });
    }
    return turn.current() && operation.valid();
}

bool EnvelopeTopology::canEraseSelected() const {
    const MeshPointMembership::Binding binding { state.cache.target(), state.cache.mesh() };
    return commandCurrent(binding, state.currentTurn())
            && !state.library.getSelectedByType(binding.target.group).empty();
}

bool EnvelopeTopology::eraseSelected(const MeshPointMembership::Binding& binding,
                                     const EnvelopeSelectionState::Turn& turn) {
    const auto operation = state.history.operation();
    if (!admitCommand(binding, turn)
            || state.library.getSelectedByType(binding.target.group).empty()
            || !membership.eraseSelected(binding, state.source.collider())
            || !turn.current() || !operation.valid()) {
        return false;
    }
    return complete(binding, turn, true);
}

std::optional<bool> EnvelopeTopology::prepareReplay() {
    const auto replayed = membership.takeReplayedTarget();
    if (!replayed) {
        return std::nullopt;
    }
    return complete(replayed->binding, state.beginTurn(), replayed->forward);
}

bool EnvelopeTopology::replacePencilRange(const MeshPencil::Binding& binding, std::vector<Intercept> fitted,
                                         Rasterization::SnapshotView prepared, MorphPosition morph) {
    const auto operation = state.history.operation();
    const auto turn = state.currentTurn();
    const MeshPointMembership::Binding captured { binding.target, binding.mesh };
    if (!admitCommand(captured, turn)) {
        return false;
    }
    return membership.replaceRange(captured, { state.dimensions, std::move(prepared), std::move(fitted), std::move(morph) },
            state.source.collider(), [this, captured, turn] {
        return turn.current() && state.source.checked(captured.target, captured.mesh);
    }) && turn.current() && operation.valid();
}

bool EnvelopeTopology::completePencilTopology(const MeshPointMembership::Binding& binding,
                                             const EnvelopeSelectionState::Turn& turn) {
    return complete(binding, turn, true);
}

MeshPointMembership::Counts EnvelopeTopology::operationCounts() const { return membership.operationCounts(); }

}
