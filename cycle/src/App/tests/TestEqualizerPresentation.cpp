#include <array>
#include <stdexcept>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

#include <App/AppConstants.h>
#include <App/SingletonRepo.h>

#include "../../UI/Presentation/EffectRowPresentation.h"
#include "../../UI/Presentation/EqualizerPresentation.h"

namespace {

using Rects = std::array<juce::Rectangle<int>, Equalizer::numParams>;
using Factory = EffectKnobPresentation::Spec (*)(int, int, double, double, double);
static_assert(std::is_same_v<decltype(&EqualizerPresentation::knob), Factory>);

struct Owner {
    Owner() :
            constants (&repo)
        ,   equalizer (&repo) {
        constants.setConstant(Constants::FreqTensionScale, 50);
        repo.addExternal(&constants);
    }

    SingletonRepo repo;
    AppConstants constants;
    Equalizer equalizer;
};

}

TEST_CASE("Equalizer retains the original ten knob bounds at 332 by 72 after base row reduction",
          "[cycle][equalizer][presentation][geometry]") {
    const auto frame = EffectRowPresentation::frame(332, 72, 20, EqualizerPresentation::minTitleSize);
    REQUIRE(frame.remaining == juce::Rectangle<int>(0, 0, 287, 72));
    const auto base = EffectRowPresentation::knobLayout(frame.remaining, 332, 72, Equalizer::numParams);
    REQUIRE(base.remaining == juce::Rectangle<int>(0, 23, 287, 26));
    const Rects expected {{
        { 0, 5, 40, 40 }, { 56, 5, 40, 40 }, { 112, 5, 40, 40 }, { 168, 5, 40, 40 }, { 224, 5, 40, 40 },
        { 34, 36, 29, 29 }, { 90, 36, 29, 29 }, { 146, 36, 29, 29 }, { 202, 36, 29, 29 }, { 258, 36, 29, 29 }
    }};
    REQUIRE(EqualizerPresentation::knobRects(base.remaining, 72) == expected);
}

TEST_CASE("Equalizer preserves narrow odd-height bounds and the origin of caller-reduced rectangles",
          "[cycle][equalizer][presentation][geometry]") {
    SECTION("Narrow row keeps every original truncation") {
        const auto frame = EffectRowPresentation::frame(199, 73, 20, EqualizerPresentation::minTitleSize);
        const auto base = EffectRowPresentation::knobLayout(frame.remaining, 199, 73, Equalizer::numParams);
        REQUIRE(base.remaining == juce::Rectangle<int>(0, 29, 154, 15));
        const Rects expected {{
            { 0, 19, 22, 22 }, { 30, 19, 22, 22 }, { 60, 19, 22, 22 }, { 90, 19, 22, 22 }, { 120, 19, 22, 22 },
            { 18, 36, 16, 16 }, { 48, 36, 16, 16 }, { 78, 36, 16, 16 }, { 108, 36, 16, 16 }, { 138, 36, 16, 16 }
        }};
        REQUIRE(EqualizerPresentation::knobRects(base.remaining, 73) == expected);
    }
    SECTION("Custom bounds are neither recentered nor clipped to the base band") {
        const Rects expected {{
            { 7, 5, 31, 31 }, { 49, 5, 31, 31 }, { 91, 5, 31, 31 }, { 133, 5, 31, 31 }, { 175, 5, 31, 31 },
            { 33, 29, 23, 23 }, { 75, 29, 23, 23 }, { 117, 29, 23, 23 }, { 159, 29, 23, 23 }, { 201, 29, 23, 23 }
        }};
        REQUIRE(EqualizerPresentation::knobRects({ 7, 19, 213, 17 }, 73) == expected);
    }
}

