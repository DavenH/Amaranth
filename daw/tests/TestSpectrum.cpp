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

TEST_CASE("Quarter-bin pairs distribute crossings by overlap before normalization", "[daw][spectrum][density]") {
    ScopedAlloc<float> samples(21);
    ScopedAlloc<float> field(5 * 9);
    PairedWaveformDensity sampler(9);

    // Four passages at row 3.5. Both shifted bins cover row 3 by 75%.
    samples.set(0.125f);
    field.zero();
    sampler.addTrace(samples, 0., 4., field);
    const auto centre = field.section(2 * 9, 9);
    REQUIRE(centre[2] == 0.5f);
    REQUIRE(centre[3] == 3.f);
    REQUIRE(centre[4] == 0.5f);
    REQUIRE(centre.sum() == 4.f);

    // A two-segment impulse fully traverses row 1 in both time phases.
    samples.zero();
    samples[10] = 1.f;
    field.zero();
    sampler.addTrace(samples, 0., 4., field);
    REQUIRE(field[1] == 0.f);
    REQUIRE(field[9 + 1] == 0.25f);
    REQUIRE(centre[1] == 1.5f);
    REQUIRE(field[3 * 9 + 1] == 0.25f);
    REQUIRE(field[4 * 9 + 1] == 0.f);
}

TEST_CASE("Detailed density tiles agree with a continuous stereo render at fractional zoom",
        "[daw][spectrum][density]") {
    ScopedAlloc<float> samples(1551);
    samples.zero();
    samples[774] = 1.f;
    samples[775] = -0.75f;
    samples[776] = 0.5f;
    constexpr int rows = 47;
    constexpr double step = 3.03125;
    ScopedAlloc<float> whole(512 * rows);
    ScopedAlloc<float> tiles(whole.size());
    PairedWaveformDensity sampler(rows);
    whole.zero();
    tiles.zero();
    for (float gain : { 0.75f, 0.5f }) {
        sampler.addTrace(samples, 0., step, whole, gain);
        for (int x : { 0, 256 }) {
            sampler.addTrace(samples, x * step, step, tiles.section(x * rows, 256 * rows), gain);
        }
    }
    REQUIRE(whole[255 * rows + 12] > 0.f);
    REQUIRE(whole[256 * rows + 12] > 0.f);
    REQUIRE(std::equal(whole.begin(), whole.end(), tiles.begin()));
}

TEST_CASE("Master density preserves stereo excursions, fades old takes and replaces replayed silence", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256, StreamingStft::Start::PadLeft);
    WaveformHistory history(stream, 41);
    AudioBuffer<float> audio(2, 896);
    for (int i = 0; i < audio.getNumSamples(); ++i) {
        const float level = i % 2 ? 0.5f : -0.5f;
        audio.setSample(0, i, level);
        audio.setSample(1, i, -level);
    }
    auto play = [&](uint64 revision) {
        input->push(audio, 0, true, revision);
        stream.drain(*input, [&](int64 end, Buffer<float>, bool) { history.write(end, stream); });
        return history.update(0., 256., 8);
    };
    play(0);
    const auto alpha = [&](int x, int y) { return history.image().getPixelAt(x, y).getAlpha(); };
    REQUIRE(alpha(0, 9) == 0);
    REQUIRE(alpha(0, 10) > 0);
    REQUIRE(alpha(0, 30) > 0);
    REQUIRE(alpha(0, 31) == 0);
    REQUIRE(alpha(2, 20) == 0);
    const int fresh = alpha(0, 20);
    history.setCurrentRevision(1);
    history.update(0., 256., 8);
    REQUIRE(alpha(0, 20) < fresh / 2);
    REQUIRE(alpha(0, 20) > 0);
    audio.setSize(2, 640);
    audio.clear();
    REQUIRE(play(1).getBounds() == Rectangle<int>(0, 0, 1, 41));
    REQUIRE(alpha(0, 20) == 0);
    REQUIRE(alpha(1, 20) > 0);
    history.update(256., 128., 8);
    REQUIRE(alpha(0, 20) > 0);
    REQUIRE(alpha(2, 20) == 0);
}

