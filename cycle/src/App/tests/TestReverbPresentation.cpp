#include <array>
#include <stdexcept>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

#include <App/SingletonRepo.h>

#include "../../Audio/Effects/Reverb.h"
#include "../../UI/Presentation/DelayPresentation.h"
#include "../../UI/Presentation/ReverbPresentation.h"

namespace {

using Factory = EffectKnobPresentation::Spec (*)(int, int);
static_assert(std::is_same_v<decltype(&ReverbPresentation::knob), Factory>);
static_assert(std::is_same_v<decltype(&DelayPresentation::knob), Factory>);
static_assert(std::is_same_v<DelayPresentation::KnobSpec, EffectKnobPresentation::Spec>);

}

TEST_CASE("Reverb captions retain the original 200 and 300 pixel thresholds and parameter hints",
          "[cycle][reverb][presentation]") {
    struct Sample {
        int width;
        std::array<const char*, 5> captions;
    };
    const Sample samples[] {
        { 199, { "sz", "dmp", "wdth", "HP", "Wet" } },
        { 200, { "sz", "Damp", "wdth", "HP", "Wet" } },
        { 299, { "sz", "Damp", "wdth", "HP", "Wet" } },
        { 300, { "Size", "Damp", "Width", "HP", "Wet" } }
    };
    const char* hints[] { "Reverb Length", "Damp", "Stereo Width", "Highpass", "Wet Amount" };
    for (const auto& sample : samples) {
        for (int index = 0; index < ReverbEffect::numReverbParams; ++index) {
            CAPTURE(sample.width, index);
            const auto spec = ReverbPresentation::knob(index, sample.width);
            REQUIRE(spec.caption == sample.captions[index]);
            REQUIRE(spec.hint == hints[index]);
        }
    }
}

TEST_CASE("Reverb Size retains its original fixed 44100 conversion and two-decimal console seconds",
          "[cycle][reverb][console][presentation]") {
    struct Sample {
        double value;
        const char* display;
        const char* console;
    };
    const Sample samples[] {
        { 0.0, "0.1", "0.09 seconds" },
        { 0.25, "0.3", "0.26 seconds" },
        { 0.5, "0.7", "0.74 seconds" },
        { 0.75, "2.1", "2.10 seconds" },
        { 1.0, "5.9", "5.94 seconds" }
    };
    auto spec = ReverbPresentation::knob(ReverbEffect::Size, 300);
    for (const auto& sample : samples) {
        CAPTURE(sample.value);
        REQUIRE(spec.display.toString(sample.value) == sample.display);
        REQUIRE(spec.console.toString(sample.value) == sample.console);
        REQUIRE(spec.displayText(sample.value) == sample.display);
        REQUIRE(spec.consoleText(sample.value) == sample.console);
        REQUIRE(spec.description(sample.value) == juce::String(sample.console) + " - Reverb Length");
    }

    // At the midpoint the original power is exactly 32768; its reciprocal is single precision.
    REQUIRE(spec.display.evaluate(3, 0.5) == 32768.0 * double(1.f / 44100.f));
    REQUIRE(spec.console.evaluate(3, 0.5) == spec.display.evaluate(3, 0.5));
}

TEST_CASE("Reverb formats authoritative reset values without owning another defaults table",
          "[cycle][reverb][defaults][presentation]") {
    juce::ScopedJuceInitialiser_GUI events;
    SingletonRepo repo;
    ReverbEffect effect(&repo);
    const auto& parameters = effect.parameters();
    struct Sample {
        int index;
        const char* display;
        const char* console;
    };
    const Sample samples[] {
        { ReverbEffect::Size, "0.7", "0.74 seconds" },
        { ReverbEffect::Damp, "0.2", "0.20" },
        { ReverbEffect::Width, "1.0", "1.00" },
        { ReverbEffect::Highpass, "0.1", "0.05" },
        { ReverbEffect::Wet, "0.4", "0.40" }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.index);
        auto spec = ReverbPresentation::knob(sample.index, 300);
        const double value = parameters.resetValue(sample.index);
        REQUIRE(spec.displayText(value) == sample.display);
        REQUIRE(spec.consoleText(value) == sample.console);
    }
}

TEST_CASE("Reverb scalar knobs retain one display decimal and two console decimals without units",
          "[cycle][reverb][console][presentation]") {
    for (int index : { ReverbEffect::Damp, ReverbEffect::Width, ReverbEffect::Highpass, ReverbEffect::Wet }) {
        CAPTURE(index);
        auto spec = ReverbPresentation::knob(index, 199);
        REQUIRE(spec.displayText(0.0) == "0.0");
        REQUIRE(spec.consoleText(0.0) == "0.00");
        REQUIRE(spec.displayText(0.26) == "0.3");
        REQUIRE(spec.consoleText(0.26) == "0.26");
        REQUIRE(spec.displayText(0.5) == "0.5");
        REQUIRE(spec.consoleText(0.5) == "0.50");
        REQUIRE(spec.displayText(1.0) == "1.0");
        REQUIRE(spec.consoleText(1.0) == "1.00");
        REQUIRE(spec.description(0.26) == "0.26 - " + spec.hint);
    }
}

TEST_CASE("Reverb invalid presentation indices retain the original name exception",
          "[cycle][reverb][presentation]") {
    for (int width : { 199, 300 }) {
        for (int index : { -1, int(ReverbEffect::numReverbParams), 99 }) {
            CAPTURE(width, index);
            REQUIRE_THROWS_MATCHES(ReverbPresentation::knob(index, width), std::out_of_range,
                                   Catch::Matchers::Message("ReverbUI::getKnobName"));
        }
    }
}

TEST_CASE("Shared effect knob helpers retain empty-hint suppression even for a configured formatter",
          "[cycle][effect-knob][presentation]") {
    auto spec = ReverbPresentation::knob(ReverbEffect::Size, 300);
    spec.hint.clear();
    REQUIRE(spec.displayText(0.5).isEmpty());
    REQUIRE(spec.consoleText(0.5).isEmpty());
    REQUIRE(spec.description(0.5).isEmpty());
}
