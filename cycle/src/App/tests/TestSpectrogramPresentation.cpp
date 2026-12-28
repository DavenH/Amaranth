#include <array>

#include <catch2/catch_test_macros.hpp>

#include <Binary/Gradients.h>
#include <UI/Presentation/SpectrogramPresentation.h>

TEST_CASE("Spectrogram presentation retains the original numeric viewport and mode-independent surface style",
          "[cycle][spectrogram][presentation][style]") {
    const auto facts = SpectrogramPresentation::style(0.05f);
    REQUIRE(facts.surface.logarithmicY);
    REQUIRE(facts.surface.valueScale == 1.25f);
    REQUIRE(facts.surface.valueOffset == 0.f);
    REQUIRE(facts.surface.colourStride == 4);
    REQUIRE(facts.initialZoom.h == 0.95f);
    REQUIRE(facts.initialZoom.yMinimum == -0.05f);
    REQUIRE(facts.initialZoom.yMaximum == 1.05f);
    REQUIRE(facts.paddingLeft == 3);
    REQUIRE(facts.paddingRight == 3);
    REQUIRE(facts.verticalPadding == 3);
    REQUIRE(facts.nameCorner == juce::Point<float>(-8, 5));
    const auto positive = SpectrogramPresentation::curveColours(false);
    const auto bipolar = SpectrogramPresentation::curveColours(true);
    REQUIRE(positive.positive == Color(0.85f, 0.68f, 0.23f));
    REQUIRE(positive.negative == positive.positive);
    REQUIRE(bipolar.positive == positive.positive);
    REQUIRE(bipolar.negative == Color(0.44f, 0.605f, 0.88f));
}

TEST_CASE("Spectrogram palette uses original burnt aluminium and preserves ColorGradient alpha bytes",
          "[cycle][spectrogram][presentation][palette]") {
    ColorGradient magnitude;
    ColorGradient phase;
    SpectrogramPresentation::readPalettes(magnitude, phase);
    auto image = juce::PNGImageFormat::loadFrom(Gradients::burntalum_png, Gradients::burntalum_pngSize);
    ColorGradient original;
    original.read(image, false, true);
    const auto actual = magnitude.getPixels();
    const auto expected = original.getPixels();
    REQUIRE(actual.size() == 512 * 4);
    REQUIRE(expected.size() == actual.size());
    for (int i = 0; i < actual.size(); ++i) {
        REQUIRE(actual[i] == expected[i]);
        REQUIRE(phase.getPixels()[i] == expected[i]);
        REQUIRE(magnitude.getFloatPixels()[i] == original.getFloatPixels()[i]);
    }
    const std::array<std::pair<int, int>, 6> frozenAlpha {
        std::pair<int, int> { 0, 0 }, { 1, 0 }, { 51, 63 }, { 102, 253 }, { 103, 255 }, { 511, 255 }
    };
    for (const auto [index, alpha] : frozenAlpha) {
        REQUIRE(actual[4 * index + 3] == alpha);
        REQUIRE(actual[4 * index] == image.getPixelAt(index, 0).getRed());
        REQUIRE(actual[4 * index + 1] == image.getPixelAt(index, 0).getGreen());
        REQUIRE(actual[4 * index + 2] == image.getPixelAt(index, 0).getBlue());
    }
}

TEST_CASE("Spectrogram harmonic grid keeps the original eight-bin skip count and high-note retention",
          "[cycle][spectrogram][presentation][grid]") {
    ScopedAlloc<float> ramp(512);
    ramp.ramp(0.125f, 0.001f);
    for (const int size : { 16, 21, 24, 511, 512 }) {
        const auto lines = SpectrogramPresentation::minorLines(ramp.withSize(size));
        REQUIRE(lines.has_value());
        REQUIRE(lines->size() == size_t((size - 8) / 8));
        for (size_t i = 0; i < lines->size(); ++i) {
            REQUIRE((*lines)[i] == ramp[8 * (i + 1)]);
        }
    }
    REQUIRE_FALSE(SpectrogramPresentation::minorLines(ramp.withSize(15)).has_value());
    REQUIRE_FALSE(SpectrogramPresentation::minorLines({}).has_value());
}
