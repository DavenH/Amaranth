#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/CalloutPresentation.h>
#include <UI/Presentation/CornerResizePresentation.h>
#include <UI/Presentation/GeneralControlsPresentation.h>
#include <UI/Presentation/JustifiedTextPresentation.h>
#include <UI/Presentation/TextEditorPresentation.h>

TEST_CASE("Original general toolbar retains every cluster slot and strict expansion thresholds",
          "[cycle][general-controls][presentation][layout]") {
    const auto narrow = GeneralControlsPresentation::frame(220, 180);
    REQUIRE(narrow.callouts == std::vector<juce::Rectangle<int>> {
        { 10, 80, 24, 24 }, { 54, 80, 24, 24 }, { 98, 80, 79, 24 }, { 184, 80, 24, 24 }
    });
    const auto threshold = GeneralControlsPresentation::frame(310, 180);
    const auto expanded = GeneralControlsPresentation::frame(311, 180);
    REQUIRE(threshold.callouts[1] == juce::Rectangle<int>(121, 80, 24, 24));
    REQUIRE(expanded.callouts[1] == juce::Rectangle<int>(121, 80, 104, 24));
    const auto wide = GeneralControlsPresentation::frame(500, 181);
    REQUIRE(wide.callouts == std::vector<juce::Rectangle<int>> {
        { 34, 80, 104, 24 }, { 169, 80, 104, 24 }, { 304, 80, 79, 24 }, { 414, 80, 54, 24 }
    });
    auto slots = GeneralControlsPresentation::originalSlots();
    slots[1] = { CalloutPresentation::collapsedSize(), true };
    REQUIRE(GeneralControlsPresentation::frame(500, 180, slots).callouts[1].getWidth() == 24);
    const auto& buttons = GeneralControlsPresentation::presetButtons();
    REQUIRE(buttons[0].cell == juce::Point<int>(2, 3));
    REQUIRE(buttons[1].cell == juce::Point<int>(8, 5));
    REQUIRE(buttons[2].cell == juce::Point<int>(2, 8));
    REQUIRE(buttons[3].cell == juce::Point<int>(3, 8));
    using Cluster = GeneralControlsPresentation::Cluster;
    REQUIRE(GeneralControlsPresentation::captionSpan(Cluster::Tool) == std::array<int, 2> { 0, 2 });
    REQUIRE(GeneralControlsPresentation::captionSpan(Cluster::Preset) == std::array<int, 2> { 0, 3 });
    REQUIRE(GeneralControlsPresentation::captionSpan(Cluster::Transport) == std::array<int, 2> { 0, 2 });
    REQUIRE(GeneralControlsPresentation::captionSpan(Cluster::Surface) == std::array<int, 2> { 0, 1 });
}

TEST_CASE("Original callout retains removed icon bounds until expansion or popup presentation",
          "[cycle][general-controls][presentation][callout]") {
    const auto popup = CalloutPresentation::popup(4, false);
    REQUIRE(popup.size == juce::Point<int>(26, 104));
    REQUIRE(popup.offset == juce::Point<int>(2, 26));
    REQUIRE(popup.icons == std::vector<juce::Rectangle<int>> {
        { 1, 1, 24, 24 }, { 1, 26, 24, 24 }, { 1, 51, 24, 24 }, { 1, 76, 24, 24 }
    });
    REQUIRE(CalloutPresentation::pulloutCell(false) == juce::Point<int>(7, 7));
    const auto initial = CalloutPresentation::frame(24, 24, true, false, popup.icons);
    REQUIRE(initial.retracted);
    REQUIRE(initial.icons == popup.icons);
    REQUIRE(initial.pullout == juce::Rectangle<int>(0, 0, 24, 100));
    const auto expanded = CalloutPresentation::frame(101, 24, true, false, initial.icons);
    REQUIRE_FALSE(expanded.retracted);
    REQUIRE(expanded.icons.back() == juce::Rectangle<int>(72, 0, 24, 24));
    const auto shrunk = CalloutPresentation::frame(24, 24, true, false, expanded.icons);
    REQUIRE(shrunk.retracted);
    REQUIRE(shrunk.icons == expanded.icons);
    REQUIRE(CalloutPresentation::frame(101, 24, true, true, expanded.icons).retracted);
    REQUIRE_FALSE(CalloutPresentation::isCollapsed(101, 24, 4, true, true));

    const juce::Rectangle<int> parent(54, 80, 24, 24);
    const auto verticalSpan = juce::Rectangle<int>(popup.icons.front().getTopLeft(), popup.icons.back().getBottomRight());
    const auto horizontalSpan = juce::Rectangle<int>(expanded.icons.front().getTopLeft(), expanded.icons.back().getBottomRight());
    REQUIRE(JustifiedTextPresentation::baseline(verticalSpan, 30, true, parent) == juce::Point<int>(52, 76));
    REQUIRE(JustifiedTextPresentation::leftBaseline({ 0, 0, 24, 11 }) == juce::Point<int>(0, 5));
    REQUIRE(JustifiedTextPresentation::leftBaseline({ 4, 145, 24, 11 }) == juce::Point<int>(4, 150));
    REQUIRE(JustifiedTextPresentation::captionBaselineY({ 4, 52, 56, 11 }) == 56);
    REQUIRE(JustifiedTextPresentation::baseline(horizontalSpan, 30, true, parent) == juce::Point<int>(87, 75));
}

