#include <utility>

#include <App/SingletonRepo.h>
#include <Curve/Mesh/Mesh.h>
#include <Inter/MeshMembershipPreparation.h>

#include "MeshSurfaceOverlay.h"
#include "SurfaceTopology.h"

namespace CycleQt {

SurfaceTopology::SurfaceTopology(SingletonRepo& repo, SessionHistory& history,
        SurfaceEditEffects& effects, MeshSurfaceOverlay& surface, Hooks hooks) :
        m_library    (repo.get<MeshLibrary>("MeshLibrary"))
    ,   m_history    (history)
    ,   m_effects    (effects)
    ,   m_surface    (surface)
    ,   m_membership (repo, history, std::move(hooks.before), {},
                      std::move(hooks.stored), std::move(hooks.detaching))
    ,   m_candidate  (std::move(hooks.candidate)) {
}

std::optional<SurfaceTopology::Candidate> SurfaceTopology::candidate(MeshPointMembership::Binding binding) const {
    const auto callback = m_candidate;
    return callback ? callback(binding) : std::nullopt;
}

std::optional<MeshPointMembership::Created> SurfaceTopology::create(
        const MeshPointMembership::Binding& binding, const MeshPointMembership::Context& context,
        const std::function<bool()>& stillCurrent) {
    return m_membership.create(binding, context, stillCurrent);
}

std::optional<MeshPointMembership::AxeOutcome> SurfaceTopology::axe(const MeshPointMembership::Binding& binding,
        const Dimensions& dimensions, const MorphPosition& morph, MeshSurfaceCut::Segment segment,
        std::shared_ptr<CollisionDetector> collision, const std::function<bool()>& stillCurrent) {
    return m_membership.axe(binding, dimensions, morph, segment, std::move(collision), stillCurrent);
}

SurfaceTopology::CommandResult SurfaceTopology::erase(MeshPointMembership::Binding binding,
        std::shared_ptr<CollisionDetector> collision, SurfaceEditEffects::Completion input, View view) {
    auto* effects = &m_effects;
    auto* history = &m_history;
    const auto current = view.current;
    const bool accepted = m_membership.eraseSelected(binding, std::move(collision), current);
    return finishCommand(binding, accepted, input, std::move(view), effects, history);
}

SurfaceTopology::CommandResult SurfaceTopology::connect(MeshPointMembership::Binding binding,
        const MeshSurfaceConnection::Context& context, std::shared_ptr<CollisionDetector> collision,
        SurfaceEditEffects::Completion input, View view) {
    auto* effects = &m_effects;
    auto* history = &m_history;
    const auto current = view.current;
    const bool accepted = m_membership.connectSelected(binding, context, std::move(collision), current);
    return finishCommand(binding, accepted, input, std::move(view), effects, history);
}

SurfaceTopology::CommandResult SurfaceTopology::extrude(MeshPointMembership::Binding binding,
        const SurfaceExtrusion::Context& context, std::shared_ptr<CollisionDetector> collision,
        SurfaceEditEffects::Completion input, View view) {
    auto* effects = &m_effects;
    auto* history = &m_history;
    const auto current = view.current;
    auto outcome = m_membership.extrudeSelected(binding, context, std::move(collision), current);
    auto result = finishCommand(binding, outcome.has_value(), input, std::move(view), effects, history);
    if (outcome) {
        result.selected = std::move(outcome->selected);
    }
    return result;
}

SurfaceTopology::CommandResult SurfaceTopology::finishCommand(const MeshPointMembership::Binding& binding,
        bool accepted, SurfaceEditEffects::Completion input, View view,
        SurfaceEditEffects* effects, SessionHistory* history) {
    const auto current = std::move(view.current);
    const auto alive = std::move(view.alive);
    const auto unprepared = std::move(view.unprepared);
    const auto captureSource = std::move(view.source);
    if (!current()) {
        if ((accepted || input.refreshRequested) && alive() && unprepared) {
            unprepared(binding.target);
        }
        return { accepted, false };
    }
    if (!accepted) {
        if (history->active()) {
            if (input.refreshRequested && unprepared) {
                unprepared(binding.target);
            }
            return {};
        }
        if (input.refreshRequested) {
            auto source = captureSource();
            if (!current()) {
                return {};
            }
            const bool resumed = effects->resumeRetiredCompletion(input, std::move(source));
            if (!current()) {
                return {};
            }
            if (resumed) {
                effects->flushPending();
            } else if (unprepared) {
                unprepared(binding.target);
            }
            if (!current()) {
                return {};
            }
        }
        return { false, true };
    }
    return { true, false, true };
}

bool SurfaceTopology::complete(MeshPointMembership::Binding binding, bool forward, bool removal, bool initial,
        View view, std::optional<SurfaceEditEffects::Completion> input, bool preserveInitialSelection) {
    // Snapshot stable collaborators before the first foreign callback. The
    // existing owner guard fences every later dereference after a callout.
    auto* library = &m_library;
    auto* effects = &m_effects;
    auto* surface = &m_surface;
    const auto admitted = [alive = view.alive, library, binding] {
        return alive() && library->isLayerTarget(binding.target)
                && library->getMesh(binding.target.group, binding.target.layer) == binding.mesh;
    };
    bool prepared = true;
    const auto current = [&] { return prepared && admitted() && view.current(); };
    if (current()) {
        m_pending = true;
    }
    if (initial && current()) {
        prepared = view.clearSelection();
    }
    if (input && input->refreshRequested && current()) {
        // A held gesture's original Restore/Update is drained after detachment
        // and before the membership roles consume their query slots.
        auto source = view.source();
        if (current()) {
            prepared = effects->resumeRetiredCompletion(*input, std::move(source));
        }
    }
    MeshMembershipPreparation::Hooks hooks;
    hooks.admitted = admitted;
    hooks.current = current;
    hooks.clearSelection = [&] { prepared = view.clearSelection(); };
    hooks.prepareRaw = [&] { prepared = view.raw && view.raw(); };
    hooks.validateAndLocate = [binding, surface] {
        binding.mesh->validate();
        surface->locateRetained();
    };
    hooks.validateStorage = [binding] { binding.mesh->validate(); };
    for (const auto role : MeshMembershipPreparation::order(forward)) {
        MeshMembershipPreparation::prepare(role, removal, hooks, preserveInitialSelection);
    }
    if (!admitted()) {
        return false;
    }
    if (!current()) {
        view.unprepared(binding.target);
        return true;
    }
    // Only the owning successor follows the old query slots' complete roles.
    auto source = view.source();
    if (!admitted()) {
        return false;
    }
    if (!current()) {
        view.unprepared(binding.target);
        return true;
    }
    return effects->adoptPreparedTarget(binding.target, std::move(source), view.unprepared);
}

std::optional<MeshPointMembership::Replay> SurfaceTopology::takeReplayedTarget() {
    return m_membership.takeReplayedTarget();
}

void SurfaceTopology::published() { m_pending = false; }
void SurfaceTopology::retire() { m_pending = false; }

}
