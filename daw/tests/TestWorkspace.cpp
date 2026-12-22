#include <catch2/catch_test_macros.hpp>

#include "UI/Workspace.h"

namespace {
using namespace juce;
using namespace Daw;

MouseEvent pointer(Component& target, Point<float> position) {
    const auto now = Time::getCurrentTime();
    return { Desktop::getInstance().getMainMouseSource(), position, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, &target, &target, now, position, now, 1, false };
}

TEST_CASE("DAW piano roll arrow edits, duplication and Backspace stay inside the clip", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.durationSeconds = 8.;
    phrase.tempoBpm = 120.;
    phrase.notes.push_back({ 60, 90, 1., 0.5 });
    int changes = 0;
    Amaranth::PresetMidiEditor editor(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++changes;
    }, {}, {}, {}, {}, {}, 0., true);
    REQUIRE(editor.keyPressed(KeyPress('A', ModifierKeys::commandModifier, 0)));
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::upKey)));
    REQUIRE(phrase.notes.front().startSeconds == 1.125);
    REQUIRE(phrase.notes.front().pitch == 61);
    REQUIRE(editor.keyPressed(KeyPress('D', ModifierKeys::commandModifier, 0)));
    REQUIRE(phrase.notes.size() == 2);
    REQUIRE(phrase.notes.back().startSeconds == 1.625);
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::backspaceKey)));
    REQUIRE(phrase.notes.size() == 1);
    REQUIRE(changes == 4);
}

TEST_CASE("Clip pinch anchors time and playback leaves manual pan alone", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.durationSeconds = 16.;
    phrase.tempoBpm = 120.;
    double seek = -1;
    double playing = 0.;
    Amaranth::PresetMidiEditor editor(phrase, {}, {}, {}, [&] { return playing; }, {},
            [&](double value) { seek = value; }, 0., true);
    auto ruler = editor.playbackRuler();
    auto at = pointer(editor, { ruler.getX() + ruler.getWidth() * 0.25f, ruler.getCentreY() });
    editor.mouseMagnify(at, 2.f);
    editor.mouseDown(at);
    editor.mouseUp(at);
    REQUIRE(std::abs(seek - 2.) < 0.001);
    MouseWheelDetails pan;
    pan.deltaX = -0.5f;
    pan.deltaY = 0.f;
    pan.isReversed = false;
    editor.mouseWheelMove(at, pan);
    playing = 15.;
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    editor.mouseDown(at);
    editor.mouseUp(at);
    REQUIRE(std::abs(seek - 4.) < 0.001);
}

TEST_CASE("Workspace pinch centres on the pointer and keyboard edits respect track selection", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    for (String track : { "a", "b" }) {
        session.dispatch(object({ { "type", "addTrack" }, { "trackId", track } }));
        session.dispatch(object({ { "type", "createClip" }, { "clipId", "clip-" + track },
                { "trackId", track }, { "startBeat", 0 }, { "lengthBeats", 8 } }));
    }
    Workspace window(session);
    window.setSize(1336, 780);
    auto at = pointer(window, { 472.f, 52.f });
    window.mouseMagnify(at, 2.f);
    window.mouseDown(at);
    REQUIRE(session.audio().position.load() == 24.);
    window.mouseDown(pointer(window, { 496.f, 52.f }));
    REQUIRE(session.audio().position.load() == 25.);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(session.audio().position.load() == 29.);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::upKey)));
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    REQUIRE(session.selection() == "clip-a");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::backspaceKey)));
    REQUIRE_FALSE(locate(session.project(), "clip-a").isValid());
    REQUIRE(locate(session.project(), "clip-b").isValid());
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    REQUIRE(locate(session.project(), "clip-a").isValid());
}

TEST_CASE("Every DAW action icon has an accessible title and legible native size", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    constexpr int count = (int) Icon::Count;
    Image strip(Image::ARGB, count * 30, 56, true);
    Graphics g(strip);
    g.fillAll(Palette::surface);
    for (int i = 0; i < count; ++i) {
        IconButton button((Icon) i);
        button.setColour(TextButton::textColourOffId, Palette::text);
        button.setSize(30, 28);
        REQUIRE(button.getTitle().isNotEmpty());
        auto image = button.createComponentSnapshot(button.getLocalBounds());
        int pixels = 0;
        Rectangle<int> ink;
        for (int y = 0; y < image.getHeight(); ++y) {
            for (int x = 0; x < image.getWidth(); ++x) {
                if (image.getPixelAt(x, y).getAlpha() >= 100) {
                    ink = ink.getUnion({ x, y, 1, 1 });
                    ++pixels;
                }
            }
        }
        CAPTURE(i, pixels);
        REQUIRE(jmax(ink.getWidth(), ink.getHeight()) >= 12);
        REQUIRE(Rectangle<int>(5, 4, 20, 20).contains(ink));
        REQUIRE(pixels >= 36);
        g.drawImageAt(image, 30 * i, 0);
        Graphics::ScopedSaveState state(g);
        g.setOrigin(30 * i, 28);
        button.paintButton(g, true, false);
    }
    if (auto path = SystemStats::getEnvironmentVariable("DAW_ICON_REVIEW", {}); path.isNotEmpty()) {
        FileOutputStream out { File(path) };
        REQUIRE(PNGImageFormat().writeImageToStream(strip, out));
    }
}
}
