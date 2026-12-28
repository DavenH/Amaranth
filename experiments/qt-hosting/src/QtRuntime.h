#pragma once

#include <juce_events/juce_events.h>

#include <memory>

class QtRuntime final : private juce::Timer {
public:
    static std::shared_ptr<QtRuntime> acquire();
    ~QtRuntime() override;
    bool isOnGuiThread() const;

private:
    QtRuntime();
    void timerCallback() override;

    struct State;
    std::unique_ptr<State> state;
};
