#pragma once

#include "Playback/Engine.h"
#include "UI/Icons.h"
#include "UI/SpectrumHistory.h"

namespace Daw {

class SpectrumLane {
public:
    SpectrumLane(Engine& engine, const juce::String& id, double bpm);
    ~SpectrumLane();

    bool matches(Engine& engine, double bpm) const;
    void update(OutputClock::Position position = {});
    void setView(SignalMode mode, bool light);
    void paint(juce::Graphics&, juce::Rectangle<int> area, double firstBeat, double span);
    void releaseImage() { display->releaseImage(); }
    juce::RectangleList<int> rasterize(double firstBeat, double beatsPerPixel, int width);
    const juce::Image& image(double firstBeat, double beatsPerPixel, int width);

private:
    const std::weak_ptr<Engine> source;
    const juce::String id;
    const double rate;
    const double tempo;
    std::shared_ptr<Amaranth::StftInput> input;
    Amaranth::StreamingStft stream { 4096, 1024, Amaranth::StreamingStft::Start::PadLeft };
    Amaranth::SpectrumHistory history;
    Amaranth::WaveformHistory waveform;
    float pixelScale = 1.f;
    Amaranth::SignalHistory* display = &history;
};

}
