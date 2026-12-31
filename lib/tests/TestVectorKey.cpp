#include <catch2/catch_test_macros.hpp>

#include "UI/Widgets/AmaranthMidiKeyboard.h"

using namespace juce;
using namespace Amaranth;

TEST_CASE("Hover traces the sides and playing tip but leaves the back of a key dark",
        "[keyboard][keyboard-pixels]") {
    ScopedJuceInitialiser_GUI gui;
    VectorKeyPainter painter;
    for (const bool vertical : { false, true }) {
        for (const int note : { 61, 62 }) {
            const auto render = [&](bool hovered) {
                Image image(Image::RGB, vertical ? 80 : 20, vertical ? 20 : 80, true);
                Graphics g(image);
                painter.paint(g, image.getBounds().toFloat(), VectorKeyPalette::Silver, note,
                        { false, hovered }, 3, vertical);
                return image;
            };
            const auto idle = render(false);
            const auto hover = render(true);
            const auto changed = [&](int across, int along) {
                const int x = vertical ? along : across;
                const int y = vertical ? across : along;
                return idle.getPixelAt(x, y) != hover.getPixelAt(x, y);
            };
            REQUIRE_FALSE(changed(10, 0));
            REQUIRE(changed(1, 40));
            REQUIRE(changed(18, 40));
            REQUIRE(changed(10, 79));
        }
    }
}

TEST_CASE("Key lighting follows the upper edge of a piano roll and the left edge of a strip",
        "[keyboard][keyboard-pixels]") {
    ScopedJuceInitialiser_GUI gui;
    VectorKeyPainter painter;
    for (const auto palette : { VectorKeyPalette::Silver, VectorKeyPalette::SmokedSilver, VectorKeyPalette::Ivory }) {
        for (const bool vertical : { false, true }) {
            const Rectangle<int> bounds = vertical ? Rectangle<int>(80, 20) : Rectangle<int>(20, 80);
            Image image(Image::RGB, bounds.getWidth(), bounds.getHeight(), true);
            Graphics g(image);
            painter.paint(g, bounds.toFloat(), palette, 62, {}, 3, vertical);
            auto brightness = [&](int across, int along) {
                return (vertical ? image.getPixelAt(along, across) : image.getPixelAt(across, along)).getBrightness();
            };
            REQUIRE(brightness(2, 24) > brightness(17, 24));
            REQUIRE(brightness(10, 67) < brightness(10, 42));
            REQUIRE(brightness(10, 67) < brightness(4, 67));
            REQUIRE(brightness(10, 67) < brightness(10, 77));
        }
    }
}

TEST_CASE("Smoked silver shows the audition note and mapping independently of the held note",
        "[keyboard][keyboard-pixels]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    AmaranthMidiKeyboard keyboard(state, MidiKeyboardComponent::horizontalKeyboard);
    keyboard.setScrollButtonsVisible(false);
    keyboard.setAvailableRange(60, 71);
    keyboard.setLowestVisibleKey(60);
    keyboard.setKeyWidth(12.f);
    keyboard.setSize(84, 60);
    keyboard.setMidiRange({ 60, 65 });
    keyboard.setHighlightedNote(62);
    const auto snapshot = [&] {
        return keyboard.createComponentSnapshot(keyboard.getLocalBounds(), true, 2.f);
    };
    const auto first = snapshot();
    const auto note = keyboard.getRectangleForKey(62);
    const int x = roundToInt(note.getCentreX() * 2.f);
    const int y = roundToInt(note.getHeight() * 0.84f * 2.f);
    const auto dot = first.getPixelAt(x, y);
    REQUIRE(dot.getBlue() > dot.getRed() + 30);
    const auto band = first.getPixelAt(x, 2);
    REQUIRE(band.getRed() > band.getBlue() + 80);
    keyboard.setHighlightedNote(63);
    const auto moved = snapshot();
    REQUIRE(moved.getPixelAt(x, y).getBrightness() < dot.getBrightness());
    REQUIRE(moved.getPixelAt(x, 2) == band);

    Image held(Image::RGB, 24, 120, true);
    Graphics g(held);
    g.addTransform(AffineTransform::scale(2.f));
    VectorKeyPainter painter;
    painter.paint(g, note.withPosition(0.f, 0.f), VectorKeyPalette::SmokedSilver, 62, { true, false, true, true });
    REQUIRE(held.getPixelAt(12, 2) == band);
    REQUIRE(held.getPixelAt(12, y) == dot);
    REQUIRE(held.getPixelAt(12, 60).getGreen() > first.getPixelAt(x, 60).getGreen() + 60);
}

TEST_CASE("Accidental groups leave matching E and F and B and C shoulders", "[keyboard]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    AmaranthMidiKeyboard keyboard(state, MidiKeyboardComponent::horizontalKeyboard);
    keyboard.setScrollButtonsVisible(false);
    keyboard.setAvailableRange(60, 73);
    keyboard.setLowestVisibleKey(60);
    keyboard.setSize(240, 80);
    for (const float width : { 14.4f, 16.8f, 24.f }) {
        keyboard.setKeyWidth(width);
        const auto key = [&](int note) { return keyboard.getRectangleForKey(note); };
        const float e = key(64).getRight() - key(63).getRight();
        const float f = key(66).getX() - key(65).getX();
        const float b = key(71).getRight() - key(70).getRight();
        const float c = key(73).getX() - key(72).getX();
        REQUIRE(std::abs(e - f) < 0.001f);
        REQUIRE(std::abs(b - c) < 0.001f);
        REQUIRE(std::abs(e - width * 0.625f) < 0.001f);
    }
}

TEST_CASE("Natural cutouts catch light only beside a neighbouring accidental and share its flat back",
        "[keyboard][keyboard-pixels]") {
    ScopedJuceInitialiser_GUI gui;
    MidiKeyboardState state;
    AmaranthMidiKeyboard keyboard(state, MidiKeyboardComponent::horizontalKeyboard);
    keyboard.setScrollButtonsVisible(false);
    keyboard.setKeyWidth(32.f);
    keyboard.setSize(64, 80);
    for (const int scale : { 1, 2 }) {
        const auto snapshot = [&](int last) {
            keyboard.setAvailableRange(60, last);
            keyboard.setLowestVisibleKey(60);
            return keyboard.createComponentSnapshot(keyboard.getLocalBounds(), true, (float) scale);
        };
        const auto plain = snapshot(60);
        const auto cut = snapshot(62);
        const auto sharp = keyboard.getRectangleForKey(61);
        for (const int x : { 10 * scale, roundToInt(sharp.getCentreX() * scale) }) {
            REQUIRE(cut.getPixelAt(x, scale - 1).getBlue() < 25);
            REQUIRE(cut.getPixelAt(x, scale).getBlue() > 35);
        }
        REQUIRE(cut.getPixelAt(10 * scale, scale) == plain.getPixelAt(10 * scale, scale));
        REQUIRE(cut.getPixelAt(10 * scale, scale).getBlue() <= cut.getPixelAt(10 * scale, 4 * scale).getBlue() + 2);
        const int side = (int) std::floor(sharp.getX() * scale) - 1;
        const int y = 20 * scale;
        REQUIRE(cut.getPixelAt(side, y).getBlue() > plain.getPixelAt(side, y).getBlue() + 6);
    }
}
