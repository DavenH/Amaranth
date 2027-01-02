#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "UI/Workspace.h"
#include "UI/PluginMenu.h"
#include "Midi/ControlCurveView.h"
#include "Midi/PatternPlaybackSchedule.h"
#include "Midi/PlaybackCursor.h"

namespace {
using namespace juce;
using namespace Daw;

MouseEvent pointer(Component& target, Point<float> position, int modifiers = 0, int clicks = 1) {
    const auto now = Time::getCurrentTime();
    return { Desktop::getInstance().getMainMouseSource(), position, ModifierKeys::leftButtonModifier | modifiers,
            1.f, 0.f, 0.f, 0.f, 0.f, &target, &target, now, position, now, clicks, false };
}

bool samePixels(const Image& first, const Image& second) {
    if (first.getBounds() != second.getBounds() || first.getFormat() != second.getFormat()) {
        return false;
    }
    Image::BitmapData a(first, Image::BitmapData::readOnly);
    Image::BitmapData b(second, Image::BitmapData::readOnly);
    for (int row = 0; row < a.height; ++row) {
        if (std::memcmp(a.getLinePointer(row), b.getLinePointer(row), (size_t) a.width * a.pixelStride) != 0) {
            return false;
        }
    }
    return true;
}

TEST_CASE("Output clock follows audible frames across delayed blocks and transport jumps", "[daw][ui]") {
    const double block = 512. / 44100.;
    OutputClock clock;
    double next = 0.;
    for (int i = 0; i < 240; ++i) {
        const double now = i / 120.;
        while (next <= now) {
            clock.publish(next + 0.245, 2. * next, block, 120.);
            next += block;
        }
        REQUIRE(std::abs(clock.at(now, 99.) - 2. * jmax(0., now - 0.245)) < 1.e-8);
    }
    clock.reset();
    REQUIRE(clock.at(3., 7.) == 7.);
    clock.publish(3.25, 7., 0.5, 120.);
    clock.publish(3.75, 2., 0.5, 60.);
    REQUIRE(clock.at(3., 9.) == 7.);
    REQUIRE(clock.at(3.5, 9.) == 7.5);
    REQUIRE(clock.at(3.75, 9.) == 2.);
    REQUIRE(clock.at(4.5, 9.) == 2.5);
}

TEST_CASE("Fractional playhead motion repaints cleanly inside the two cursor strips", "[daw][ui]") {
    using namespace Amaranth::PlaybackCursor;
    ScopedJuceInitialiser_GUI gui;
    auto draw = [](Image image, float x, RectangleList<int> region) {
        Graphics g(image);
        g.reduceClipRegion(region);
        g.fillAll(Colours::black);
        g.setColour(Colours::white);
        paint(g, x, 0.f, 64.f, 15.f);
    };
    Image partial(Image::RGB, 80, 64, true);
    const auto full = partial.getBounds();
    float previous = 12.5f;
    draw(partial, previous, RectangleList<int>(full));
    REQUIRE(partial.getPixelAt(12, 35) == Colours::white);
    REQUIRE(partial.getPixelAt(8, 3) == partial.getPixelAt(16, 3));
    for (auto x : { 12.75f, 13.1f, 56.75f, 0.5f }) {
        auto before = partial.createCopy();
        RectangleList<int> dirty(bounds(previous, 64));
        dirty.add(bounds(x, 64));
        draw(partial, x, dirty);
        Image fresh(Image::RGB, 80, 64, true);
        draw(fresh, x, RectangleList<int>(full));
        REQUIRE_FALSE(samePixels(before, partial));
        REQUIRE(samePixels(partial, fresh));
        previous = x;
    }
}

TEST_CASE("A grip stops continuously on the endpoint circle on steep legs", "[daw][ui]") {
    using Amaranth::ControlCurve::grip;
    Amaranth::PresetMidiControl control;
    for (const bool reverse : { true, false }) {
        const Point<float> start { 0.f, 0.f };
        const Point<float> end { 48.f, 360.f };
        const auto endpoint = reverse ? end : start;
        auto previous = endpoint;
        for (int i = 0; i <= 100; ++i) {
            const double y = i * 0.001;
            control.bend = Amaranth::ControlBend({ reverse ? 1. : 0., reverse ? 1. - y : y }, 0.12);
            const auto mark = grip(start, end, control);
            REQUIRE(mark.getDistanceFrom(endpoint) >= 11.99f);
            if (i > 0) {
                REQUIRE(mark.getDistanceFrom(previous) < 1.f);
            }
            previous = mark;
        }
    }
}

TEST_CASE("Automation insertions and removals only affect neighbouring segments", "[daw][ui]") {
    using Amaranth::ControlCurve::changedSpan;
    for (int count : { 16, 4096 }) {
        CAPTURE(count);
        const Range<double> window(0., count);
        std::vector<Amaranth::PresetMidiControl> points;
        for (int i = 0; i < count; ++i) {
            points.push_back({ 1, i % 128, (double) i });
        }
        std::swap(points[2], points[8]);
        auto edited = points;
        edited.erase(edited.begin() + 2);
        REQUIRE(changedSpan(points, edited, window) == Range<double>(7., 9.));
        REQUIRE(changedSpan(edited, points, window) == Range<double>(7., 9.));
        edited = points;
        edited.push_back({ 1, 123, 3.5 });
        REQUIRE(changedSpan(points, edited, window) == Range<double>(3., 4.));
        REQUIRE(changedSpan(edited, points, window) == Range<double>(3., 4.));
    }
}

TEST_CASE("Automation point edits and drags repaint like a fresh lane", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.durationSeconds = 8.;
    Amaranth::PresetMidiEditor roll(phrase, {}, {}, {}, {}, { 1 }, {}, 0., true);
    roll.onControlEdit = [](int, const Amaranth::PresetMidiControl*) {};
    roll.onCurveEdit = [](size_t, int, const Amaranth::ControlBend&) {};
    roll.setSize(960, 400);
    std::vector<Amaranth::PresetMidiControl> source;
    for (int i = 0; i <= 128; ++i) {
        const double x = i % 2 ? 0.2 : 0.75;
        source.push_back({ 1, (i * 37) % 128, i / 16., { { x, 1. - x }, 0.12 } });
    }
    std::swap(source[33], source[95]);
    auto points = source;
    const auto publish = [&] {
        roll.setControlRegions(points, { { 1, { 0., 8. }, 0, points.size(), {}, {} } }, 1);
    };
    for (float scale : { 1.f, 2.f }) {
        CAPTURE(scale);
        points = source;
        const auto snapshot = [&] { return roll.createComponentSnapshot(roll.getLocalBounds(), true, scale); };
        const auto check = [&] {
            const auto partial = snapshot();
            roll.resized();
            REQUIRE(samePixels(partial, snapshot()));
        };
        publish();
        const auto original = snapshot();
        points[33].value = 127 - points[33].value;
        publish();
        REQUIRE_FALSE(samePixels(original, snapshot()));
        check();
        points[20].timeSeconds += 0.17;
        publish();
        points[87].bend = Amaranth::ControlBend({ 0.8, 0.2 }, 0.12);
        publish();
        check();
        const auto grid = roll.controlGrid(1);
        const auto down = pointer(roll, grid.getRelativePoint(0.5f, 1.f - points[64].value / 127.f));
        roll.mouseMove(down);
        roll.mouseDown(down);
        check();
        roll.mouseDrag(down.withNewPosition(down.position.translated(20.f, -38.f)));
        check();
        roll.mouseUp(down);
        check();

        points[0].value = 120;
        points.back().value = 12;
        publish();
        check();

        points.erase(points.begin() + 24, points.begin() + 30);
        publish();
        check();
        points.push_back({ 1, 111, 1.6, { { 0.2, 0.8 }, 0.12 } });
        publish();
        check();

        // A trimmed clip still interpolates from the point left of its window.
        points.erase(points.begin());
        auto trimmed = [&] {
            Amaranth::PresetMidiControl before { 1, 63, -0.5, { { 0.8, 0.2 }, 0.12 } };
            roll.setControlRegions(points, { { 1, { 0., 8. }, 0, points.size(), before, {} } }, 1);
        };
        trimmed();
        snapshot();
        points.erase(points.begin());
        trimmed();
        check();

        // Use a long linear segment so the pointer is clear of both handles.
        points = { { 1, 20, 1. }, { 1, 100, 7. } };
        publish();
        snapshot();
        const auto bend = pointer(roll, grid.getRelativePoint(0.5f, 1.f - 60.f / 127.f));
        roll.mouseMove(bend);
        check();
        roll.mouseDown(bend);
        roll.mouseDrag(bend.withNewPosition(bend.position.translated(0.f, 36.f)));
        check();
        roll.mouseUp(bend);
        check();
    }
}

TEST_CASE("Piano roll white keys shade the playing surface inside the rim", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Amaranth::PresetMidiEditor editor({}, {}, {}, {}, {}, {}, {}, 0., true);
    const bool mesa = GENERATE(false, true);
    editor.setPalette(Theme(mesa));
    editor.setSize(908, 403);
    const auto keys = editor.createComponentSnapshot(editor.getLocalBounds().withWidth(78), true, 2.f);
    // Compare the middle of D with the three exposed edges, away from the C label.
    const float bottom = editor.pitchRow(60).getBottom();
    const float width = (bottom - editor.pitchRow(72).getBottom()) / 7.f;
    const int middle = roundToInt(2.f * (bottom - 1.5f * width));
    const auto centre = keys.getPixelAt(118, middle).getBrightness();
    REQUIRE(centre < keys.getPixelAt(118, middle - roundToInt(width * 0.65f)).getBrightness());
    REQUIRE(centre < keys.getPixelAt(118, middle + roundToInt(width * 0.65f)).getBrightness());
    REQUIRE(centre < keys.getPixelAt(144, middle).getBrightness());
    REQUIRE(centre > keys.getPixelAt(149, middle).getBrightness());
    const int seam = roundToInt(2.f * (bottom - width));
    REQUIRE(keys.getPixelAt(149, seam) == keys.getPixelAt(152, seam));
    if (mesa) {
        editor.setPalette(fold);
        const auto dark = editor.createComponentSnapshot(editor.getLocalBounds().withWidth(78), true, 2.f);
        const auto darkCentre = dark.getPixelAt(118, middle).getBrightness();
        REQUIRE(darkCentre < centre);
        REQUIRE(darkCentre / dark.getPixelAt(144, middle).getBrightness()
                < centre / keys.getPixelAt(144, middle).getBrightness());
    }
}

TEST_CASE("Piano roll divides each octave into seven equal white keys", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Amaranth::PresetMidiEditor editor({}, {}, {}, {}, {}, {}, {}, 0., true);
    editor.setPalette(Theme(true));
    for (int height : { 403, 557 }) {
        editor.setSize(908, height);
        const auto keys = editor.createComponentSnapshot(editor.getLocalBounds().withWidth(78), true, 2.f);
        const float bottom = editor.pitchRow(60).getBottom();
        const float width = (bottom - editor.pitchRow(72).getBottom()) / 7.f;
        // Sample the exposed ivory beyond the accidentals, clear of the C label.
        for (int i = 0; i < 7; ++i) {
            const int seam = roundToInt(2.f * (bottom - i * width));
            REQUIRE(keys.getPixelAt(100, seam).getBrightness() < 0.5f);
            REQUIRE(keys.getPixelAt(100, seam - roundToInt(width)).getBrightness() > 0.5f);
        }
    }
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

TEST_CASE("Piano roll transposes the score or selected notes without clipping intervals", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.durationSeconds = 4.;
    phrase.notes = { { 60, 90, 0., 0.25 }, { 64, 80, 1., 0.25 } };
    int changes = 0;
    Amaranth::PresetMidiEditor editor(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++changes;
    }, {}, {}, {}, {}, {}, 0., true);
    const KeyPress octaveUp(KeyPress::upKey, ModifierKeys::commandModifier, 0);
    const KeyPress halfStepDown(KeyPress::downKey, ModifierKeys::shiftModifier, 0);
    REQUIRE(editor.keyPressed(octaveUp));
    REQUIRE(editor.keyPressed(halfStepDown));
    REQUIRE(phrase.notes[0].pitch == 71);
    REQUIRE(phrase.notes[1].pitch == 75);
    REQUIRE(editor.copyNotes().notes.empty());
    const auto event = pointer(editor, { editor.noteGrid().getX() + 2.f, editor.pitchRow(71).getCentreY() });
    editor.mouseDown(event);
    editor.mouseUp(event);
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::downKey, ModifierKeys::commandModifier, 0)));
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::upKey, ModifierKeys::shiftModifier, 0)));
    REQUIRE(phrase.notes[0].pitch == 60);
    REQUIRE(phrase.notes[1].pitch == 75);
    REQUIRE(changes == 4);
    REQUIRE(editor.keyPressed(KeyPress(KeyPress::escapeKey)));
    for (int i = 0; i < 5; ++i) {
        REQUIRE(editor.keyPressed(octaveUp));
    }
    REQUIRE(phrase.notes[0].pitch == 108);
    REQUIRE(phrase.notes[1].pitch == 123);
    REQUIRE(changes == 8);
}

TEST_CASE("Pitch uses automation grips, editable endpoints and non-destructive insertion", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 60, 90, .5, 2. } };
    int commits = 0;
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++commits;
    }, {}, {}, {}, {}, {}, 0., true);
    roll.setSize(960, 500);
    roll.setLaneVisibility(true, false);
    REQUIRE(roll.keyPressed(KeyPress('B')));
    const auto area = roll.pitchRow(60);
    const auto at = [&](float fraction, float pitch) {
        return area.getRelativePoint(.125f + fraction * .5f, .5f - pitch);
    };
    const auto drag = [&](Point<float> from, Point<float> to, bool cancel = false) {
        const auto event = pointer(roll, from);
        const int before = commits;
        roll.mouseDown(event);
        roll.mouseDrag(event.withNewPosition(to));
        REQUIRE(commits == before);
        if (cancel) {
            REQUIRE(roll.keyPressed(KeyPress(KeyPress::escapeKey)));
        }
        roll.mouseUp(event.withNewPosition(to));
    };
    drag(at(0.f, 0.f), at(.1f, -.5f));
    drag(at(1.f, 0.f), at(1.f, 1.5f));
    REQUIRE(commits == 2);
    const auto shape = [&] { return phrase.notes.front().expression; };
    REQUIRE(shape().points.size() == 2);
    REQUIRE(shape().points.front().time == 0.f);
    REQUIRE(shape().points.back().time == 1.f);
    REQUIRE(std::abs(shape().pitchAt(.5f) - .5f) < .001f);
    roll.mouseExit(pointer(roll, at(1.f, 1.5f)));
    const auto before = roll.createComponentSnapshot(roll.getLocalBounds());
    const auto middle = at(.5f, .5f);
    roll.mouseMove(pointer(roll, middle));
    REQUIRE_FALSE(samePixels(before, roll.createComponentSnapshot(roll.getLocalBounds())));
    roll.mouseExit(pointer(roll, middle));
    REQUIRE(samePixels(before, roll.createComponentSnapshot(roll.getLocalBounds())));
    drag(middle, middle.translated(0.f, 8.f));
    REQUIRE(commits == 3);
    REQUIRE(shape().pitchAt(.5f) < .4f);
    const auto grip = [&] {
        const auto s = shape();
        return Amaranth::ControlCurve::grip(at(0.f, s.points[0].pitch), at(1.f, s.points[1].pitch), s.points[0].bend);
    };
    MouseWheelDetails scroll {};
    scroll.deltaY = .25f;
    const auto sharpness = shape().points[0].bend.sharpness;
    roll.mouseWheelMove(pointer(roll, grip()), scroll);
    REQUIRE(commits == 4);
    REQUIRE(shape().points[0].bend.sharpness > sharpness);
    const auto curved = shape();
    drag(grip(), grip().translated(-40.f, -5.f), true);
    REQUIRE(commits == 4);
    REQUIRE(roll.copyNotes().notes.front().expression == curved);
    const auto handle = pointer(roll, grip());
    roll.mouseDown(handle);
    roll.mouseUp(handle);
    REQUIRE(commits == 4);
    const auto insert = pointer(roll, at(.22f, curved.pitchAt(.22f)));
    roll.mouseDown(insert);
    roll.mouseUp(insert);
    REQUIRE(shape().points.size() == 3);
    for (int i = 0; i <= 100; ++i) {
        const float t = i / 100.f;
        REQUIRE(std::abs(shape().pitchAt(t) - curved.pitchAt(t)) < .0001f);
    }
    const auto remove = pointer(roll, insert.position, ModifierKeys::rightButtonModifier);
    roll.mouseDown(remove);
    roll.mouseUp(remove);
    REQUIRE(shape().points.size() == 2);
}

TEST_CASE("Pitch range choices apply to new bends and leave existing bends intact", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    const int width = GENERATE(550, 760, 920, 1200);
    Phrase phrase;
    phrase.notes = { { 60, 90, .5, .5 }, { 60, 90, 1.5, .5 } };
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) {
        phrase = std::move(next);
    }, {}, {}, {}, {}, {}, 0., true);
    roll.setSize(width, 400);
    roll.setLaneVisibility(true, false);
    REQUIRE(roll.keyPressed(KeyPress('B')));
    const auto choose = [&](int x) {
        const auto press = pointer(roll, { (float) x, 17.f });
        roll.mouseMove(press);
        REQUIRE(roll.getMouseCursor() == MouseCursor::PointingHandCursor);
        REQUIRE(roll.getTooltip() == "Range for new bends");
        roll.mouseDown(press);
        roll.mouseUp(press);
    };
    const auto snapshot = [&](int scale) {
        return roll.createComponentSnapshot({ 0, 0, width, 34 }, true, (float) scale);
    };
    const auto row = roll.pitchRow(60);
    const auto bend = [&](float fraction, float semitones) {
        const auto down = pointer(roll, row.getRelativePoint(fraction, .5f));
        roll.mouseMove(down);
        roll.mouseDown(down);
        const auto drag = down.withNewPosition(down.position.translated(0.f, -semitones * row.getHeight()));
        roll.mouseDrag(drag);
        roll.mouseUp(drag);
    };
    const int split = width - 48;
    choose(split + 21);
    choose(split);
    roll.mouseExit(pointer(roll, {}));
    const auto idle = snapshot(1);
    const auto selectedFill = idle.getPixelAt(split + 8, 17);
    const auto trackFill = idle.getPixelAt(split - 8, 17);
    REQUIRE(selectedFill != trackFill);
    const auto end = pointer(roll, row.getRelativePoint(.25f, .5f));
    roll.mouseMove(end);
    REQUIRE_FALSE(samePixels(idle, snapshot(1)));
    roll.mouseExit(end);
    REQUIRE(samePixels(idle, snapshot(1)));
    bend(.25f, -13.f);
    REQUIRE(phrase.notes[0].expression.range == 12);
    REQUIRE(phrase.notes[0].expression.points.back().pitch == -12.f);
    choose(split - 1);
    roll.mouseExit(pointer(roll, {}));
    const auto narrowRange = snapshot(1);
    CHECK(narrowRange.getPixelAt(split - 8, 17) == selectedFill);
    CHECK(narrowRange.getPixelAt(split + 8, 17) == trackFill);
    bend(.5f, 13.f);
    REQUIRE(phrase.notes[1].expression.points.back().pitch == 2.f);
    REQUIRE(phrase.notes[0].expression.range == 12);

    roll.mouseMove(pointer(roll, row.getRelativePoint(.25f, 12.5f)));
    for (bool mesa : { false, true }) {
        const Theme palette(mesa);
        roll.setPalette(palette);
        for (int scale : { 1, 2 }) {
            const auto bar = snapshot(scale);
            CHECK(bar.getPixelAt(split * scale, 17 * scale) == palette.dockSurface);
            for (int centre : { split - 21, split + 21 }) {
                const auto bounds = Rectangle<int>(centre - 21, 3, 42, 28) * scale;
                const auto inner = bounds.reduced(8 * scale, 6 * scale);
                const auto fill = bar.getPixelAt(inner.getX(), inner.getCentreY());
                Rectangle<int> ink;
                for (int y = inner.getY(); y < inner.getBottom(); ++y) {
                    for (int x = inner.getX(); x < inner.getRight(); ++x) {
                        if (std::abs(bar.getPixelAt(x, y).getPerceivedBrightness() - fill.getPerceivedBrightness()) > .12f) {
                            ink = ink.getUnion({ x, y, 1, 1 });
                        }
                    }
                }
                REQUIRE_FALSE(ink.isEmpty());
                CHECK(ink.getX() >= bounds.getX() + 6 * scale);
                CHECK(std::abs(ink.getX() + ink.getRight() - 2 * centre * scale) <= 1);
                CHECK(std::abs(ink.getY() + ink.getBottom() - bar.getHeight()) <= 1);
            }
            if (const auto path = SystemStats::getEnvironmentVariable("DAW_ROLL_REVIEW", {}); path.isNotEmpty()) {
                const auto name = String(mesa ? "Mesa" : "Fold") + String(width) + "Pitch" + String(scale) + ".png";
                FileOutputStream out(File(path).getChildFile(name));
                REQUIRE(out.setPosition(0));
                REQUIRE(out.truncate().wasOk());
                REQUIRE(PNGImageFormat().writeImageToStream(bar, out));
            }
        }
    }
}

TEST_CASE("Pitch chooses the nearest point on either side of a shared note boundary", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 60, 90, .5, .5 }, { 60, 95, 1., 1. } };
    phrase.notes[0].expression.modulation[1].points = { { 0.f, 1.f }, { 1.f, .25f } };
    const auto modulation = phrase.notes.front().expression.modulation;
    int commits = 0;
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++commits;
    }, {}, {}, {}, {}, {}, 0., true);
    roll.setSize(960, GENERATE(195, 400));
    roll.setLaneVisibility(true, false);
    REQUIRE(roll.keyPressed(KeyPress('B')));
    const auto row = roll.pitchRow(60);
    const auto seam = row.getRelativePoint(.25f, .5f);
    const auto gesture = [&](float dx, float move, bool cancel = false) {
        const auto down = pointer(roll, seam.translated(dx, 0.f));
        roll.mouseMove(down);
        REQUIRE(roll.getMouseCursor() == MouseCursor::DraggingHandCursor);
        roll.mouseDown(down);
        const auto drag = down.withNewPosition(down.position.translated(move, -row.getHeight()));
        roll.mouseDrag(drag);
        if (cancel) {
            REQUIRE(roll.keyPressed(KeyPress(KeyPress::escapeKey)));
        }
        roll.mouseUp(drag);
    };
    SECTION("The final point changes length and pitch together and cancellation restores both") {
        gesture(-10.f, -row.getWidth() / 16.f, true);
        REQUIRE(commits == 0);
        gesture(-10.f, -row.getWidth() / 16.f);
        REQUIRE(commits == 1);
        REQUIRE(phrase.notes[0].durationSeconds == .25);
        REQUIRE(phrase.notes[0].expression.points.size() == 2);
        REQUIRE(std::abs(phrase.notes[0].expression.points.back().pitch - 1.f) < .001f);
        REQUIRE(phrase.notes[0].expression.modulation == modulation);
        REQUIRE(phrase.notes[1].expression.empty());
    }
    SECTION("The next attack is independently reachable") {
        gesture(2.f, 0.f);
        REQUIRE(commits == 1);
        REQUIRE(phrase.notes[0].expression.empty());
        REQUIRE(phrase.notes[1].expression.points.size() == 2);
        REQUIRE(std::abs(phrase.notes[1].expression.points.front().pitch - 1.f) < .001f);
    }
}

