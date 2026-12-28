#pragma once

#include <utility>

// Hosts rearm their GUI timer for holdMilliseconds after every publication,
// including an identical value. Expiry hides the indicator, not its last value.
struct SliderFeedbackState {
    static constexpr int holdMilliseconds = 2000;

    void publish(float value) noexcept;
    bool expire() noexcept;

    bool drawsValue {};
    float currentValue {};
};

inline void SliderFeedbackState::publish(float value) noexcept {
    currentValue = value;
    drawsValue = true;
}

inline bool SliderFeedbackState::expire() noexcept {
    return std::exchange(drawsValue, false);
}
