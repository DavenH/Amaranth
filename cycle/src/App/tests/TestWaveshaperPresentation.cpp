#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "../../Audio/Effects/WaveShaper.h"
#include "../../UI/Presentation/WaveshaperPresentation.h"

namespace {

namespace Presentation = WaveshaperPresentation;
namespace Strip = ControlsStripPresentation;

static_assert(Waveshaper::Preamp == 0);
static_assert(Waveshaper::Postamp == 1);
static_assert(Waveshaper::numWaveshaperParams == 2);

}

TEST_CASE("Waveshaper strip preserves original spacer knob button and chooser allocations in both orientations",
          "[cycle][waveshaper][presentation][geometry]") {
    const auto slots = Presentation::stripSlots();
    const auto horizontal = Strip::frame(300, 36, slots.data(), slots.size());
    const auto vertical = Strip::frame(36, 300, slots.data(), slots.size());
    const std::array<juce::Rectangle<int>, Presentation::SlotCount> expected {{
        { 0, 6, 9, 24 },
        { 8, 6, 25, 24 },
        { 32, 6, 11, 24 },
        { 42, 4, 29, 28 },
        { 70, 6, 5, 24 },
        { 74, 4, 29, 28 },
        { 102, 6, 81, 24 },
        { 182, 6, 23, 24 }
    }};
    REQUIRE(horizontal.horizontal);
    REQUIRE_FALSE(vertical.horizontal);
    REQUIRE(horizontal.slots.size() == expected.size());
    REQUIRE(vertical.slots.size() == expected.size());
    for (std::size_t index = 0; index < expected.size(); ++index) {
        CAPTURE(index);
        const auto bounds = expected[index];
        REQUIRE(horizontal.slots[index].visible);
        REQUIRE_FALSE(horizontal.slots[index].collapsed);
        REQUIRE(horizontal.slots[index].bounds == bounds);
        REQUIRE(vertical.slots[index].bounds == juce::Rectangle<int>(bounds.getY(), bounds.getX(),
                                                                     bounds.getHeight(), bounds.getWidth()));
    }
    // Knob's major extent includes the overlapping pixel; MeshSelector's minor size is not its 22px major size.
    REQUIRE(slots[Presentation::PreampKnob].expandedSize == 28);
    REQUIRE(slots[Presentation::PreampKnob].collapsedSize == 24);
    REQUIRE(slots[Presentation::MeshChooser].expandedSize == 22);
    REQUIRE(slots[Presentation::MeshChooser].minorSize == 24);
}

TEST_CASE("Controls strip retains strict fit hidden-slot exclusion forced collapse and square orientation",
          "[cycle][waveshaper][presentation][geometry]") {
    std::array<Strip::Slot, 3> slots {{ { 8, 2, 24 }, { 100, 1, 24, false }, { 10, 3, 24 } }};
    const auto exactFit = Strip::frame(19, 12, slots.data(), slots.size());
    REQUIRE(exactFit.slots[0].collapsed);
    REQUIRE(exactFit.slots[0].bounds == juce::Rectangle<int>(0, -6, 3, 24));
    REQUIRE_FALSE(exactFit.slots[1].visible);
    REQUIRE(exactFit.slots[1].bounds.isEmpty());
    REQUIRE_FALSE(exactFit.slots[2].collapsed);
    REQUIRE(exactFit.slots[2].bounds == juce::Rectangle<int>(2, -6, 11, 24));

    const auto fits = Strip::frame(20, 12, slots.data(), slots.size());
    REQUIRE_FALSE(fits.slots[0].collapsed);
    REQUIRE(fits.slots[0].bounds == juce::Rectangle<int>(0, -6, 9, 24));
    REQUIRE(fits.slots[2].bounds == juce::Rectangle<int>(8, -6, 11, 24));

    slots[0].alwaysCollapsed = true;
    const auto forced = Strip::frame(300, 36, slots.data(), slots.size());
    REQUIRE(forced.slots[0].collapsed);
    REQUIRE(forced.slots[2].bounds.getX() == 2);
    const auto vertical = Strip::frame(12, 19, slots.data(), slots.size());
    REQUIRE_FALSE(vertical.horizontal);
    REQUIRE(vertical.slots[0].bounds == juce::Rectangle<int>(-6, 0, 24, 3));
    REQUIRE(vertical.slots[2].bounds == juce::Rectangle<int>(-6, 2, 24, 11));
    REQUIRE_FALSE(Strip::frame(24, 24, slots.data(), slots.size()).horizontal);
    REQUIRE(Strip::frame(300, 36, nullptr, 0).slots.empty());
}