TEST_CASE("Waveform coverage follows individual pixels inside a hop and after an unaligned replay", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256, StreamingStft::Start::PadLeft);
    WaveformHistory history(stream, 41);
    AudioBuffer<float> audio(2, 640);
    audio.clear();
    audio.setSample(0, 37, 0.5f);
    audio.setSample(1, 198, -0.5f);
    auto write = [&](int start) {
        input->push(audio, start, true);
        stream.drain(*input, [&](int64 end, Buffer<float>, bool) { history.write(end, stream); });
    };
    write(256);
    history.update(256., 256., 1);
    const auto edge = history.image().getPixelAt(0, 10);
    REQUIRE(edge.isOpaque());
    history.update(256., 16., 16);
    for (int x = 0; x < 16; ++x) {
        REQUIRE(history.image().getPixelAt(x, 10).isOpaque() == (x == 2));
        REQUIRE(history.image().getPixelAt(x, 30).isOpaque() == (x == 12));
    }
    REQUIRE(history.image().getPixelAt(2, 10) == edge);
    audio.clear();
    input->push(audio, 288, true, 0, 1);
    stream.drain(*input, [&](int64 end, Buffer<float>, bool) { history.write(end, stream); });
    history.present(1, 1, 352);
    history.update(256., 16., 16);
    REQUIRE(history.image().getPixelAt(2, 10).isTransparent());
    REQUIRE(history.image().getPixelAt(12, 30).isOpaque());
    history.present(2, 2, 1024);
    history.releaseImage();
    history.update(256., 16., 16);
    REQUIRE(history.image().getPixelAt(12, 30).isOpaque());
    write(128);
    history.update(256., 16., 16);
    REQUIRE(history.image().getPixelAt(2, 10).isTransparent());
    history.update(384., 8., 16);
    REQUIRE(history.image().getPixelAt(8, 30).isOpaque());
    history.update(256., 256., 1);
    REQUIRE(history.image().getPixelAt(0, 10).isTransparent());
    REQUIRE(history.image().getPixelAt(0, 30).isOpaque());
}

TEST_CASE("Zoomed waveform heat blends across consecutive hops without growing the outline", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256, StreamingStft::Start::PadLeft);
    WaveformHistory history(stream, 41);
    AudioBuffer<float> audio(1, 896);
    audio.clear();
    for (int i = 0; i < 256; i += 32) {
        audio.setSample(0, i, 0.5f);
    }
    FloatVectorOperations::fill(audio.getWritePointer(0, 256), 0.5f, 256);
    auto push = [&](int start, int size) {
        AudioBuffer<float> block(audio.getArrayOfWritePointers(), 1, start, size);
        input->push(block, start);
        stream.drain(*input, [&](int64 end, Buffer<float>, bool) { history.write(end, stream); });
        return history.update(0., 64., 16);
    };
    push(0, 640);
    const auto edge = [&](int x) { return history.image().getPixelAt(x, 10); };
    const auto sparse = edge(3);
    REQUIRE(push(640, 256).getBounds() == Rectangle<int>(2, 0, 8, 41));
    REQUIRE(sparse == edge(1));
    REQUIRE(edge(3) != sparse);
    REQUIRE(edge(3) != edge(4));
    REQUIRE(edge(4) != edge(6));
    REQUIRE(history.image().getPixelAt(4, 11).isTransparent());
    const auto blended = edge(3);
    history.releaseImage();
    history.update(0., 64., 16);
    REQUIRE(edge(3) == blended);
}

