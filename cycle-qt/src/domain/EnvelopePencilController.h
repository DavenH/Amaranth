#pragma once

#include <optional>

#include "EnvelopeSelectionState.h"
#include "MeshPencil.h"
#include "MeshPointMembership.h"

namespace CycleQt {

class EnvelopeTopology;

// Source phases around one borrowed neutral stroke. Input retains the sole
// physical receipt and continuation; shared Pencil owns path/math/history.
class EnvelopePencilController final {
public:
    using Context = PointInteractionContext;
    using Turn = EnvelopeSelectionState::Turn;
    using Binding = MeshPointMembership::Binding;

    EnvelopePencilController(EnvelopeSelectionState& state, EnvelopeTopology& topology, MeshPencil& pencil);

    bool begin(const Context& context, PencilInteraction::Action action, const Turn& turn);
    bool drag(const Context& context, const Binding& captured, const Turn& turn);
    bool finish(const Context& context, const Binding& captured, bool physicalRelease, const Turn& turn);
    std::optional<bool> prepareReplay();

private:
    EnvelopeSelectionState& state;
    EnvelopeTopology& topology;
    MeshPencil& pencil;
};

}
