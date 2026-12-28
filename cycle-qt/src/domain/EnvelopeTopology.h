#pragma once

#include <optional>

#include "EnvelopeSelectionState.h"
#include "MeshPointMembership.h"
#include "MeshPencil.h"

namespace CycleQt {

// Structural commands and captured-source completion. The facade owns this
// service for the session; physical receipts and their Turn stay with Input.
class EnvelopeTopology final {
public:
    struct Creation {
        MeshPointMembership::Binding binding;
        MeshPointDrag::Origin origin;
        Vertex* vertex {};
        VertCube* cube {};
    };

    explicit EnvelopeTopology(EnvelopeSelectionState& state, MeshPointMembership::Before before = {},
                              MeshPointMembership::BeforeDetaching beforeDetaching = {});
    std::optional<Creation> create(const PointInteractionContext& context,
                                  const EnvelopeSelectionState::Turn& turn);
    bool completeCreation(const Creation& creation, const EnvelopeSelectionState::Turn& turn);
    bool canEraseSelected() const;
    bool eraseSelected(const MeshPointMembership::Binding& binding,
                       const EnvelopeSelectionState::Turn& turn);
    bool replacePencilRange(const MeshPencil::Binding& binding, std::vector<Intercept> fitted,
                           Rasterization::SnapshotView prepared, MorphPosition morph);
    bool completePencilTopology(const MeshPointMembership::Binding& binding,
                                const EnvelopeSelectionState::Turn& turn);
    std::optional<bool> prepareReplay();
    MeshPointMembership::Counts operationCounts() const;

private:
    bool commandCurrent(const MeshPointMembership::Binding& binding,
                        const EnvelopeSelectionState::Turn& turn) const;
    bool admitCommand(const MeshPointMembership::Binding& binding, const EnvelopeSelectionState::Turn& turn);
    MeshPointMembership::Preparation beforeMutation(
            const MeshPointMembership::Binding& binding, bool interactive);
    bool complete(const MeshPointMembership::Binding& binding,
                  const EnvelopeSelectionState::Turn& turn, bool forward);

    EnvelopeSelectionState& state;
    MeshPointMembership::Before before;
    MeshPointMembership membership;
};

}
