#include <array>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/TabbedSelectorPresentation.h>

#include "Support/TabbedSelectorReference.h"

namespace {

namespace Tabs = TabbedSelectorPresentation;

std::array<float, 6> matrix(const juce::AffineTransform& transform) {
    return { transform.mat00, transform.mat01, transform.mat02, transform.mat10, transform.mat11, transform.mat12 };
}

int originalHit(int width, int tabHeight, int count, juce::Point<int> position) {
    for (int index = 0; index < count; ++index) {
        if (juce::Rectangle<int>(0, index * tabHeight, width, tabHeight).contains(position)) {
            return index;
        }
    }
    return -1;
}

}

TEST_CASE("TabbedSelector preserves integer height truncation and hit bands independently of paint insets",
          "[tabs][rail][presentation][input]") {
    for (int width : { 22, 30, 51 }) {
        for (int height : { 10, 71, 240, 317, 601 }) {
            for (int count : { 1, 2, 3, 6 }) {
                const int tabHeight = int(float(height - 10) / float(count) - 0.5f);
                const auto geometry = Tabs::geometry(width, height, count);
                REQUIRE(geometry.tabHeight == tabHeight);
                for (int index = -1; index <= count; ++index) {
                    REQUIRE(Tabs::tabBounds(geometry, index) == (index < 0 || index >= count
                            ? juce::Rectangle<int>() : juce::Rectangle<int>(0, index * tabHeight, width, tabHeight)));
                    for (int x : { -1, 0, width - 1, width }) {
                        for (int y : { index * tabHeight - 1, index * tabHeight, index * tabHeight + 1, height - 1, height }) {
                            REQUIRE(Tabs::hitTest(geometry, { x, y }) == originalHit(width, tabHeight, count, { x, y }));
                        }
                    }
                }
            }
        }
    }
    const auto geometry = Tabs::geometry(22, 240, 3);
    REQUIRE(geometry.tabHeight == 76);
    REQUIRE(Tabs::hitTest(geometry, { 10, 0 }) == 0);
    REQUIRE(Tabs::hitTest(geometry, { 10, 4 }) == 0);
    REQUIRE(Tabs::hitTest(geometry, { 10, 75 }) == 0);
    REQUIRE(Tabs::hitTest(geometry, { 10, 76 }) == 1);
    REQUIRE(Tabs::hitTest(geometry, { 10, 227 }) == 2);
    REQUIRE(Tabs::hitTest(geometry, { 10, 228 }) == -1);
    REQUIRE(Tabs::hitTest(Tabs::geometry(22, 240, 0), { 10, 0 }) == -1);
}

TEST_CASE("TabbedSelector shared paths preserve the original selected bridges stroke and paint order",
          "[tabs][rail][presentation][paths]") {
    const juce::StringArray names { "Waveform", "Effects", "Presets" };
    for (int width : { 22, 30 }) {
        for (int height : { 240, 317, 601 }) {
            const auto geometry = Tabs::geometry(width, height, 3);
            for (int selected : { -1, 0, 1, 2 }) {
                for (int hovered : { -1, 0, 1, 2 }) {
                    const auto frame = Tabs::frame(geometry, names, selected, hovered);
                    std::vector<int> order;
                    for (int index = 0; index < 3; ++index) {
                        if (index != selected) {
                            order.push_back(index);
                        }
                    }
                    if (selected >= 0) {
                        order.push_back(selected);
                    }
                    REQUIRE(frame.shapes.size() == order.size());
                    for (std::size_t position = 0; position < order.size(); ++position) {
                        const int index = order[position];
                        const bool active = index == selected;
                        const auto expected = TabbedSelectorReference::path(width, height, 3, geometry.tabHeight, index, active);
                        const auto& actual = frame.shapes[position];
                        REQUIRE(actual.path == expected);
                        REQUIRE(actual.selected == active);
                        REQUIRE(actual.fill == (active ? juce::Colour(0.60f, 0.35f, 0.25f, 1.f)
                                : juce::Colour::greyLevel(index == hovered ? 0.20f : 0.15f)));
                        juce::Path stroke;
                        if (active) {
                            juce::PathStrokeType(1.f).createStrokedPath(stroke, expected,
                                                                      juce::AffineTransform::translation(-0.5f, -0.5f));
                        }
                        REQUIRE(actual.outlinePath == stroke);
                    }
                }
            }
        }
    }
}