TEST_CASE("Draw and Select edit visible pitch handles without taking over the note bar", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 60, 90, .5, 2. }, { 65, 83, 2.75, .5 } };
    phrase.notes[0].expression.points = { { 0.f, 0.f }, { .5f, 1.25f }, { 1.f, 0.f } };
    int commits = 0;
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++commits;
    }, {}, {}, {}, {}, {}, 0., true);
    roll.setLaneVisibility(true, false);
    roll.setSize(960, GENERATE(195, 400));
    const auto tool = GENERATE('D', 'V');
    REQUIRE(roll.keyPressed(KeyPress(tool)));
    const auto row = roll.pitchRow(60);
    const auto at = [&](float fraction, float pitch) {
        return row.getRelativePoint(.125f + fraction * .5f, .5f - pitch);
    };
    const auto gesture = [&](Point<float> from, Point<float> to, int modifiers = 0) {
        const int before = commits;
        const auto down = pointer(roll, from, modifiers);
        roll.mouseMove(down);
        roll.mouseDown(down);
        if (from != to) {
            roll.mouseDrag(down.withNewPosition(to));
        }
        REQUIRE(commits == before);
        roll.mouseUp(down.withNewPosition(to));
    };
    const auto shape = [&] { return phrase.notes[0].expression; };
    const auto original = shape();
    const auto middle = at(.5f, 1.25f);
    const auto end = at(1.f, 0.f);
    SECTION("Shift snaps points and returning to the origin keeps a fractional pitch and the group") {
        REQUIRE(roll.keyPressed(KeyPress('A', ModifierKeys::commandModifier, 0)));
        const auto down = pointer(roll, middle, ModifierKeys::shiftModifier);
        roll.mouseDown(down);
        roll.mouseDrag(down.withNewPosition(at(.4f, -.8f)));
        roll.mouseDrag(down);
        roll.mouseUp(down);
        REQUIRE(commits == 0);
        REQUIRE(roll.copyNotes().notes.size() == 2);
        gesture(middle, at(.4f, -.8f), ModifierKeys::shiftModifier);
        REQUIRE(commits == 1);
        REQUIRE(shape().points[1].pitch == -1.f);
        REQUIRE(std::abs(shape().points[1].time - .4f) < .001f);
        REQUIRE(roll.copyNotes().notes.size() == 2);
        const auto point = at(.4f, -1.f);
        gesture(point, point, ModifierKeys::rightButtonModifier);
        REQUIRE(commits == 2);
        REQUIRE(phrase.notes.size() == 2);
        REQUIRE(shape().empty());
    }
    SECTION("An endpoint takes priority over resizing and right-click resets it") {
        roll.mouseMove(pointer(roll, end));
        REQUIRE(roll.getMouseCursor() == MouseCursor::DraggingHandCursor);
        gesture(end, at(.8f, 1.f));
        REQUIRE(commits == 1);
        REQUIRE(phrase.notes[0].durationSeconds == 2.);
        REQUIRE(std::abs(shape().points.back().pitch - 1.f) < .001f);
        gesture(at(1.f, 1.f), at(1.f, 1.f), ModifierKeys::rightButtonModifier);
        REQUIRE(shape() == original);
    }
    SECTION("A grip changes curvature and sharpness without inserting points") {
        const auto grip = [&] {
            return Amaranth::ControlCurve::grip(at(0.f, 0.f), middle, shape().points[0].bend);
        };
        gesture(grip(), grip());
        gesture(grip(), grip(), ModifierKeys::rightButtonModifier);
        REQUIRE(commits == 0);
        gesture(grip(), grip().translated(-25.f, 6.f));
        REQUIRE(commits == 1);
        REQUIRE(shape().points.size() == 3);
        REQUIRE(shape().pitchAt(.25f) != original.pitchAt(.25f));
        const auto sharpness = shape().points[0].bend.sharpness;
        MouseWheelDetails scroll {};
        scroll.deltaY = .25f;
        roll.mouseWheelMove(pointer(roll, grip()), scroll);
        REQUIRE(commits == 2);
        REQUIRE(shape().points[0].bend.sharpness > sharpness);
    }
    SECTION("The edge next to the pitch endpoint still resizes the note") {
        const auto edge = end.translated(-9.f, 0.f);
        roll.mouseMove(pointer(roll, edge));
        REQUIRE(roll.getMouseCursor() == MouseCursor::LeftRightResizeCursor);
        gesture(edge, edge.translated(-65.f, 0.f));
        REQUIRE(phrase.notes[0].durationSeconds < 2.);
        REQUIRE(shape() == original);
    }
    SECTION("The bar still moves and flat notes have no hidden endpoints") {
        const auto body = at(.1f, original.pitchAt(.1f));
        gesture(body, body.translated(75.f, 0.f));
        REQUIRE(phrase.notes[0].startSeconds > .5);
        REQUIRE(shape() == original);
        const auto edge = roll.pitchRow(65).getRelativePoint(.8125f, .5f).translated(-2.f, 0.f);
        gesture(edge, edge.translated(-65.f, 0.f));
        REQUIRE(phrase.notes[1].durationSeconds < .5);
        REQUIRE(phrase.notes[1].expression.empty());
    }
}

TEST_CASE("Earlier slides and bends import into a shared editable pitch contour", "[daw][expression]") {
    const auto old = object({ { "range", 2 }, { "slideStart", .5 }, { "slide", 2 },
            { "bends", Array<var> { object({ { "time", .25 }, { "pitch", -1. } }) } } });
    const auto shape = readExpression(old);
    REQUIRE(shape.pitchAt(.25f) == -1.f);
    REQUIRE(shape.pitchAt(1.f) == 2.f);
    const auto smooth = [](float t) {
        t = jlimit(0.f, 1.f, t);
        return t * t * (3.f - 2.f * t);
    };
    for (int i = 0; i <= 1000; ++i) {
        const float t = i / 1000.f;
        const float bend = t < .25f ? -smooth(4.f * t) : smooth((t - .25f) / .75f) - 1.f;
        const float expected = bend + 2.f * smooth((t - .5f) / .415f);
        REQUIRE(std::abs(shape.pitchAt(t) - expected) < .003f);
    }
}

TEST_CASE("Expression focuses one voice, links relative edits and pastes across rolls", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 55, 100, .5, 3. }, { 60, 90, .25, 2.5 }, { 64, 80, 1., 2.75 }, { 52, 88, .125, 3.125 } };
    auto& voice = phrase.notes.front().expression;
    voice.points = { { 0, 0 }, { .33f, 0 }, { .52f, 1 }, { .8f, 1 }, { 1, 0 } };
    voice.modulation[128].points = { { 0, -.56f, { { .45, .94 }, .33 } }, { .5f, .48f },
            { .74f, .65f, { { .75, .2 }, .45 } }, { 1, -.35f } };
    voice.modulation[129].points = { { 0, .32f }, { .34f, -.7f }, { .53f, .4f }, { .8f, -.18f }, { 1, .2f } };
    voice.modulation[130].points = { { 0, -.3f }, { .55f, .82f }, { .86f, -.4f }, { 1, -.12f } };
    phrase.notes[1].expression.modulation[128].points = { { 0, .2f }, { .5f, -.2f }, { 1, .5f } };
    phrase.notes[2].expression.modulation[128].points = { { 0, -.4f }, { .5f, -.8f }, { 1, .55f } };
    int changes = 0;
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++changes;
    }, {}, {}, {}, {}, {}, 1.75, true);
    roll.setLaneVisibility(true, false);
    roll.setControlRegions({ { 17, 8, .25 }, { 17, 88, 1.25 }, { 17, 44, 2.5 }, { 17, 107, 3.5 } },
            { { 17, { 0., 4. }, 0, 4, {}, {} } }, -1);
    roll.setVoiceTargets({ { 128, "Brightness" }, { 129, "Vibrato depth" }, { 130, "Breath" } });
    roll.setSize(960, 520);
    const auto cmd = [](int code) { return KeyPress(code, ModifierKeys::commandModifier, 0); };
    REQUIRE(roll.keyPressed(cmd('A')));
    REQUIRE(roll.keyPressed(KeyPress('E')));
    REQUIRE(roll.velocityGrid().isEmpty());
    const auto top = roll.noteGrid().getBottom();
    const auto grid = roll.noteGrid().withBottom(520 - 14).withTop(top + 48);
    const auto p = grid.getRelativePoint(.5f, .26f);
    const auto gesture = [&](Point<float> from, Point<float> to, bool cancel = false) {
        const auto down = pointer(roll, from);
        roll.mouseDown(down);
        const int before = changes;
        roll.mouseDrag(down.withNewPosition(to));
        REQUIRE(changes == before);
        if (cancel) {
            REQUIRE(roll.keyPressed(KeyPress(KeyPress::escapeKey)));
        }
        roll.mouseUp(down.withNewPosition(to));
    };
    if (const auto path = SystemStats::getEnvironmentVariable("DAW_ROLL_REVIEW", {}); path.isNotEmpty()) {
        for (bool mesa : { false, true }) {
            roll.setPalette(Theme(mesa));
            for (int height : { 195, 520 }) {
                roll.setSize(960, height);
                const auto file = String(mesa ? "Mesa" : "Fold") + String(height) + "Expression.png";
                FileOutputStream out(File(path).getChildFile(file));
                REQUIRE(out.setPosition(0));
                REQUIRE(out.truncate().wasOk());
                REQUIRE(PNGImageFormat().writeImageToStream(roll.createComponentSnapshot(roll.getLocalBounds()), out));
            }
        }
    }
    const auto level = [&](int i) { return phrase.notes[i].expression.modulation.at(128).points[1].pitch; };
    SECTION("Compact expression expands independently and restores the divider") {
        roll.setSize(550, 195);
        const auto compact = roll.noteGrid();
        const auto click = [&](float x) {
            const auto press = pointer(roll, { x, roll.noteGrid().getBottom() + 22.f });
            roll.mouseMove(press);
            roll.mouseDown(press);
            roll.mouseUp(press);
        };
        click(255);
        const auto plot = roll.controlGrid(17);
        REQUIRE(plot.getHeight() >= 68.f);
        click(534);
        CHECK(roll.noteGrid().isEmpty());
        CHECK(roll.controlGrid(17).getHeight() > plot.getHeight() + 40.f);
        click(534);
        CHECK(roll.noteGrid() == compact);
        CHECK(roll.controlGrid(17) == plot);
        click(255);
        REQUIRE(roll.controlGrid(17).isEmpty());
        click(153);
        auto* menu = Component::getCurrentlyModalComponent();
        REQUIRE(menu);
        CHECK(roll.getTooltip() == "More curves");
        menu->exitModalState(129);
        MessageManager::getInstance()->runDispatchLoopUntil(60);
        CHECK(changes == 0);
        const auto mid = roll.noteGrid().getBottom() + 22.f;
        roll.mouseMove(pointer(roll, { 534, mid }));
        CHECK(roll.getTooltip() == "Expand expression");
        click(305);
        REQUIRE(Component::getCurrentlyModalComponent());
        PopupMenu::dismissAllActiveMenus();
        MessageManager::getInstance()->runDispatchLoopUntil(60);
        CHECK(changes == 0);
        REQUIRE(roll.copyNotes().notes.size() == 4);
        // The overflow choice made Vibrato depth the editable curve.
        const auto knot = plot.getRelativePoint(.125f + .75f * .34f, .85f);
        gesture(knot, knot.translated(0, -7.f));
        REQUIRE(changes == 1);
        CHECK(phrase.notes.front().expression.modulation.at(129).points[1].pitch > -.6f);
        CHECK(level(0) == .48f);
    }
    SECTION("A gesture previews, cancels and commits once per drag") {
        const auto to = p.translated(0, grid.getHeight() * .1f);
        gesture(p, to, true);
        REQUIRE(changes == 0);
        gesture(p, to);
        REQUIRE(changes == 1);
        REQUIRE(std::abs(level(0) - .28f) < .001f);
        REQUIRE(level(1) == -.2f);
        const Point<float> link { 770, top + 18 };
        gesture(link, link);
        gesture(to, p);
        REQUIRE(changes == 2);
        REQUIRE(std::abs(level(0) - .48f) < .001f);
        REQUIRE(std::abs(level(1)) < .001f);
        REQUIRE(phrase.notes[3].expression.modulation.count(128) == 1);
    }
    SECTION("Linked point nudges use relative changes on other voices") {
        const Point<float> link { 770, top + 18 };
        gesture(link, link);
        gesture(p, p);
        REQUIRE(roll.keyPressed(KeyPress(KeyPress::downKey)));
        CHECK(std::abs(level(0) - .47f) < .0001f);
        CHECK(std::abs(level(1) + .21f) < .0001f);
        CHECK(changes == 1);
    }
    SECTION("Switching fine control preserves the acquired value and commits only once") {
        const auto down = pointer(roll, p);
        roll.mouseDown(down);
        const auto drag = [&](float dy, int mods) {
            roll.mouseDrag(pointer(roll, p.translated(0, dy), mods));
            return roll.copyNotes().notes.front().expression.modulation.at(128).points[1].pitch;
        };
        const float start = drag(40, 0);
        CHECK(drag(40, ModifierKeys::shiftModifier) == start);
        const float fine = drag(41, ModifierKeys::shiftModifier);
        CHECK(std::abs(fine - start + .2f / grid.getHeight()) < .0001f);
        CHECK(drag(41, 0) == fine);
        CHECK(changes == 0);
        roll.mouseUp(down);
        REQUIRE(changes == 1);
        CHECK(level(0) == fine);
    }
    SECTION("Arrow and delete commands stay with the lane until a click in the note grid") {
        roll.addToDesktop(ComponentPeer::windowIsTemporary);
        roll.setVisible(true);
        roll.toFront(true);
        roll.grabKeyboardFocus();
        const auto send = [&](int code, int flags = 0) {
            REQUIRE(roll.getPeer()->handleKeyPress(KeyPress(code, flags, 0)));
        };
        gesture(p, p);
        send(KeyPress::upKey);
        send(KeyPress::upKey, ModifierKeys::shiftModifier);
        send(KeyPress::rightKey);
        CHECK(std::abs(level(0) - .491f) < .0001f);
        CHECK(std::abs(phrase.notes[0].expression.modulation.at(128).points[1].time - .51f) < .0001f);
        CHECK(phrase.notes[0].pitch == 55);
        CHECK(phrase.notes[1].pitch == 60);
        send(KeyPress::deleteKey);
        CHECK(phrase.notes.front().expression.modulation.at(128).points.size() == 3);
        const Point<float> vibrato { 205, top + 18 };
        gesture(vibrato, vibrato);
        send(KeyPress::backspaceKey);
        send(KeyPress::deleteKey);
        REQUIRE(phrase.notes.size() == 4);
        CHECK(changes == 4);
        const auto note = pointer(roll, roll.pitchRow(64).getCentre());
        roll.mouseDown(note);
        roll.mouseUp(note);
        send(KeyPress::upKey);
        CHECK(phrase.notes[2].pitch == 65);
        roll.removeFromDesktop();
    }
    SECTION("An inserted point follows the drag and cancels without leaving stale selection") {
        const auto start = grid.getRelativePoint(.3f, .85f);
        const auto down = pointer(roll, start, 0, 2);
        const auto moved = down.withNewPosition(start.translated(12.f, -20.f));
        roll.mouseDown(down);
        roll.mouseDrag(moved);
        REQUIRE(roll.keyPressed(KeyPress(KeyPress::escapeKey)));
        roll.mouseUp(moved);
        REQUIRE(changes == 0);
        roll.mouseDown(down);
        roll.mouseDrag(moved);
        REQUIRE(changes == 0);
        roll.mouseUp(moved);
        REQUIRE(changes == 1);
        REQUIRE(phrase.notes[0].expression.modulation.at(128).points.size() == 5);
    }
    SECTION("Box-selected points paste relative to the ruler, leaving other targets alone") {
        gesture(p.translated(-25, -23), p.translated(23, 23));
        REQUIRE(roll.keyPressed(cmd('C')));
        roll.setPlaybackPosition(1.25);
        REQUIRE(roll.keyPressed(cmd('V')));
        REQUIRE(changes == 1);
        const auto& points = phrase.notes[0].expression.modulation.at(128).points;
        REQUIRE(points.size() == 5);
        REQUIRE(points[1].time == .25f);
        REQUIRE(points[1].pitch == .48f);
        REQUIRE(phrase.notes[0].expression.modulation.at(129).points.size() == 5);
    }
    SECTION("The shared track lane edits its region without touching the selected notes") {
        const Point<float> cc { 665, top + 18 };
        roll.onRemoveControls = [](const auto&) { FAIL("Paste must be one transaction"); };
        gesture(cc, cc);
        const auto area = roll.controlGrid(17);
        REQUIRE_FALSE(area.isEmpty());
        const auto point = area.getRelativePoint(.3125f, 1.f - 88.f / 127.f);
        const auto down = pointer(roll, point.translated(-20, -14), ModifierKeys::shiftModifier);
        roll.mouseDown(down);
        roll.mouseDrag(down.withNewPosition(point.translated(20, 14)));
        roll.mouseUp(down);
        REQUIRE(roll.controlSelection().size() == 1);
        REQUIRE(roll.keyPressed(cmd('C')));
        int pastes = 0;
        roll.onPasteControls = [&](size_t i, Range<double> range, const auto& points) {
            REQUIRE(i == 0);
            REQUIRE(range.getStart() == 1.75);
            REQUIRE(points.size() == 1);
            REQUIRE(points[0].controller == 17);
            REQUIRE(points[0].value == 88);
            ++pastes;
        };
        REQUIRE(roll.keyPressed(cmd('V')));
        REQUIRE(pastes == 1);
        REQUIRE(changes == 0);
        REQUIRE(roll.copyNotes().notes.size() == 4);
    }
    SECTION("Rebinding after undo restores the expression view and selection") {
        Amaranth::PresetMidiEditor replacement(phrase, {}, {}, {}, {}, {}, {}, 0., true);
        replacement.setSize(960, 520);
        replacement.restoreNoteTools(roll);
        REQUIRE(replacement.noteGrid() == roll.noteGrid());
        REQUIRE(replacement.copyNotes().notes.size() == 4);
        REQUIRE(replacement.velocityGrid().isEmpty());
    }
    SECTION("A full expression travels between projects with a different note length") {
        REQUIRE(roll.keyPressed(cmd('C')));
        Phrase other;
        other.notes = { { 69, 70, .25, .75 } };
        Amaranth::PresetMidiEditor destination(other, [&](Phrase next) { other = std::move(next); },
                {}, {}, {}, {}, {}, 0., true);
        destination.setSize(800, 198);
        REQUIRE(destination.keyPressed(KeyPress('E')));
        REQUIRE(destination.keyPressed(cmd('V')));
        REQUIRE(other.notes[0].expression == phrase.notes[0].expression);
        REQUIRE(other.notes[0].durationSeconds == .75);
    }
}

TEST_CASE("Changing sensitivity mid-drag keeps note scale under the pointer", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 60, 100, 0., 1. } };
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) { phrase = std::move(next); },
            {}, {}, {}, {}, {}, 0., true);
    roll.setSize(960, 400);
    REQUIRE(roll.keyPressed(KeyPress('A', ModifierKeys::commandModifier, 0)));
    for (float x : { 620.f, 780.f }) {
        const Point<float> start { x, 17.f };
        roll.mouseDown(pointer(roll, start));
        roll.mouseDrag(pointer(roll, start.translated(-40, 0)));
        roll.mouseDrag(pointer(roll, start.translated(-50, 0), ModifierKeys::shiftModifier));
        roll.mouseDrag(pointer(roll, start.translated(-51, 0)));
        roll.mouseUp(pointer(roll, start.translated(-51, 0)));
    }
    CHECK(phrase.notes.front().velocity == 58);
    CHECK(std::abs(phrase.notes.front().durationSeconds - .58) < .0001);
}

TEST_CASE("Expression acquires the closer of two overlapping point targets", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 55, 100, .5, 3. } };
    phrase.notes.front().expression.modulation[128].points = { { 0, 0 }, { .5f, 0 }, { .515f, 0 }, { 1, 0 } };
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) { phrase = std::move(next); },
            {}, {}, {}, {}, {}, 0., true);
    roll.setSize(960, 520);
    REQUIRE(roll.keyPressed(KeyPress('E')));
    auto grid = roll.noteGrid();
    grid = grid.withBottom(520 - 14).withTop(grid.getBottom() + 48);
    const auto down = pointer(roll, grid.getCentre().translated(6.75f, 0));
    roll.mouseMove(down);
    roll.mouseDown(down);
    const auto up = down.withNewPosition(down.position.translated(0, -32));
    roll.mouseDrag(up);
    roll.mouseUp(up);
    const auto& knots = phrase.notes.front().expression.modulation.at(128).points;
    REQUIRE(knots.size() == 4);
    CHECK(knots[1].pitch == 0.f);
    CHECK(std::abs(knots[2].pitch - 64.f / grid.getHeight()) < .0001f);
}

TEST_CASE("Strata note tools collapse without losing shortcuts or expression", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 60, 80, 0., .5 }, { 64, 64, .5, .5 } };
    int changes = 0;
    Amaranth::PresetMidiEditor roll(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++changes;
    }, {}, {}, {}, {}, {}, 0., true);
    roll.setLaneVisibility(true, false);
    roll.setSize(960, 240);
    const auto full = roll.noteGrid();
    roll.setSize(960, 239);
    REQUIRE(roll.playbackRuler().getY() == 0.f);
    REQUIRE(roll.noteGrid().getHeight() > full.getHeight() + 25.f);
    const auto at = [&](float t, int pitch) {
        const auto row = roll.pitchRow(pitch);
        return row.getRelativePoint(t, .5f);
    };
    const auto drag = [&](Point<float> start, Point<float> end) {
        const auto down = pointer(roll, start);
        const int count = changes;
        roll.mouseDown(down);
        roll.mouseDrag(down.withNewPosition(end));
        roll.mouseDrag(down.withNewPosition(end));
        REQUIRE(changes == count);
        roll.mouseUp(down.withNewPosition(end));
    };
    REQUIRE(roll.keyPressed(KeyPress('B')));
    drag(at(.06f, 60), at(.06f, 61));
    REQUIRE(changes == 1);
    REQUIRE(phrase.notes[0].expression.points.size() == 3);
    REQUIRE(std::abs(phrase.notes[0].expression.points[1].pitch - 1.f) < .001f);
    REQUIRE_FALSE(roll.keyPressed(KeyPress('S')));
    const auto end = pointer(roll, at(.249f, 64), ModifierKeys::shiftModifier);
    roll.mouseDown(end);
    roll.mouseDrag(end.withNewPosition(at(.249f, 62).translated(0.f, -1.f)));
    roll.mouseUp(end);
    REQUIRE(phrase.notes[1].expression.points.back().pitch == -2.f);
    REQUIRE(roll.keyPressed(KeyPress('R')));
    drag(at(.04f, 60), at(.05f, 60));
    REQUIRE(phrase.notes[0].velocity == 112);
    REQUIRE(changes == 3);
    REQUIRE(roll.keyPressed(KeyPress('V')));
    drag(at(.001f, 66), at(.27f, 59));
    REQUIRE(roll.copyNotes().notes.size() == 2);
    REQUIRE(roll.keyPressed(KeyPress(KeyPress::escapeKey)));
    roll.setSize(960, 400);
    REQUIRE(roll.playbackRuler().getY() > 0.f);
    const auto grip = Point<float>(at(.25f, 64).x, roll.pitchRow(64).getY() - 7.f);
    drag(grip, grip.translated(roll.noteGrid().getWidth() / 4, 0.f));
    REQUIRE(phrase.notes[1].startSeconds == 1.);
    REQUIRE(phrase.notes[0].durationSeconds == 1.);
    drag({ 780.f, 17.f }, { 730.f, 17.f });
    REQUIRE(phrase.notes[1].startSeconds == 1.);
    REQUIRE(phrase.notes[0].durationSeconds == .5);
    drag({ 620.f, 17.f }, { 720.f, 17.f });
    REQUIRE(phrase.notes[0].velocity == 127);
    drag({ 620.f, 17.f }, { 520.f, 17.f });
    REQUIRE(phrase.notes[0].velocity == 112);
    const auto copied = roll.copyNotes();
    const auto reset = pointer(roll, { 780.f, 17.f }, 0, 2);
    roll.mouseMove(reset);
    REQUIRE(roll.getTooltip() == "Keeps note starts fixed");
    roll.mouseDown(reset);
    roll.mouseUp(reset);
    REQUIRE(phrase.notes[1].durationSeconds == 1.);
    REQUIRE(phrase.notes[1].startSeconds == 1.);
    Phrase other;
    other.tempoBpm = 60.;
    Amaranth::PresetMidiEditor target(other, [&](Phrase next) { other = std::move(next); },
            {}, {}, {}, {}, {}, 0., true);
    REQUIRE(target.pasteNotes(copied, .25));
    REQUIRE(other.notes[1].startSeconds == 2.25);
    REQUIRE(other.notes[0].expression == phrase.notes[0].expression);
    REQUIRE(other.notes[1].expression == phrase.notes[1].expression);
    REQUIRE(other.notes[1].eventId.isNotEmpty());
    if (const auto path = SystemStats::getEnvironmentVariable("DAW_ROLL_REVIEW", {}); path.isNotEmpty()) {
        Phrase context;
        context.notes = { { 55, 74, 0., .9 }, { 62, 80, .5, .375 }, { 57, 64, 1., .75 },
                { 67, 90, 1.5, .5 }, { 60, 78, 1.875, .875 }, { 69, 105, 2., .75 },
                { 67, 92, 2.75, .25 }, { 64, 82, 3., .375 }, { 55, 70, 3.125, .875 },
                { 62, 100, 3.5, .5 } };
        context.notes[3].expression.points = { { 0.f, 0.f }, { .5f, 0.f }, { .9f, 2.f }, { 1.f, 2.f } };
        context.notes[5].expression.points = {
            { 0.f, 0.f, { { .6, .1 }, .35 } }, { .32f, 1.7f, { { .6, .9 }, .45 } },
            { .68f, -.8f, { { .5, .05 }, .25 } }, { 1.f, 0.f }
        };
        REQUIRE(roll.pasteNotes(context, 0.));
        REQUIRE(roll.keyPressed(KeyPress('V')));
        drag(at(.001f, 66), at(.36f, 59));
        roll.setSize(1200, 400);
        for (bool mesa : { false, true }) {
            roll.setPalette(Theme(mesa));
            FileOutputStream out(File(path).getChildFile(mesa ? "MesaSelect.png" : "FoldSelect.png"));
            REQUIRE(out.setPosition(0));
            REQUIRE(out.truncate().wasOk());
            REQUIRE(PNGImageFormat().writeImageToStream(roll.createComponentSnapshot(roll.getLocalBounds()), out));
        }
        REQUIRE(roll.keyPressed(KeyPress('D')));
        REQUIRE(roll.keyPressed(KeyPress('B')));
        roll.setPlaybackPosition(1.75);
        for (bool mesa : { false, true }) {
            roll.setPalette(Theme(mesa));
            for (int height : { 400, 195 }) {
                roll.setSize(960, height);
                const auto hover = pointer(roll, at(.56f, 69).translated(0.f, -1.7f * roll.pitchRow(69).getHeight()));
                roll.mouseExit(hover);
                FileOutputStream clean(File(path).getChildFile(String(mesa ? "Mesa" : "Fold") + String(height) + "Rest.png"));
                REQUIRE(clean.setPosition(0));
                REQUIRE(clean.truncate().wasOk());
                REQUIRE(PNGImageFormat().writeImageToStream(roll.createComponentSnapshot(roll.getLocalBounds()), clean));
                roll.mouseMove(hover);
                FileOutputStream out(File(path).getChildFile(String(mesa ? "Mesa" : "Fold") + String(height) + ".png"));
                REQUIRE(out.setPosition(0));
                REQUIRE(out.truncate().wasOk());
                REQUIRE(PNGImageFormat().writeImageToStream(roll.createComponentSnapshot(roll.getLocalBounds()), out));
            }
        }
    }
}

