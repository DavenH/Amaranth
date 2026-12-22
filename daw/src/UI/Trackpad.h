#pragma once

#include <JuceHeader.h>

#include <optional>

namespace Daw {

// Track physical finger separation, independent of the order of the touches.
class PinchAxis {
public:
    void observe(juce::Point<float> separation);
    bool vertical();
    void reset();

private:
    std::optional<juce::Point<float>> initial;
    juce::Point<float> current;
    std::optional<bool> locked;
};

#if JUCE_MAC
class Trackpad {
public:
    Trackpad(juce::ComponentPeer& peer, PinchAxis& axis);
    ~Trackpad();

private:
    void* monitor = nullptr;
    JUCE_DECLARE_NON_COPYABLE(Trackpad)
};
#endif

}