TEST_CASE("TabbedSelector retains the original 14px measure 15px inset label transform and source ownership",
          "[tabs][rail][presentation][text]") {
    const auto geometry = Tabs::geometry(22, 240, 3);
    juce::StringArray names { "Waveform", "Effects", "Presets" };
    const auto frame = Tabs::frame(geometry, names, 1, 2);
    names.set(0, "Changed after preparation");
    REQUIRE(frame.labels[0].text == "WAVEFORM");
    REQUIRE(frame.labels[1].text == "EFFECTS");
    REQUIRE(frame.labels[2].text == "PRESETS");
    REQUIRE(Tabs::measurementFontHeight == 14);
    REQUIRE(InsetLabelPresentation::fontHeight == 15);
    for (int index = 0; index < 3; ++index) {
        const auto& label = frame.labels[std::size_t(index)];
        REQUIRE(label.bounds == juce::Rectangle<int>(0, 0, 76, 22));
        REQUIRE(label.style.offset == juce::Point<float>(-0.8f, 0.8f));
        REQUIRE(label.style.dim == juce::Colours::black);
        REQUIRE(matrix(Tabs::unscaledTextTransform(geometry, label)) == matrix(Tabs::textTransform(geometry, label, 0)));
        REQUIRE(label.style.bright == juce::Colour::fromHSV(0.6f, index == 1 ? 0.45f : 0.f,
                0.3f + (index == 1 ? 0.28f : index == 2 ? 0.18f : 0.f), 1.f));
        for (int measuredWidth : { 24, 56, 83, 137 }) {
            const float scale = float(juce::jmin(76 - 20, measuredWidth)) / float(measuredWidth);
            auto expected = juce::AffineTransform().rotated(juce::MathConstants<float>::halfPi);
            expected = expected.scaled(1, scale).translated(4, float(5 + index * 76)).translated(22 - 6, 0);
            REQUIRE(matrix(Tabs::textTransform(geometry, label, measuredWidth)) == matrix(expected));
        }
    }
}

TEST_CASE("InsetLabel shared paint preserves the original two centred passes and offset clipping",
          "[tabs][rail][presentation][inset]") {
    // Final GUI release drains DeletedAtShutdown after all local font/graphics users are gone.
    juce::ScopedJuceInitialiser_GUI gui;
    const juce::Rectangle<int> bounds(0, 0, 76, 22);
    const auto style = InsetLabelPresentation::coloured(0.45f, 0.58f, { -0.8f, 0.8f });
    const juce::Font font(juce::FontOptions(15, juce::Font::bold));
    juce::GlyphArrangement glyphs;
    glyphs.addCurtailedLineOfText(font, "EFFECTS", 0, 0, 76, false);
    const auto glyphBounds = glyphs.getBoundingBox(0, -1, false);
    const auto firstGlyphX = glyphs.getGlyph(0).getBounds().getX();
    const auto baseline = InsetLabelPresentation::centredBaseline(bounds, glyphBounds.getWidth(),
                                                                 font.getHeight(), font.getAscent());
    glyphs.justifyGlyphs(0, glyphs.getNumGlyphs(), 0, 0, 76, 22, juce::Justification::centred);
    REQUIRE(glyphs.getGlyph(0).getBaselineY() == Catch::Approx(baseline.y).margin(0.0001));
    REQUIRE(glyphs.getGlyph(0).getBounds().getX()
            == Catch::Approx(baseline.x + firstGlyphX - glyphBounds.getX()).margin(0.0001));
    juce::Image expected(juce::Image::ARGB, 76, 22, true);
    juce::Graphics original(expected);
    original.setFont(juce::Font(juce::FontOptions(15, juce::Font::bold)));
    original.setColour(juce::Colour::fromHSV(0.6f, 0.45f, 0.58f, 1));
    original.drawText("WAVEFORM", bounds, juce::Justification::centred, false);
    original.addTransform(juce::AffineTransform::translation(-0.8f, 0.8f));
    original.setColour(juce::Colours::black);
    original.drawText("WAVEFORM", bounds, juce::Justification::centred, false);
    juce::Image actual(juce::Image::ARGB, 76, 22, true);
    juce::Graphics graphics(actual);
    InsetLabelPresentation::paint(graphics, bounds, "WAVEFORM", style, font);
    for (int y = 0; y < 22; ++y) {
        for (int x = 0; x < 76; ++x) {
            REQUIRE(actual.getPixelAt(x, y) == expected.getPixelAt(x, y));
        }
    }
}