TEST_CASE("Piano roll inserts in the clicked cell and resizes by quarter cells", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.durationSeconds = 4.;
    phrase.notes.push_back({ 60, 90, 0., 0.0625 });
    int changes = 0;
    Amaranth::PresetMidiEditor editor(phrase, [&](Phrase next) {
        phrase = std::move(next);
        ++changes;
    }, {}, {}, {}, {}, {}, 0., true);
    const auto grid = editor.noteGrid();
    const auto at = [&](float step) {
        return pointer(editor, { grid.getX() + step * grid.getWidth() / 32.f, editor.pitchRow(60).getCentreY() });
    };
    editor.mouseDown(at(0.45f));
    editor.mouseDrag(at(0.46f));
    editor.mouseUp(at(0.46f));
    REQUIRE(changes == 0);
    editor.mouseDown(at(0.45f));
    editor.mouseDrag(at(0.7f));
    editor.mouseUp(at(0.7f));
    REQUIRE(phrase.notes.front().durationSeconds == 0.09375);
    editor.mouseDown(at(3.501f));
    editor.mouseUp(at(3.501f));
    REQUIRE(phrase.notes.size() == 2);
    REQUIRE(phrase.notes.back().startSeconds == 0.375);
}

TEST_CASE("Shrinking an imported note below a quarter cell cannot lengthen it", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.tempoBpm = 120.;
    phrase.durationSeconds = 4.;
    phrase.notes.push_back({ 12, 90, 0., 0.015625 });
    Amaranth::PresetMidiEditor editor(phrase, [&](Phrase next) { phrase = std::move(next); },
            {}, {}, {}, {}, {}, 0., true);
    editor.setSize(1074, 455);
    const auto row = editor.pitchRow(12);
    REQUIRE(editor.noteGrid().contains(row.getCentre()));
    auto edge = pointer(editor, { row.getX() + 3.f, row.getCentreY() });
    auto shorter = edge.withNewPosition(edge.position.translated(-row.getWidth() / 128.f, 0.f));
    editor.mouseDown(edge);
    editor.mouseDrag(shorter);
    editor.mouseUp(shorter);
    REQUIRE(phrase.notes.front().durationSeconds == 0.015625);
    auto longer = edge.withNewPosition(edge.position.translated(row.getWidth() / 128.f, 0.f));
    editor.mouseDown(edge);
    editor.mouseDrag(longer);
    editor.mouseUp(longer);
    REQUIRE(phrase.notes.front().durationSeconds == 0.046875);
}

TEST_CASE("Hover identifies the controller point that will move", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.controls.push_back({ 1, 64, 2. });
    Amaranth::PresetMidiEditor editor(phrase, [&](Phrase next) { phrase = std::move(next); },
            {}, {}, {}, {}, {}, 0., true);
    const auto grid = editor.controlGrid(1);
    const auto near = pointer(editor, grid.getCentre().translated(5.f, 0.f));
    editor.mouseMove(near);
    REQUIRE(editor.getMouseCursor() == MouseCursor::DraggingHandCursor);
    editor.mouseDown(near);
    auto moved = near.withNewPosition(grid.getCentre().translated(0.f, 20.f));
    editor.mouseDrag(moved);
    editor.mouseUp(moved);
    REQUIRE(phrase.controls.size() == 1);
    REQUIRE(phrase.controls.front().value < 64);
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

TEST_CASE("Pitch pinch stays anchored, bounded and independent of time zoom", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.durationSeconds = 16.;
    phrase.tempoBpm = 120.;
    double seek = -1.;
    Amaranth::PresetMidiEditor editor(phrase, {}, {}, {}, {}, {},
            [&](double time) { seek = time; }, 0., true);
    PinchAxis axis;
    editor.isVerticalPinch = [&] { return axis.vertical(); };
    auto rows = [&] {
        return roundToInt(editor.noteGrid().getHeight() / editor.pitchRow(60).getHeight());
    };
    auto at = pointer(editor, editor.pitchRow(71).getCentre());
    const auto ruler = pointer(editor, editor.playbackRuler().getCentre());
    auto middleTime = [&] {
        editor.mouseDown(ruler);
        editor.mouseUp(ruler);
        return seek;
    };
    const auto initialRows = rows();
    const double initialTime = middleTime();
    axis.observe({ 70.f, 36.f });
    axis.observe({ -71.f, -49.f });
    for (int i = 0; i < 50; ++i) {
        editor.mouseMagnify(at, 1.005f);
    }
    REQUIRE(rows() < initialRows);
    REQUIRE(editor.pitchRow(71).contains(at.position));
    REQUIRE(middleTime() == initialTime);
    axis.observe({ 130.f, 40.f });
    editor.mouseMagnify(at, 100.f);
    REQUIRE(rows() >= 24);
    REQUIRE(editor.pitchRow(71).getHeight() <= 23.f);
    REQUIRE(middleTime() == initialTime);
    const int enlarged = rows();
    axis.reset();
    axis.observe({ 80.f, 25.f });
    axis.observe({ 96.f, 27.f });
    editor.mouseMagnify(at.withNewPosition(Point<float> { editor.noteGrid().getX(), at.position.y }), 2.f);
    REQUIRE(rows() == enlarged);
    REQUIRE(middleTime() == initialTime / 2.);
    axis.reset();
    editor.setSize(1074, 455);
    REQUIRE(rows() == 24);
    const auto keys = pointer(editor, { 32.f, editor.noteGrid().getCentreY() });
    editor.mouseMagnify(keys, 0.01f);
    REQUIRE(rows() > 40);
    REQUIRE(editor.pitchRow(60).getHeight() >= 5.9f);
    editor.mouseMagnify(keys, 100.f);
    REQUIRE(rows() == 24);
}

TEST_CASE("Pitch zoom resolves bends around the pointer without changing normal row scale", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    Phrase phrase;
    phrase.notes = { { 60, 100, 0., 2. } };
    Amaranth::PresetMidiEditor roll(phrase, {}, {}, {}, {}, {}, {}, 0., true);
    roll.setSize(960, 400);
    const auto before = roll.visiblePitchRange();
    const auto time = roll.visibleTime();
    const auto anchor = pointer(roll, roll.pitchRow(62).getCentre(), ModifierKeys::shiftModifier);
    REQUIRE(roll.keyPressed(KeyPress('B')));
    CHECK(roll.visiblePitchRange() == before);
    roll.mouseMagnify(anchor, 100.f);
    CHECK(roll.visiblePitchRange().getLength() == 6);
    CHECK(roll.pitchRow(62).contains(anchor.position));
    CHECK(roll.visibleTime() == time);
    roll.mouseMagnify(anchor, .8f);
    CHECK(roll.visiblePitchRange().getLength() > 6);
    CHECK(roll.pitchRow(62).contains(anchor.position));
    REQUIRE(roll.keyPressed(KeyPress('D')));
    CHECK(roll.visiblePitchRange().getLength() == before.getLength());

    roll.setSize(550, 195);
    const auto compact = roll.visiblePitchRange();
    REQUIRE(roll.keyPressed(KeyPress('B')));
    const auto keys = pointer(roll, { 30, roll.noteGrid().getCentreY() });
    roll.mouseMagnify(keys, .9f);
    CHECK(roll.visiblePitchRange() == compact);
    roll.mouseMagnify(keys, 1.05f);
    CHECK(roll.visiblePitchRange().getLength() == 23);
}

TEST_CASE("The full playhead tab straddles beat zero and clears on seek", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session, recent.getFile());
    const auto tab = [&] { return window.createComponentSnapshot({ 332, 44, 9, 10 }); };
    const auto start = tab();
    for (int x = 0; x < start.getWidth(); ++x) {
        REQUIRE(start.getPixelAt(x, 5) == fold.text);
    }
    auto seek = pointer(window, { 520.f, 52.f });
    window.mouseDown(seek);
    window.mouseUp(seek);
    REQUIRE(tab().getPixelAt(0, 5) != fold.text);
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
    window.setSize(1488, 780);
    auto at = pointer(window, { 624.f, 52.f });
    window.mouseMagnify(at, 2.f);
    window.mouseDown(at);
    REQUIRE(session.audio().position.load() == 24.);
    auto dragged = at.withNewPosition(Point<float>(648.f, 150.f));
    window.mouseDrag(dragged);
    window.mouseUp(dragged);
    REQUIRE(session.audio().position.load() == 25.);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(session.audio().position.load() == 29.);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::upKey)));
    const bool waitForRoll = GENERATE(false, true);
    if (waitForRoll) {
        MessageManager::getInstance()->runDispatchLoopUntil(30);
    }
    REQUIRE(session.selection() == "clip-a");
    REQUIRE(window.keyPressed(KeyPress(KeyPress::backspaceKey)));
    REQUIRE(locate(session.project(), "clip-b").isValid());
    REQUIRE_FALSE(locate(session.project(), "clip-a").isValid());
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    REQUIRE(locate(session.project(), "clip-a").isValid());
}

TEST_CASE("Workspace routes note shortcuts and Return through the focused component", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    const auto note = object({ { "beat", 1. }, { "duration", 0.5 }, { "pitch", 60 } });
    session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "riff" },
            { "startBeat", 8 }, { "lengthBeats", 4 }, { "notes", Array<var> { note } } }));
    const auto clip = locate(session.project(), "riff");
    REQUIRE(clip.isValid());

    Workspace window(session);
    window.addToDesktop(ComponentPeer::windowIsTemporary);
    window.setTopLeftPosition(-2000, -2000);
    window.setVisible(true);
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    window.grabKeyboardFocus();
    auto press = [&](int code, int modifiers = 0) {
        CAPTURE(code, modifiers);
        REQUIRE(window.getPeer()->handleKeyPress(KeyPress(code, modifiers, 0)));
    };
    REQUIRE(window.hasKeyboardFocus(false));
    press(KeyPress::upKey, ModifierKeys::commandModifier);
    REQUIRE((int) clip["notes"][0]["pitch"] == 72);
    press(KeyPress::downKey, ModifierKeys::shiftModifier);
    REQUIRE((int) clip["notes"][0]["pitch"] == 71);
    press('B');
    press(KeyPress::upKey, ModifierKeys::commandModifier);
    REQUIRE((int) clip["notes"][0]["pitch"] == 71);
    press(KeyPress::escapeKey);
    REQUIRE(window.hasKeyboardFocus(false));
    press('A', ModifierKeys::commandModifier);
    REQUIRE(dynamic_cast<Amaranth::PresetMidiEditor*>(Component::getCurrentlyFocusedComponent()));
    press(KeyPress::upKey);
    REQUIRE((int) clip["notes"][0]["pitch"] == 72);

    session.audio().seek(10., true);
    press(KeyPress::returnKey);
    REQUIRE(session.audio().position.load() == 0.);
    REQUIRE(session.playRequested());
    press(KeyPress::deleteKey);
    press(KeyPress::deleteKey);
    press(KeyPress::backspaceKey);
    REQUIRE(session.audio().position.load() == 0.);
    REQUIRE(clip["notes"].size() == 0);
    REQUIRE(locate(session.project(), "riff").isValid());
}

TEST_CASE("Track creation chips follow the last row through additions and scrolling", "[daw][ui][steps]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session, recent.getFile());
    window.setSize(980, 580);
    window.setVisible(true);
    auto chip = [&](const String& label) -> TextButton* {
        for (auto* child : window.getChildren()) {
            if (auto* b = dynamic_cast<TextButton*>(child); b && b->getButtonText() == label) {
                return b;
            }
        }
        return nullptr;
    };
    auto* plugin = chip("+ Plugin");
    auto* steps = chip("+ Steps");
    REQUIRE(plugin != nullptr);
    REQUIRE(steps != nullptr);
    auto checkRow = [&] {
        REQUIRE(plugin->getRight() < steps->getX());
        REQUIRE(plugin->getY() == steps->getY());
        for (auto* button : { plugin, steps }) {
            REQUIRE(window.getComponentAt(button->getBounds().getCentre()) == button);
        }
    };
    checkRow();
    const int emptyY = plugin->getY();
    plugin->onClick();
    REQUIRE_FALSE((bool) session.project().getChildWithName("track")["steps"]);
    REQUIRE(plugin->getY() > emptyY);
    checkRow();
    plugin->onClick();
    steps->onClick();
    REQUIRE((bool) locate(session.project(), session.selection()).getParent()["steps"]);
    checkRow();

    MouseWheelDetails wheel {};
    wheel.deltaY = 1.f;
    window.mouseWheelMove(pointer(window, { 25.f, 150.f }), wheel);
    REQUIRE_FALSE(plugin->isVisible());
    REQUIRE_FALSE(steps->isVisible());
    wheel.deltaY = -1.f;
    window.mouseWheelMove(pointer(window, { 25.f, 150.f }), wheel);
    checkRow();
}

TEST_CASE("Steps paints a linked page in one gesture and returns to the roll without quantizing", "[daw][ui][steps]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session);
    auto flush = [] { MessageManager::getInstance()->runDispatchLoopUntil(40); };
    auto button = [&](const String& name) {
        for (auto* child : window.getChildren()) {
            if (auto* control = dynamic_cast<TextButton*>(child)) {
                if (control->isVisible() && (control->getButtonText() == name || control->getName() == name)) {
                    control->onClick();
                    flush();
                    return;
                }
            }
        }
        FAIL("Missing button " << name);
    };
    button("+ Steps");
    auto a = locate(session.project(), session.selection());
    REQUIRE((double) a["lengthBeats"] == 4.);
    const auto track = a.getParent();
    REQUIRE((bool) track["steps"]);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        flush();
    };
    auto original = Array<var> {
        object({ { "beat", .5 }, { "duration", .5 }, { "pitch", 36 } }),
        object({ { "beat", 5.02 }, { "duration", .5 }, { "pitch", 36 } }),
        object({ { "beat", 5.25 }, { "duration", .5 }, { "pitch", 62 } })
    };
    run(object({ { "type", "resizeClip" }, { "clipId", a["id"] }, { "offset", 1. }, { "lengthBeats", 8. } }));
    run(object({ { "type", "setNotes" }, { "clipId", a["id"] }, { "notes", original } }));
    const auto beforePaint = a["notes"];
    run(object({ { "type", "duplicateClip" }, { "clipId", a["id"] }, { "newId", "b" } }));
    auto b = find(track, "b");
    StepEditor* editor = nullptr;
    for (auto* child : window.getChildren()) {
        if (auto* grid = dynamic_cast<StepEditor*>(child)) {
            editor = grid;
        }
    }
    REQUIRE(editor);
    REQUIRE(editor->isVisible());
    REQUIRE(editor->keyPressed(KeyPress(KeyPress::rightKey)));
    // Silence the lane to test live pointer input without opening a system audio device.
    run(object({ { "type", "setKitMix" }, { "trackId", track["id"] }, { "kitMute", 1 } }));
    auto first = pointer(*editor, { 308.f, 80.f });
    auto fourth = first.withNewPosition(Point<float>(510.f, 80.f));
    editor->mouseDown(first);
    editor->mouseDrag(first.withNewPosition(Point<float>(376.f, 80.f)));
    editor->mouseDrag(fourth);
    REQUIRE(a["notes"].size() == 3);
    editor->mouseUp(fourth);
    REQUIRE(a["notes"].size() == 7);
    REQUIRE(b["notes"].getArray() == a["notes"].getArray());
    REQUIRE((double) a["notes"][3]["beat"] == 5.);
    REQUIRE((double) a["notes"][6]["beat"] == 5.75);
    run(object({ { "type", "undo" } }));
    REQUIRE(a["notes"].getArray() == beforePaint.getArray());
    run(object({ { "type", "redo" } }));
    run(object({ { "type", "makeClipUnique" }, { "clipId", "b" } }));
    editor->mouseDown(first);
    auto softer = first.withNewPosition(Point<float>(308.f, 110.f));
    editor->mouseDrag(softer);
    editor->mouseUp(softer);
    REQUIRE((int) b["notes"][3]["velocity"] == 73);
    REQUIRE((int) a["notes"][3]["velocity"] == 103);
    auto minimum = pointer(*editor, { 308.f, (float) editor->getHeight() - 7 });
    editor->mouseDown(minimum);
    editor->mouseUp(minimum);
    REQUIRE((int) b["notes"][3]["velocity"] == 1);
    auto roll = pointer(*editor, { 38.f, 14.f });
    editor->mouseDown(roll);
    editor->mouseUp(roll);
    flush();
    REQUIRE_FALSE(editor->isVisible());
    REQUIRE_FALSE((bool) track["steps"]);
    REQUIRE(phrase(b, 120.).notes.size() == 6);
    button("Steps");
    REQUIRE(editor->isVisible());
    run(object({ { "type", "selectClip" }, { "clipId", a["id"] } }));
    REQUIRE(editor->keyPressed(KeyPress(KeyPress::rightKey)));
    editor->mouseDown(first);
    editor->mouseUp(first);
    REQUIRE(a["notes"].size() == 6);
    REQUIRE(b["notes"].size() == 7);
}

