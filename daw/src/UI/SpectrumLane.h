#pragma once

#include "Playback/Engine.h"
#include "UI/SpectrumHistory.h"

namespace Daw {

class SpectrumLane {
public:
    SpectrumLane(Engine& engine, const juce::String& id, double bpm);
    ~SpectrumLane();

    void suspend();
    bool matches(Engine& engine, double bpm) const;
    juce::RectangleList<int> update(double firstBeat, double beatsPerPixel, int width);
    const juce::Image& image(double firstBeat, double beatsPerPixel, int width);

private:
    void drain();
    juce::RectangleList<int> rasterize(double firstBeat, double beatsPerPixel, int width);

    const std::weak_ptr<Engine> source;
    const juce::String id;
    const double rate;
    const double tempo;
    std::shared_ptr<Amaranth::StftInput> input;
    Amaranth::StreamingStft stream { 4096, 1024, Amaranth::StreamingStft::Start::PadLeft };
    Amaranth::SpectrumHistory history;
};

}
