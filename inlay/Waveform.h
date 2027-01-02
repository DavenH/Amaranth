#pragma once

#include "KeyMap.h"

namespace Inlay {

class Waveform final : public juce::Component {
public:
    explicit Waveform(const Amaranth::InstrumentTheme& palette) : theme(palette) {}
    void setZone(Zone*);
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    std::function<void()> changed;
    float cursor = -1.f;

private:
    void prepare();

    const Amaranth::InstrumentTheme& theme;
    Zone* zone {};
    std::shared_ptr<const Sample> source;
    juce::Image image, shadow;
    juce::Path pitch;
    juce::ThreadPool workers { 1 };
    int revision {};
    int original {};
    bool left {};
    bool dragging {};
};

}