TEST_CASE("Equalizer gain captions truncate targets before choosing their sign",
          "[cycle][equalizer][presentation]") {
    struct Sample {
        double target;
        const char* caption;
    };
    const Sample samples[] {
        { -30.0, "-30" }, { -1.99, "-1" }, { -0.99, "0" }, { 0.0, "0" },
        { 0.99, "0" }, { 1.99, "+1" }, { 30.0, "+30" }
    };
    for (int index = Equalizer::Band1Gain; index <= Equalizer::Band5Gain; ++index) {
        for (const auto& sample : samples) {
            CAPTURE(index, sample.target);
            const auto spec = EqualizerPresentation::knob(index, 332, sample.target, 1200.0, 50.0);
            REQUIRE(spec.caption == sample.caption);
            REQUIRE(spec.hint == juce::String::formatted("Band %d Gain", index + 1));
        }
    }
}

TEST_CASE("Equalizer frequency captions retain width and integer Hz to k thresholds",
          "[cycle][equalizer][presentation]") {
    struct Sample {
        int width;
        double target;
        const char* caption;
    };
    const Sample samples[] {
        { 299, 999.99, "999" }, { 299, 1000.0, "1k" }, { 299, 1999.99, "1k" },
        { 299, 9999.99, "9k" }, { 300, 1000.99, "1000" }, { 300, 9999.99, "9999" },
        { 300, 10000.0, "10k" }, { 332, 10999.99, "10k" }, { 332, 16000.99, "16k" }
    };
    for (int index = Equalizer::Band1Freq; index <= Equalizer::Band5Freq; ++index) {
        for (const auto& sample : samples) {
            CAPTURE(index, sample.width, sample.target);
            const auto spec = EqualizerPresentation::knob(index, sample.width, 12.9, sample.target, 50.0);
            REQUIRE(spec.caption == sample.caption);
            REQUIRE(spec.hint == juce::String::formatted("Band %d Frequency", index - Equalizer::Band1Freq + 1));
        }
    }
}

TEST_CASE("Equalizer gain display stays normalized while console decibels truncate without units",
          "[cycle][equalizer][presentation][console]") {
    struct Sample {
        double value;
        const char* display;
        const char* console;
    };
    const Sample samples[] {
        { 0.0, "0.0", "-30" }, { 0.26, "0.3", "-14" }, { 0.49, "0.5", "0" },
        { 0.51, "0.5", "0" }, { 0.75, "0.8", "15" }, { 1.0, "1.0", "30" }
    };
    for (int index = Equalizer::Band1Gain; index <= Equalizer::Band5Gain; ++index) {
        auto spec = EqualizerPresentation::knob(index, 332, 12.9, 1200.0, 50.0);
        for (const auto& sample : samples) {
            CAPTURE(index, sample.value);
            REQUIRE(spec.caption == "+12");
            REQUIRE(spec.displayText(sample.value) == sample.display);
            REQUIRE(spec.consoleText(sample.value) == sample.console);
            REQUIRE(spec.description(sample.value) == juce::String(sample.console) + " - " + spec.hint);
        }
    }
}

TEST_CASE("Equalizer frequency console keeps the original tension expression precision and lack of units",
          "[cycle][equalizer][presentation][console]") {
    struct Sample {
        double tension;
        double value;
        const char* console;
    };
    const Sample samples[] {
        { 50.0, 0.0, "40.0" }, { 50.0, 0.1, "203.0" }, { 50.0, 0.25, "772.6" },
        { 50.0, 0.5, "3410.6" }, { 50.0, 0.75, "12417.9" }, { 50.0, 1.0, "43172.5" },
        { 1.0, 0.5, "10379.5" }, { 1.0, 1.0, "27492.5" },
        { 500.0, 0.5, "1147.7" }, { 500.0, 1.0, "43460.5" }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.tension, sample.value);
        auto spec = EqualizerPresentation::knob(Equalizer::Band1Freq, 332, 12.9, 1700.9, sample.tension);
        REQUIRE(spec.caption == "1700");
        REQUIRE(spec.displayText(0.26) == "0.3");
        REQUIRE(spec.console.toString(sample.value) == sample.console);
        REQUIRE(spec.consoleText(sample.value) == sample.console);
        REQUIRE(spec.description(sample.value) == juce::String(sample.console) + " - Band 1 Frequency");
    }
}

