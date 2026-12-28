#include <type_traits>

#include <UI/Presentation/UndoHistoryPresentation.h>

#include "MeshMembershipChange.h"

namespace {

MeshMembershipChange::HistoryFacts factsForCounts(
        std::size_t cubes, std::size_t vertices, bool removal, bool preserve = false) {
    const auto count = static_cast<std::ptrdiff_t>(vertices);
    return { removal ? -count : count, removal, cubes == 0, preserve };
}

}

MeshMembershipChange::Metadata MeshMembershipChange::describe(const Operation& operation) {
    return std::visit([](const auto& delta) -> Metadata {
        if (!delta) {
            return {};
        }
        using Delta = typename std::decay_t<decltype(delta)>::element_type;
        Metadata result;
        if constexpr (std::is_same_v<Delta, MeshCubeInsertion>) {
            result.description = UndoHistoryPresentation::line(false);
            result.history = factsForCounts(1, delta->vertices().size(), false);
        } else if constexpr (std::is_same_v<Delta, MeshRemovalOperation>) {
            result.description = UndoHistoryPresentation::line(true);
            result.history = factsForCounts(delta->cubes().size(), delta->vertices().size(), true);
            result.replay.removal = true;
        } else {
            result.description = UndoHistoryPresentation::cubeChange(delta->beforeCubeCount(), delta->afterCubeCount());
            if constexpr (std::is_same_v<Delta, MeshCubeReplacement>) {
                const auto difference = static_cast<std::ptrdiff_t>(delta->afterVertexCount())
                        - static_cast<std::ptrdiff_t>(delta->beforeVertexCount());
                result.history = { difference, difference < 0,
                                   delta->beforeCubeCount() == delta->afterCubeCount(), false,
                                   UndoHistoryPresentation::pencilDraw };
                result.replay = { true, true };
            } else if constexpr (std::is_same_v<Delta, SurfaceAxeOperation>) {
                const auto* changed = delta->hasCut() ? delta->created() : delta->detached(true);
                result.history = factsForCounts(changed != nullptr ? changed->cubes().size() : 0,
                        changed != nullptr ? changed->vertices().size() : 0, delta->removal(), true);
                result.replay.removal = delta->removal();
            } else if constexpr (std::is_same_v<Delta, MeshSurfaceConnection>) {
                result.history = factsForCounts(delta->added().cubes().size(), delta->added().vertices().size(), false);
            } else {
                std::size_t cubes {};
                std::size_t vertices {};
                for (const auto& connection : delta->connections()) {
                    cubes += connection.added().cubes().size();
                    vertices += connection.added().vertices().size();
                }
                result.history = factsForCounts(cubes, vertices, false, true);
            }
        }
        return result;
    }, operation);
}

bool MeshMembershipChange::isApplied(const Mesh& mesh) const {
    return std::visit([&](const auto& delta) { return delta && delta->isApplied(mesh); }, operation);
}

bool MeshMembershipChange::canWrite(const Mesh& mesh, bool forward) const {
    return std::visit([&](const auto& delta) {
        return delta && (forward ? delta->canRedo(mesh) : delta->canUndo(mesh));
    }, operation);
}

bool MeshMembershipChange::write(Mesh& mesh, bool forward,
        const MeshBeforeDetaching& detaching, ReplayCounts* work) const {
    return std::visit([&](auto& delta) {
        if (!delta) {
            return false;
        }
        using Delta = typename std::decay_t<decltype(delta)>::element_type;
        if constexpr (std::is_same_v<Delta, MeshCubeInsertion>) {
            return forward ? delta->redo(mesh) : delta->undo(mesh, detaching);
        } else if constexpr (std::is_same_v<Delta, MeshCubeReplacement>) {
            return forward ? delta->redo(mesh, detaching) : delta->undo(mesh, detaching);
        } else if constexpr (std::is_same_v<Delta, MeshRemovalOperation>) {
            auto* counts = work != nullptr ? &work->removal : nullptr;
            return forward ? delta->redo(mesh, counts, detaching) : delta->undo(mesh, counts);
        } else if constexpr (std::is_same_v<Delta, SurfaceAxeOperation>) {
            auto* cut = work != nullptr ? &work->cut : nullptr;
            auto* noHit = work != nullptr ? &work->noHit : nullptr;
            return forward ? delta->redo(mesh, detaching, cut, noHit) : delta->undo(mesh, detaching, cut, noHit);
        } else if constexpr (std::is_same_v<Delta, MeshSurfaceConnection>) {
            auto* counts = work != nullptr ? &work->connection : nullptr;
            return forward ? delta->redo(mesh, detaching, counts) : delta->undo(mesh, detaching, counts);
        } else {
            auto* counts = work != nullptr ? &work->extrusion : nullptr;
            return forward ? delta->redo(mesh, detaching, counts) : delta->undo(mesh, detaching, counts);
        }
    }, operation);
}
