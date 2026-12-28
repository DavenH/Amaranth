#include <array>

#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/CurvePresentation.h>

#include "../../Inter/SpectrumPointerInteraction.h"

namespace Pointer = SpectrumPointerInteraction;

TEST_CASE("Spectrum pointer lookup clamps endpoints and handles an empty harmonic product",
          "[spectrum-pointer][harmonic][parity]") {
    REQUIRE(Pointer::closestHarmonic(-0.05f, 31, 0.2) == 0);
    REQUIRE(Pointer::closestHarmonic(1.05f, 31, 0.2) == 30);
    REQUIRE(Pointer::closestHarmonic(0.5f, 1, 0.2) == 0);
    REQUIRE(Pointer::closestHarmonic(0.5f, 0, 0.2) == 0);
}

TEST_CASE("Spectrum pointer feedback preserves original mode formatting and guards unavailable ragged rows",
          "[spectrum-pointer][coordinates][parity]") {
    const std::array<float, 4> column { 0.f, 1.f, 0.5f, 0.75f };
    Pointer::Readout input { { column.data(), int(column.size()) }, 4, 60, 0, true, 2, 500.f };
    REQUIRE(*Pointer::coordinates(input) == juce::String::fromUTF8("#1 (130Hz),  -\xe2\x88\x9e" "dB"));
    input.harmonic = 1;
    REQUIRE(*Pointer::coordinates(input) == "#2 (261Hz), 6.00dB");
    input.magnitude = false;
    input.harmonic = 3;
    REQUIRE(*Pointer::coordinates(input) == juce::String::fromUTF8("#4 (523Hz), 2.00\xcf\x80"));
    input.firstColumnSize = 3;
    REQUIRE_FALSE(Pointer::coordinates(input));
    input.firstColumnSize = 4;
    input.column = { column.data(), 3 };
    REQUIRE_FALSE(Pointer::coordinates(input));
    input.column = {};
    input.harmonic = 0;
    REQUIRE_FALSE(Pointer::coordinates(input));
    input.column = { column.data(), int(column.size()) };
    input.harmonic = -1;
    REQUIRE_FALSE(Pointer::coordinates(input));
    REQUIRE(CurvePresentation::pointerCoordinates(0.123f, -0.376f) == "0.12, -0.38");
}