TEST_CASE("Waveshaper frame shares original 36px strip captions AA placement and reserved real chooser bounds",
          "[cycle][waveshaper][presentation][geometry]") {
    const Presentation::KnobWidths labelWidths { 18, 24 };
    const auto frame = Presentation::frame(300, 36, labelWidths);
    REQUIRE(frame.bounds == juce::Rectangle<int>(0, 0, 300, 36));
    REQUIRE(frame.horizontal);
    REQUIRE(frame.enable == juce::Rectangle<int>(8, 6, 25, 24));
    REQUIRE(frame.knobs[Waveshaper::Preamp] == juce::Rectangle<int>(42, 1, 29, 28));
    REQUIRE(frame.knobs[Waveshaper::Postamp] == juce::Rectangle<int>(74, 1, 29, 28));
    REQUIRE(frame.labels[Waveshaper::Preamp] == juce::Rectangle<int>(47, 29, 18, 6));
    REQUIRE(frame.labels[Waveshaper::Postamp] == juce::Rectangle<int>(76, 29, 24, 6));
    REQUIRE(frame.oversampleBox == juce::Rectangle<int>(118, 3, 45, 21));
    REQUIRE(frame.oversampleLabel == juce::Rectangle<int>(118, 25, 70, 8));
    REQUIRE(frame.selector == juce::Rectangle<int>(182, 6, 23, 24));
    const auto odd = Presentation::frame(300, 37, labelWidths);
    REQUIRE(odd.oversampleBox == juce::Rectangle<int>(118, 3, 45, 22));
    REQUIRE(odd.oversampleLabel == juce::Rectangle<int>(118, 26, 70, 8));

    const auto slots = Presentation::stripSlots();
    const auto strip = Strip::frame(300, 36, slots.data(), slots.size());
    const auto delegated = Presentation::frame(300, 36, strip, labelWidths);
    REQUIRE(delegated.knobs == frame.knobs);
    REQUIRE(delegated.labels == frame.labels);
    REQUIRE(delegated.oversampleBox == frame.oversampleBox);
    REQUIRE(delegated.oversampleLabel == frame.oversampleLabel);
    REQUIRE(delegated.selector == frame.selector);
}

TEST_CASE("Waveshaper resize preserves the original pre-layout minor size and vertical y override quirks",
          "[cycle][waveshaper][presentation][geometry]") {
    const Presentation::KnobWidths labelWidths { 18, 24 };
    const auto collapsed = Presentation::frame(200, 36, labelWidths);
    REQUIRE(collapsed.knobsCollapsed[Waveshaper::Preamp]);
    REQUIRE_FALSE(collapsed.knobsCollapsed[Waveshaper::Postamp]);
    REQUIRE(collapsed.knobs[Waveshaper::Preamp] == juce::Rectangle<int>(34, 1, 25, 28));
    REQUIRE(collapsed.knobs[Waveshaper::Postamp] == juce::Rectangle<int>(62, 1, 29, 28));
    REQUIRE(collapsed.oversampleBox == juce::Rectangle<int>(106, 3, 45, 21));
    REQUIRE(collapsed.selector == juce::Rectangle<int>(170, 6, 23, 24));
    REQUIRE_FALSE(Presentation::frame(201, 36, labelWidths).knobsCollapsed[Waveshaper::Preamp]);

    const auto settled = Presentation::frame(200, 36, labelWidths, collapsed.knobsCollapsed);
    REQUIRE(settled.knobs[Waveshaper::Preamp] == juce::Rectangle<int>(34, 1, 25, 24));
    REQUIRE(settled.labels[Waveshaper::Preamp] == juce::Rectangle<int>(37, 25, 18, 6));
    const auto expanded = Presentation::frame(300, 36, labelWidths, settled.knobsCollapsed);
    REQUIRE_FALSE(expanded.knobsCollapsed[Waveshaper::Preamp]);
    REQUIRE(expanded.knobs[Waveshaper::Preamp] == juce::Rectangle<int>(42, 1, 29, 24));
    const auto expandedSettled = Presentation::frame(300, 36, labelWidths, expanded.knobsCollapsed);
    REQUIRE(expandedSettled.knobs[Waveshaper::Preamp] == juce::Rectangle<int>(42, 1, 29, 28));

    const auto vertical = Presentation::frame(36, 300, labelWidths);
    REQUIRE_FALSE(vertical.horizontal);
    REQUIRE(vertical.knobs[Waveshaper::Preamp] == juce::Rectangle<int>(4, 1, 28, 29));
    REQUIRE(vertical.knobs[Waveshaper::Postamp] == vertical.knobs[Waveshaper::Preamp]);
    REQUIRE(vertical.selector == juce::Rectangle<int>(6, 182, 24, 23));
}

