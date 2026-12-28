#pragma once

#include <array>
#include <functional>

// Original C1 membership preparation roles. Storage, scheduling, history and
// source implementations remain with the caller; this core owns their sequence.
namespace MeshMembershipPreparation {

enum class Role { Vertices, Cube };

struct Hooks {
    // Required quiet queries. Current includes the captured target's admission;
    // an admitted noncurrent target may still validate its durable storage.
    std::function<bool()> admitted;
    std::function<bool()> current;

    // Required source operations. Clear may notify foreign observers; the
    // original repeated current query fences every subsequent operation.
    std::function<void()> clearSelection;
    std::function<void()> prepareRaw;
    std::function<void()> validateAndLocate;
    std::function<void()> validateStorage;
};

// Preserve the first cut selection through initial queued roles; Undo retires it
// for every later delivery, including an already-pending initial role.
void prepare(Role role, bool removal, Hooks hooks,
             bool preserveSelectionOnInitialUpdate = false, bool haveUndone = false);
std::array<Role, 2> order(bool forward) noexcept;

}
