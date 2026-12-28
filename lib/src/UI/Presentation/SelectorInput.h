#pragma once

#include <optional>

namespace SelectorInput {

inline constexpr float defaultWheelThreshold = 0.2f;
inline constexpr float layerWheelThreshold = 0.42f;

struct State {
    int indexDragged {};
    float wheelDeltaAccum {};
};

int constrainedIndex(int requested, int count);
void preview(State& state, int current, int count, int offset);
void drag(State& state, int current, int count, int distanceY);
std::optional<int> release(State& state, int current, int count);

// Original wheel accumulation, including one threshold per event. A host that
// publishes preview feedback before commit can use the offset step directly.
std::optional<int> wheelOffset(State& state, float deltaY, bool inertial, float threshold);
std::optional<int> wheel(State& state, int current, int count,
                         float deltaY, bool inertial, float threshold);

}
