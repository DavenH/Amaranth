#include <array>
#include <type_traits>

#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/IconButtonPresentation.h>

namespace {
using IconButtonPresentation::EffectKind;
using IconButtonPresentation::Input;
using IconButtonPresentation::calculate;
}

TEST_CASE("IconButton preserves effect priority, applicability and foreground pass opacity", "[icon-button][presentation]") {
    struct State {
        bool applicable;
        bool hover;
        bool down;
        int pending;
        EffectKind effect;
        float opacity;
    };
    const std::array<State, 9> states {{
        { true, false, false, 0, EffectKind::Shadow, 1.f },
        { true, false, false, -1, EffectKind::Shadow, 1.f },
        { true, false, false, 3, EffectKind::Pending, 0.7f },
        { true, true, false, 0, EffectKind::Hover, 0.5f },
        { true, true, false, 3, EffectKind::Hover, 0.5f },
        { true, false, true, 0, EffectKind::Pressed, 0.7f },
        { true, true, true, 3, EffectKind::Pressed, 0.7f },
        { false, false, false, 0, EffectKind::None, 0.4f },
        { false, true, true, 3, EffectKind::None, 0.4f }
    }};
    for (const auto& state : states) {
        Input input { 24, 24 };
        input.applicable = state.applicable;
        input.mouseOver = state.hover;
        input.buttonDown = state.down;
        input.pendingCount = state.pending;
        const auto result = calculate(input);
        REQUIRE(result.effect.kind == state.effect);
        REQUIRE(result.image.opacity == state.opacity);
    }
    const auto hover = IconButtonPresentation::effectStyle(EffectKind::Hover);
    REQUIRE(hover.radius == 2.f);
    REQUIRE(hover.colour == juce::Colours::lightblue.withAlpha(0.5f));
    REQUIRE(IconButtonPresentation::effectStyle(EffectKind::Shadow).offset == juce::Point<int>(2, 1));
    REQUIRE(IconButtonPresentation::effectStyle(EffectKind::Pressed).colour == juce::Colour(240, 180, 0));
    REQUIRE(IconButtonPresentation::effectStyle(EffectKind::Pending).colour == juce::Colour(90, 180, 240));
}

TEST_CASE("IconButton keeps fixed 24-frame placement and independent highlight and power products", "[icon-button][presentation]") {
    static_assert(!std::is_copy_assignable_v<IconButtonPresentation::Result>);
    Input input { 31, 27, 30, 20, true, true, true };
    const auto result = calculate(input);
    REQUIRE(result.image.bounds == juce::Rectangle<int>(-3, 2, 30, 20));
    REQUIRE(result.highlight.visible);
    REQUIRE(result.highlight.bounds == juce::Rectangle<float>(0, 0, 24, 24));
    REQUIRE(result.highlight.centre == juce::Point<float>(5, 5));
    REQUIRE(result.highlight.edge == juce::Point<float>(26, 20));
    REQUIRE(result.highlight.inner == juce::Colour::greyLevel(0.7f));
    REQUIRE(result.highlight.outer == juce::Colour(70, 84, 98));
    REQUIRE(result.highlight.opacity == 0.35f);
    REQUIRE(result.highlight.cornerRadius == 2.f);
    REQUIRE(result.power.bounds == juce::Rectangle<int>(2, 2, 2, 2));
    REQUIRE(result.power.ink == juce::Colour(204, 204, 204));
    input.applicable = false;
    REQUIRE_FALSE(calculate(input).highlight.visible);
    REQUIRE(calculate(input).power.visible);
    REQUIRE(calculate(input).power.ink == result.power.ink);
    input.highlit = false;
    REQUIRE(calculate(input).power.ink == juce::Colour(153, 153, 153));
    input.width = 1;
    input.height = 1;
    REQUIRE(calculate(input).power.bounds.isEmpty());
    input.imageWidth = 25;
    REQUIRE(calculate(input).image.bounds.getX() == 0);
    REQUIRE(IconButtonPresentation::atlasCell(8, 1) == juce::Rectangle<int>(192, 24, 24, 24));
}

TEST_CASE("IconButton outline is a separate actual-bounds rounded half-pixel stroke", "[icon-button][presentation]") {
    const auto outline = IconButtonPresentation::outline(31, 27);
    REQUIRE(outline.path.getBounds() == juce::Rectangle<float>(0, 0, 30, 26));
    REQUIRE(outline.translation == juce::Point<float>(0.5f, 0.5f));
    REQUIRE(outline.thickness == 1.f);
    REQUIRE(outline.ink == juce::Colours::black);
    const auto fill = IconButtonPresentation::outlineFill(outline);
    REQUIRE(fill.contains(15.f, 0.5f));
    REQUIRE(fill.contains(0.5f, 13.f));
    REQUIRE_FALSE(fill.contains(15.f, 13.f));
    REQUIRE_FALSE(outline.path.contains(0.1f, 0.1f));
    REQUIRE(outline.path.contains(15.f, 13.f));
}