TEST_CASE("Waveshaper knob formatting retains original truncation units descriptions and parameter order",
          "[cycle][waveshaper][presentation][formatting]") {
    struct Sample {
        double value;
        const char* preamp;
        const char* postamp;
    };
    const Sample samples[] {
        { 0.0, "-45", "-30" },
        { 0.0625, "-39", "-26" },
        { 0.25, "-22", "-15" },
        { 0.49, "0", "0" },
        { 0.5, "0", "0" },
        { 0.51, "0", "0" },
        { 0.75, "22", "15" },
        { 1.0, "45", "30" }
    };
    for (int width : { 36, 199, 200, 300, 600 }) {
        for (int index : { Waveshaper::Preamp, Waveshaper::Postamp }) {
            CAPTURE(width, index);
            const bool preamp = index == Waveshaper::Preamp;
            auto spec = Presentation::knob(index, width);
            REQUIRE(spec.caption == (preamp ? "Pre" : "Post"));
            REQUIRE(spec.hint == (preamp ? "Preamp" : "Postamp"));
            REQUIRE(WaveshaperState::resetValue(index) == 0.5);
            REQUIRE(spec.displayText(WaveshaperState::resetValue(index)) == "0");
            for (const auto& sample : samples) {
                CAPTURE(sample.value);
                const juce::String display(preamp ? sample.preamp : sample.postamp);
                REQUIRE(spec.displayText(sample.value) == display);
                REQUIRE(spec.consoleText(sample.value) == display + " dB");
                REQUIRE(spec.description(sample.value) == display + " dB - " + spec.hint);
            }
        }
    }
    for (int index : { -1, int(Waveshaper::numWaveshaperParams) }) {
        auto invalid = Presentation::knob(index, 300);
        REQUIRE(invalid.caption.isEmpty());
        REQUIRE(invalid.hint.isEmpty());
        REQUIRE(invalid.displayText(0.5).isEmpty());
        REQUIRE(invalid.description(0.5).isEmpty());
    }

    INFO("Preserve the legacy Post display/DSP discrepancy rather than changing its audible range");
    auto postamp = Presentation::knob(Waveshaper::Postamp, 300);
    REQUIRE(postamp.displayText(1.0) == "30");
    REQUIRE(NumberUtils::toDecibels(Waveshaper::calcPostamp(1.0)) == Catch::Approx(45.0));
    REQUIRE(NumberUtils::toDecibels(Waveshaper::calcPostamp(0.0)) == Catch::Approx(-45.0));
}

TEST_CASE("Waveshaper AA ids retain factors and original no-selection and unknown-factor fallbacks",
          "[cycle][waveshaper][presentation][oversampling]") {
    const int expected[] { 1, 1, 2, 4, 8 };
    for (int selectedId = 0; selectedId < 5; ++selectedId) {
        CAPTURE(selectedId);
        REQUIRE(Presentation::oversampFactors[selectedId] == expected[selectedId]);
        REQUIRE(Presentation::oversampleFactorForSelectedId(selectedId) == expected[selectedId]);
        if (selectedId > 0) {
            REQUIRE(Presentation::oversampleSelectedIdForFactor(expected[selectedId]) == selectedId);
        }
    }
    for (int factor : { -1, 0, 3, 16 }) {
        REQUIRE(Presentation::oversampleSelectedIdForFactor(factor) == 1);
    }
    REQUIRE(Presentation::oversampleFactorForSelectedId(-1) == 1);
    REQUIRE(Presentation::oversampleFactorForSelectedId(5) == 1);
}

TEST_CASE("Waveshaper style takes engine padding and preserves the original non-bipolar curve viewport",
          "[cycle][waveshaper][presentation][viewport]") {
    const auto style = Presentation::style(0.125f);
    REQUIRE_FALSE(style.bipolar);
    REQUIRE(style.colourA == Color(0.8f, 0.8f, 0.9f));
    REQUIRE(style.colourB == style.colourA);
    REQUIRE(juce::String(style.title) == "Waveshaper");
    REQUIRE(style.nameCorner == juce::Point<float>(-25.f, 25.f));
    REQUIRE(juce::String(style.oversampleCaption) == "AA factor");
    REQUIRE(style.labelInk == juce::Colour::greyLevel(0.55f));
    REQUIRE(style.oversampleLabelInk == juce::Colour::greyLevel(0.65f));
    for (float padding : { 0.125f, 0.2f }) {
        const auto configured = Presentation::style(padding);
        REQUIRE(configured.grid.paddingLeft == padding);
        REQUIRE(configured.grid.paddingRight == padding);
        REQUIRE(configured.grid.paddingTop == padding);
        REQUIRE(configured.grid.paddingBottom == padding);
        REQUIRE_FALSE(configured.grid.timeRelevant);
        REQUIRE(configured.initialZoom == ZoomRect(0.5f * padding, 0.5f * padding, 1.f - padding, 1.f - padding));
    }
}