TEST_CASE("Arrangement duplicate links clips and Make Unique detaches the selection", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    session.dispatch(object({ { "type", "createClip" }, { "clipId", "riff" },
            { "trackId", "a" }, { "startBeat", 0 }, { "lengthBeats", 4 } }));
    if (GENERATE(false, true)) {
        REQUIRE((bool) session.dispatch(object({ { "type", "setSteps" }, { "trackId", "a" }, { "steps", true } }))["ok"]);
    }
    Workspace window(session);
    REQUIRE(window.keyPressed(KeyPress('D', ModifierKeys::commandModifier, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    const auto original = locate(session.project(), "riff");
    const auto copy = locate(session.project(), session.selection());
    REQUIRE(copy != original);
    REQUIRE(copy.hasProperty("patternId"));
    REQUIRE(copy["patternId"] == original["patternId"]);
    REQUIRE(window.keyPressed(KeyPress('U', ModifierKeys::commandModifier, 0)));
    REQUIRE_FALSE(copy.hasProperty("patternId"));
    REQUIRE_FALSE(original.hasProperty("patternId"));
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    REQUIRE(copy.hasProperty("patternId"));
    REQUIRE(copy["patternId"] == original["patternId"]);
}

TEST_CASE("Opening a long arrangement and duplicating its last clip keeps the end visible", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    session.dispatch(object({ { "type", "createClip" }, { "clipId", "last" },
            { "trackId", "a" }, { "startBeat", 112 }, { "lengthBeats", 16 } }));
    Workspace window(session);
    auto rightEdge = [&] {
        auto event = pointer(window, { (float) window.getWidth() - 1.f, 52.f });
        window.mouseDown(event);
        window.mouseUp(event);
        return session.audio().position.load();
    };
    REQUIRE(rightEdge() > 127.);
    REQUIRE(window.keyPressed(KeyPress('D', ModifierKeys::commandModifier, 0)));
    REQUIRE(rightEdge() > 143.);
}

TEST_CASE("Dragging between track headers opens a live, undoable connection", "[daw][connections][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    const String palette = GENERATE("Fold", "Mesa");
    theme.getFile().replaceWithText(palette);
    for (auto id : { "Drums", "Bass" }) {
        auto run = [&](var cmd) { REQUIRE((bool) session.dispatch(cmd)["ok"]); };
        run(object({ { "type", "addTrack" }, { "trackId", id }, { "name", id } }));
        run(object({ { "type", "setSteps" }, { "trackId", id }, { "steps", true } }));
        Array<var> notes;
        for (int i = 0; i < 16; ++i) {
            notes.add(object({ { "beat", (double) i }, { "duration", .125 }, { "pitch", 36 }, { "velocity", 110 } }));
        }
        run(object({ { "type", "createClip" }, { "trackId", id }, { "startBeat", 0. },
                { "lengthBeats", 16. }, { "notes", notes } }));
    }
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1120, 872);
    auto down = pointer(window, { 51.f, 166.f });
    auto drop = down.withNewPosition(Point<float>(60.f, 261.f));
    const auto version = session.revision();
    window.mouseDown(down);
    window.mouseDrag(drop);
    REQUIRE(session.revision() == version);
    window.mouseUp(drop);
    auto bass = find(session.project(), "Bass");
    auto slot = bass.getChildWithName("effect");
    REQUIRE(slot["peerId"].toString() == "Drums");
    auto* panel = window.findChildWithID("connections");
    REQUIRE(panel);
    REQUIRE(panel->isVisible());
    auto* dial = dynamic_cast<Slider*>(panel->findChildWithID("amount"));
    REQUIRE(dial);
    REQUIRE(dial->keyPressed(KeyPress(KeyPress::upKey)));
    REQUIRE(std::abs((double) slot["amount"] - 8.1) < .001);
    REQUIRE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
    REQUIRE_FALSE(slot.hasProperty("amount"));
    const int beforeDrag = session.revision();
    const auto start = pointer(*dial, { 64.f, 50.f });
    const auto end = start.withNewPosition(Point<float>(64.f, 10.f));
    dial->mouseDown(start);
    dial->mouseDrag(end);
    REQUIRE(session.revision() == beforeDrag);
    dial->mouseUp(end);
    REQUIRE(session.revision() == beforeDrag + 1);
    REQUIRE((double) slot["amount"] > 8.);
    REQUIRE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
    REQUIRE_FALSE(slot.hasProperty("amount"));
    REQUIRE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
    REQUIRE_FALSE(bass.getChildWithName("effect").isValid());
    REQUIRE((bool) session.dispatch(object({ { "type", "redo" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "pad" }, { "name", "Glass pad" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "addConnection" }, { "trackId", "pad" }, { "peerId", "Bass" },
            { "connection", "link" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "addConnection" }, { "trackId", "Drums" },
            { "connection", "send" } }))["ok"]);
    if (const auto path = SystemStats::getEnvironmentVariable("DAW_CONNECTION_REVIEW", {}); path.isNotEmpty()) {
        session.audio().seek(0, true);
        AudioBuffer<float> block(2, 128);
        for (int i = 0; i < 92; ++i) {
            for (int n = 0; n < 12; ++n) {
                session.audio().process(block);
            }
            Timer::callPendingTimersSynchronously();
            MessageManager::getInstance()->runDispatchLoopUntil(34);
        }
        auto save = [&](const String& name) {
            FileOutputStream out(File(path).getChildFile(name + palette + ".png"));
            REQUIRE(out.setPosition(0));
            REQUIRE(out.truncate().wasOk());
            REQUIRE(PNGImageFormat().writeImageToStream(window.createComponentSnapshot({ 0, 0, 1000, 675 }), out));
        };
        save("Ducker");
        for (auto* child : window.getChildren()) {
            if (child->getName() == "Connections") {
                dynamic_cast<Button*>(child)->triggerClick();
                MessageManager::getInstance()->runDispatchLoopUntil(160);
            }
        }
        save("Overview");
        auto openLink = pointer(*panel, { 180.f, 209.f });
        panel->mouseDown(openLink);
        panel->mouseUp(openLink);
        save("Link");
        auto curve = pointer(*panel, { 214.f, 185.f });
        panel->mouseDown(curve);
        panel->mouseDrag(curve.withNewPosition(Point<float>(214.f, 150.f)));
        panel->mouseUp(curve);
        REQUIRE((double) find(session.project(), "pad").getChildWithName("effect")["bend"] > 1.65);
    }
}

TEST_CASE("Rotary mixer controls change gain without changing stored pan", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    Workspace window(session);
    window.setSize(1392, 872);
    auto track = find(session.project(), "a");
    auto master = find(session.project(), "master");
    auto drag = [&](MouseEvent down, float dx, float dy) {
        const int revision = session.revision();
        window.mouseMove(down);
        window.mouseDown(down);
        auto moved = down.withNewPosition(down.position.translated(dx, dy));
        window.mouseDrag(moved);
        REQUIRE(session.revision() == revision);
        window.mouseUp(moved);
        REQUIRE(session.revision() == revision + 1);
    };
    auto reset = [&](Point<float> at) {
        auto click = pointer(window, at, 0, 2);
        window.mouseDown(click);
        window.mouseUp(click);
    };
    SECTION("Rotary gain clamps at both limits and undo restores the previous position") {
        const Point<float> knob(307.f, 180.f);
        const auto face = [&] { return window.createComponentSnapshot({ 288, 152, 38, 42 }, true, 2.f); };
        window.mouseMove(pointer(window, knob));
        const auto unity = face();
        drag(pointer(window, knob), 0.f, 300.f);
        REQUIRE((double) track["gain"] == -60.);
        const auto minimum = face();
        REQUIRE_FALSE(samePixels(unity, minimum));
        drag(pointer(window, knob), 0.f, -300.f);
        REQUIRE((double) track["gain"] == 6.);
        REQUIRE_FALSE(samePixels(minimum, face()));
        REQUIRE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
        REQUIRE((double) track["gain"] == -60.);
    }
    SECTION("Vertical drag changes only the selected gain") {
        REQUIRE((bool) session.dispatch(object({ { "type", "setPan" }, { "trackId", "a" }, { "pan", 0.5 } }))["ok"]);
        const Point<float> knob(307.f, 180.f);
        drag(pointer(window, knob), 0.f, 40.f);
        REQUIRE(window.getMouseCursor() == MouseCursor::UpDownResizeCursor);
        REQUIRE(std::abs((double) track["gain"] + 10.) < 0.001);
        REQUIRE((double) master["gain"] == 0.);
        REQUIRE((double) track["pan"] == 0.5);
        reset(knob);
        REQUIRE((double) track["gain"] == 0.);
    }
    SECTION("Master fine gain remains accessible at minimum size") {
        window.setSize(980, 660);
        drag(pointer(window, { 307.f, 98.f }, ModifierKeys::shiftModifier), 0.f, 100.f);
        REQUIRE(std::abs((double) master["gain"] + 2.5) < 0.001);
        REQUIRE((double) track["gain"] == 0.);
    }
}

TEST_CASE("Arrangement groups square clips with finer rules inside a track", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 16. } }))["ok"]);
    for (int cc : { 1, 11 }) {
        REQUIRE((bool) session.dispatch(object({ { "type", "createAutomationClip" }, { "trackId", "a" },
                { "controller", cc }, { "startBeat", 0. }, { "lengthBeats", 16. } }))["ok"]);
    }
    TemporaryFile recent(".txt");
    Workspace window(session, recent.getFile());
    window.setSize(1392, 920);
    const auto image = window.createComponentSnapshot({ 0, 0, 920, 310 }, true, 2.f);
    // At 11 px per beat the first interior bar crosses both automation rows at x = 380.
    for (int top : { 226, 266 }) {
        const auto background = image.getPixelAt(370 * 2, (top + 8) * 2);
        REQUIRE(image.getPixelAt(380 * 2, (top + 8) * 2) != background);
        REQUIRE(image.getPixelAt(370 * 2, (top + 19) * 2) != background);
    }
    constexpr int right = 511 * 2 - 1;
    constexpr int emptyLaneX = 900 * 2;
    for (int top : { 134, 226, 266 }) {
        REQUIRE(image.getPixelAt(right, top * 2) == image.getPixelAt(right - 12, top * 2));
    }
    for (int bottom : { 226, 266 }) {
        const auto background = image.getPixelAt(emptyLaneX, bottom * 2 - 3);
        REQUIRE(image.getPixelAt(emptyLaneX, bottom * 2 - 2) == background);
        REQUIRE(image.getPixelAt(emptyLaneX, bottom * 2 - 1) != background);
        REQUIRE(image.getPixelAt(emptyLaneX, bottom * 2 - 1) != fold.border);
    }
    REQUIRE(image.getPixelAt(emptyLaneX, 306 * 2 - 2) == fold.border);
    REQUIRE(image.getPixelAt(emptyLaneX, 306 * 2 - 1) == fold.border);
}

TEST_CASE("Track, signal and automation share a band independent of selection", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    for (auto id : { "a", "b" }) {
        REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", id } }))["ok"]);
    }
    REQUIRE((bool) session.dispatch(object({ { "type", "createAutomationClip" }, { "trackId", "a" },
            { "controller", 1 }, { "startBeat", 0. }, { "lengthBeats", 16. } }))["ok"]);
    theme.getFile().replaceWithText(GENERATE("Mesa", "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1392, 1100);
    auto click = [&](Point<float> at) {
        auto event = pointer(window, at);
        window.mouseDown(event);
        window.mouseUp(event);
    };
    click({ 265, 167 });
    auto snapshot = [&] { return window.createComponentSnapshot({ 0, 0, 920, 370 }, true, 2.f); };
    const auto first = snapshot();
    click({ 10, 351 });
    const auto second = snapshot();
    const int x = 900 * 2;
    for (const auto& image : { first, second }) {
        const auto band = image.getPixelAt(x, 140 * 2);
        REQUIRE(image.getPixelAt(x, 226 * 2 - 1) == band);
        REQUIRE(image.getPixelAt(x, 230 * 2) == band);
        REQUIRE(image.getPixelAt(x, 310 * 2) == band);
        REQUIRE(image.getPixelAt(x, 350 * 2) != band);
        REQUIRE(image.getPixelAt(2, 298 * 2 - 1) == image.getPixelAt(2, 140 * 2));
        REQUIRE(image.getPixelAt(2, 310 * 2) == image.getPixelAt(2, 140 * 2));
    }
    for (int y : { 140, 310, 350 }) {
        REQUIRE(first.getPixelAt(8, y * 2) != second.getPixelAt(8, y * 2));
        REQUIRE(first.getPixelAt(x, y * 2) == second.getPixelAt(x, y * 2));
    }
}

TEST_CASE("Signal control distinguishes off, waveform and spectrum in both palettes", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    theme.getFile().replaceWithText(GENERATE("Mesa", "Fold"));
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(980, 660);
    const auto icon = [&] { return window.createComponentSnapshot({ 253, 83, 24, 20 }, true, 2.f); };
    const auto cycle = [&] {
        const auto event = pointer(window, { 265.f, 93.f });
        window.mouseDown(event);
        window.mouseUp(event);
    };
    const auto wave = icon();
    cycle();
    const auto spectrum = icon();
    cycle();
    const auto off = icon();
    REQUIRE_FALSE(samePixels(wave, spectrum));
    REQUIRE_FALSE(samePixels(wave, off));
    REQUIRE_FALSE(samePixels(spectrum, off));
    cycle();
    REQUIRE(samePixels(wave, icon()));
}

TEST_CASE("Retina automation clips resolve thin lines and keep edited strips aligned", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    auto points = [](int middle) {
        Array<var> events;
        for (int beat = 0; beat <= 16; beat += 2) {
            events.add(object({ { "beat", beat }, { "controller", 1 }, { "value", beat == 8 ? middle : 62 } }));
        }
        return events;
    };
    run(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "cc" },
            { "startBeat", 0. }, { "lengthBeats", 16. }, { "cc", points(62) } }));
    Workspace window(session, recent.getFile());
    window.setSize(1512, 780);
    const auto snapshot = [&](float scale) {
        return window.createComponentSnapshot({ 341, 230, 182, 31 }, true, scale);
    };
    auto contrast = [](const Image& image) {
        int red = 0;
        for (int y = 0; y < image.getHeight(); ++y) {
            red = jmax(red, (int) image.getPixelAt(16, y).getRed());
        }
        return red - image.getPixelAt(16, 0).getRed();
    };
    const auto logical = snapshot(1.f);
    const auto retina = snapshot(2.f);
    // A line centred between two logical rows covers two full physical rows at 2×.
    REQUIRE(contrast(retina) > 1.4f * contrast(logical));
    run(object({ { "type", "setCCLane" }, { "clipId", "cc" }, { "cc", points(108) } }));
    const auto edited = snapshot(2.f);
    REQUIRE_FALSE(samePixels(edited, retina));
    snapshot(1.f);
    REQUIRE(samePixels(edited, snapshot(2.f)));
    run(object({ { "type", "undo" } }));
    REQUIRE(samePixels(retina, snapshot(2.f)));
}

TEST_CASE("Automation header follows the playhead and ignores clip hover", "[daw][ui][mix]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    const Array<var> points {
        object({ { "beat", 0. }, { "value", 10 }, { "controller", 1 } }),
        object({ { "beat", 12. }, { "value", 110 }, { "controller", 1 } })
    };
    REQUIRE((bool) session.dispatch(object({ { "type", "createAutomationClip" }, { "trackId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 16. }, { "cc", points } }))["ok"]);
    Workspace window(session);
    window.setSize(1512, 780);
    const auto readout = [&] {
        MessageManager::getInstance()->runDispatchLoopUntil(90);
        return window.createComponentSnapshot({ 186, 226, 148, 40 });
    };
    const auto initial = readout();
    window.mouseMove(pointer(window, { 504.f, 246.f }));
    REQUIRE(samePixels(initial, readout()));
    REQUIRE((bool) session.dispatch(object({ { "type", "seek" }, { "beat", 12. } }))["ok"]);
    const auto afterSeek = readout();
    REQUIRE_FALSE(samePixels(initial, afterSeek));
    window.mouseMove(pointer(window, { 372.f, 246.f }));
    REQUIRE(samePixels(afterSeek, readout()));
}

TEST_CASE("Leaving an FX label repaints the power button background", "[daw][ui][mixer]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "addConnection" }, { "trackId", "a" },
            { "connection", "send" } }))["ok"]);
    Workspace window(session, recent.getFile());
    window.setSize(1392, 872);
    window.setVisible(true);
    struct Damage final : CachedComponentImage {
        void paint(Graphics&) override {}
        void releaseResources() override {}
        bool invalidateAll() override {
            area.add({ 0, 0, 1392, 872 });
            return true;
        }
        bool invalidate(const Rectangle<int>& bounds) override {
            area.add(bounds);
            return true;
        }
        RectangleList<int> area;
    };
    auto* damage = new Damage();
    window.setCachedComponentImage(damage);
    const auto power = pointer(window, { 49.f, 195.f });
    const auto label = pointer(window, { 62.f, 195.f });
    window.mouseMove(power);
    REQUIRE(window.getTooltip().startsWith("Bypass"));
    window.mouseMove(label);
    REQUIRE(window.getTooltip().isEmpty());
    for (bool entering : { false, true }) {
        damage->area.clear();
        if (entering) {
            window.mouseMove(label);
        } else {
            window.mouseExit(label);
        }
        REQUIRE(damage->area.containsPoint(power.x, power.y));
        REQUIRE(damage->area.containsPoint(label.x, label.y));
    }
}

TEST_CASE("Track slots and the expanded piano roll have distinct targets", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    session.dispatch(object({ { "type", "createClip" }, { "clipId", "riff" },
            { "trackId", "a" }, { "startBeat", 0 }, { "lengthBeats", 16 } }));
    TemporaryFile recent(".txt");
    Workspace window(session, recent.getFile());
    window.setSize(1392, 872);
    window.mouseMove(pointer(window, { 46.f, 167.f }));
    REQUIRE(window.getMouseCursor() == MouseCursor::NormalCursor);
    REQUIRE(window.getTooltip().isEmpty());
    window.mouseMove(pointer(window, { 148.f, 167.f }));
    REQUIRE(window.getMouseCursor() == MouseCursor::PointingHandCursor);
    REQUIRE(window.getTooltip().isEmpty());
    window.mouseMove(pointer(window, { 238.f, 167.f }));
    REQUIRE(window.getMouseCursor() == MouseCursor::PointingHandCursor);
    REQUIRE(window.getTooltip().contains("Automate"));
    window.mouseMove(pointer(window, { 55.f, 195.f }));
    REQUIRE(window.getTooltip().isEmpty());
    auto press = [&](float y) {
        auto event = pointer(window, { 22.f, y });
        window.mouseDown(event);
        window.mouseUp(event);
    };
    press(167.f);
    REQUIRE((bool) find(session.project(), "a")["mute"]);
    REQUIRE_FALSE((bool) find(session.project(), "a")["solo"]);
    press(195.f);
    REQUIRE((bool) find(session.project(), "a")["solo"]);

    auto visibleRows = [&] {
        for (auto* child : window.getChildren()) {
            auto* editor = dynamic_cast<Amaranth::PresetMidiEditor*>(child);
            if (editor && editor->isVisible() && editor->isEnabled()) {
                const auto grid = editor->noteGrid();
                REQUIRE(grid.getY() == editor->playbackRuler().getBottom());
                REQUIRE(editor->playbackRuler().getHeight() == 24.f);
                REQUIRE(grid.contains(editor->pitchRow(60).getCentre()));
                return roundToInt(grid.getHeight() / editor->pitchRow(60).getHeight());
            }
        }
        return 0;
    };
    const auto docked = visibleRows();
    REQUIRE(docked >= 28);
    REQUIRE(window.keyPressed(KeyPress('F', 0, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    const auto expanded = visibleRows();
    REQUIRE(expanded >= 64);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    REQUIRE(visibleRows() == docked);
}

TEST_CASE("Track colours respect overrides and pressing a clip keeps its add ghost visible", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    TemporaryFile recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" }, { "startBeat", 0. }, { "lengthBeats", 16. } }));
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "b" }, { "colour", "ff30a299" } }));
    Workspace window(session, recent.getFile());
    window.setSize(1488, 780);
    const auto snap = [&] { return window.createComponentSnapshot(window.getLocalBounds()); };
    const auto before = snap();
    REQUIRE(before.getPixelAt(1, 158) == fold.copper);
    REQUIRE(before.getPixelAt(1, 250) == Colour(0xff30a299));
    auto down = pointer(window, { 431.f, 158.f });
    window.mouseDown(down);
    const auto during = snap();
    REQUIRE(before.getPixelAt(552, 180) != before.getPixelAt(600, 180));
    REQUIRE(during.getPixelAt(552, 180) == before.getPixelAt(552, 180));
    window.mouseUp(down);
}

TEST_CASE("Signal selectors reserve space without changing clips or session history", "[daw][ui][spectrum]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    MessageManager::getInstance()->runDispatchLoopUntil(15);
    Workspace window(session);
    window.setSize(1472, 780);
    const auto revision = session.revision();
    auto select = [&](float x, float y, const String& hint) {
        auto click = pointer(window, { x, y });
        window.mouseMove(click);
        REQUIRE(window.getTooltip() == hint);
        REQUIRE(window.getMouseCursor() == MouseCursor::PointingHandCursor);
        window.mouseDown(click);
        window.mouseUp(click);
    };
    select(265.f, 93.f, "Live spectrum");
    window.mouseDoubleClick(pointer(window, { 456.f, 98.f }, 0, 2));
    REQUIRE(session.revision() == revision);
    select(265.f, 93.f, "Hide signal");
    select(265.f, 93.f, "Waveform density");
    select(265.f, 167.f, "Waveform density");
    window.mouseDoubleClick(pointer(window, { 456.f, 233.f }, 0, 2));
    REQUIRE(session.revision() == revision);
    select(265.f, 167.f, "Live spectrum");
    select(265.f, 167.f, "Hide signal");
    REQUIRE(session.revision() == revision);
    window.mouseDoubleClick(pointer(window, { 456.f, 168.f }, 0, 2));
    REQUIRE(session.revision() == revision + 1);
}

TEST_CASE("Add targets follow the bar at high zoom and remain clickable at low zoom", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    for (const auto* id : { "a", "b" }) {
        REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", id } }))["ok"]);
    }
    Workspace window(session, recent.getFile());
    window.setSize(1488, 780);
    const auto onTarget = [&](float x, float y) {
        window.mouseMove(pointer(window, { x, y }));
        return window.getMouseCursor() == MouseCursor::PointingHandCursor;
    };
    const auto origin = pointer(window, { 336.f, 168.f });
    window.mouseMagnify(origin, 4.f);
    for (float y : { 168.f, 260.f }) {
        REQUIRE(onTarget(520.f, y));
        REQUIRE_FALSE(onTarget(530.f, y));
    }
    SECTION("The minimum width stays clickable") {
        window.mouseMagnify(origin, 0.05f);
        REQUIRE(onTarget(360.f, 168.f));
        REQUIRE_FALSE(onTarget(370.f, 168.f));
    }
    SECTION("A one-pixel difference at a bar line does not shift the button or quantize insertion") {
        for (const auto* id : { "a", "b" }) {
            REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", id },
                    { "startBeat", 0. }, { "lengthBeats", String(id) == "a" ? 4. : 3.98 } }))["ok"]);
        }
        MessageManager::getInstance()->runDispatchLoopUntil(20);
        for (float y : { 168.f, 260.f }) {
            REQUIRE_FALSE(onTarget(530.f, y));
            REQUIRE(onTarget(531.f, y));
        }
        const auto click = pointer(window, { 624.f, 260.f });
        window.mouseDown(click);
        window.mouseUp(click);
        REQUIRE((double) locate(session.project(), session.selection())["startBeat"] == 3.98);
    }
}

TEST_CASE("Compact lane buttons append the correct clip length and still allow marquee drags", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    Workspace window(session);
    window.setSize(1488, 780);
    auto append = [&](float x, float y, double start, int lane, double length = 16.) {
        window.mouseMove(pointer(window, { x + 48.f, y }));
        REQUIRE(window.getMouseCursor() != MouseCursor::PointingHandCursor);
        auto click = pointer(window, { x, y });
        window.mouseMove(click);
        REQUIRE(window.getMouseCursor() == MouseCursor::PointingHandCursor);
        REQUIRE(window.getTooltip().isEmpty());
        const int revision = session.revision();
        window.mouseDown(click);
        REQUIRE(session.revision() == revision);
        window.mouseUp(click);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
        REQUIRE(session.revision() == revision + 1);
        auto clip = locate(session.project(), session.selection());
        REQUIRE(clip.isValid());
        REQUIRE((double) clip["startBeat"] == start);
        REQUIRE((double) clip["lengthBeats"] == length);
        REQUIRE(laneOf(clip) == lane);
        REQUIRE_FALSE(clip.hasProperty("patternId"));
    };
    append(360.f, 168.f, 0., -1);
    SECTION("Steps keeps the same target and appends one bar") {
        run(object({ { "type", "setSteps" }, { "trackId", "a" }, { "steps", true } }));
        append(552.f, 168.f, 16., -1, 4.);
    }
    SECTION("Repeated appends keep the next target visible at the edge of the viewport") {
        for (int i = 1; i <= 7; ++i) {
            append(jmin(1320.f, 360.f + i * 192.f), 168.f, i * 16., -1);
        }
    }
    SECTION("MIDI and controller lanes append independently regardless of insertion order") {
        run(object({ { "type", "createClip" }, { "trackId", "a" }, { "startBeat", 22. }, { "lengthBeats", 3.25 } }));
        run(object({ { "type", "createClip" }, { "trackId", "a" }, { "startBeat", 18. }, { "lengthBeats", 2. } }));
        run(object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "controller", 7 },
                { "startBeat", 2. }, { "lengthBeats", 4. } }));
        auto down = pointer(window, { 663.f, 168.f });
        auto drag = down.withNewPosition(Point<float>(596.f, 168.f));
        const int revision = session.revision();
        window.mouseDown(down);
        window.mouseDrag(drag);
        window.mouseUp(drag);
        REQUIRE(session.revision() == revision);
        append(663.f, 168.f, 25.25, -1);
        append(432.f, 246.f, 6., 7);
        run(object({ { "type", "undo" } }));
        REQUIRE(find(session.project(), "a").getNumChildren() == 5);
    }
}

void toggleLane(Workspace& window, String name) {
    for (auto* child : window.getChildren()) {
        if (auto* button = dynamic_cast<IconButton*>(child); button && button->getName() == name) {
            REQUIRE(button->isVisible());
            button->triggerClick();
            MessageManager::getInstance()->runDispatchLoopUntil(90);
            return;
        }
    }
    FAIL("Missing lane toggle");
}

static Amaranth::PresetMidiEditor& activeRoll(Workspace& window) {
    for (auto* child : window.getChildren()) {
        if (auto* roll = dynamic_cast<Amaranth::PresetMidiEditor*>(child); roll && roll->isEnabled()) {
            return *roll;
        }
    }
    throw String("Missing roll");
}

TEST_CASE("A selected MIDI clip maps the visible roll and remembers both axes", "[daw][ui][viewport]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    for (int i : { 1, 0 }) {
        Array<var> notes;
        notes.add(object({ { "beat", 0. }, { "duration", 0.25 }, { "pitch", i ? 84 : 40 } }));
        if (i == 0) {
            notes.add(object({ { "beat", 15. }, { "duration", 0.25 }, { "pitch", 80 } }));
        }
        run(object({ { "type", "createClip" }, { "clipId", i ? "b" : "riff" }, { "trackId", "a" },
                { "startBeat", i * 16. }, { "lengthBeats", 16. }, { "notes", notes } }));
    }
    Workspace window(session, recent.getFile());
    window.setSize(1392, 940);
    const int revision = session.revision();
    const auto clip = [&] { return window.createComponentSnapshot({ 336, 134, 176, 90 }); };
    auto& first = activeRoll(window);
    const auto keys = pointer(first, { 20.f, first.noteGrid().getCentreY() });
    const int initialRows = first.visiblePitchRange().getLength();
    first.mouseMagnify(keys, 2.f);
    first.zoom(2.);
    const auto view = clip();
    const auto centre = view.getPixelAt(86, 54).getBrightness();
    REQUIRE(view.getPixelAt(18, 54).getBrightness() < centre);
    REQUIRE(view.getPixelAt(86, 27).getBrightness() < centre);
    REQUIRE(view.getPixelAt(86, 81).getBrightness() < centre);
    MouseWheelDetails pan {};
    pan.deltaX = -0.25f;
    pan.deltaY = 0.12f;
    first.mouseWheelMove(keys, pan);
    const auto pitches = first.visiblePitchRange();
    const auto seconds = first.visibleTime();
    REQUIRE(pitches.getLength() < initialRows);
    const auto shifted = clip();
    REQUIRE_FALSE(samePixels(view, shifted));
    REQUIRE(shifted.getPixelAt(52, 54).getBrightness() < centre);
    run(object({ { "type", "selectClip" }, { "clipId", "b" } }));
    auto& second = activeRoll(window);
    REQUIRE(second.visiblePitchRange().getLength() == pitches.getLength());
    REQUIRE(second.visiblePitchRange().contains(84));
    REQUIRE(second.visibleTime().getStart() == 0.);
    const auto overview = second.overviewPitches();
    second.mouseMagnify(pointer(second, { 20.f, second.noteGrid().getCentreY() }), 0.8f);
    const auto other = second.visiblePitchRange();
    REQUIRE(other.getLength() > pitches.getLength());
    REQUIRE(second.overviewPitches() == overview);
    run(object({ { "type", "selectClip" }, { "clipId", "" } }));
    run(object({ { "type", "selectClip" }, { "clipId", "riff" } }));
    REQUIRE(activeRoll(window).visiblePitchRange() == pitches);
    REQUIRE(activeRoll(window).visibleTime() == seconds);
    REQUIRE(samePixels(clip(), shifted));
    run(object({ { "type", "selectClip" }, { "clipId", "b" } }));
    REQUIRE(activeRoll(window).visiblePitchRange() == other);
    REQUIRE(session.revision() == revision);
}