TEST_CASE("Master waveform edges stay visible when retained audio changes theme", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256, StreamingStft::Start::PadLeft);
    WaveformHistory history(stream, 41);
    AudioBuffer<float> audio(2, 896);
    audio.clear();
    // One crossing at the top edge, then a full hop at the same amplitude.
    audio.setSample(0, 255, 0.5f);
    for (int i = 256; i < 512; ++i) {
        audio.setSample(0, i, i % 2 ? 0.5f : -0.5f);
    }
    input->push(audio, 0);
    stream.drain(*input, [&](int64 end, Buffer<float>, bool) { history.write(end, stream); });
    auto edge = [&](int x) { return history.image().getPixelAt(x, 10); };
    history.update(0., 256., 8);
    const auto dark = edge(0);
    REQUIRE(dark.isOpaque());
    REQUIRE(dark.getPerceivedBrightness() > Colour(0xff111822).getPerceivedBrightness() + 0.04f);
    REQUIRE(dark.getBlue() > dark.getGreen());
    REQUIRE(dark.getPerceivedBrightness() < edge(1).getPerceivedBrightness());
    REQUIRE(history.image().getPixelAt(0, 9).isTransparent());

    history.setLightBackground(true);
    history.update(0., 256., 8);
    REQUIRE(edge(0).isOpaque());
    REQUIRE(edge(0).getPerceivedBrightness() < 0.7f);
    REQUIRE(edge(0).getPerceivedBrightness() > edge(1).getPerceivedBrightness());
    REQUIRE(edge(1).getPerceivedBrightness() > history.image().getPixelAt(1, 11).getPerceivedBrightness());
    REQUIRE(edge(1).getRed() > edge(1).getBlue());
    REQUIRE(history.image().getPixelAt(0, 9).isTransparent());
    history.setLightBackground(true);
    REQUIRE(history.update(0., 256., 8).isEmpty());
    history.setLightBackground(false);
    history.update(0., 256., 8);
    REQUIRE(edge(0) == dark);
}

TEST_CASE("Fold maps sparse to dense waveform crossings from Soft Alum blue through copper to ivory", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256, StreamingStft::Start::PadLeft);
    WaveformHistory history(stream, 41);
    AudioBuffer<float> audio(1, 896);
    // Repeat four terraces across the shifted windows. Measure inside each
    // plateau, away from the fractional boundary between adjacent colours.
    for (int i = 0; i < audio.getNumSamples(); i += 2) {
        const int phase = i % 256;
        audio.setSample(0, i, -0.125f);
        const float level = phase < 148 ? 0.5f : phase < 204 ? 0.25f : 0.125f;
        audio.setSample(0, i + 1, phase < 4 ? 0.875f : level);
    }
    input->push(audio, 0);
    stream.drain(*input, [&](int64 end, Buffer<float>, bool) { history.write(end, stream); });
    history.update(256., 256., 1);
    const auto sparse = history.image().getPixelAt(0, 6);
    const auto high = history.image().getPixelAt(0, 12);
    const auto higher = history.image().getPixelAt(0, 16);
    const auto peak = history.image().getPixelAt(0, 20);
    REQUIRE(sparse.getBlue() > sparse.getRed() + 40);
    REQUIRE(sparse.getBlue() > sparse.getGreen());
    REQUIRE(high.getRed() > high.getGreen());
    REQUIRE(high.getGreen() > high.getBlue());
    REQUIRE(higher.getPerceivedBrightness() > high.getPerceivedBrightness() + 0.08f);
    REQUIRE(peak.getPerceivedBrightness() > higher.getPerceivedBrightness() + 0.08f);
    REQUIRE(peak == Colour(0xfff3f1e8));
}

