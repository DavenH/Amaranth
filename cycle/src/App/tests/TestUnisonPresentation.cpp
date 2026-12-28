#include <array>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_exception.hpp>

#include "../../Audio/Effects/Unison.h"
#include "../../UI/Presentation/EffectRowPresentation.h"
#include "../../UI/Presentation/UnisonPresentation.h"

namespace {

using Rect = juce::Rectangle<int>;
using KnobFactory = EffectKnobPresentation::Spec (*)(int, int, int, int);
static_assert(std::is_same_v<decltype(&UnisonPresentation::knob), KnobFactory>);
static_assert(UnisonPresentation::minTitleSize == 115);

}

TEST_CASE("Unison captions retain the original 250 and 300 pixel thresholds and hints",
          "[cycle][unison][presentation]") {
    struct Sample {
        int width;
        std::array<const char*, 7> captions;
    };
    const Sample samples[] {
        { 249, { "wth", "pn", "phs", "ord", "jtr", "pan", "dtn%" } },
        { 250, { "wdth", "Pan", "phs", "ord", "jttr", "pan", "dtn %" } },
        { 299, { "wdth", "Pan", "phs", "ord", "jttr", "pan", "dtn %" } },
        { 300, { "Width", "Pan", "Phase", "Order", "Jitter", "pan", "dtune %" } },
        { 332, { "Width", "Pan", "Phase", "Order", "Jitter", "pan", "dtune %" } }
    };
    const char* hints[] {
        "Detune Width", "Pan Spread", "Phase", "Unison Order", "Detune/Phase Jitter", "Voice Pan", "Fine Tune"
    };
    for (const auto& sample : samples) {
        for (int index = 0; index < Unison::numParams; ++index) {
            CAPTURE(sample.width, index);
            const auto spec = UnisonPresentation::knob(index, sample.width, 10, 70);
            REQUIRE(spec.caption == sample.captions[index]);
            REQUIRE(spec.hint == hints[index]);
        }
    }
}

TEST_CASE("Unison retains cents voice counts and bipolar fine tuning with original precision",
          "[cycle][unison][console][presentation]") {
    struct Sample {
        int index;
        double value;
        const char* display;
        const char* console;
    };
    const Sample samples[] {
        { Unison::Width, 0.0, "0.0", "0.0 cents" },
        { Unison::Width, 0.25, "17.5", "17.5 cents" },
        { Unison::Width, 0.5, "35.0", "35.0 cents" },
        { Unison::Width, 1.0, "70.0", "70.0 cents" },
        { Unison::Order, 0.0, "1", "1 voice(s)" },
        { Unison::Order, 0.09, "1", "1 voice(s)" },
        { Unison::Order, 0.1, "2", "2 voice(s)" },
        { Unison::Order, 0.25, "3", "3 voice(s)" },
        { Unison::Order, 0.5, "6", "6 voice(s)" },
        { Unison::Order, 0.9, "10", "10 voice(s)" },
        { Unison::Order, 1.0, "10", "10 voice(s)" },
        { Unison::Fine, 0.0, "-1.0", "-1.00" },
        { Unison::Fine, 0.25, "-0.5", "-0.50" },
        { Unison::Fine, 0.5, "0.0", "0.00" },
        { Unison::Fine, 0.63, "0.3", "0.26" },
        { Unison::Fine, 1.0, "1.0", "1.00" }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.index, sample.value);
        auto spec = UnisonPresentation::knob(sample.index, 332, 10, 70);
        REQUIRE(spec.display.toString(sample.value) == sample.display);
        REQUIRE(spec.console.toString(sample.value) == sample.console);
        REQUIRE(spec.displayText(sample.value) == sample.display);
        REQUIRE(spec.consoleText(sample.value) == sample.console);
        REQUIRE(spec.description(sample.value) == juce::String(sample.console) + " - " + spec.hint);
    }

    auto width = UnisonPresentation::knob(Unison::Width, 249, 4, 120);
    REQUIRE(width.consoleText(0.5) == "60.0 cents");
    auto order = UnisonPresentation::knob(Unison::Order, 249, 4, 120);
    REQUIRE(order.consoleText(0.5) == "3 voice(s)");
    REQUIRE(order.consoleText(1.0) == "4 voice(s)");
}

