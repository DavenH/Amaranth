#include "MeshMembershipPreparation.h"

namespace MeshMembershipPreparation {
namespace {

void prepareVertices(bool removal, const Hooks& hooks) {
    if (!hooks.current()) {
        return;
    }
    if (removal) {
        hooks.clearSelection();
    }
    if (hooks.current()) {
        hooks.prepareRaw();
    }
}

void prepareCube(const Hooks& hooks, bool preserveSelectionOnInitialUpdate, bool haveUndone) {
    if (!hooks.admitted()) {
        return;
    }
    if (!hooks.current()) {
        hooks.validateStorage();
        return;
    }
    if (!preserveSelectionOnInitialUpdate || haveUndone) {
        hooks.clearSelection();
    }
    if (!hooks.current()) {
        return;
    }
    hooks.validateAndLocate();
}

}

// Own callbacks across a clear observer that can retire their original owner.
// NOLINTNEXTLINE(performance-unnecessary-value-param)
void prepare(Role role, bool removal, Hooks hooks,
             bool preserveSelectionOnInitialUpdate, bool haveUndone) {
    switch (role) {
        case Role::Vertices:
            prepareVertices(removal, hooks);
            return;
        case Role::Cube:
            prepareCube(hooks, preserveSelectionOnInitialUpdate, haveUndone);
            return;
    }
}

std::array<Role, 2> order(bool forward) noexcept {
    return forward ? std::array<Role, 2> { Role::Vertices, Role::Cube }
                   : std::array<Role, 2> { Role::Cube, Role::Vertices };
}

}