TEST_CASE("Spectrum power runs from cool to warm on Fold and warm to cool on Mesa", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    StreamingStft stream(1024, 256);
    SpectrumHistory history(stream, 48000., {});
    ScopedAlloc<float> power(511);
    int x = 0;
    for (float level : { 0.f, 1.e-6f, 1.e-4f, 1.e-2f, 1.f }) {
        power.set(level);
        history.write(640 + x * 256, power);
        ++x;
    }
    const auto band = [&](int column) { return history.image().getPixelAt(column, 10); };
    history.update(0., 256., x);
    REQUIRE(band(0).isTransparent());
    // Burnt Alum differentiates low and middle power by hue before rising to gold.
    REQUIRE(band(1).getBlue() > band(1).getRed());
    REQUIRE(band(2).getRed() > band(2).getBlue());
    REQUIRE(band(3).getPerceivedBrightness() > band(2).getPerceivedBrightness() + 0.2f);
    REQUIRE(band(4).getPerceivedBrightness() > band(3).getPerceivedBrightness() + 0.2f);

    history.setLightBackground(true);
    history.update(0., 256., x);
    REQUIRE(band(0).isTransparent());
    REQUIRE(band(1).getRed() > band(1).getBlue());
    REQUIRE(band(4).getBlue() > band(4).getRed());
    const auto paper = Colour(0xffdbccb3);
    for (int i = 1; i < x; ++i) {
        REQUIRE(paper.overlaidWith(band(i)).getPerceivedBrightness()
                < paper.overlaidWith(band(i - 1)).getPerceivedBrightness() - 0.05f);
    }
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

TEST_CASE("Replay only replaces heard intervals and scrolling can discard the raster", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    StreamingStft stream(1024, 256);
    SpectrumHistory history(stream, 48000., { 32, 8 });
    ScopedAlloc<float> power(511);
    auto write = [&](int start, float value) {
        power.set(value);
        history.write(start + 640, power);
    };
    auto visible = [&](int x) { return history.image().getPixelAt(x, 0).getAlpha() > 0; };
    write(0, 1.f);
    write(256, 1.f);
    write(512, 1.f);
    history.update(0., 128., 10);
    history.releaseImage();
    REQUIRE(history.image().isNull());
    history.update(0., 128., 10);
    REQUIRE(visible(0));
    REQUIRE(visible(5));

    SECTION("Restart and repeated loop passes leave future columns intact") {
        for (int pass = 0; pass < 16; ++pass) {
            write(0, 0.f);
        }
        REQUIRE(history.update(0., 128., 10).getBounds() == Rectangle<int>(0, 0, 2, 32));
        REQUIRE_FALSE(visible(0));
        REQUIRE(visible(2));
        REQUIRE(visible(5));
    }
    SECTION("Unaligned seeks keep both edges and a gap stays transparent") {
        write(128, 0.f);
        write(1024, 1.f);
        history.update(0., 128., 10);
        REQUIRE(visible(0));
        REQUIRE_FALSE(visible(1));
        REQUIRE_FALSE(visible(2));
        REQUIRE(visible(3));
        REQUIRE_FALSE(visible(7));
        REQUIRE(visible(8));
        history.update(128., 256., 5);
        REQUIRE_FALSE(visible(0));
        REQUIRE(visible(1));
    }
}

TEST_CASE("An edit separates contiguous queued audio before FFT overlap", "[daw][spectrum]") {
    auto input = std::make_unique<StftInput>();
    StreamingStft stream(1024, 256);
    AudioBuffer<float> samples(1, 1024);
    FloatVectorOperations::fill(samples.getWritePointer(0), 1.f, 1024);
    input->push(samples, 0, false, 7);
    samples.clear();
    input->push(samples, 1024, false, 8);
    int frames = 0;
    stream.drain(*input, [&](int64 end, Buffer<float> power, bool reset) {
        REQUIRE(reset);
        REQUIRE(end == (frames + 1) * 1024);
        REQUIRE(stream.revision() == (uint64) (7 + frames));
        if (frames == 1) {
            REQUIRE(power.max() == 0.f);
        }
        ++frames;
    });
    REQUIRE(frames == 2);
}

TEST_CASE("Fresh silence wins over stale peaks in a zoomed out spectrum", "[daw][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    StreamingStft stream(1024, 256);
    SpectrumHistory history(stream, 48000., { 32, 8 });
    ScopedAlloc<float> power(511);
    power.set(1.f);
    for (int i = 0; i < 4; ++i) {
        history.write(640 + i * 256, power, 1);
    }
    history.setCurrentRevision(2);
    history.update(0., 256., 4);
    const auto stale = history.image().getPixelAt(0, 0).getAlpha();
    REQUIRE(stale > 0);
    REQUIRE(stale < 128);
    power.zero();
    history.write(896, power, 2);
    history.update(0., 512., 2);
    REQUIRE(history.image().getPixelAt(0, 0).getAlpha() == 0);
    REQUIRE(history.image().getPixelAt(1, 0).getAlpha() == stale);
    history.update(0., 256., 4);
    REQUIRE(history.image().getPixelAt(0, 0).getAlpha() == stale);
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
        history.write(384 + column * 256, power);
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
