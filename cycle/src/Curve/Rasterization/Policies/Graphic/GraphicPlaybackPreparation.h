#pragma once

#include <array>

#include "GraphicPolicies.h"

class GraphicRasterizer;
class SingletonRepo;

namespace Cycle::Rasterization {

// PlaybackPanel's original graphical primary-position update. The accepted
// coordinate and any upstream Scratch grids must already be published by their
// owners. Each rasterizer resolves its own morph/Scratch position before seeding.
class GraphicPlaybackPreparation final {
public:
    enum class Domain { Time, Magnitude, Phase };

    struct Captured {
        std::array<GraphicMorphPositionPolicy::Context, 3> contexts;
        bool scratchInputsPending {};
    };

    // Owning semantic-event facts, including the then-current Scratch lookup.
    // Both operations take the existing source/calculation gates. No geometry,
    // guide tables or source grids are prepared, and no later routing is queried.
    // Pending prior inputs defer only the captured channel's lookup until apply.
    static Captured capture(SingletonRepo& repo, bool scratchInputsPending = false);
    static void applySeeds(SingletonRepo& repo, const Captured& captured);

    // Preserve the unselected roles' playback seed state without rendering their geometry.
    static void pullAndSeed(GraphicRasterizer& rasterizer, Domain domain);
    static void update(GraphicRasterizer& rasterizer, Domain domain);

private:
    static void apply(GraphicRasterizer& rasterizer, Domain domain,
                      const GraphicMorphPositionPolicy::Context& context);
};

}
