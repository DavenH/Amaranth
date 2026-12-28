#include <catch2/catch_test_macros.hpp>

#include "UI/Widgets/AmaranthMidiKeyboard.h"

using namespace juce;
using namespace Amaranth;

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
