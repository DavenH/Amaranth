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
