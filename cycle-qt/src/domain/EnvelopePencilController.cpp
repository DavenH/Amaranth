#include "EnvelopePencilController.h"
#include "EnvelopeTopology.h"

namespace CycleQt {

EnvelopePencilController::EnvelopePencilController(
        EnvelopeSelectionState& state, EnvelopeTopology& topology, MeshPencil& pencil) :
        state    (state)
    ,   topology (topology)
    ,   pencil   (pencil) {
}

bool EnvelopePencilController::begin(const Context& context, PencilInteraction::Action action, const Turn& turn) {
    if (!turn.current() || !state.admitted() || !state.source.publication().envelope) {
        return false;
    }
    state.view.position(context);
    return pencil.begin(state.source.pencilBinding(), state.view.pointer().world, action);
}

bool EnvelopePencilController::drag(const Context& context, const Binding& captured, const Turn& turn) {
    const auto operation = state.history.operation();
    if (!turn.current() || !state.admitted() || !state.source.checked(captured.target, captured.mesh)
            || !pencil.active()) {
        return false;
    }
    state.view.position(context);
    MeshPencil::Movement movement;
    PointListInteraction::Effects phase;
    bool prepared {};
    {
        const juce::ScopedLock gate(state.audio);
        if (!pencil.creating() && state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.admitted()
                || !state.source.checked(captured.target, captured.mesh) || !pencil.active()) {
            return false;
        }
        movement = pencil.update(state.view.pointer().world, state.source.pencilContext(context));
        if (!movement.valid) {
            return false;
        }
        phase = state.source.effects(PointListInteraction::Phase::Movement,
                movement.prepareLocal, movement.firstMove, false);
        prepared = state.applyPhase(captured.target, captured.mesh, phase);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback({ captured.target, prepared, phase.globalRefresh, false, false });
    }
    return turn.current() && operation.valid();
}

bool EnvelopePencilController::finish(
        const Context& context, const Binding& captured, bool physicalRelease, const Turn& turn) {
    const auto operation = state.history.operation();
    if (!turn.current() || !state.source.checked(captured.target, captured.mesh)
            || (physicalRelease && !state.admitted()) || !pencil.active()) {
        return false;
    }
    std::optional<MeshPencil::Completion> result;
    std::vector<VertCube*> markerOwners;
    std::optional<EnvelopeMarkerEditing::SelectionFacts> markerSelection;
    if (pencil.creating()) {
        if (physicalRelease) {
            const juce::ScopedLock gate(state.audio);
            markerSelection = state.source.captureMarkerSelection(markerOwners);
        }
        // Fitting stays outside audio exclusion; the topology owner locks its
        // accepted storage write. The neutral child retains its last pointer.
        result = pencil.finish(state.source.pencilContext(context), !physicalRelease);
    } else {
        const juce::ScopedLock gate(state.audio);
        if (state.source.readLatestPrepared()) {
            state.copyPreparedGeometry(false);
        }
        if (!turn.current() || !operation.valid() || !state.source.checked(captured.target, captured.mesh)
                || !pencil.active()) {
            return false;
        }
        result = pencil.finish(state.source.pencilContext(context), !physicalRelease);
    }
    if (!turn.current() || !operation.valid() || !result || !result->accepted
            || !state.source.checked(captured.target, captured.mesh)) {
        return false;
    }
    if (result->membershipChanged) {
        {
            const juce::ScopedLock gate(state.audio);
            if (physicalRelease) {
                state.source.finishMarkers(captured.target, captured.mesh, markerSelection);
            }
        }
        return turn.current() && operation.valid() && topology.completePencilTopology(captured, turn);
    }
    EnvelopeSelectionChange completion;
    {
        const juce::ScopedLock gate(state.audio);
        completion = state.completeCoordinateRelease(captured.target, captured.mesh,
                { result->prepareLocal, result->releaseIntent, false, result->recorded },
                physicalRelease);
    }
    if (!turn.current() || !operation.valid()) {
        return false;
    }
    const auto callback = state.completed;
    if (callback) {
        callback(completion);
    }
    return turn.current() && operation.valid();
}

std::optional<bool> EnvelopePencilController::prepareReplay() {
    const auto replayed = pencil.takeReplayedTarget();
    return replayed ? std::optional<bool>(state.prepareReplay(replayed)) : std::nullopt;
}

}