TEST_CASE("Unison scalar knobs retain one display decimal and two console decimals without units",
          "[cycle][unison][console][presentation]") {
    for (int index : { Unison::PanSpread, Unison::Phase, Unison::Jitter, Unison::Pan }) {
        CAPTURE(index);
        auto spec = UnisonPresentation::knob(index, 249, 10, 70);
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

TEST_CASE("Unison invalid presentation indices retain the original name exception",
          "[cycle][unison][presentation]") {
    for (int rowWidth : { 249, 332 }) {
        for (int index : { -1, int(Unison::numParams), 99 }) {
            CAPTURE(rowWidth, index);
            REQUIRE_THROWS_MATCHES(UnisonPresentation::knob(index, rowWidth, 10, 70), std::out_of_range,
                                   Catch::Matchers::Message("UnisonUI::getKnobName"));
        }
    }
}

TEST_CASE("Unison mode presentation retains parameter order and the original HSV Width colour",
          "[cycle][unison][presentation]") {
    REQUIRE(UnisonPresentation::parameterIds(true) == std::vector<int> { 0, 1, 2, 3, 4 });
    REQUIRE(UnisonPresentation::parameterIds(false) == std::vector<int> { 0, 6, 5, 2 });
    REQUIRE(UnisonPresentation::widthColour(true) == juce::Colour::greyLevel(0.65f));
    REQUIRE(UnisonPresentation::widthColour(false) == juce::Colour::fromHSV(0.11f, 0.5f, 0.95f, 1.f));
    REQUIRE(UnisonPresentation::widthColour(false) != juce::Colour::fromFloatRGBA(0.11f, 0.5f, 0.95f, 1.f));
}

TEST_CASE("Unison composes complete production and narrow odd-height rows with parameter-mapped knobs",
          "[cycle][unison][effect-row][presentation]") {
    struct Mode {
        bool group;
        UnisonPresentation::ExtraRight extra;
        int size;
        int spacing;
        Rect remaining;
        std::vector<std::pair<int, Rect>> knobs;
    };
    struct Sample {
        int width;
        int height;
        EffectRowPresentation::Frame frame;
        Rect mode;
        Rect extraTitle;
        std::vector<Mode> modes;
    };
    // A supplied advance keeps geometry independent of either toolkit's font rasterizer.
    const int titleAdvance = 60;
    const Sample samples[] {
        { 332, 72,
          { { 0, 0, 217, 72 }, { 263, 12, 64, 12 }, { 303, 43, 24, 24 }, { 217, 24, 82, 43 } },
          { 231, 43, 68, 24 }, { 217, 24, 82, 19 },
          {
              { true, { { 0, 18, 217, 36 }, {}, {} }, 39, 3, { 210, 18, 7, 36 },
                { { 0, { 0, 18, 39, 36 } }, { 1, { 42, 18, 39, 36 } }, { 2, { 84, 18, 39, 36 } },
                  { 3, { 126, 18, 39, 36 } }, { 4, { 168, 18, 39, 36 } } } },
              { false, { { 0, 18, 157, 36 }, { 151, 18, 24, 36 }, { 182, 18, 24, 36 } },
                34, 4, { 152, 19, 5, 34 },
                { { 0, { 0, 19, 34, 34 } }, { 6, { 38, 19, 34, 34 } }, { 5, { 76, 19, 34, 34 } },
                  { 2, { 114, 19, 34, 34 } } } }
          } },
        { 249, 61,
          { { 0, 0, 134, 61 }, { 180, 8, 64, 12 }, { 220, 32, 24, 24 }, { 134, 20, 82, 36 } },
          { 148, 32, 68, 24 }, { 134, 20, 82, 12 },
          {
              { true, { { 0, 12, 134, 37 }, {}, {} }, 25, 1, { 130, 18, 4, 25 },
                { { 0, { 0, 18, 25, 25 } }, { 1, { 26, 18, 25, 25 } }, { 2, { 52, 18, 25, 25 } },
                  { 3, { 78, 18, 25, 25 } }, { 4, { 104, 18, 25, 25 } } } },
              { false, { { 0, 12, 71, 37 }, { 68, 12, 24, 37 }, { 99, 12, 24, 37 } },
                16, 1, { 68, 22, 3, 17 },
                { { 0, { 0, 22, 16, 17 } }, { 6, { 17, 22, 16, 17 } }, { 5, { 34, 22, 16, 17 } },
                  { 2, { 51, 22, 16, 17 } } } }
          } }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.width, sample.height);
        auto frame = EffectRowPresentation::frame(sample.width, sample.height, titleAdvance,
                                                  UnisonPresentation::minTitleSize);
        REQUIRE(frame.remaining == sample.frame.remaining);
        REQUIRE(frame.title == sample.frame.title);
        REQUIRE(frame.enable == sample.frame.enable);
        REQUIRE(frame.extraTitle == sample.frame.extraTitle);
        REQUIRE(UnisonPresentation::modeBounds(frame.extraTitle) == sample.mode);
        REQUIRE(frame.extraTitle == sample.extraTitle);
        for (const auto& mode : sample.modes) {
            CAPTURE(mode.group);
            const auto extra = UnisonPresentation::extraRight(frame.remaining, mode.group);
            REQUIRE(frame.remaining == sample.frame.remaining);
            REQUIRE(extra.remaining == mode.extra.remaining);
            REQUIRE(extra.selector == mode.extra.selector);
            REQUIRE(extra.addRemove == mode.extra.addRemove);
            const auto ids = UnisonPresentation::parameterIds(mode.group);
            REQUIRE(ids.size() == mode.knobs.size());
            auto layout = EffectRowPresentation::knobLayout(extra.remaining, sample.width, sample.height,
                                                            int(ids.size()));
            REQUIRE(layout.size == mode.size);
            REQUIRE(layout.spacing == mode.spacing);
            for (size_t index = 0; index < ids.size(); ++index) {
                CAPTURE(index, ids[index]);
                REQUIRE(ids[index] == mode.knobs[index].first);
                REQUIRE(layout.next() == mode.knobs[index].second);
            }
            REQUIRE(layout.remaining == mode.remaining);
        }
    }
}

TEST_CASE("Unison mode bounds consume the bottom strip and clamp to narrow short title space",
          "[cycle][unison][effect-row][presentation]") {
    Rect extraTitle(10, 20, 90, 40);
    REQUIRE(UnisonPresentation::modeBounds(extraTitle) == Rect(32, 36, 68, 24));
    REQUIRE(extraTitle == Rect(10, 20, 90, 16));
    extraTitle = { 10, 20, 40, 13 };
    REQUIRE(UnisonPresentation::modeBounds(extraTitle) == Rect(10, 20, 40, 13));
    REQUIRE(extraTitle == Rect(10, 20, 40, 0));
}

TEST_CASE("Unison Single mode preserves the negative-strip threshold without padding short rows",
          "[cycle][unison][effect-row][presentation]") {
    struct Sample {
        int width;
        Rect remaining;
        Rect selector;
        Rect addRemove;
    };
    const Sample samples[] {
        { 215, { 10, 20, 152, 35 }, { 159, 20, 24, 35 }, { 190, 20, 24, 35 } },
        { 216, { 10, 20, 156, 35 }, { 160, 20, 24, 35 }, { 191, 20, 24, 35 } }
    };
    for (const auto& sample : samples) {
        CAPTURE(sample.width);
        const Rect input(10, 20, sample.width, 35);
        REQUIRE(UnisonPresentation::extraRight(input, true).remaining == input);
        const auto single = UnisonPresentation::extraRight(input, false);
        REQUIRE(single.remaining == sample.remaining);
        REQUIRE(single.selector == sample.selector);
        REQUIRE(single.addRemove == sample.addRemove);
    }
}
