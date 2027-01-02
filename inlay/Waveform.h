#pragma once

#include "KeyMap.h"

namespace Inlay {

class Waveform final :
        public juce::Component
    ,   private juce::Timer {
public:
    Waveform(const Processor& processor, const Amaranth::InstrumentTheme& palette) :
            synth(processor)
        ,   theme(palette) {}
    void setZone(Zone*);
    void paintEnvelope(juce::Graphics&, juce::Rectangle<float>) const;
    void showEnvelope(bool);
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;

    std::function<void()> changed;
    std::function<void()> trimMoved;
    std::function<void(int)> listen;
    static juce::String timeLabel(double seconds, double interval);
    static juce::String trimLabel(double seconds, double interval);
    bool overlay {};
    float cursor = -1.f;

private:
    enum class Handle { None, Start, End };
    void timerCallback() override;
    void prepare();
    juce::Rectangle<float> plotArea() const;
    float xAt(int frame) const;
    Handle handleAt(juce::Point<float> point) const;
    void hover(Handle);

    const Processor& synth;
    const Amaranth::InstrumentTheme& theme;
    Zone* zone {};
    std::shared_ptr<const Sample> source;
    juce::Image image, shadow;
    juce::Path pitch;
    juce::ThreadPool workers { 1 };
    int revision {};
    int original {};
    Handle hovered = Handle::None;
    Handle dragging = Handle::None;
};

}