TEST_CASE("The arrangement ruler draws and resizes a loop without scrubbing", "[daw][ui][range]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session, recent.getFile());
    window.setSize(1392, 940);
    auto drag = [&](float x, float to, int modifiers = 0) {
        const auto down = pointer(window, { x, 69.f }, modifiers);
        const auto move = down.withNewPosition(Point<float> { to, 69.f });
        const int before = session.revision();
        window.mouseDown(down);
        window.mouseDrag(move);
        REQUIRE(session.revision() == before);
        window.mouseUp(move);
    };
    auto range = [&] {
        auto root = session.project();
        return Range<double>(root["loopStart"], root["loopEnd"]);
    };
    drag(512, 380);
    REQUIRE((bool) session.project()["loop"]);
    REQUIRE(range() == Range<double>(4., 16.));
    drag(380, 424);
    REQUIRE(range() == Range<double>(8., 16.));
    drag(512, 556);
    REQUIRE(range() == Range<double>(8., 20.));
    REQUIRE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
    REQUIRE(range() == Range<double>(8., 16.));
    drag(512, 530, ModifierKeys::altModifier);
    REQUIRE(range().getEnd() > 17.);
    REQUIRE(range().getEnd() < 18.);
    const auto before = range();
    const auto draw = pointer(window, { 380.f, 52.f }, ModifierKeys::shiftModifier);
    const auto move = draw.withNewPosition(Point<float> { 512.f, 52.f });
    window.mouseDown(draw);
    window.mouseDrag(move);
    REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
    window.mouseUp(move);
    REQUIRE(range() == before);
    const auto click = pointer(window, { 490.f, 52.f });
    window.mouseDown(click);
    window.mouseUp(click);
    REQUIRE(range() == before);
    REQUIRE(session.audio().position.load() > 11.);
}

TEST_CASE("Trim to last note changes only the selected placement", "[daw][ui][range]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var cmd) {
        REQUIRE((bool) session.dispatch(cmd)["ok"]);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "keys" } }));
    Array<var> notes;
    for (double beat : { 68., 57.5, 0. }) {
        notes.add(object({ { "beat", beat }, { "duration", .5 }, { "pitch", 58 } }));
    }
    run(object({ { "type", "createClip" }, { "trackId", "keys" }, { "clipId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 64. }, { "offset", 2. }, { "notes", notes } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    run(object({ { "type", "selectClip" }, { "clipId", "a" } }));
    Workspace window(session, recent.getFile());
    window.setSize(1392, 940);
    auto clip = [&](String id) { return locate(session.project(), id); };
    REQUIRE(window.keyPressed(KeyPress('J', ModifierKeys::commandModifier, 0)));
    REQUIRE((double) clip("a")["lengthBeats"] == 56.);
    REQUIRE((double) clip("b")["lengthBeats"] == 64.);
    REQUIRE(clip("a")["notes"].size() == 3);
    REQUIRE(clip("a")["patternId"] == clip("b")["patternId"]);
    run(object({ { "type", "undo" } }));
    REQUIRE((double) clip("a")["lengthBeats"] == 64.);
    REQUIRE(window.keyPressed(KeyPress('J', ModifierKeys::commandModifier, 0)));
    REQUIRE(window.keyPressed(KeyPress('L', 0, 0)));
    REQUIRE((double) session.project()["loopEnd"] == 56.);
}

TEST_CASE("The selected clip pans the piano roll without editing or seeking", "[daw][ui][viewport]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "keys" } }))["ok"]);
    Array<var> notes;
    for (int pitch : { 40, 80 }) {
        notes.add(object({ { "beat", 2. }, { "duration", 0.25 }, { "pitch", pitch } }));
    }
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "clipId", "riff" }, { "trackId", "keys" },
            { "startBeat", 0. }, { "lengthBeats", 16. }, { "notes", notes } }))["ok"]);
    Workspace window(session, recent.getFile());
    window.setSize(1392, 940);
    auto& roll = activeRoll(window);
    const auto duration = roll.visibleTime().getLength();
    roll.zoom(2.);
    roll.mouseMagnify(pointer(roll, { 20.f, roll.noteGrid().getCentreY() }), 2.f);
    const auto time = roll.visibleTime();
    const auto pitches = roll.visiblePitchRange();
    const auto map = roll.overviewPitches();
    const int revision = session.revision();
    const auto beat = session.audiblePosition().beat;
    const Rectangle<int> preview(341, 155, 166, 67);
    const auto down = pointer(window, { 396.f, 188.f });
    SECTION("The initial grab point follows the pointer along both axes") {
        window.mouseDown(down);
        REQUIRE(roll.visibleTime() == time);
        REQUIRE(roll.visiblePitchRange() == pitches);
        const auto move = down.withNewPosition(down.position.translated(20.f, -6.f));
        window.mouseDrag(move);
        REQUIRE(std::abs(roll.visibleTime().getStart() - time.getStart() - duration * 20. / preview.getWidth()) < 0.001);
        REQUIRE(roll.visiblePitchRange().getStart() == pitches.getStart() + roundToInt(6. * map.getLength() / preview.getHeight()));
        const auto edge = down.withNewPosition(Point<float> { 950.f, 555.f });
        window.mouseDrag(edge);
        REQUIRE(roll.visibleTime().getEnd() == duration);
        REQUIRE(roll.visiblePitchRange().getStart() == map.getStart());
        window.mouseDrag(down);
        window.mouseUp(down);
        REQUIRE(roll.visibleTime() == time);
        REQUIRE(roll.visiblePitchRange() == pitches);
    }
    SECTION("Clicking the shade recentres and can continue into a drag") {
        const auto jump = pointer(window, { 442.f, 160.f });
        window.mouseDown(jump);
        const double target = duration * (jump.x - preview.getX()) / preview.getWidth();
        REQUIRE(std::abs(roll.visibleTime().getStart() + time.getLength() / 2. - target) < 0.001);
        REQUIRE(roll.visiblePitchRange().getEnd() == map.getEnd());
        const auto move = jump.withNewPosition(Point<float> { 200.f, 168.f });
        window.mouseDrag(move);
        window.mouseUp(move);
        REQUIRE(roll.visibleTime().getStart() == 0.);
        REQUIRE(roll.visiblePitchRange().getEnd() < map.getEnd());
    }
    SECTION("When the whole clip fits horizontally only pitch moves") {
        roll.zoom(0.5);
        window.mouseDown(down);
        const auto move = down.withNewPosition(down.position.translated(60.f, 8.f));
        window.mouseDrag(move);
        window.mouseUp(move);
        REQUIRE(roll.visibleTime() == Range<double>(0., duration));
        REQUIRE(roll.visiblePitchRange().getStart() < pitches.getStart());
        REQUIRE(session.revision() == revision);
        return;
    }
    SECTION("The trim edge takes priority over the dimmed preview") {
        const auto edge = pointer(window, { 506.f, 188.f });
        const auto move = edge.withNewPosition(Point<float> { 462.f, 188.f });
        window.mouseDown(edge);
        window.mouseDrag(move);
        window.mouseUp(move);
        REQUIRE((double) locate(session.project(), "riff")["lengthBeats"] == 12.);
        return;
    }
    SECTION("The title still moves the clip") {
        const auto title = pointer(window, { 396.f, 142.f });
        const auto move = title.withNewPosition(Point<float> { 440.f, 142.f });
        window.mouseDown(title);
        window.mouseDrag(move);
        window.mouseUp(move);
        REQUIRE((double) locate(session.project(), "riff")["startBeat"] == 4.);
        return;
    }
    REQUIRE(roll.visibleTime().getLength() == time.getLength());
    REQUIRE(roll.visiblePitchRange().getLength() == pitches.getLength());
    REQUIRE(session.selection() == "riff");
    REQUIRE(session.revision() == revision);
    REQUIRE(session.audiblePosition().beat == beat);
}

TEST_CASE("Long track tips keep the channel suffix on one line", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" },
            { "name", "Orchestral strings\tfrom the main stage channel 12" } }))["ok"]);
    Workspace window(session, recent.getFile());
    window.setSize(980, 660);
    window.mouseMove(pointer(window, { 49.f, 167.f }));
    REQUIRE(window.getTooltip() == "Orchestral strings from... channel 12");
}

TEST_CASE("Transpose tooltip clears the entire slider from every approach", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session, recent.getFile());
    window.setVisible(true);
    TooltipWindow* tip = nullptr;
    Slider* slider = nullptr;
    for (auto* child : window.getChildren()) {
        if (auto* popup = dynamic_cast<TooltipWindow*>(child)) {
            tip = popup;
        }
        if (child->getName() == "Global pitch") {
            slider = dynamic_cast<Slider*>(child);
        }
    }
    REQUIRE(tip);
    REQUIRE(slider);
    REQUIRE(slider->getTooltip() == "Global pitch (semitones)");
    REQUIRE(slider->getTextFromValue(0) == "0");
    REQUIRE(slider->getTextFromValue(pitchOffsetLimit) == "+12");
    REQUIRE(slider->getTextFromValue(-pitchOffsetLimit) == "-12");
    for (int width : { 980, 1392 }) {
        window.setSize(width, 660);
        const auto control = slider->getBounds();
        Rectangle<int> placement;
        for (int x : { control.getX() + 8, control.getRight() - 12 }) {
            for (int y : { control.getY() + 1, control.getCentreY(), control.getBottom() - 2 }) {
                const Point<int> point(x, y);
                auto* hit = dynamic_cast<TooltipClient*>(window.getComponentAt(point));
                REQUIRE(hit);
                REQUIRE(hit->getTooltip() == slider->getTooltip());
                tip->displayTip(window.localPointToGlobal(point), hit->getTooltip());
                REQUIRE(tip->isVisible());
                REQUIRE(tip->getY() > control.getBottom());
                REQUIRE(window.getLocalBounds().contains(tip->getBounds()));
                if (!placement.isEmpty()) {
                    REQUIRE(tip->getBounds() == placement);
                }
                placement = tip->getBounds();
            }
        }
    }
    if (auto path = SystemStats::getEnvironmentVariable("DAW_PITCH_TIP_REVIEW", {}); path.isNotEmpty()) {
        FileOutputStream out { File(path) };
        REQUIRE(out.setPosition(0));
        REQUIRE(out.truncate().wasOk());
        auto region = slider->getBounds().expanded(110, 60).getIntersection(window.getLocalBounds());
        REQUIRE(PNGImageFormat().writeImageToStream(window.createComponentSnapshot(region, true, 2.f), out));
    }
}

TEST_CASE("Piano roll hover shows the scheduled MIDI channel only after a pause", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) { REQUIRE((bool) session.dispatch(command)["ok"]); };
    run(object({ { "type", "addTrack" }, { "trackId", "a" }, { "channel", 4 } }));
    // Keep a live MIDI source without loading a third-party instrument.
    for (bool steps : { true, false }) {
        run(object({ { "type", "setSteps" }, { "trackId", "a" }, { "steps", steps } }));
    }
    Phrase notes;
    notes.notes = { { 60, 94, 0., 1. }, { 64, 94, 0., 1. } };
    notes.notes[1].expression.points = { { 0.f, 0.f }, { 1.f, 2.f } };
    run(object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "part" },
            { "startBeat", 0 }, { "lengthBeats", 8 }, { "notes", events(notes)["notes"] } }));
    Workspace window(session, recent.getFile());
    window.setVisible(true);
    auto& roll = activeRoll(window);
    const auto hover = [&](int pitch) {
        const auto at = roll.pitchRow(pitch).getRelativePoint(.125f, .5f);
        roll.mouseMove(pointer(roll, at));
        REQUIRE(roll.getTooltip().isEmpty());
        MessageManager::getInstance()->runDispatchLoopUntil(330);
        return roll.getTooltip();
    };
    REQUIRE(hover(60) == "MIDI channel 4");
    REQUIRE(roll.keyPressed(KeyPress('B')));
    REQUIRE(hover(65) == "MIDI channel 1\tIndependent voice");
    const auto anchor = window.getLocalPoint(&roll, roll.pitchRow(65).getRelativePoint(.125f, .5f).roundToInt());
    const auto bounds = window.getLookAndFeel().getTooltipBounds(roll.getTooltip(), anchor, window.getLocalBounds());
    REQUIRE(bounds.getCentreX() == anchor.x);
    REQUIRE(bounds.getBottom() < anchor.y);
    roll.mouseExit(pointer(roll, {}));
    REQUIRE(roll.getTooltip().isEmpty());
}

TEST_CASE("Piano roll tips follow the hovered slider and clear the toolbar", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 4. } }))["ok"]);
    Workspace window(session, recent.getFile());
    window.setVisible(true);
    auto& roll = activeRoll(window);
    const auto tipAt = [&](int x) {
        const Point<int> at(x, 17);
        roll.mouseMove(pointer(roll, at.toFloat()));
        REQUIRE(roll.getTooltip() == "Select notes first");
        return window.getLookAndFeel().getTooltipBounds(roll.getTooltip(),
                window.getLocalPoint(&roll, at), window.getLocalBounds());
    };
    const int middle = roll.getWidth() - 212;
    const auto tip = tipAt(middle - 48);
    CHECK(tip == tipAt(middle + 48));
    CHECK(tip.getCentreX() == roll.getX() + middle);
    CHECK(tip.getBottom() <= roll.getY() + 3);
}

TEST_CASE("Zoom tips clear their icons from either approach", "[daw][ui][viewport]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 16. } }))["ok"]);
    Workspace window(session, recent.getFile());
    window.setVisible(true);
    int checked = 0;
    for (auto* child : window.getChildren()) {
        auto* button = dynamic_cast<IconButton*>(child);
        if (!button || !button->isVisible() || !button->getName().startsWith("Zoom")) {
            continue;
        }
        const auto icon = button->getBounds();
        auto tipAt = [&](int y) {
            return window.getLookAndFeel().getTooltipBounds(button->getTooltip(), { icon.getCentreX(), y },
                    window.getLocalBounds());
        };
        const auto tip = tipAt(icon.getY() + 1);
        REQUIRE(tip == tipAt(icon.getBottom() - 2));
        REQUIRE_FALSE(icon.intersects(tip));
        REQUIRE(window.getLocalBounds().contains(tip));
        if (icon.getX() > window.getWidth() / 2) {
            REQUIRE(tip.getRight() <= icon.getX());
            REQUIRE(icon.getY() >= window.getHeight() - 64);
        }
        ++checked;
    }
    REQUIRE(checked == 4);
}

TEST_CASE("Expression uses a fine divider with the same grip as the sequencer", "[daw][ui][divider]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    Phrase phrase;
    phrase.notes = { { 55, 90, .5, 2.5 }, { 62, 76, 1.5, 2. } };
    phrase.notes[0].expression.modulation[128].points = { { 0, -.5f }, { .4f, .7f }, { 1, -.25f } };
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 8. }, { "notes", events(phrase)["notes"] } }))["ok"]);
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1200, 900);
    auto& roll = activeRoll(window);
    roll.setVoiceTargets({ { 128, "Brightness" } });
    REQUIRE(roll.keyPressed(KeyPress('E')));
    const auto revision = session.revision();
    const float y = roll.noteGrid().getBottom();
    const int centre = roll.getBounds().getCentreX();
    const int top = roll.getY() - 8;
    const int bottom = roll.getY() + roundToInt(y);
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_DIVIDERS", {}); path.isNotEmpty()) {
        const auto view = window.getLocalBounds().withTop(top - 64);
        FileOutputStream out(File(path).getChildFile(light ? "mesa.png" : "fold.png"));
        REQUIRE(out.setPosition(0));
        REQUIRE(out.truncate().wasOk());
        REQUIRE(PNGImageFormat().writeImageToStream(window.createComponentSnapshot(view), out));
    }
    const auto handle = [&](int row, float scale) {
        return window.createComponentSnapshot({ centre - 48, row, 96, 8 }, true, scale);
    };
    const Theme palette(light);
    for (int scale : { 1, 2 }) {
        const auto panel = handle(top, scale);
        const auto lane = handle(bottom, scale);
        for (int row = 0; row < lane.getHeight(); ++row) {
            CHECK(panel.getPixelAt(0, row) == palette.divider);
            CHECK(lane.getPixelAt(0, row) == (row < scale ? palette.divider : palette.raisedSurface));
        }
        for (const auto& image : { panel, lane }) {
            const auto background = image.getPixelAt(0, 4 * scale);
            Rectangle<int> grip;
            for (int row = scale; row < image.getHeight(); ++row) {
                for (int x = 0; x < image.getWidth(); ++x) {
                    if (image.getPixelAt(x, row) != background) {
                        grip = grip.getUnion({ x, row, 1, 1 });
                    }
                }
            }
            CHECK(grip == image.getBounds().withSizeKeepingCentre(44 * scale, 2 * scale));
        }
    }
    const auto before = handle(bottom, 1.f);
    const auto grab = pointer(roll, { 150.f, y + 7.f });
    roll.mouseMove(grab);
    REQUIRE(roll.getMouseCursor() == MouseCursor::UpDownResizeCursor);
    REQUIRE_FALSE(samePixels(before, handle(bottom, 1.f)));
    const auto drag = grab.withNewPosition(grab.position.translated(0.f, 40.f));
    roll.mouseDown(grab);
    roll.mouseDrag(drag);
    roll.mouseUp(drag);
    REQUIRE(roll.noteGrid().getBottom() == y + 40.f);
    const auto reset = pointer(roll, drag.position, 0, 2);
    roll.mouseDown(reset);
    roll.mouseUp(reset);
    REQUIRE(roll.noteGrid().getBottom() == y);
    REQUIRE(session.revision() == revision);
}

TEST_CASE("Divider and independent roll lanes return space without editing clips", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "cc" },
            { "startBeat", 0. }, { "lengthBeats", 16. } }));
    run(object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "notes" },
            { "startBeat", 0. }, { "lengthBeats", 16. } }));
    Workspace window(session);
    window.setSize(1392, 872);
    auto editor = [&]() -> auto& { return activeRoll(window); };
    const int revision = session.revision();
    REQUIRE(editor().controlGrid().isEmpty());
    toggleLane(window, "Show modulation and controllers");
    const auto grid = editor().noteGrid();
    REQUIRE(editor().getWidth() == window.getWidth() - 34);
    toggleLane(window, "Show velocity");
    REQUIRE(editor().velocityGrid().isEmpty());
    REQUIRE_FALSE(editor().controlGrid().isEmpty());
    REQUIRE(editor().noteGrid().getHeight() == grid.getHeight() + 52.f);
    toggleLane(window, "Show modulation and controllers");
    REQUIRE(editor().controlGrid().isEmpty());
    REQUIRE(editor().noteGrid().getBottom() == editor().getHeight() - 4);
    auto split = pointer(window, { 1200.f, editor().getY() - 4.f });
    window.mouseMove(split);
    REQUIRE(window.getMouseCursor() == MouseCursor::UpDownResizeCursor);
    const int y = editor().getY();
    auto drag = split.withNewPosition(split.position.translated(0.f, -80.f));
    window.mouseDown(split);
    window.mouseDrag(drag);
    window.mouseUp(drag);
    REQUIRE(editor().getY() == y - 80);
    REQUIRE(session.revision() == revision);
    run(object({ { "type", "selectClip" }, { "clipId", "cc" } }));
    REQUIRE(editor().noteGrid().isEmpty());
    REQUIRE_FALSE(editor().controlGrid().isEmpty());
    run(object({ { "type", "selectClip" }, { "clipId", "notes" } }));
    REQUIRE(editor().controlGrid().isEmpty());
    REQUIRE(editor().velocityGrid().isEmpty());
    toggleLane(window, "Show velocity");
    REQUIRE(editor().velocityGrid().getHeight() == 96.f);
    REQUIRE(editor().controlGrid().isEmpty());
    toggleLane(window, "Show modulation and controllers");
    REQUIRE(editor().noteGrid().getHeight() == grid.getHeight() + 80.f);
    auto reset = pointer(window, drag.position, 0, 2);
    window.mouseDown(reset);
    window.mouseUp(reset);
    REQUIRE(editor().noteGrid() == grid);
    window.setSize(980, 660);
    for (float delta : { 900.f, -900.f }) {
        auto grab = pointer(window, { 500.f, editor().getY() - 4.f });
        auto end = grab.withNewPosition(grab.position.translated(0.f, delta));
        window.mouseDown(grab);
        window.mouseDrag(end);
        window.mouseUp(end);
        REQUIRE(editor().getY() >= 270);
        REQUIRE(editor().getHeight() >= 268);
        REQUIRE(editor().noteGrid().getHeight() > 100.f);
    }
}

TEST_CASE("Mixer width stays bounded and wheel release leaves the first row in view", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    // Truncated names expose the complete channel in a tooltip.
    const auto channel = [](int n) { return "OrchestralStringsWithAnExceptionallyLongName channel " + String(n); };
    for (int i = 0; i < 10; ++i) {
        REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "name", channel(i + 1) } }))["ok"]);
    }
    Workspace window(session);
    window.setSize(980, 660);
    const auto row = pointer(window, { 49.f, 142.f });
    auto top = [&] {
        window.mouseMove(row);
        return window.getTooltip();
    };
    auto wheel = [&](MouseEvent position, float y, bool inertia = false) {
        MouseWheelDetails motion {};
        motion.deltaY = y;
        motion.isInertial = inertia;
        window.mouseWheelMove(position, motion);
    };
    wheel(row, -1.f);
    REQUIRE(top() == channel(2));
    wheel(row, 1.f);
    REQUIRE(top() == channel(1));
    wheel(row, 0.f);
    wheel(row, -0.0001f, true);
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    REQUIRE(top() == channel(1));

    MouseWheelDetails smooth {};
    smooth.isSmooth = true;
    smooth.deltaY = -24.f / 512.f;
    window.mouseWheelMove(row, smooth);
    REQUIRE(top() == channel(1));
    window.mouseWheelMove(row, smooth);
    REQUIRE(top() == channel(2));
    smooth.deltaY = 48.f / 512.f;
    window.mouseWheelMove(row, smooth);
    REQUIRE(top() == channel(1));
    auto button = [&](String name) -> IconButton& {
        for (auto* child : window.getChildren()) {
            if (auto* icon = dynamic_cast<IconButton*>(child); icon && icon->getName() == name) {
                return *icon;
            }
        }
        throw String("Missing button ") + name;
    };
    button("Expand mixer").triggerClick();
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    const int boundary = button("Compact mixer").getRight() + 10;
    REQUIRE(boundary >= window.getWidth() / 2);
    REQUIRE(boundary <= window.getWidth() * 2 / 3);
    const auto mixer = pointer(window, { boundary - 29.f, 158.f });
    for (int i = 0; i < 7; ++i) {
        wheel(mixer, -1.f);
    }
    REQUIRE(top() == channel(8));
    auto drag = mixer.withNewPosition(mixer.position.translated(0, 20));
    window.mouseDown(mixer);
    window.mouseDrag(drag);
    window.mouseUp(drag);
    REQUIRE((double) session.project().getChildWithProperty("name", channel(8))["gain"] < 0.);
    REQUIRE((double) session.project().getChildWithProperty("name", channel(1))["gain"] == 0.);
    window.mouseMove(mixer);
    REQUIRE(window.getMouseCursor() == MouseCursor::UpDownResizeCursor);
}

