#include <algorithm>
#include <chrono>
#include <cmath>
#include <iostream>

#include <catch2/catch_test_macros.hpp>

#include "Midi/ControlCurve.h"
#include "Midi/PatternPlaybackSchedule.h"
#include "Midi/PresetMidiEditor.h"
#include "Project/AutomationFit.h"

namespace {

using namespace Amaranth;
using namespace juce;

template<class Operation>
void measure(const char* stage, int repetitions, Operation operation) {
    using Clock = std::chrono::steady_clock;
    std::vector<double> times;
    times.reserve((size_t) repetitions);
    for (int i = 0; i < 10; ++i) {
        operation(i);
    }
    for (int i = 0; i < repetitions; ++i) {
        const auto start = Clock::now();
        operation(i);
        times.push_back(std::chrono::duration<double, std::micro>(Clock::now() - start).count());
    }
    std::sort(times.begin(), times.end());
    std::cout << stage << " (us) p50 " << times[times.size() / 2]
            << " p95 " << times[times.size() * 95 / 100] << std::endl;
}

void measurePlayback(const PresetMidiSequence& sequence) {
    const auto& points = sequence.controls;
    size_t count = 0;
    String error;
    measure("Expand eight seconds", 300, [&](int) {
        const auto events = PatternPlaybackSchedule::expand(sequence, error);
        if (events) {
            count += events->size();
        }
    });
    REQUIRE(error.isEmpty());
    REQUIRE(count > 0);
    const double step = sequence.durationSeconds / points.size();
    int sum = 0;
    measure("100k CC values", 80, [&](int) {
        for (int i = 0; i < 100000; ++i) {
            sum += ControlCurve::value(points[1], points[2], step * (1. + i / 100000.));
        }
    });
    std::cout << "Value checksum " << sum << std::endl;
}

void measureEditor(std::vector<PresetMidiControl> points) {
    PresetMidiSequence phrase;
    phrase.durationSeconds = 8.;
    PresetMidiEditor roll(phrase, {}, {}, {}, {}, { 1 }, {}, 0., true);
    int commits = 0;
    roll.onControlEdit = [](int, const PresetMidiControl*) {};
    roll.onCurveEdit = [&](size_t, int, const ControlBend&) { ++commits; };
    roll.setSize(1392, 600);
    const auto publish = [&] {
        roll.setControlRegions(points, { { 1, { 0., 8. }, 0, points.size(), {}, {} } }, 1);
    };
    publish();
    Image image(Image::RGB, roll.getWidth(), roll.getHeight(), true, SoftwareImageType());
    Graphics g(image);
    measure("Full repaint", 40, [&](int) {
        roll.resized();
        roll.paintEntireComponent(g, true);
    });

    // Hold the grabbed segment and damage area fixed as unrelated state grows.
    for (size_t i = 1; i < points.size(); ++i) {
        points[i].timeSeconds = 2. + (i - 1) * 6. / points.size();
    }
    publish();
    const auto position = roll.controlGrid().getRelativePoint(0.125f, 0.5f);
    const auto now = Time::getCurrentTime();
    const MouseEvent down(Desktop::getInstance().getMainMouseSource(), position, ModifierKeys::leftButtonModifier,
            1.f, 0.f, 0.f, 0.f, 0.f, &roll, &roll, now, position, now, 1, false);
    roll.mouseMove(down);
    roll.mouseDown(down);
    measure("Drag and repaint", 120, [&](int i) {
        roll.mouseDrag(down.withNewPosition(position.translated(30.f + i % 20, -15.f + i % 10)));
        roll.paintEntireComponent(g, true);
    });
    REQUIRE(commits == 0);
    roll.mouseUp(down);
    REQUIRE(commits == 1);
}

TEST_CASE("Measure automation simplification", "[.automation-performance][simplify-benchmark]") {
    const auto sweep = [](const char* name, int count, auto value) {
        Daw::AutomationFit::Points source;
        for (int i = 0; i < count; ++i) {
            const double t = (double) i / (count - 1);
            source.push_back({ 8. * t, roundToInt(127. * value(t)), i, true });
        }
        size_t retained = 0;
        measure(name, 31, [&](int) {
            retained = Daw::AutomationFit::simplify(source, 2.).size();
        });
        std::cout << count << " -> " << retained << " points" << std::endl;
        REQUIRE(retained >= 2);
    };
    const ControlBend sharp({ 0.81, 0.40 }, 0.82);
    sweep("Off-centre bend", 33, [&](double t) { return sharp.value(t); });
    for (int count : { 32, 64, 128, 256 }) {
        sweep("Half cosine", count, [](double t) { return 0.5 * (1. - std::cos(MathConstants<double>::pi * t)); });
    }
    sweep("Wavy rise", 256, [](double t) { return t + 0.026 * std::sin(10. * MathConstants<double>::pi * t); });
}

TEST_CASE("Measure controller scheduling and segment editing", "[.automation-performance]") {
    ScopedJuceInitialiser_GUI gui;
    for (int count : { 32, 4096 }) {
        std::cout << count << " CC points" << std::endl;
        PresetMidiSequence phrase;
        phrase.durationSeconds = 8.;
        for (int i = 0; i < count; ++i) {
            PresetMidiControl point { 1, i % 2 ? 108 : 19, 8. * i / count };
            if (i > 0) {
                point.bend = ControlBend({ 0.8, 0.18 }, 0.12);
            }
            phrase.controls.push_back(point);
        }
        measurePlayback(phrase);
        measureEditor(std::move(phrase.controls));
    }
}

}

TEST_CASE("Bend grips preserve wheel changes across absolute drag updates", "[automation]") {
    using namespace Amaranth::ControlCurve;
    const juce::Point<float> a { 0, 100 }, b { 100, 0 };
    Amaranth::ControlBend bend;
    REQUIRE(hitSegment(a, b, bend, grip(a, b, bend)) == Hit::Grip);
    BendGesture gesture { bend, (b - a).toDouble() };
    REQUIRE_FALSE(gesture.move(bend, { 1, 0 }));
    REQUIRE(gesture.move(bend, { 20, 10 }));
    const auto first = bend;
    bend = gesture.scroll(bend, 0.5f);
    REQUIRE(gesture.move(bend, { 10, 20 }));
    REQUIRE(gesture.move(bend, { 20, 10 }));
    REQUIRE(bend == first.withSharpness(first.sharpness + 0.2));
    REQUIRE_FALSE(hasGrip(a, { 100, 100 }));
    REQUIRE_FALSE(hasGrip(a, { 25, 0 }));
}
