#pragma once

#include <array>
#include <cstddef>
#include <functional>

namespace CycleQt {

enum class SelectedCommandKind { Erase, Extrude };

inline constexpr std::array<SelectedCommandKind, 2> selectedCommandKinds {
    SelectedCommandKind::Erase, SelectedCommandKind::Extrude
};

constexpr std::size_t selectedCommandIndex(SelectedCommandKind kind) {
    return static_cast<std::size_t>(kind);
}

// Availability is quiet. Execution delegates to the checked source owner;
// toolkit projections never receive its concrete editor or admission receipt.
struct SelectedCommand {
    std::function<bool()> available;
    std::function<bool()> perform;
};

}
