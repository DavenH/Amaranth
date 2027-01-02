#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <Audio/CycleDsp/EqualizerCore.h>

TEST_CASE("Equalizer core exposes its configured response", "[CycleDsp][equalizer]") {
    CycleDsp::EqualizerCore equalizer(2);
    for (int band = 0; band < CycleDsp::EqualizerCore::bandCount; ++band) {
        equalizer.configureBand(band, 48000.0, 1000.f, band == 2 ? 18.f : 0.f);
    }

    REQUIRE(equalizer.responseDecibels(1000.0) > 10.f);
    REQUIRE(equalizer.responseDecibels(100.0) < equalizer.responseDecibels(1000.0));
}

TEST_CASE("Equalizer core keeps channel histories independent", "[CycleDsp][equalizer]") {
    CycleDsp::EqualizerCore equalizer(2);
    for (int band = 0; band < CycleDsp::EqualizerCore::bandCount; ++band) {
        equalizer.configureBand(band, 48000.0, 1000.f, band == 2 ? 18.f : 0.f);
    }

    float leftSamples[] { 1.f, 0.f, 0.f, 0.f };
    float rightSamples[] { 0.f, 0.f, 0.f, 0.f };
    equalizer.process(0, { leftSamples, 4 });
    equalizer.process(1, { rightSamples, 4 });

    REQUIRE(leftSamples[0] != 0.f);
    REQUIRE(rightSamples[0] == 0.f);
}

TEST_CASE("Parametric EQ centres the requested gain and passes flat transients", "[CycleDsp][equalizer]") {
    CycleDsp::EqualizerCore equalizer(2);
    for (double rate : { 44100., 48000., 96000. }) {
        for (float q : { 0.55f, 1.43f, 12.f }) {
            CAPTURE(rate, q);
            for (int i = 0; i < 5; ++i) {
                equalizer.configureBand(i, rate, 1000.f, 0.f, q);
            }
            equalizer.clear();
            float impulse[32] { 1.f };
            equalizer.process(0, { impulse, 32 });
            REQUIRE(impulse[0] == Catch::Approx(1.f));
            REQUIRE(juce::FloatVectorOperations::findMinAndMax(impulse + 1, 31).getLength() < 1.e-5f);

            for (float hz : { 80.f, 1000.f, 16000.f }) {
                equalizer.configureBand(2, rate, hz, 6.f, q);
                REQUIRE(equalizer.responseDecibels(hz) == Catch::Approx(6.f).margin(0.001));
                REQUIRE(equalizer.responseDecibels(hz * 0.9) < 6.f);
                REQUIRE(equalizer.responseDecibels(hz * 1.1) < 6.f);
            }
        }
    }
}

TEST_CASE("Flattening one EQ band preserves its tail and reopens cleanly", "[CycleDsp][equalizer]") {
    CycleDsp::EqualizerCore eq(2);
    eq.configureBand(2, 48000, 900, 12, 3);
    float start[] { 1.f };
    eq.process(0, { start, 1 });
    eq.configureBand(2, 48000, 900, 0, 3);
    float tail[128] {};
    eq.process(0, { tail, 1 });
    eq.process(0, { tail + 1, 127 });
    REQUIRE(juce::FloatVectorOperations::findMaximum(tail, 128) > 1.e-4f);

    float silence[8192] {};
    eq.process(0, { silence, 8192 });
    for (int i = 0; i < 128; ++i) {
        float sample = (float) i / 128;
        eq.process(0, { &sample, 1 });
        REQUIRE(sample == (float) i / 128);
    }

    eq.configureBand(2, 48000, 900, 12, 3);
    float left[128] { 1.f };
    float right[128] { 1.f };
    eq.process(0, { left, 128 });
    eq.process(1, { right, 128 });
    REQUIRE(left[0] != 1.f);
    REQUIRE(std::equal(left, left + 128, right));
}
