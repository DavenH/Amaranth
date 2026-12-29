#pragma once

#include "Algo/FFT.h"

namespace Amaranth {

// One producer, one consumer. Positions are samples on the source timeline.
class StftInput {
public:
    void push(const juce::AudioBuffer<float>& audio, juce::int64 start, bool reset = false,
            juce::uint64 revision = 0, juce::uint64 pass = 0) noexcept;

private:
    friend class StreamingStft;

    static constexpr int frames = 256;
    struct Packet {
        juce::int64 start;
        juce::uint64 revision, pass;
        int count;
        bool reset;
        float samples[2][frames];
    };

    juce::AbstractFifo fifo { 129 };
    Packet packets[129];
    bool discontinuity = true;
};

class StreamingStft {
public:
    // The borrowed power bins start at sampleRate / size. Reset marks a new run.
    using Sink = std::function<void(juce::int64 end, Buffer<float> power, bool reset)>;

    enum class Start { FullWindow, PadLeft };

    explicit StreamingStft(int size = 4096, int hop = 1024, Start start = Start::FullWindow);
    void drain(StftInput& input, const Sink& sink);

    // Borrowed context for shifted waveform bins, valid only inside the sink.
    Buffer<float> windowSamples(int channel) { return Buffer<float>(history, channel); }
    // Borrowed, unwindowed centre hop. Only valid during the sink callback.
    Buffer<float> centreHop(int channel) {
        return windowSamples(channel).section((windowSize() - hop) / 2, hop);
    }
    juce::uint64 pass() const { return currentPass; }
    juce::uint64 revision() const { return currentRevision; }
    int windowSize() const { return window.size(); }
    int hopSize() const { return hop; }

private:
    void consume(const StftInput::Packet& packet, const Sink& sink);
    void analyze();

    const int hop;
    const int padding;
    int filled = 0;
    bool first = true;
    juce::int64 next = -1;
    juce::uint64 currentRevision = 0;
    juce::uint64 currentPass = 0;
    Transform fft;
    juce::AudioBuffer<float> history;
    ScopedAlloc<float> window, work, power, right;
};

}
