#include "JuceHeader.h"

#include "SelectorInput.h"

namespace SelectorInput {

int constrainedIndex(int requested, int count) {
    return count > 0 ? juce::jlimit(0, count - 1, requested) : -1;
}

void preview(State& state, int current, int count, int offset) {
    state.indexDragged = count > 0 ? constrainedIndex(current + offset, count) - current : 0;
}

void drag(State& state, int current, int count, int distanceY) {
    preview(state, current, count, -(distanceY * count) / 60);
}

std::optional<int> release(State& state, int current, int count) {
    if (state.indexDragged == 0) {
        return {};
    }
    const int selected = constrainedIndex(current + state.indexDragged, count);
    state.indexDragged = 0;
    return selected >= 0 ? std::optional<int>(selected) : std::nullopt;
}

std::optional<int> wheelOffset(State& state, float deltaY, bool inertial, float threshold) {
    if (inertial || juce::approximatelyEqual(deltaY, 0.0f)) {
        return {};
    }
    if ((state.wheelDeltaAccum > 0.f && deltaY < 0.f) || (state.wheelDeltaAccum < 0.f && deltaY > 0.f)) {
        state.wheelDeltaAccum = 0.f;
    }
    state.wheelDeltaAccum += deltaY;
    if (state.wheelDeltaAccum < threshold && state.wheelDeltaAccum > -threshold) {
        return {};
    }
    const int direction = state.wheelDeltaAccum > 0.f ? 1 : -1;
    state.wheelDeltaAccum -= direction * threshold;
    return direction;
}

std::optional<int> wheel(State& state, int current, int count, float deltaY, bool inertial, float threshold) {
    const auto offset = wheelOffset(state, deltaY, inertial, threshold);
    if (!offset.has_value()) {
        return {};
    }
    preview(state, current, count, *offset);
    return release(state, current, count);
}

}
