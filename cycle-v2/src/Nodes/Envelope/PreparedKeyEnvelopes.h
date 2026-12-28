#pragma once

#include <array>

#include <App/AppConstants.h>
#include <Curve/Rasterization/EnvelopeMaterialization.h>

namespace CycleV2 {

struct GraphExecutionPlan;

// Immutable playback data shared by all voices of one prepared graph.
class PreparedKeyEnvelopes {
public:
    struct Entry {
        float red {};
        Rasterization::RenderResult display;
        Rasterization::RenderResult loop;
        Rasterization::EnvelopeMaterializationResult markers;
    };

    static void prepare(GraphExecutionPlan& plan);
    const Entry* find(const MorphPosition& morph) const;

private:
    static constexpr int keyCount = Constants::HighestMidiNote - Constants::LowestMidiNote + 1;
    bool build(const Rasterization::RealtimeEnvelopePlan& plan);

    float time {};
    std::array<Entry, keyCount> entries;
};

}
