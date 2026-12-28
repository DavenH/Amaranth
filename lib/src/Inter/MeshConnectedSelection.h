#pragma once

#include <cstddef>
#include <vector>

class Vertex;

// Original primary-pole loop search followed by its connected-component fallback.
// Callers retain admitted vertex/owner storage and own locks and publication.
namespace MeshConnectedSelection {

struct Counts {
    std::size_t loopCalls {};
    std::size_t loopOwnerVisits {};
    std::size_t closureHits {};
    std::size_t connectedCalls {};
    std::size_t connectedOwnerVisits {};
    std::size_t fallbackPasses {};
};

// Replaces selected in original owner order. A null current clears selection.
// Counters accumulate actual traversed entries, without scanning mesh storage.
void selectPrimary(std::vector<Vertex*>& selected, Vertex* current, int primaryDimension, Counts* work = nullptr);

}