TEST_CASE("Automation grows on point edits beyond four bars, bounded by its lane", "[daw][ui][viewport]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "s" } }));
    run(object({ { "type", "createAutomationClip" }, { "trackId", "s" }, { "clipId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 16. },
            { "cc", Array<var> { object({ { "beat", 12. }, { "controller", 1 }, { "value", 60 } }) } } }));
    Workspace window(session, recent.getFile());
    window.setSize(1488, 780);
    auto clip = locate(session.project(), "a");
    auto scroll = [&](float delta) {
        auto& roll = activeRoll(window);
        MouseWheelDetails wheel {};
        wheel.deltaX = delta;
        roll.mouseWheelMove(pointer(roll, roll.controlGrid().getCentre()), wheel);
    };
    SECTION("The arrangement edge resizes without scaling point times") {
        const auto down = pointer(window, { 524.f, 246.f });
        window.mouseMove(down);
        REQUIRE(window.getMouseCursor() == MouseCursor::LeftRightResizeCursor);
        window.mouseDown(down);
        auto drag = down.withNewPosition(Point<float>(620.f, 246.f));
        window.mouseDrag(drag);
        window.mouseUp(drag);
        REQUIRE((double) clip["lengthBeats"] == 24.);
        REQUIRE((double) clip["cc"][0]["beat"] == 12.);
        return;
    }
    SECTION("Scrolling is local and adding a point grows through its bar in one edit") {
        const int revision = session.revision();
        scroll(-1.f);
        scroll(-1.f);
        auto& roll = activeRoll(window);
        const auto view = roll.visibleTime();
        REQUIRE(view.getStart() == 16.);
        REQUIRE(session.revision() == revision);
        auto click = pointer(roll, roll.controlGrid().getRelativePoint(0.375f, 0.25f));
        roll.mouseDown(click);
        roll.mouseUp(click);
        MessageManager::getInstance()->runDispatchLoopUntil(30);
        REQUIRE(session.revision() == revision + 1);
        REQUIRE((double) clip["lengthBeats"] == 40.);
        REQUIRE((double) clip["cc"][1]["beat"] == 38.);
        REQUIRE(activeRoll(window).visibleTime() == view);
    }
    SECTION("Dragging an existing point stops before a linked placement") {
        run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" }, { "startBeat", 22. } }));
        run(object({ { "type", "selectClip" }, { "clipId", "a" } }));
        scroll(-1.f);
        auto& roll = activeRoll(window);
        REQUIRE(roll.visibleTime().getEnd() == 11.);
        const auto grid = roll.controlGrid();
        const auto down = pointer(roll, grid.getRelativePoint(0.375f, 67.f / 127.f));
        auto drag = down.withNewPosition(grid.getRelativePoint(0.9375f, 0.25f));
        roll.mouseDown(down);
        roll.mouseDrag(drag);
        roll.mouseUp(drag);
        REQUIRE((double) clip["lengthBeats"] == 22.);
        REQUIRE(clip["cc"].size() == 1);
        REQUIRE((double) clip["cc"][0]["beat"] == 21.);
        REQUIRE((double) locate(session.project(), "b")["lengthBeats"] == 16.);
    }
    run(object({ { "type", "undo" } }));
    REQUIRE((double) clip["lengthBeats"] == 16.);
    REQUIRE(clip["cc"].size() == 1);
    REQUIRE((double) clip["cc"][0]["beat"] == 12.);
}

TEST_CASE("Automation selection and segment bends publish one undoable change", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    auto point = [](double beat, int value) {
        return object({ { "beat", beat }, { "controller", 1 }, { "value", value } });
    };
    run(object({ { "type", "addTrack" }, { "trackId", "s" } }));
    run(object({ { "type", "createAutomationClip" }, { "trackId", "s" }, { "clipId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 4. },
            { "cc", Array<var> { point(1., 20), point(3., 108) } } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    run(object({ { "type", "createClip" }, { "trackId", "s" }, { "clipId", "m" },
            { "startBeat", 0. }, { "lengthBeats", 8. } }));
    auto a = locate(session.project(), "a");
    auto b = locate(session.project(), "b");
    TemporaryFile recent(".txt");
    Workspace window(session, recent.getFile());
    auto editor = [&]() -> Amaranth::PresetMidiEditor& {
        for (auto* child : window.getChildren()) {
            auto* roll = dynamic_cast<Amaranth::PresetMidiEditor*>(child);
            if (roll && roll->isVisible() && roll->isEnabled()) {
                return *roll;
            }
        }
        throw String("Missing piano roll");
    };
    toggleLane(window, "Show modulation and controllers");
    auto drag = [&](float x, float y, float endX, float endY, bool shift) {
        const auto grid = editor().controlGrid();
        auto down = pointer(editor(), grid.getRelativePoint(x, y), shift ? ModifierKeys::shiftModifier : 0);
        const auto move = down.withNewPosition(grid.getRelativePoint(endX, endY));
        const int before = session.revision();
        editor().mouseMove(down);
        editor().mouseDown(down);
        editor().mouseDrag(move);
        REQUIRE(session.revision() == before);
        editor().mouseUp(move);
    };
    SECTION("The cached CC lane keeps its contrast with or without velocity") {
        auto& roll = editor();
        auto peak = [&] {
            const auto grid = roll.controlGrid();
            const auto p = grid.getRelativePoint(0.125f, 107.f / 127.f).roundToInt();
            const auto image = roll.createComponentSnapshot(roll.getLocalBounds());
            return image.getPixelAt(p.x, p.y).getRed();
        };
        const auto withVelocity = peak();
        REQUIRE(withVelocity > 160);
        REQUIRE(peak() == withVelocity);
        roll.setLaneVisibility(false, true);
        REQUIRE(peak() == withVelocity);
    }
    SECTION("Shift-drag highlights the cached handles and Escape restores the lane") {
        auto& roll = editor();
        const auto grid = roll.controlGrid();
        const auto handle = grid.getRelativePoint(0.125f, 107.f / 127.f).roundToInt();
        auto colour = [&] {
            return roll.createComponentSnapshot(roll.getLocalBounds()).getPixelAt(handle.x, handle.y);
        };
        const auto before = colour();
        auto down = pointer(roll, grid.getRelativePoint(0.05f, 0.7f), ModifierKeys::shiftModifier);
        auto move = down.withNewPosition(grid.getRelativePoint(0.2f, 0.95f));
        roll.mouseDown(down);
        roll.mouseDrag(move);
        REQUIRE(colour() != before);
        roll.mouseUp(move);
        REQUIRE(colour() == fold.grid);
        REQUIRE(roll.keyPressed(KeyPress(KeyPress::escapeKey)));
        REQUIRE(colour() == before);
    }
    auto automationFader = [&]() -> AutomationRecorder& {
        run(object({ { "type", "selectClip" }, { "clipId", "a" } }));
        for (auto* child : editor().getChildren()) {
            if (auto* fader = dynamic_cast<AutomationRecorder*>(child)) {
                return *fader;
            }
        }
        throw String("Missing automation fader");
    };
    SECTION("The fader follows fractional cursor positions between MIDI steps") {
        auto& fader = automationFader();
        const auto snap = [&] { return fader.createComponentSnapshot(fader.getLocalBounds(), true, 2.f); };
        session.audio().seek(2., false);
        MessageManager::getInstance()->runDispatchLoopUntil(85);
        const auto atCursor = snap();
        // The ramp moves from 20 to 108 in a second. Both times round to CC 64.
        fader.setPlaybackPosition(1.004);
        REQUIRE_FALSE(samePixels(atCursor, snap()));
        fader.setPlaybackPosition(1.);
        REQUIRE(samePixels(atCursor, snap()));
    }
    SECTION("An armed touch replaces only the played span and detaches the recorded copy in one commit") {
        auto* fader = &automationFader();
        auto& roll = editor();
        const auto down = pointer(*fader, { 24.f, 48.f });
        const auto low = down.withNewPosition(Point<float> { 24.f, (float) fader->getHeight() - 14.f });
        const int before = session.revision();
        session.audio().seek(0.5, true);
        fader->mouseDown(down);
        fader->mouseUp(down);
        REQUIRE(session.revision() == before);
        REQUIRE(window.keyPressed(KeyPress('R')));
        const auto snap = [&] { return roll.createComponentSnapshot(roll.getLocalBounds()); };
        const auto original = snap();
        fader->mouseDown(down);
        const auto touched = fader->createComponentSnapshot(fader->getLocalBounds());
        fader->setPlaybackPosition(1.);
        REQUIRE(samePixels(touched, fader->createComponentSnapshot(fader->getLocalBounds())));
        auto motion = [&](float y, int milliseconds) {
            fader->mouseDrag(MouseEvent(down.source, { 24.f, y }, down.mods, 1.f, 0.f, 0.f, 0.f, 0.f,
                    fader, fader, down.eventTime + RelativeTime::milliseconds(milliseconds),
                    down.position, down.eventTime, 1, true));
        };
        // Two changes of direction before the transport publishes the next block.
        motion(low.position.y, 3);
        motion(down.position.y, 7);
        REQUIRE(fader->preview().size() == 3);
        REQUIRE(std::abs(fader->preview()[1].timeSeconds - 0.253) < 1.e-8);
        REQUIRE(std::abs(fader->preview()[2].timeSeconds - 0.257) < 1.e-8);
        fader->cancel();
        fader->mouseDown(down);
        // Timer ticks between mouse events must not create a staircase.
        session.audio().position = 0.65;
        MessageManager::getInstance()->runDispatchLoopUntil(55);
        REQUIRE(fader->preview().size() == 1);
        session.audio().position = 1.5;
        fader->mouseDrag(low);
        REQUIRE(fader->preview().size() == 2);
        REQUIRE(session.revision() == before);
        const auto during = snap();
        const auto grid = roll.controlGrid();
        const auto pixel = grid.getRelativePoint(0.25f, 0.5f).roundToInt();
        REQUIRE(during.getPixelAt(pixel.x, pixel.y) != original.getPixelAt(pixel.x, pixel.y));
        session.audio().position = 2.;
        fader->mouseUp(low);
        REQUIRE(fader->preview().empty());
        REQUIRE(session.revision() == before + 1);
        REQUIRE_FALSE(a.hasProperty("patternId"));
        REQUIRE(b["cc"].size() == 2);
        const auto result = phrase(a, 120.).controls;
        REQUIRE(AutomationTake::valueAt(result, 0.25) > 115);
        REQUIRE(AutomationTake::valueAt(result, 0.75) < 10);
        REQUIRE(std::abs(AutomationTake::valueAt(result, 0.5) - 63) <= 2);
        REQUIRE(AutomationTake::valueAt(result, 1.5) == 108);
        REQUIRE(AutomationTake::valueAt(phrase(b, 120.).controls, 0.25) == 20);
        run(object({ { "type", "undo" } }));
        REQUIRE(a["cc"].size() == 2);
        REQUIRE((int) a["cc"][0]["value"] == 20);
        REQUIRE((int) b["cc"][0]["value"] == 20);
        fader->mouseDown(down);
        session.audio().position = 2.5;
        fader->mouseDrag(low);
        session.audio().seek(0., true);
        fader->mouseUp(down);
        REQUIRE(fader->preview().empty());
        REQUIRE(AutomationTake::valueAt(phrase(a, 120.).controls, 0.5) == 20);
        REQUIRE(AutomationTake::valueAt(phrase(a, 120.).controls, 1.25) < 10);
        session.audio().seek(1., false);
        fader->mouseDown(down);
        REQUIRE(fader->preview().empty());
        run(object({ { "type", "moveClip" }, { "clipId", "a" }, { "startBeat", 12. } }));
        session.audio().seek(13., true);
        fader->mouseDown(down);
        REQUIRE(fader->preview().size() == 1);
        REQUIRE(fader->preview().front().timeSeconds == 0.5);
        const int moved = session.revision();
        REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
        fader->mouseUp(low);
        REQUIRE(session.revision() == moved);
    }
    SECTION("Automation guides mark sixteenths and controller levels more softly than beats and centre") {
        run(object({ { "type", "selectClip" }, { "clipId", "a" } }));
        const auto grid = editor().controlGrid();
        const auto image = editor().createComponentSnapshot(editor().getLocalBounds());
        auto brightness = [&](float beat, int value) {
            const auto p = grid.getRelativePoint(beat / 4.f, 1.f - value / 127.f).roundToInt();
            return image.getPixelAt(p.x, p.y).getPerceivedBrightness();
        };
        const auto background = brightness(0.125f, 92);
        REQUIRE(background < brightness(0.25f, 92));
        REQUIRE(brightness(0.25f, 92) < brightness(1.f, 92));
        REQUIRE(background < brightness(0.125f, 96));
        REQUIRE(brightness(0.125f, 96) < brightness(0.125f, 64));
    }
    SECTION("A provisional point can cross linked clips and be removed by Backspace") {
        auto& roll = editor();
        const auto editCount = [&] {
            return session.dispatch(object({ { "type", "inspectEditHistory" } }))["data"]["entries"].size();
        };
        const int before = editCount();
        auto snapshot = [&] { return roll.createComponentSnapshot(roll.getLocalBounds()); };
        const auto check = [&] {
            const auto partial = snapshot();
            roll.resized();
            REQUIRE(samePixels(partial, snapshot()));
        };
        const auto original = snapshot();
        const auto grid = roll.controlGrid();
        const auto down = pointer(roll, grid.getRelativePoint(0.25f, 0.1f));
        const auto move = down.withNewPosition(grid.getRelativePoint(0.75f, 0.85f));
        roll.mouseDown(down);
        REQUIRE_FALSE(samePixels(original, snapshot()));
        check();
        roll.mouseDrag(down.withNewPosition(grid.getRelativePoint(0.45f, 0.5f)));
        roll.mouseDrag(move);
        check();
        REQUIRE(a["cc"].size() == 2);
        REQUIRE(editCount() == before);
        roll.mouseUp(move);
        REQUIRE(editCount() == before + 1);
        REQUIRE(a["cc"].size() == 3);
        REQUIRE(b["cc"].size() == 3);
        check();
        REQUIRE(roll.keyPressed(KeyPress(KeyPress::upKey)));
        check();
        REQUIRE(roll.keyPressed(KeyPress(KeyPress::backspaceKey)));
        REQUIRE(a["cc"].size() == 2);
        REQUIRE(b["cc"].size() == 2);
        REQUIRE(samePixels(original, snapshot()));
        run(object({ { "type", "undo" } }));
        REQUIRE(a["cc"].size() == 3);
        check();
    }
    SECTION("A stale box selection cannot erase a replacement lane before the next UI update") {
        drag(0.05f, 0.05f, 0.45f, 0.95f, true);
        REQUIRE(editor().controlSelection().size() == 2);
        const auto replaced = session.dispatch(object({ { "type", "setCCLane" }, { "clipId", "a" },
                { "cc", Array<var> { point(1., 88) } }, { "keepSelection", true } }));
        REQUIRE((bool) replaced["ok"]);
        const int revision = session.revision();
        REQUIRE(editor().keyPressed(KeyPress(KeyPress::deleteKey)));
        REQUIRE(session.revision() == revision);
        REQUIRE(a["cc"].size() == 1);
        REQUIRE((int) a["cc"][0]["value"] == 88);
        REQUIRE(editor().controlSelection().empty());
    }
    SECTION("Box deletion combines linked selections and preserves unsorted survivors") {
        const Array<var> source { point(3., 20), point(2.75, 112), point(1.5, 24),
                point(2., 116), point(1.75, 28), point(1., 106) };
        run(object({ { "type", "setCCLane" }, { "clipId", "a" }, { "cc", source }, { "keepSelection", true } }));
        // The box catches index 0 in the first placement and 2 and 4 in the second.
        drag(0.30f, 0.70f, 0.76f, 0.95f, true);
        REQUIRE(editor().controlSelection().size() == 3);
        REQUIRE(editor().keyPressed(KeyPress(KeyPress::deleteKey)));
        for (auto clip : { a, b }) {
            REQUIRE(clip["cc"].size() == 3);
            REQUIRE((int) clip["cc"][0]["value"] == 112);
            REQUIRE((int) clip["cc"][1]["value"] == 116);
            REQUIRE((int) clip["cc"][2]["value"] == 106);
        }
        run(object({ { "type", "undo" } }));
        REQUIRE(a["cc"].size() == 6);
        REQUIRE(b["cc"].size() == 6);
    }
    SECTION("Shift boxes start on points or empty space and delete linked source indices once") {
        const int revision = session.revision();
        drag(0.25f, 0.5f, 0.25f, 0.5f, true);
        REQUIRE(session.revision() == revision);
        drag(0.125f, 107.f / 127.f, 0.92f, 0.05f, true);
        REQUIRE(session.revision() == revision);
        REQUIRE(editor().keyPressed(KeyPress(KeyPress::backspaceKey)));
        REQUIRE(session.revision() == revision + 1);
        REQUIRE(a["cc"].size() == 0);
        REQUIRE(b["cc"].size() == 0);
        REQUIRE(session.selection() == "m");
        run(object({ { "type", "undo" } }));
        REQUIRE(a["cc"].size() == 2);
        REQUIRE(b["cc"].size() == 2);
        run(object({ { "type", "selectClip" }, { "clipId", "a" } }));
        drag(0.95f, 0.02f, 0.55f, 0.9f, true);
        REQUIRE(editor().keyPressed(KeyPress(KeyPress::deleteKey)));
        REQUIRE(a["cc"].size() == 1);
        REQUIRE((int) a["cc"][0]["value"] == 20);
    }
    SECTION("Reflected drags mirror the grip and scheduled levels across the neutral line") {
        auto start = point(1., 20);
        start.getDynamicObject()->setProperty("bend", writeBend({ { 1., 0.5 }, 0.12 }));
        run(object({ { "type", "setCCLane" }, { "clipId", "a" },
                { "cc", Array<var> { start, point(3., 108) } }, { "keepSelection", true } }));
        const auto first = phrase(a, 120.).controls;
        const auto mark = first.front().bend.grip();
        const float x = (float) (0.125 + mark.x * 0.25);
        const float y = (float) ((107. - mark.y * 88.) / 127.);
        drag(x, y, x - 0.125f, y - 44.f / 127.f, false);
        REQUIRE(a["cc"].size() == 2);
        const auto second = phrase(a, 120.).controls;
        const auto reflected = second.front().bend.grip();
        REQUIRE(std::abs(reflected.x - mark.y) < 1.e-5);
        REQUIRE(std::abs(reflected.y - mark.x) < 1.e-5);
        for (int i = 0; i <= 64; ++i) {
            const auto p = first.front().bend.at(i / 64.);
            const int level = AutomationTake::valueAt(first, 0.5 + p.x);
            const int mirror = AutomationTake::valueAt(second, 0.5 + p.y);
            REQUIRE(std::abs(level - (20. + 88. * p.y)) <= 0.501);
            REQUIRE(std::abs(mirror - (20. + 88. * p.x)) <= 0.501);
        }
    }
    SECTION("Grip and off-centre drags are relative and return exactly to their starting shape") {
        const int revision = session.revision();
        drag(0.25f, 0.5f, 0.3125f, 0.5f, false);
        REQUIRE(session.revision() == revision + 1);
        REQUIRE(a["cc"].size() == 2);
        const auto points = phrase(b, 120.).controls;
        const auto& bend = points.front().bend;
        REQUIRE(std::abs(bend.elbow.x - 0.75) < 0.001);
        REQUIRE(bend.elbow.y == 0.5);
        REQUIRE(bend.sharpness == 0.12);
        REQUIRE(AutomationTake::valueAt(points, 0.5) == 20);
        REQUIRE(AutomationTake::valueAt(points, 1.) < 60);
        REQUIRE(AutomationTake::valueAt(points, 1.5) == 108);

        auto& roll = editor();
        const auto grid = roll.controlGrid();
        const auto at = [&](double x) {
            return grid.getRelativePoint((float) (0.125 + x * 0.25), (float) ((107. - 88. * bend.value(x)) / 127.));
        };
        const auto down = pointer(roll, at(0.25));
        const auto move = down.withNewPosition(down.position.translated(-grid.getWidth() / 8.f, -grid.getHeight() / 8.f));
        roll.mouseDown(down);
        roll.mouseDrag(move);
        roll.mouseDrag(down);
        roll.mouseUp(down);
        REQUIRE(session.revision() == revision + 1);
        roll.mouseDown(down);
        roll.mouseDrag(move);
        roll.mouseUp(move);
        REQUIRE(session.revision() == revision + 2);
        const auto changed = phrase(a, 120.).controls.front().bend;
        REQUIRE(std::abs(changed.elbow.x - 0.25) < 0.001);
        REQUIRE(std::abs(changed.elbow.y - (0.5 + 127. / 704.)) < 0.001);
        run(object({ { "type", "undo" } }));
        REQUIRE(phrase(a, 120.).controls.front().bend == bend);
    }
    SECTION("Hover, wheel during drag, schedule, save, reopen and undo") {
        auto& roll = editor();
        const auto grid = roll.controlGrid();
        const auto down = pointer(roll, grid.getRelativePoint(0.25f, 0.5f));
        roll.mouseMove(down);
        REQUIRE(roll.getMouseCursor() == MouseCursor::DraggingHandCursor);
        const int revision = session.revision();
        const auto move = down.withNewPosition(grid.getRelativePoint(0.25f, 0.25f));
        roll.mouseDown(down);
        roll.mouseDrag(move);
        MouseWheelDetails wheel {};
        wheel.deltaY = 0.25f;
        roll.mouseWheelMove(move, wheel);
        roll.mouseDrag(move);
        REQUIRE(session.revision() == revision);
        roll.mouseUp(move);
        REQUIRE(session.revision() == revision + 1);
        const auto bend = phrase(a, 120.).controls.front().bend;
        REQUIRE(bend.elbow.y > 0.85);
        REQUIRE(bend.sharpness == 0.22);
        REQUIRE(phrase(b, 120.).controls.front().bend == bend);
        TemporaryFile archive(".amr");
        REQUIRE(saveProject(session.project(), archive.getFile(), "m").wasOk());
        Tree saved;
        REQUIRE(readProject(archive.getFile(), saved).wasOk());
        auto sequence = phrase(locate(saved, "a"), 120.);
        String error;
        auto expanded = Amaranth::PatternPlaybackSchedule::expand(sequence, error);
        REQUIRE(expanded.has_value());
        int midpoint = -1;
        for (auto& event : *expanded) {
            if (event.timeSeconds <= 1.) {
                midpoint = event.message.getControllerValue();
            }
        }
        REQUIRE(midpoint == roundToInt(20. + 88. * bend.at(0.5).y));
        REQUIRE(midpoint > 80);
        run(object({ { "type", "undo" } }));
        REQUIRE(phrase(a, 120.).controls.front().bend.straight());
        REQUIRE(phrase(b, 120.).controls.front().bend.straight());
    }
    SECTION("Wheel on a grip adjusts sharpness without inserting points or stealing adjacent scrolling") {
        auto& roll = editor();
        const auto grid = roll.controlGrid();
        const auto grip = pointer(roll, grid.getRelativePoint(0.25f, 63.f / 127.f));
        const int revision = session.revision();
        MouseWheelDetails wheel {};
        wheel.deltaY = -0.1f;
        roll.mouseWheelMove(grip.withNewPosition(grid.getRelativePoint(0.1f, 0.5f)), wheel);
        REQUIRE(session.revision() == revision);
        roll.mouseWheelMove(grip, wheel);
        REQUIRE(session.revision() == revision + 1);
        REQUIRE(a["cc"].size() == 2);
        REQUIRE(std::abs(phrase(a, 120.).controls.front().bend.sharpness - 0.08) < 1.e-6);
    }
    SECTION("A visible slice bends the segment whose endpoints are both outside") {
        run(object({ { "type", "createClip" }, { "trackId", "s" }, { "clipId", "tail" },
                { "startBeat", 10. }, { "lengthBeats", 1. } }));
        run(object({ { "type", "moveClip" }, { "clipId", "a" }, { "startBeat", 8.5 } }));
        run(object({ { "type", "selectClip" }, { "clipId", "tail" } }));
        drag(0.5f, 0.5f, 0.5f, 0.8f, false);
        REQUIRE(phrase(a, 120.).controls.front().bend.elbow.y < 0.5);
        REQUIRE(a["cc"].size() == 2);
    }
}

TEST_CASE("XY recording crosses automation clips and gaps in one local, undoable take", "[daw][ui][xy]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        const auto response = session.dispatch(command);
        INFO(response["message"].toString().toStdString());
        REQUIRE((bool) response["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(20);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "t" }, { "name", "Lead" } }));
    auto track = find(session.project(), "t");
    Workspace window(session);
    auto open = [&]() -> XYRecorder& {
        REQUIRE(window.keyPressed(KeyPress('X')));
        MessageManager::getInstance()->runDispatchLoopUntil(100);
        for (auto* child : window.getChildren()) {
            if (auto* pad = dynamic_cast<XYRecorder*>(child); pad && pad->isVisible()) {
                return *pad;
            }
        }
        throw String("XY pad did not open");
    };
    auto clipAt = [&](int cc, double start) {
        for (auto item : track) {
            if (laneOf(item) == cc && (double) item["startBeat"] == start) {
                return item;
            }
        }
        return Tree();
    };
    SECTION("Empty track, escape, seek, and a fresh pass") {
        auto& pad = open();
        const auto down = pointer(pad, { 100.f, 100.f });
        const int before = session.revision();
        REQUIRE(window.keyPressed(KeyPress('R')));
        pad.mouseDown(down);
        REQUIRE_FALSE(pad.touching());
        session.audio().seek(5., true);
        pad.mouseDown(down);
        REQUIRE(pad.touching());
        REQUIRE(window.keyPressed(KeyPress(KeyPress::escapeKey)));
        pad.mouseUp(down);
        REQUIRE(session.revision() == before);
        pad.mouseDown(down);
        session.audio().position = 6.;
        pad.mouseDrag(down.withNewPosition(Point<float>(212.f, 220.f)));
        session.audio().seek(0., true);
        pad.mouseUp(down);
        REQUIRE(session.revision() == before + 1);
        REQUIRE(track.getNumChildren() == 2);
        REQUIRE(clipAt(1, 4.)["cc"].size() == 2);
        REQUIRE(clipAt(11, 4.)["cc"].size() == 2);
        REQUIRE((double) clipAt(11, 4.)["lengthBeats"] == 4.);
        REQUIRE(session.selection().isEmpty());
        run(object({ { "type", "undo" } }));
        REQUIRE(track.getNumChildren() == 0);
        run(object({ { "type", "redo" } }));
        REQUIRE(track.getNumChildren() == 2);
    }
    SECTION("Mapped X splits at a trim, a gap and a linked copy while Y spans the take") {
        auto point = [](double beat, int value) {
            return object({ { "controller", 74 }, { "value", value }, { "beat", beat } });
        };
        run(object({ { "type", "createAutomationClip" }, { "trackId", "t" }, { "clipId", "a" },
                { "controller", 74 }, { "startBeat", 0. }, { "lengthBeats", 4. }, { "offset", 1. },
                { "cc", Array<var> { point(0., 11), point(2., 25), point(6., 110) } } }));
        run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" }, { "startBeat", 6. } }));
        run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "c" }, { "startBeat", 12. } }));
        run(object({ { "type", "selectClip" }, { "clipId", "a" } }));
        auto& pad = open();
        const auto down = pointer(pad, { 25.f, 58.f });
        const auto high = down.withNewPosition(Point<float>(440.f, 480.f));
        const int before = session.revision();
        REQUIRE(window.keyPressed(KeyPress('R')));
        session.audio().seek(2., true);
        pad.mouseDown(down);
        session.audio().position = 5.;
        pad.mouseDrag(down.withNewPosition(Point<float>(200.f, 240.f)));
        REQUIRE(session.revision() == before);
        session.audio().position = 8.;
        pad.mouseUp(high);
        REQUIRE(session.revision() == before + 1);
        REQUIRE(session.selection() == "a");
        REQUIRE(track.getNumChildren() == 5);
        const auto a = clipAt(74, 0.);
        const auto gap = clipAt(74, 4.);
        const auto b = clipAt(74, 6.);
        REQUIRE_FALSE(a.hasProperty("patternId"));
        REQUIRE_FALSE(b.hasProperty("patternId"));
        REQUIRE((double) gap["lengthBeats"] == 2.);
        REQUIRE((double) clipAt(11, 0.)["lengthBeats"] == 8.);
        REQUIRE((int) a["cc"][0]["value"] == 11);
        REQUIRE((int) b["cc"][b["cc"].size() - 1]["value"] == 110);
        REQUIRE(clipAt(74, 12.)["cc"].size() == 3);
        AutomationLane x;
        AutomationLane y;
        x.bind(track, 74);
        y.bind(track, 11);
        REQUIRE(x.valueAt(1.) < 10);
        REQUIRE(x.valueAt(4.) == 127);
        REQUIRE(y.valueAt(1.) > 110);
        REQUIRE(y.valueAt(4.) == 0);
        REQUIRE(std::abs(x.valueAt(2.) - x.valueAt(1.99999)) <= 1);
        REQUIRE(std::abs(x.valueAt(3.) - x.valueAt(2.99999)) <= 1);
        run(object({ { "type", "undo" } }));
        REQUIRE(track.getNumChildren() == 3);
        REQUIRE(a.hasProperty("patternId"));
        REQUIRE(a["patternId"] == b["patternId"]);
        REQUIRE(a["cc"].size() == 3);
    }
}

TEST_CASE("Every DAW action icon has an accessible title and legible native size", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    constexpr int count = (int) Icon::Count;
    Image strip(Image::ARGB, count * 30, 56, true);
    Graphics g(strip);
    g.fillAll(fold.surface);
    for (int i = 0; i < count; ++i) {
        IconButton button((Icon) i);
        button.setColour(TextButton::textColourOffId, fold.text);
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

TEST_CASE("Tempo edits keep the numeric selection separate from BPM", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    theme.getFile().replaceWithText("Mesa");
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.addToDesktop(ComponentPeer::windowIsTemporary);
    window.setTopLeftPosition(-2000, -2000);
    window.setVisible(true);
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    window.grabKeyboardFocus();
    TextEditor* editor = nullptr;
    for (auto* child : window.getChildren()) {
        if (child->getName() == "Tempo") {
            editor = dynamic_cast<TextEditor*>(child);
        }
    }
    REQUIRE(editor);
    const auto digits = [&] { return editor->getTextBounds({ 0, 3 }).getBounds(); };
    const auto resting = digits();
    REQUIRE_FALSE(resting.isEmpty());
    editor->grabKeyboardFocus();
    REQUIRE(editor->getHighlightedText() == "120");
    REQUIRE(digits() == resting);
    editor->insertTextAtCaret("135.5 BPM");
    REQUIRE(editor->getText() == "135.5");
    REQUIRE(editor->keyPressed(KeyPress(KeyPress::returnKey)));
    MessageManager::getInstance()->runDispatchLoopUntil(120);
    REQUIRE((double) session.project()["tempo"] == 135.5);
    editor->grabKeyboardFocus();
    editor->setText("90");
    editor->keyPressed(KeyPress(KeyPress::escapeKey));
    MessageManager::getInstance()->runDispatchLoopUntil(120);
    REQUIRE(editor->getText() == "135.5");
    REQUIRE((double) session.project()["tempo"] == 135.5);
}

static void pressTrackMenu(Workspace& window, const String& action,
        AccessibilityActionType type = AccessibilityActionType::press) {
    auto event = pointer(window, { 28.f, 148.f }, ModifierKeys::rightButtonModifier);
    window.mouseDown(event);
    window.mouseUp(event);
    auto* menu = Component::getCurrentlyModalComponent();
    REQUIRE(menu);
    for (auto* child : menu->getChildren()) {
        if (auto* item = child->getAccessibilityHandler(); item && item->getTitle() == action) {
            REQUIRE(item->getActions().invoke(type));
            if (type == AccessibilityActionType::press) {
                MessageManager::getInstance()->runDispatchLoopUntil(100);
            }
            return;
        }
    }
    FAIL("Missing track menu item " << action.toStdString());
}

static void snapshotPicker(Component& popup, String name, bool light) {
    REQUIRE(popup.getWidth() < 300);
    if (auto path = SystemStats::getEnvironmentVariable("STRATA_PICKER", {}); path.isNotEmpty()) {
        const auto image = popup.createComponentSnapshot(popup.getLocalBounds(), true, 2.f);
        MemoryOutputStream stream;
        REQUIRE(PNGImageFormat().writeImageToStream(image, stream));
        REQUIRE(File(path + name + (light ? "-mesa.png" : "-fold.png")).replaceWithData(
                stream.getData(), stream.getDataSize()));
    }
}

TEST_CASE("Expression menus share the workspace menu style", "[daw][ui][picker][expression]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    Phrase phrase;
    phrase.notes = { { 55, 90, 0., 1. }, { 64, 80, .5, 1. } };
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
            { "startBeat", 0. }, { "lengthBeats", 8. }, { "notes", events(phrase)["notes"] } }))["ok"]);
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setSize(1392, 940);
    auto& roll = activeRoll(window);
    REQUIRE(roll.keyPressed(KeyPress('E')));
    REQUIRE(roll.keyPressed(KeyPress('A', ModifierKeys::commandModifier, 0)));
    const auto check = [&](float x, String name) {
        const auto click = pointer(roll, { x, roll.noteGrid().getBottom() + 18.f });
        roll.mouseDown(click);
        roll.mouseUp(click);
        auto* popup = Component::getCurrentlyModalComponent();
        REQUIRE(popup);
        CHECK(&popup->getLookAndFeel() == &window.getLookAndFeel());
        snapshotPicker(*popup, "expression-" + name, light);
        PopupMenu::dismissAllActiveMenus();
        MessageManager::getInstance()->runDispatchLoopUntil(60);
    };
    check(35.f, "voice");
    check(94.f, "targets");
    check(roll.getWidth() - 150.f, "edit");
    check(roll.getWidth() - 45.f, "visibility");
}

TEST_CASE("Track colour swatches keep their fill on hover and apply the displayed colour", "[daw][ui][picker]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    window.setVisible(true);
    pressTrackMenu(window, "Colour", AccessibilityActionType::showMenu);
    auto* menu = Component::getCurrentlyModalComponent();
    REQUIRE(menu);
    const Theme palette(light);
    for (auto* row : menu->getChildren()) {
        auto* item = row->getAccessibilityHandler();
        if (item && item->getTitle() == "Blue") {
            REQUIRE(item->getActions().invoke(AccessibilityActionType::focus));
            snapshotPicker(*menu, "track-colours", light);
            const auto image = row->createComponentSnapshot(row->getLocalBounds());
            const auto centre = image.getBounds().getCentre();
            for (int dx : { -9, 9 }) {
                for (int dy : { -9, 9 }) {
                    REQUIRE(image.getPixelAt(centre.x + dx, centre.y + dy) == palette.periwinkle);
                }
            }
            REQUIRE(item->getActions().invoke(AccessibilityActionType::press));
            MessageManager::getInstance()->runDispatchLoopUntil(60);
            REQUIRE(find(session.project(), "a")["colour"].toString() == palette.periwinkle.toString());
            return;
        }
    }
    FAIL("Missing blue swatch");
}

TEST_CASE("Inlay is available before a scan and remains a single instrument choice", "[daw][ui][picker]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile root;
    const auto build = root.getFile().getChildFile("build");
    const auto app = build.getChildFile("standalone-release/daw/AmaranthDaw_artefacts/Release/Strata.app");
    const auto bundle = build.getChildFile("plugin-release/inlay/Inlay.vst3");
    REQUIRE(inlayBundle(app, {}) == File());
    REQUIRE(bundle.createDirectory().wasOk());
    REQUIRE(inlayBundle(app, {}) == bundle);
    REQUIRE(inlayBundle(File("/Applications/Strata.app"), FileSearchPath(bundle.getParentDirectory().getFullPathName())) == bundle);

    String selection;
    const auto choose = [&](String value) { selection = value; };
    PopupMenu instruments, effects;
    addPluginChoices(instruments, {}, true, choose, bundle);
    addPluginChoices(effects, {}, false, choose, bundle);
    REQUIRE(effects.getNumItems() == 0);
    REQUIRE(instruments.getNumItems() == 1);
    PopupMenu::MenuItemIterator first(instruments);
    REQUIRE(first.next());
    REQUIRE(first.getItem().text == "Inlay");
    first.getItem().action();
    REQUIRE(selection == bundle.getFullPathName());

    PluginDescription scanned;
    scanned.name = "Inlay";
    scanned.isInstrument = true;
    scanned.pluginFormatName = "VST3";
    scanned.fileOrIdentifier = selection;
    PopupMenu registered;
    addPluginChoices(registered, { { scanned, {} } }, true, choose, bundle);
    REQUIRE(registered.getNumItems() == 1);
    PopupMenu::MenuItemIterator next(registered);
    REQUIRE(next.next());
    next.getItem().action();
    REQUIRE(selection == scanned.createIdentifierString());
}

TEST_CASE("Plugin menus keep formats separate and load the selected copy", "[daw][ui][picker]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    const bool light = GENERATE(false, true);
    REQUIRE(theme.getFile().replaceWithText(light ? "Mesa" : "Fold"));
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    std::vector<CatalogEntry> plugins;
    auto add = [&](String name, String format, String path, bool instrument) {
        PluginDescription type;
        type.name = name;
        type.pluginFormatName = format;
        type.fileOrIdentifier = path;
        type.isInstrument = instrument;
        plugins.push_back({ type, {} });
    };
    add("FL Studio", "AudioUnit", "au:fl", true);
    add("Cycle", "VST3", "/work/victoria/build/plugin-debug/cycle/Cycle.vst3", true);
    add("DLSMusicDevice", "AudioUnit", "au:dls", true);
    add("Cycle", "VST3", "/work/abu-dhabi/build/plugin-release/cycle/Cycle.vst3", true);
    add("Cycle", "VST3", "/Users/test/Library/Audio/Plug-Ins/VST3/Amaranth/Cycle.vst3", true);
    add("Delay", "VST3", "/fx/Delay.vst3", false);
    add("Equalizer", "VST3", "/fx/Equalizer.vst3", false);
    add("AUMatrixReverb", "AudioUnit", "au:reverb", false);
    add("AUDelay", "AudioUnit", "au:delay", false);

    String selected;
    auto choose = [&](String id) { selected = id; };
    PopupMenu instruments, effects;
    addPluginChoices(instruments, plugins, true, choose);
    addPluginChoices(effects, plugins, false, choose);
    REQUIRE(instruments.getNumItems() == 3);
    REQUIRE(effects.getNumItems() == 4);
    PopupMenu::MenuItemIterator rows(instruments);
    REQUIRE(rows.next());
    REQUIRE(rows.getItem().text == "FL Studio");
    REQUIRE(rows.getItem().shortcutKeyDescription == "AudioUnit");
    rows.getItem().action();
    REQUIRE(selected == plugins[0].type.createIdentifierString());
    REQUIRE(rows.next());
    REQUIRE(rows.getItem().text == "Cycle");
    REQUIRE(rows.getItem().shortcutKeyDescription == "VST3");
    auto* copies = rows.getItem().subMenu.get();
    REQUIRE(copies);
    REQUIRE(copies->getNumItems() == 3);
    PopupMenu::MenuItemIterator choices(*copies);
    for (int index : { 1, 3, 4 }) {
        REQUIRE(choices.next());
        auto& item = choices.getItem();
        REQUIRE_FALSE(item.text.contains("/"));
        REQUIRE_FALSE(item.shortcutKeyDescription.contains("/"));
        if (index == 3) {
            REQUIRE(item.text == "abu-dhabi");
            REQUIRE(item.shortcutKeyDescription == "Release");
        }
        item.action();
        REQUIRE(selected == plugins[index].type.createIdentifierString());
    }

    for (auto* menu : { &effects, &instruments }) {
        menu->setLookAndFeel(&window.getLookAndFeel());
        menu->addSeparator();
        menu->addItem("Scan VST3...", [] {});
        menu->showMenuAsync(PopupMenu::Options().withTargetComponent(&window));
        auto* popup = Component::getCurrentlyModalComponent();
        REQUIRE(popup);
        if (menu == &instruments) {
            for (auto* child : popup->getChildren()) {
                auto* item = child->getAccessibilityHandler();
                if (item && item->getTitle() == "Cycle") {
                    REQUIRE(item->getActions().invoke(AccessibilityActionType::focus));
                    REQUIRE(item->getActions().invoke(AccessibilityActionType::showMenu));
                    break;
                }
            }
            auto* submenu = Component::getCurrentlyModalComponent();
            REQUIRE(submenu);
            REQUIRE(submenu != popup);
            snapshotPicker(*popup, "instruments", light);
            snapshotPicker(*submenu, "copies", light);
            for (auto* child : submenu->getChildren()) {
                auto* item = child->getAccessibilityHandler();
                if (item && item->getTitle() == "abu-dhabi") {
                    REQUIRE(item->getActions().invoke(AccessibilityActionType::press));
                    break;
                }
            }
        } else {
            snapshotPicker(*popup, "effects", light);
            PopupMenu::dismissAllActiveMenus();
        }
        MessageManager::getInstance()->runDispatchLoopUntil(60);
    }
    REQUIRE(selected == plugins[3].type.createIdentifierString());
}

TEST_CASE("Copies in matching folders retain a distinct location beside the published build", "[daw][ui][picker]") {
    PluginDescription type;
    type.name = "Delay";
    type.pluginFormatName = "VST3";
    type.version = "1.0";
    std::vector<CatalogEntry> entries;
    for (auto path : { "/installed/Delay.vst3", "/first/fx/Delay.vst3", "/second/fx/Delay.vst3" }) {
        type.fileOrIdentifier = path;
        entries.push_back({ type, {} });
    }
    entries.front().build = object({ { "published", true }, { "configuration", "Release" },
            { "release", "1.0" }, { "build", 12 } });
    PopupMenu menu;
    addPluginChoices(menu, entries, false, [](String) {});
    PopupMenu::MenuItemIterator rows(menu);
    REQUIRE(rows.next());
    REQUIRE(rows.getItem().subMenu);
    PopupMenu::MenuItemIterator copies(*rows.getItem().subMenu);
    REQUIRE(copies.next());
    REQUIRE(copies.getItem().text == "Published");
    REQUIRE(copies.getItem().shortcutKeyDescription == "Release 1.0.12");
    REQUIRE(copies.next());
    REQUIRE(copies.getItem().text == "first");
    REQUIRE(copies.next());
    REQUIRE(copies.getItem().text == "second");
}

TEST_CASE("Relink instrument shows the current VST3 and only compatible paths", "[daw][ui][relink]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt"), missing(".vst3"), installed(".vst3"), unrelated(".vst3");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "lead" } }))["ok"]);
    auto track = find(session.project(), "lead");
    PluginDescription synth;
    synth.pluginFormatName = "VST3";
    synth.name = "Lead";
    synth.uniqueId = 42;
    synth.isInstrument = true;
    synth.fileOrIdentifier = missing.getFile().getFullPathName();
    track.appendChild(Tree("instrument", { { "id", "slot" }, { "plugin", synth.createIdentifierString() },
            { "description", synth.createXml()->toString() } }), nullptr);
    REQUIRE(installed.getFile().create().wasOk());
    synth.fileOrIdentifier = installed.getFile().getFullPathName();
    catalog.plugins.addType(synth);
    REQUIRE(unrelated.getFile().create().wasOk());
    synth.fileOrIdentifier = unrelated.getFile().getFullPathName();
    synth.uniqueId = 43;
    catalog.plugins.addType(synth);

    Workspace window(session, recent.getFile());
    window.setVisible(true);
    pressTrackMenu(window, "Relink instrument", AccessibilityActionType::showMenu);
    auto* menu = Component::getCurrentlyModalComponent();
    REQUIRE(menu);
    StringArray choices;
    for (auto* child : menu->getChildren()) {
        if (auto* item = child->getAccessibilityHandler()) {
            choices.add(item->getTitle());
        }
    }
    PopupMenu::dismissAllActiveMenus();
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    REQUIRE(choices.contains(missing.getFile().getFullPathName()));
    REQUIRE(choices.contains(installed.getFile().getFullPathName()));
    REQUIRE_FALSE(choices.contains(unrelated.getFile().getFullPathName()));
    REQUIRE(choices.contains("Scan VST3..."));
}

