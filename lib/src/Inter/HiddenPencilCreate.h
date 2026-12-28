#pragma once

#include <optional>
#include <vector>

#include "Dimensions.h"
#include "MeshPointCreation.h"
#include "../Curve/Mesh/MeshCubeReplacement.h"

// A prepared, quiet hidden Pencil command. The host retains fitted points and
// the owning prepared source, including removed interpolation sources, until
// apply finishes. No callback may mutate membership during preparation.
class HiddenPencilCreate final {
public:
    struct Context {
        const std::vector<Intercept>& fitted;
        const std::vector<Intercept>& intercepts;
        MorphPosition interactionMorph;
        MorphPosition box;
        Dimensions dimensions;
        bool wraps {};
    };

    static std::optional<HiddenPencilCreate> prepare(const Mesh& mesh, const Context& context,
                                                   MeshCubeRemoval::Counts* work = nullptr);
    std::optional<MeshCubeReplacement> apply(Mesh& mesh, const Context& context,
            const MeshPointCreation::Adjust& adjust = {}, const MeshBeforeDetaching& detaching = {},
            std::size_t* normalizationVisits = nullptr);
    const std::optional<MeshCubeRemoval>& removed() const { return removal; }

private:
    HiddenPencilCreate(const Mesh& mesh, std::optional<MeshCubeRemoval> removal);

    const Mesh* target;
    std::optional<MeshCubeRemoval> removal;
};
