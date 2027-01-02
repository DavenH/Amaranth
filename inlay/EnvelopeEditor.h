#pragma once

#include "Processor.h"
#include "UI/InstrumentTheme.h"

namespace Inlay {

class EnvelopeEditor final : public juce::Component {
public:
    EnvelopeEditor(Processor&, const Amaranth::InstrumentTheme&);
    ~EnvelopeEditor() override;

    void paint(juce::Graphics&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;

private:
    using Point = juce::Point<float>;
    struct Leg {
        Point start, end;
        Amaranth::ControlBend bend;
        bool hasGrip() const;
    };

    struct Target {
        int index = -1;
        bool vertex {};
        bool operator==(const Target& other) const { return index == other.index && vertex == other.vertex; }
    };

    juce::Rectangle<float> plotArea() const;
    void drawGrid(juce::Graphics&, float releaseStart) const;
    float travel() const;
    std::array<Leg, 3> legs() const;
    Target hit(Point) const;
    void finish();

    Processor& synth;
    const Amaranth::InstrumentTheme& theme;
    std::vector<std::unique_ptr<juce::ParameterAttachment>> observers;
    Target hover, active;
    Leg original;
    bool bent {};
    std::array<juce::AudioProcessorParameter*, 2> editing {};
    std::array<float, 2> initial {};
};

}