TEST_CASE("Delete Track removes the last channel through its header and undo brings it back", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    Workspace window(session, recent.getFile());
    window.setVisible(true);
    pressTrackMenu(window, "Delete Track");
    REQUIRE(session.project().getNumChildren() == 1);
    REQUIRE(find(session.project(), "master").isValid());
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    REQUIRE(find(session.project(), "a").isValid());
}

TEST_CASE("Rename a track from its header menu", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "name", "Bass" }, { "trackId", "a" } }));
    Workspace window(session, recent.getFile());
    window.setVisible(true);
    pressTrackMenu(window, "Rename...");
    auto* dialog = dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent());
    REQUIRE(dialog);
    auto* field = dialog->getTextEditor("name");
    REQUIRE(field);
    REQUIRE(field->getHighlightedText() == "Bass");
    REQUIRE(field->getRight() == dialog->getButton("Cancel")->getRight());
    REQUIRE(field->getX() == dialog->getHeight() - dialog->getButton("Cancel")->getBottom());
    if (auto path = SystemStats::getEnvironmentVariable("DAW_RENAME_REVIEW", {}); path.isNotEmpty()) {
        FileOutputStream out { File(path) };
        REQUIRE(out.setPosition(0));
        REQUIRE(out.truncate().wasOk());
        REQUIRE(PNGImageFormat().writeImageToStream(dialog->createComponentSnapshot(dialog->getLocalBounds(), true, 2.f), out));
    }
    field->setText("Low Bass");
    dialog->triggerButtonClick("Rename");
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    REQUIRE(find(session.project(), "a")["name"].toString() == "Low Bass");
}

TEST_CASE("Discard uses an icon-free prompt and only confirms the reviewed revision", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "renameProject" }, { "name", "Low Orbit" } }));
    TemporaryFile theme(".theme");
    const bool mesa = GENERATE(false, true);
    theme.getFile().replaceWithText(mesa ? "Mesa" : "Fold");
    const Theme palette(mesa);
    Workspace window(session, theme.getFile().withFileExtension("txt"));
    bool proceeded = false;
    auto open = [&] {
        window.confirmDiscard([&] { proceeded = true; });
        MessageManager::getInstance()->runDispatchLoopUntil(30);
        auto* alert = dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent());
        REQUIRE(alert != nullptr);
        REQUIRE(alert->getAlertType() == MessageBoxIconType::NoIcon);
        REQUIRE(alert->getButton("Cancel"));
        REQUIRE(alert->getButton("Discard"));
        REQUIRE(alert->getButton("Save"));
        REQUIRE(alert->getNumButtons() == 3);
        REQUIRE(alert->getButton("Save")->getHeight() == 28);
        REQUIRE(alert->findColour(AlertWindow::backgroundColourId) == palette.surface);
        REQUIRE(alert->findColour(AlertWindow::textColourId) == palette.text);
        REQUIRE(alert->getButton("Cancel")->findColour(TextButton::textColourOffId) == palette.text);
        return alert;
    };
    auto* first = open();
    if (auto path = SystemStats::getEnvironmentVariable("DAW_DIALOG_REVIEW", {}); path.isNotEmpty()) {
        const File target(path);
        const auto file = mesa ? target.getSiblingFile(target.getFileNameWithoutExtension() + "-mesa.png") : target;
        FileOutputStream out(file);
        REQUIRE(out.setPosition(0));
        REQUIRE(out.truncate().wasOk());
        auto image = first->createComponentSnapshot(first->getLocalBounds(), true, 2.f);
        REQUIRE(PNGImageFormat().writeImageToStream(image, out));
    }
    static_cast<Component*>(first)->keyPressed(KeyPress(KeyPress::escapeKey));
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    REQUIRE_FALSE(proceeded);
    auto* second = open();
    session.dispatch(object({ { "type", "renameProject" }, { "name", "New edits" } }));
    second->triggerButtonClick("Discard");
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    REQUIRE_FALSE(proceeded);
    SECTION("Save persists the reviewed changes before continuing") {
        TemporaryFile file(".amr");
        session.dispatch(object({ { "type", "saveProject" }, { "path", file.getFile().getFullPathName() } }));
        session.dispatch(object({ { "type", "renameProject" }, { "name", "Final mix" } }));
        open()->triggerButtonClick("Save");
        MessageManager::getInstance()->runDispatchLoopUntil(80);
        REQUIRE(proceeded);
        REQUIRE_FALSE(session.dirty());
        Tree saved;
        REQUIRE(readProject(file.getFile(), saved).wasOk());
        REQUIRE(saved["name"].toString() == "Final mix");
        return;
    }
    open()->triggerButtonClick("Discard");
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    REQUIRE(proceeded);
}

