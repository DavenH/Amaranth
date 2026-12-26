#include <catch2/catch_test_macros.hpp>

#include "Playback/Nodes.h"
#include "UI/SpectrumHistory.h"

namespace {

using namespace juce;
using namespace Amaranth;

TEST_CASE("Channel power survives stereo cancellation and follows the live fader", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    Daw::Timeline clock;
    Daw::Level channel(&clock);
    channel.spectrum = std::make_shared<StftInput>();
    StreamingStft stream(1024, 256);
    AudioBuffer<float> samples(2, 128);
    MidiBuffer midi;
    auto send = [&](int blocks) {
        for (int i = 0; i < blocks; ++i) {
            for (int j = 0; j < 128; ++j) {
                const float tone = std::sin(MathConstants<float>::twoPi * j / 32);
                samples.setSample(0, j, tone);
                samples.setSample(1, j, -tone);
            }
            channel.processBlock(samples, midi);
            clock.sample += 128;
        }
    };
    channel.setMix(0.f, 0.f);
    send(8);
    clock.playing = true;
    send(10);
    int frames = 0;
    stream.drain(*channel.spectrum, [&](int64 end, Buffer<float> power, bool reset) {
        REQUIRE(reset == (frames == 0));
        REQUIRE(end == 2048 + frames * 256);
        REQUIRE(power[31] > 0.999f);
        REQUIRE(power[31] < 1.001f);
        REQUIRE(power[42] < 1.e-6f);
        ++frames;
    });
    REQUIRE(frames == 2);
    channel.set(Daw::Tree("track"), true);
    clock.sample = 0;
    send(8);
    stream.drain(*channel.spectrum, [&](int64 end, Buffer<float> power, bool reset) {
        REQUIRE(reset);
        REQUIRE(end == 1024);
        REQUIRE(power.max() == 0.f);
        ++frames;
    });
    REQUIRE(frames == 3);
}

TEST_CASE("A stalled spectrum consumer drops input and restarts without mixing windows", "[daw][spectrum]") {
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256, StreamingStft::Start::PadLeft);
    AudioBuffer<float> burst(1, 65536);
    FloatVectorOperations::fill(burst.getWritePointer(0), 0.5f, burst.getNumSamples());
    input->push(burst, 0);
    int64 last = 0;
    stream.drain(*input, [&](int64 end, Buffer<float>, bool) { last = end; });
    REQUIRE(last > 0);
    REQUIRE(last < burst.getNumSamples());

    AudioBuffer<float> silence(1, 640);
    silence.clear();
    input->push(silence, burst.getNumSamples());
    int received = 0;
    stream.drain(*input, [&](int64 end, Buffer<float> power, bool reset) {
        REQUIRE(reset);
        REQUIRE(end == burst.getNumSamples() + 640);
        REQUIRE(power.max() == 0.f);
        ++received;
    });
    REQUIRE(received == 1);
}

TEST_CASE("Spectrum history preserves peaks at zoom out and expires wrapped columns", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    StreamingStft stream(1024, 256);
    SpectrumHistory history(stream, 48000., { 32, 4 });
    ScopedAlloc<float> power(511);
    power.zero();
    auto visible = [&](int x) {
        for (int y = 0; y < 32; ++y) {
            if (history.image().getPixelAt(x, y).getAlpha() > 0) {
                return true;
            }
        }
        return false;
    };
    auto append = [&](int column) {
        history.append(384 + column * 256, power, column == 1);
    };
    append(1);
    power[31] = 1.f;
    append(2);
    power.zero();
    append(3);
    history.update(0., 256., 8);
    REQUIRE_FALSE(visible(0));
    REQUIRE(visible(1));
    REQUIRE_FALSE(visible(2));
    REQUIRE(history.update(0., 256., 8).isEmpty());
    history.update(0., 1024., 8);
    REQUIRE(visible(0));
    append(4);
    append(5);
    history.update(0., 1024., 8);
    REQUIRE(visible(0));
    append(6);
    const auto dirty = history.update(0., 1024., 8);
    REQUIRE(dirty.getBounds().getWidth() == 2);
    REQUIRE_FALSE(visible(0));
}
}