TEST_CASE("Original pullout hover lifetime cancels pending hide when pointer reaches popup",
          "[cycle][general-controls][presentation][interaction]") {
    using Event = CalloutPresentation::Event;
    auto state = CalloutPresentation::update({}, Event::TriggerEntered);
    REQUIRE(state.visible);
    REQUIRE_FALSE(state.hidePending);
    state = CalloutPresentation::update(state, Event::TriggerExited);
    REQUIRE(state.visible);
    REQUIRE(state.hidePending);
    REQUIRE(CalloutPresentation::hideDelayMs == 400);
    state = CalloutPresentation::update(state, Event::PopupEntered);
    REQUIRE(state.visible);
    REQUIRE_FALSE(state.hidePending);
    state = CalloutPresentation::update(state, Event::PopupExited);
    REQUIRE(state.hidePending);
    state = CalloutPresentation::update(state, Event::HideTimeout);
    REQUIRE_FALSE(state.visible);
    REQUIRE_FALSE(state.hidePending);
    state = CalloutPresentation::update(state, Event::TriggerEntered);
    state = CalloutPresentation::update(state, Event::Closed);
    REQUIRE_FALSE(state.visible);
    REQUIRE_FALSE(state.hidePending);
}

TEST_CASE("Shared text editor outline preserves the original border and SDK bevel with focus and theme overrides",
          "[cycle][text-editor][presentation][outline]") {
    const auto colours = TextEditorPresentation::defaultColours();
    for (bool enabled : { false, true }) {
        for (bool focused : { false, true }) {
            for (bool readOnly : { false, true }) {
                for (bool metadataTheme : { false, true }) {
                    CAPTURE(enabled, focused, readOnly, metadataTheme);
                    const auto normal = metadataTheme ? juce::Colour::greyLevel(0.28f) : colours.outline;
                    const auto focus = metadataTheme ? juce::Colours::orange.withMultipliedBrightness(0.75f)
                                                     : colours.focusedOutline;
                    juce::Image expected(juce::Image::ARGB, 64, 22, true);
                    juce::Image actual(juce::Image::ARGB, 64, 22, true);
                    {
                        juce::Graphics graphics(expected);
                        graphics.fillAll(colours.background);
                        if (enabled) {
                            const bool editing = focused && !readOnly;
                            graphics.setColour(editing ? focus : normal);
                            graphics.drawRect(0, 0, 64, 22);
                            graphics.setOpacity(1.f);
                            const auto shadow = colours.shadow.withMultipliedAlpha(editing ? 0.75f : 1.f);
                            juce::LookAndFeel_V2::drawBevel(graphics, 0, 0, 64, 22, 3, shadow, shadow, false, true);
                        }
                    }
                    {
                        juce::Graphics graphics(actual);
                        graphics.fillAll(colours.background);
                        TextEditorPresentation::paintOutline(graphics, TextEditorPresentation::outline(64, 22,
                                enabled, focused, readOnly, normal, focus, colours.shadow));
                    }
                    int differences = 0;
                    for (int y = 0; y < actual.getHeight(); ++y) {
                        for (int x = 0; x < actual.getWidth(); ++x) {
                            differences += actual.getPixelAt(x, y) != expected.getPixelAt(x, y);
                        }
                    }
                    REQUIRE(differences == 0);
                }
            }
        }
    }
}

TEST_CASE("Shared corner artwork retains original C1 line primitive coverage",
          "[cycle][corner-resize][presentation]") {
    juce::Image expected(juce::Image::ARGB, 18, 18, true);
    juce::Image actual(juce::Image::ARGB, 18, 18, true);
    {
        juce::Graphics graphics(expected);
        const float thickness = 18 * 0.075f;
        for (float portion = 0.f; portion < 1.f; portion += 0.3f) {
            graphics.setColour(juce::Colours::lightgrey);
            graphics.drawLine(18 * portion, 19.f, 19.f, 18 * portion, thickness);
            graphics.setColour(juce::Colours::darkgrey);
            graphics.drawLine(18 * portion + thickness, 19.f, 19.f, 18 * portion + thickness, thickness);
        }
    }
    {
        juce::Graphics graphics(actual);
        CornerResizePresentation::paint(graphics, CornerResizePresentation::frame(18, 18));
    }
    int differences = 0;
    for (int y = 0; y < 18; ++y) {
        for (int x = 0; x < 18; ++x) {
            differences += actual.getPixelAt(x, y) != expected.getPixelAt(x, y);
        }
    }
    REQUIRE(differences == 0);
}