TEST_CASE("Saving shows a compact outlined notice over the ruler", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt"), project(".amr");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session, recent.getFile());
    REQUIRE((bool) session.dispatch(object({ { "type", "saveProject" },
            { "path", project.getFile().getFullPathName() } }))["ok"]);
    const auto ruler = [&] {
        return window.createComponentSnapshot({ window.getWidth() / 2 - 200, 44, 400, 44 });
    };
    const auto before = ruler();
    REQUIRE(window.keyPressed(KeyPress('S', ModifierKeys::commandModifier, 0)));
    const auto saved = ruler();
    REQUIRE(saved.getPixelAt(200, 6) == fold.strongBorder);
    REQUIRE(saved.getPixelAt(200, 8) == fold.raisedSurface);
    REQUIRE(saved.getPixelAt(30, 20) == before.getPixelAt(30, 20));
}

TEST_CASE("Appearance follows the workspace across launches without changing the project", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), theme(".theme");
    const auto recent = theme.getFile().withFileExtension("txt");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    const auto revision = session.revision();
    const auto checkMenu = [](Workspace& window, const Theme& theme) {
        auto& style = window.getLookAndFeel();
        REQUIRE(style.findColour(PopupMenu::backgroundColourId) == theme.surface);
        REQUIRE(style.findColour(PopupMenu::textColourId) == theme.text);
        REQUIRE(style.findColour(PopupMenu::highlightedBackgroundColourId) == theme.areaSelection);
        REQUIRE(style.findColour(PopupMenu::highlightedTextColourId) == theme.text);
    };
    const auto accent = [](Workspace& window) {
        window.setSize(1280, 780);
        return window.createComponentSnapshot(window.getLocalBounds()).getPixelAt(1, 158);
    };
    {
        Workspace window(session, recent);
        REQUIRE(accent(window) == fold.copper);
        checkMenu(window, fold);
        auto menu = window.fileMenu();
        PopupMenu::MenuItemIterator it(menu, true);
        while (it.next()) {
            if (it.getItem().text == "Mesa (light)") {
                it.getItem().action();
                break;
            }
        }
        REQUIRE(accent(window) == Theme(true).copper);
        checkMenu(window, Theme(true));
        REQUIRE(session.revision() == revision);
    }
    Workspace restored(session, recent);
    REQUIRE(accent(restored) == Theme(true).copper);
}

TEST_CASE("Scan VST3 starts a catalog job directly from the File menu", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    Workspace window(session);
    auto menu = window.fileMenu();
    PopupMenu::MenuItemIterator items(menu);
    while (items.next()) {
        if (items.getItem().text == "Scan VST3...") {
            items.getItem().action();
            break;
        }
    }

    // Completion runs on the next message loop, so the scan must already own the job.
    const auto duplicate = session.dispatch(object({ { "type", "scanPlugins" } }));
    REQUIRE_FALSE((bool) duplicate["ok"]);
    REQUIRE(duplicate["message"].toString() == "Plugin scan already running");
    REQUIRE_FALSE(session.dirty());
}

TEST_CASE("Recent projects survive a fresh workspace and ignore failed opens", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml"), recent(".txt"), project(".amr"), missing(".amr");
    Catalog catalog(cache.getFile());
    const auto path = project.getFile().getFullPathName();
    {
        Session first(catalog);
        Workspace window(first, recent.getFile());
        first.dispatch(object({ { "type", "renameProject" }, { "name", "Recent test" } }));
        REQUIRE((bool) first.dispatch(object({ { "type", "saveProject" }, { "path", path } }))["ok"]);
        REQUIRE_FALSE((bool) first.dispatch(object({ { "type", "openProject" },
                { "path", missing.getFile().getFullPathName() } }))["ok"]);
        REQUIRE(recent.getFile().loadFileAsString() == path);
    }
    Session second(catalog);
    Workspace window(second, recent.getFile());
    REQUIRE(window.isInterestedInFileDrag({ path }));
    REQUIRE(window.isInterestedInFileDrag({ project.getFile().withFileExtension(".amaranthdaw").getFullPathName() }));
    REQUIRE_FALSE(window.isInterestedInFileDrag({ recent.getFile().getFullPathName() }));
    auto menu = window.fileMenu();
    PopupMenu::MenuItemIterator it(menu, true);
    while (it.next()) {
        if (it.getItem().text == project.getFile().getFileNameWithoutExtension()) {
            it.getItem().action();
            break;
        }
    }
    REQUIRE(second.project()["name"].toString() == "Recent test");
}

TEST_CASE("Undo keeps the pitch tool active in the same clip", "[daw][ui][expression]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
    Phrase notes;
    notes.notes = { { 60, 94, 0., 1. } };
    REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
            { "clipId", "part" }, { "startBeat", 0 }, { "lengthBeats", 8 },
            { "notes", events(notes)["notes"] } }))["ok"]);
    Workspace window(session);
    auto& editor = activeRoll(window);
    REQUIRE(editor.keyPressed(KeyPress('B')));
    const auto at = editor.pitchRow(60).getRelativePoint(.125f, .5f);
    const auto down = pointer(editor, at);
    editor.mouseDown(down);
    editor.mouseDrag(down.withNewPosition(at.translated(0.f, -10.f)));
    editor.mouseUp(down);
    REQUIRE(locate(session.project(), "part")["notes"][0].hasProperty("expression"));
    REQUIRE(window.keyPressed(KeyPress('Z', ModifierKeys::commandModifier, 0)));
    MessageManager::getInstance()->runDispatchLoopUntil(50);
    REQUIRE_FALSE(locate(session.project(), "part")["notes"][0].hasProperty("expression"));
    auto& restored = activeRoll(window);
    restored.mouseMove(pointer(restored, restored.pitchRow(60).getRelativePoint(.125f, .5f)));
    REQUIRE(restored.getMouseCursor() == MouseCursor::CrosshairCursor);
    REQUIRE(restored.copyNotes().notes.size() == 1);
}

TEST_CASE("Copy expression across Strata projects, undo and reopen", "[daw][expression]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    TemporaryFile saved(".amr");
    Catalog catalog(cache.getFile());
    auto create = [](Session& session, const Phrase& notes) {
        REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }))["ok"]);
        REQUIRE((bool) session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" },
                { "clipId", "part" }, { "startBeat", 0 }, { "lengthBeats", 8 },
                { "notes", events(notes)["notes"] } }))["ok"]);
    };
    const auto cmd = [](int key) { return KeyPress(key, ModifierKeys::commandModifier, 0); };
    {
        Session source(catalog);
        Phrase notes;
        notes.notes = { { 60, 94, 0., .5 }, { 67, 80, .5, 1. } };
        notes.notes[0].expression.points = { { 0.f, 0.f }, { .5f, 0.f }, { .9f, 2.f }, { 1.f, 2.f } };
        notes.notes[1].expression.points = { { 0.f, 0.f, { { .7, .3 }, .4 } }, { .5f, -1.f }, { 1.f, 0.f } };
        create(source, notes);
        Workspace window(source);
        REQUIRE(window.keyPressed(KeyPress('F')));
        MessageManager::getInstance()->runDispatchLoopUntil(80);
        REQUIRE(window.keyPressed(cmd('A')));
        REQUIRE(window.keyPressed(cmd('C')));
    }
    Session target(catalog);
    create(target, {});
    Workspace window(target);
    REQUIRE(window.keyPressed(KeyPress('F')));
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    REQUIRE(window.keyPressed(cmd('V')));
    auto part = [&] { return locate(target.project(), "part"); };
    REQUIRE(part()["notes"].size() == 2);
    REQUIRE(saveProject(target.project(), saved.getFile(), "part").wasOk());
    REQUIRE(window.keyPressed(cmd('Z')));
    REQUIRE(part()["notes"].size() == 0);
    Tree reopened;
    REQUIRE(readProject(saved.getFile(), reopened).wasOk());
    auto result = phrase(locate(reopened, "part"), 120.);
    REQUIRE(result.notes.size() == 2);
    REQUIRE(result.notes[0].expression.points.back().pitch == 2);
    REQUIRE(result.notes[1].expression.points.size() == 3);
    REQUIRE(result.notes[1].expression.points[1].pitch == -1.f);
    REQUIRE(result.notes[1].expression.points[0].bend == Amaranth::ControlBend({ .7, .3 }, .4));
}

TEST_CASE("Clip clipboard preserves trim and pasted notes keep their beat spacing", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    session.dispatch(object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "part" },
            { "startBeat", 0 }, { "lengthBeats", 4 }, { "offset", 1 } }));
    Workspace window(session);
    REQUIRE(window.keyPressed(KeyPress('C', ModifierKeys::commandModifier, 0)));
    REQUIRE(window.keyPressed(KeyPress(KeyPress::rightKey)));
    REQUIRE(window.keyPressed(KeyPress('V', ModifierKeys::commandModifier, 0)));
    const auto pasted = locate(session.project(), session.selection());
    REQUIRE((double) pasted["startBeat"] == 4.);
    REQUIRE((double) pasted["offset"] == 1.);
    Phrase notes, destination;
    notes.tempoBpm = 120.;
    notes.durationSeconds = 2.;
    notes.notes = { { 60, 90, 1., 0.25 }, { 62, 82, 1.5, 0.5 } };
    destination.tempoBpm = 60.;
    destination.durationSeconds = 4.;
    Amaranth::PresetMidiEditor editor(destination, [&](Phrase next) { destination = std::move(next); },
            {}, {}, {}, {}, {}, 0., true);
    REQUIRE_FALSE(editor.pasteNotes(notes, 3.));
    REQUIRE(editor.pasteNotes(notes, 1.));
    REQUIRE(destination.notes.size() == 2);
    REQUIRE(destination.notes[1].startSeconds == 2.);
    REQUIRE(destination.notes[1].durationSeconds == 1.);
}

TEST_CASE("A MIDI clip edits its track's automation window without moving hidden points", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(25);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "synth" } }));
    run(object({ { "type", "addTrack" }, { "trackId", "other" } }));
    auto point = [](double beat, int value) {
        return object({ { "beat", beat }, { "controller", 1 }, { "value", value } });
    };
    for (const auto& id : { "synth", "other" }) {
        run(object({ { "type", "createAutomationClip" }, { "trackId", id }, { "clipId", String(id) + "-cc" },
                { "startBeat", 2. }, { "lengthBeats", 8. }, { "offset", 1. },
                { "cc", Array<var> { point(1., 12), point(5., 64), point(9., 115) } } }));
    }
    run(object({ { "type", "createClip" }, { "trackId", "synth" }, { "clipId", "midi" },
            { "startBeat", 4. }, { "lengthBeats", 4. }, { "offset", 20. } }));
    Workspace window(session);
    auto editor = [&]() -> Amaranth::PresetMidiEditor& {
        for (auto* child : window.getChildren()) {
            auto* roll = dynamic_cast<Amaranth::PresetMidiEditor*>(child);
            if (roll && roll->isVisible() && roll->isEnabled()) {
                return *roll;
            }
        }
        throw std::runtime_error("Missing piano roll");
    };
    toggleLane(window, "Show modulation and controllers");
    const auto owner = locate(session.project(), "synth-cc");
    const auto grid = editor().controlGrid(1);
    run(object({ { "type", "moveClip" }, { "clipId", "midi" }, { "startBeat", 10. } }));
    REQUIRE(editor().controlGrid().isEmpty());
    run(object({ { "type", "undo" } }));
    REQUIRE(editor().controlGrid(1) == grid);
    auto down = pointer(editor(), grid.getCentre());
    editor().mouseDown(down);
    auto drag = down.withNewPosition(grid.getRelativePoint(0.75f, 0.25f));
    editor().mouseDrag(drag);
    editor().mouseUp(drag);
    REQUIRE(session.selection() == "midi");
    REQUIRE(owner["cc"].size() == 3);
    REQUIRE((double) owner["cc"][1]["beat"] == 6.);
    REQUIRE((int) owner["cc"][1]["value"] == 95);
    REQUIRE((int) owner["cc"][0]["value"] == 12);
    REQUIRE((int) owner["cc"][2]["value"] == 115);
    REQUIRE((int) locate(session.project(), "other-cc")["cc"][1]["value"] == 64);
    REQUIRE(editor().keyPressed(KeyPress(KeyPress::backspaceKey)));
    REQUIRE(owner["cc"].size() == 2);
    // Both endpoints now lie outside the window. Add a point on the crossing curve.
    editor().mouseDown(down);
    editor().mouseUp(down);
    REQUIRE(owner["cc"].size() == 3);
    REQUIRE((double) owner["cc"][2]["beat"] == 5.);
    REQUIRE((double) owner["cc"][1]["beat"] == 9.);
    run(object({ { "type", "undo" } }));
    REQUIRE(owner["cc"].size() == 2);
    run(object({ { "type", "undo" } }));
    REQUIRE(owner["cc"].size() == 3);
    run(object({ { "type", "undo" } }));
    REQUIRE((double) owner["cc"][1]["beat"] == 5.);
    run(object({ { "type", "moveClip" }, { "clipId", "midi" }, { "startBeat", 8. } }));
    editor().mouseMove(pointer(editor(), grid.getCentre()));
    REQUIRE(editor().getMouseCursor() != MouseCursor::DraggingHandCursor);
    auto gap = pointer(editor(), grid.getRelativePoint(0.75f, 0.5f));
    editor().mouseDown(gap);
    editor().mouseUp(gap);
    REQUIRE(session.selection() == "midi");
    auto added = find(session.project(), "synth").getChildWithProperty("startBeat", 10.);
    REQUIRE(added.isValid());
    REQUIRE((double) added["lengthBeats"] == 2.);
    REQUIRE((double) added["cc"][0]["beat"] == 1.);
    REQUIRE(owner["cc"].size() == 3);
    editor().clearEvents();
    REQUIRE(owner["cc"].size() == 3);
    REQUIRE(added["cc"].size() == 1);
    auto existing = pointer(editor(), grid.getRelativePoint(0.25f, 0.5f));
    editor().mouseDown(existing);
    editor().mouseUp(existing);
    REQUIRE(owner["cc"].size() == 4);
    REQUIRE((double) owner["cc"][3]["beat"] == 8.);
    REQUIRE(added["cc"].size() == 1);
    run(object({ { "type", "undo" } }));
    run(object({ { "type", "selectClip" }, { "clipId", added["id"] } }));
    REQUIRE(editor().noteGrid().isEmpty());
    REQUIRE(editor().controlGrid().getHeight() > grid.getHeight());
    auto clearPrompt = [&] {
        for (auto* child : window.getChildren()) {
            if (auto* button = dynamic_cast<IconButton*>(child); button && button->getName() == "Clear notes and controllers") {
                button->onClick();
            }
        }
        auto* alert = dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent());
        REQUIRE(alert != nullptr);
        return alert;
    };
    clearPrompt()->triggerButtonClick("Cancel");
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    REQUIRE(added["cc"].size() == 1);
    clearPrompt()->triggerButtonClick("Clear");
    MessageManager::getInstance()->runDispatchLoopUntil(80);
    REQUIRE(added["cc"].size() == 0);
    REQUIRE(owner["cc"].size() == 3);
    run(object({ { "type", "undo" } }));
    REQUIRE(added["cc"].size() == 1);
}

TEST_CASE("Drawing modulation creates a movable lane independent from linked note placements", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    session.dispatch(object({ { "type", "addTrack" }, { "trackId", "s" } }));
    session.dispatch(object({ { "type", "createClip" }, { "trackId", "s" }, { "clipId", "one" },
            { "startBeat", 0. }, { "lengthBeats", 4. } }));
    session.dispatch(object({ { "type", "duplicateClip" }, { "clipId", "one" }, { "newId", "two" } }));
    Workspace window(session);
    window.setSize(1488, 780);
    auto track = find(session.project(), "s");
    for (auto* child : window.getChildren()) {
        auto* roll = dynamic_cast<Amaranth::PresetMidiEditor*>(child);
        if (roll && roll->isEnabled()) {
            REQUIRE(roll->controlGrid().isEmpty());
            const auto notesHeight = roll->noteGrid().getHeight();
            REQUIRE(roll->velocityGrid().getHeight() > 48.f);
            toggleLane(window, "Show modulation and controllers");
            REQUIRE(roll->velocityGrid().getHeight() == 48.f);
            REQUIRE(roll->noteGrid().getHeight() < notesHeight);
            auto add = pointer(*roll, roll->controlGrid().getCentre());
            roll->mouseDown(add);
            roll->mouseUp(add);
            REQUIRE_FALSE(roll->controlGrid().isEmpty());
        }
    }
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    auto mod = track.getChildWithProperty("controller", 1);
    REQUIRE(mod.isValid());
    REQUIRE((double) mod["startBeat"] == 4.);
    REQUIRE((double) mod["cc"][0]["beat"] == 2.);
    REQUIRE(session.selection() == "two");
    REQUIRE_FALSE(find(track, "one").hasProperty("cc"));
    auto down = pointer(window, { 408.f, 244.f });
    window.mouseDown(down);
    auto drag = down.withNewPosition(down.position.translated(-48.f, 0.f));
    window.mouseDrag(drag);
    window.mouseUp(drag);
    REQUIRE(session.selection() == mod["id"].toString());
    REQUIRE((double) mod["startBeat"] == 0.);
    REQUIRE((double) find(track, "two")["startBeat"] == 4.);
    REQUIRE((double) find(track, "one")["startBeat"] == 0.);
}


TEST_CASE("Marquee drags MIDI and automation by one legal offset and undoes together", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    for (auto id : { "one", "two" }) {
        REQUIRE((bool) session.dispatch(object({ { "type", "addTrack" }, { "trackId", id } }))["ok"]);
    }
    auto add = [&](String id, String track, double beat, bool cc = false) {
        REQUIRE((bool) session.dispatch(object({ { "type", cc ? "createAutomationClip" : "createClip" },
                { "trackId", track }, { "clipId", id }, { "startBeat", beat }, { "lengthBeats", 4. } }))["ok"]);
        return locate(session.project(), id);
    };
    auto a = add("a", "one", 4.);
    auto mod = add("mod", "one", 6., true);
    auto b = add("b", "two", 4.);
    auto blocker = add("blocker", "two", 14.);
    auto outside = add("other", "one", 20., true);
    Workspace window(session);
    window.setSize(1488, 780);
    auto drag = [&](Point<float> start, Point<float> end) {
        auto down = pointer(window, start);
        window.mouseDown(down);
        auto move = down.withNewPosition(end);
        window.mouseDrag(move);
        const int before = session.revision();
        window.mouseUp(move);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
        return session.revision() - before;
    };
    REQUIRE(drag({ 462.f, 270.f }, { 382.f, 170.f }) == 0);
    REQUIRE(drag({ 402.f, 170.f }, { 502.f, 170.f }) == 1);
    REQUIRE((double) a["startBeat"] == 10.);
    REQUIRE((double) mod["startBeat"] == 12.);
    REQUIRE((double) b["startBeat"] == 10.);
    REQUIRE((double) blocker["startBeat"] == 14.);
    REQUIRE((double) outside["startBeat"] == 20.);
    REQUIRE((bool) session.dispatch(object({ { "type", "undo" } }))["ok"]);
    REQUIRE((double) a["startBeat"] == 4.);
    REQUIRE((double) mod["startBeat"] == 6.);
    REQUIRE((double) b["startBeat"] == 4.);
    REQUIRE(drag({ 427.f, 240.f }, { 297.f, 240.f }) == 1);
    REQUIRE((double) mod["startBeat"] == 2.);
    REQUIRE((double) a["startBeat"] == 0.);
    REQUIRE((double) b["startBeat"] == 0.);
}

TEST_CASE("Clip drag finds the nearest gap on either side and retains exact fits", "[daw]") {
    Tree lane("track");
    auto add = [&](String id, double beat) {
        Tree clip("clip", { { "id", id }, { "startBeat", beat }, { "lengthBeats", 4. } });
        lane.appendChild(clip, nullptr);
        return clip;
    };
    auto moving = add("a", 0.);
    add("b", 6.);
    add("c", 14.);
    ClipPlacement placement;
    placement.prepare({ { "a", moving } });
    REQUIRE(placement.nearest(4.) == 2.);
    REQUIRE(placement.nearest(8.) == 10.);
    REQUIRE(placement.nearest(12.) == 10.);
    REQUIRE(placement.nearest(17.) == 18.);
    REQUIRE(placement.nearest(-4.) == 0.);
}


TEST_CASE("Shift-drag previews linked copies and commits a selection only on drop", "[daw][ui]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "a" } }));
    run(object({ { "type", "createClip" }, { "trackId", "a" }, { "clipId", "riff" },
            { "startBeat", 4. }, { "lengthBeats", 4. } }));
    run(object({ { "type", "createAutomationClip" }, { "trackId", "a" }, { "clipId", "mod" },
            { "startBeat", 6. }, { "lengthBeats", 4. } }));
    Workspace window(session);
    window.setSize(1488, 780);
    auto lane = find(session.project(), "a");
    auto riff = find(lane, "riff");
    auto mod = find(lane, "mod");
    auto down = pointer(window, { 402.f, 170.f }, ModifierKeys::shiftModifier);
    auto moved = down.withNewPosition(Point<float> { 444.f, 170.f });
    const int revision = session.revision();
    window.mouseDown(down);
    window.mouseDrag(moved);
    REQUIRE(lane.getNumChildren() == 2);
    REQUIRE_FALSE(riff.hasProperty("patternId"));
    window.mouseDrag(down);
    window.mouseUp(down);
    REQUIRE(session.revision() == revision);
    SECTION("Single copy adjacent to the original") {
        window.mouseDown(down);
        window.mouseDrag(moved);
        window.mouseUp(moved);
        REQUIRE(lane.getNumChildren() == 3);
        auto copy = find(lane, session.selection());
        REQUIRE((double) copy["startBeat"] == 8.);
        REQUIRE((double) riff["startBeat"] == 4.);
        REQUIRE(copy.hasProperty("patternId"));
        REQUIRE(copy["patternId"] == riff["patternId"]);
        REQUIRE_FALSE(mod.hasProperty("patternId"));
    }
    SECTION("Selected MIDI and automation keep spacing and become the moving group") {
        auto box = pointer(window, { 372.f, 170.f });
        window.mouseDown(box);
        auto end = box.withNewPosition(Point<float> { 482.f, 248.f });
        window.mouseDrag(end);
        window.mouseUp(end);
        window.mouseDown(down);
        auto far = down.withNewPosition(Point<float> { 498.f, 170.f });
        window.mouseDrag(far);
        window.mouseUp(far);
        MessageManager::getInstance()->runDispatchLoopUntil(20);
        REQUIRE(session.revision() == revision + 1);
        REQUIRE(lane.getNumChildren() == 4);
        auto copy = find(lane, session.selection());
        auto curve = lane.getChildWithProperty("startBeat", 14.);
        REQUIRE((double) copy["startBeat"] == 12.);
        REQUIRE(copy["patternId"] == riff["patternId"]);
        REQUIRE(curve["patternId"] == mod["patternId"]);
        REQUIRE(curve["patternId"] != copy["patternId"]);
        REQUIRE(window.keyPressed(KeyPress(KeyPress::rightKey, ModifierKeys::shiftModifier, 0)));
        REQUIRE((double) copy["startBeat"] == 12.25);
        REQUIRE((double) curve["startBeat"] == 14.25);
        run(object({ { "type", "undo" } }));
    }
    run(object({ { "type", "undo" } }));
    REQUIRE(lane.getNumChildren() == 2);
    REQUIRE_FALSE(riff.hasProperty("patternId"));
    REQUIRE_FALSE(mod.hasProperty("patternId"));
}

}
