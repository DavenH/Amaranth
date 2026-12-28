#pragma once

#include <functional>

class Mesh;

// Captured storage admission. Callbacks must fence owner lifetime and binding
// identity before touching borrowed state; preparation remains with the source.
struct MeshMembershipTarget {
    std::function<Mesh*()> resolve;
    // Selected source preparation may still target an existing preview binding.
    std::function<bool()> current;
    // Interactive continuation also requires the captured mesh to be effective.
    std::function<bool()> effective;
};