TEST_CASE("Equalizer presentation reads real reset defaults without publishing them over startup commands",
          "[cycle][equalizer][presentation][defaults]") {
    Owner owner;
    const auto& effect = owner.equalizer;
    const auto& state = effect.parameters();
    const auto before = state.snapshot();
    const double tension = owner.constants.getAppConstant(Constants::FreqTensionScale);
    const char* frequencyCaptions[] { "60", "250", "1200", "4000", "8000" };
    for (int index = 0; index < Equalizer::numParams; ++index) {
        CAPTURE(index);
        const int band = index % Equalizer::numPartitions;
        const bool gain = index < Equalizer::Band1Freq;
        auto spec = EqualizerPresentation::knob(index, 332, effect.getGainTarget(band),
                                               effect.getFrequencyTarget(band), tension);
        const double reset = state.resetValue(index);
        REQUIRE(spec.caption == (gain ? "0" : frequencyCaptions[band]));
        REQUIRE(spec.displayText(reset) == (gain ? "0.5" : "1.0"));
        REQUIRE(spec.consoleText(reset) == (gain ? "0" : "43172.5"));
        REQUIRE(state.commandValue(index) == before.parameterValue(index));
        if (!gain) {
            REQUIRE(state.parameterValue(index) != reset);
        }
    }
    REQUIRE(state.revision() == before.revision());
}

TEST_CASE("Equalizer captions follow successive real targets without settling smoothed current values",
          "[cycle][equalizer][presentation][targets]") {
    Owner owner;
    auto& effect = owner.equalizer;
    auto& state = effect.parameters();
    const double tension = owner.constants.getAppConstant(Constants::FreqTensionScale);
    REQUIRE(state.setParameter(Equalizer::Band1Gain, 0.75, false).accepted);
    REQUIRE(state.setParameter(Equalizer::Band1Freq, 0.0, false).accepted);
    const auto gain = EqualizerPresentation::knob(Equalizer::Band1Gain, 332, effect.getGainTarget(0),
                                                 effect.getFrequencyTarget(0), tension);
    const auto frequency = EqualizerPresentation::knob(Equalizer::Band1Freq, 332, effect.getGainTarget(0),
                                                      effect.getFrequencyTarget(0), tension);
    REQUIRE(gain.caption == "+15");
    REQUIRE(frequency.caption == "40");
    REQUIRE(effect.getGain(0) == 0.0);
    REQUIRE(effect.getFrequency(0) == 60.0);

    REQUIRE(state.setParameter(Equalizer::Band1Gain, 0.25, false).accepted);
    REQUIRE(state.setParameter(Equalizer::Band1Freq, 0.5, false).accepted);
    const auto revision = state.revision();
    auto nextGain = EqualizerPresentation::knob(Equalizer::Band1Gain, 299, effect.getGainTarget(0),
                                               effect.getFrequencyTarget(0), tension);
    auto nextFrequency = EqualizerPresentation::knob(Equalizer::Band1Freq, 299, effect.getGainTarget(0),
                                                    effect.getFrequencyTarget(0), tension);
    REQUIRE(nextGain.caption == "-15");
    REQUIRE(nextFrequency.caption == "1k");
    REQUIRE(nextFrequency.displayText(state.parameterValue(Equalizer::Band1Freq)) == "0.5");
    REQUIRE(nextFrequency.consoleText(state.parameterValue(Equalizer::Band1Freq)) == "3410.6");
    REQUIRE(effect.getGain(0) == 0.0);
    REQUIRE(effect.getFrequency(0) == 60.0);
    REQUIRE(state.revision() == revision);
    REQUIRE(state.resetValue(Equalizer::Band1Gain) == 0.5);
    REQUIRE(state.resetValue(Equalizer::Band1Freq) == 1.0);
}

TEST_CASE("Equalizer presenter rejects invalid parameter indices before using target facts",
          "[cycle][equalizer][presentation]") {
    for (int index : { -1, int(Equalizer::numParams), 99 }) {
        CAPTURE(index);
        REQUIRE_THROWS_MATCHES(EqualizerPresentation::knob(index, 332, 0.0, 1000.0, 50.0),
                               std::out_of_range, Catch::Matchers::Message("EqualizerPresentation::knob"));
    }
}
