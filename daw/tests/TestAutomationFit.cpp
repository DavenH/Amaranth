#include <catch2/catch_test_macros.hpp>

#include "Midi/ControlCurve.h"
#include "Project/AutomationFit.h"
#include "UI/Workspace.h"

namespace {

using namespace juce;
using namespace Daw;
using AutomationFit::Points;

double level(const Points& points, double beat) {
    auto it = std::lower_bound(points.begin() + 1, points.end(), beat,
            [](const auto& point, double time) { return point.beat < time; });
    const auto& left = *std::prev(it);
    const double t = (beat - left.beat) / (it->beat - left.beat);
    return left.value + (it->value - left.value) * Amaranth::ControlCurve::fraction(left.bend.value(t), left.curve, left.skew);
}

TEST_CASE("Simplify bounds continuous CC error between samples, including previous bends", "[daw][simplify]") {
    // Three collinear handles disguise two steep curves with opposite bends.
    Points curved { { 0., 0, 6., 0, true }, { 1., 60, -6., 1, true }, { 2., 120, 0., 2, true } };
    REQUIRE(AutomationFit::simplify(curved, 2.).size() == 3);

    Points skewed { { 0., 0, 0., 0, true, 0.7 }, { 1., 40, 0., 1, true },
            { 2., 80, 0., 2, true }, { 3., 120, 0., 3, true } };
    const auto retained = AutomationFit::simplify(skewed, 2.);
    REQUIRE(retained.size() == 3);
    REQUIRE(level(retained, 0.5) == level(skewed, 0.5));

    skewed.front().skew = 0.;
    skewed.front().bend = Amaranth::ControlBend({ 0.1, 0.8 }, 0.12);
    REQUIRE(level(AutomationFit::simplify(skewed, 2.), 0.5) == level(skewed, 0.5));

    Points rise;
    for (int i = 0; i <= 32; ++i) {
        const int value = roundToInt(120. * Amaranth::ControlCurve::fraction(i / 32., 4.));
        rise.push_back({ i / 32., value, 0., i, true });
    }
    auto fit = AutomationFit::simplify(rise, 2.);
    // Quantisation creates a short hold at the start of the rise.
    REQUIRE(fit.size() == 3);
    REQUIRE(fit[1].beat == rise[1].beat);
    REQUIRE(fit[1].curve > 3.7);
    for (int i = 0; i <= 1024; ++i) {
        const double beat = i / 1024.;
        REQUIRE(std::abs(level(fit, beat) - level(rise, beat)) <= 2.);
    }
}

TEST_CASE("Dense rises and falls keep the shortest bounded fit across short holds", "[daw][simplify]") {
    for (const bool rising : { true, false }) {
        Points source;
        for (int i = 0; i < 256; ++i) {
            const double t = i / 255.;
            const int value = roundToInt(63.5 * (1. - std::cos(MathConstants<double>::pi * t)));
            source.push_back({ 8. * t, rising ? value : 127 - value, 0., i, true });
        }
        const auto fit = AutomationFit::simplify(source, 2.);
        REQUIRE(fit.size() == 6);
        double peak = 0.;
        for (int i = 0; i <= 8192; ++i) {
            const double beat = i / 1024.;
            peak = jmax(peak, std::abs(level(fit, beat) - level(source, beat)));
        }
        REQUIRE(peak <= 2.);
        int polls = 0;
        REQUIRE(AutomationFit::simplify(source, 2., [&] { return ++polls > 10; }).empty());
    }
}

TEST_CASE("A held minimum, equal-time jumps and unselected points constrain the fit", "[daw][simplify]") {
    Points source;
    for (int value : { 80, 60, 40, 20, 20, 20, 40, 60, 80 }) {
        const int index = (int) source.size();
        source.push_back({ index * 0.25, value, 0., index, true });
    }
    auto fit = AutomationFit::simplify(source, 2.);
    REQUIRE(fit.size() == 4);
    REQUIRE(fit[1].beat == 0.75);
    REQUIRE(fit[2].beat == 1.25);
    source[6].selected = false;
    source[2].beat = source[1].beat;
    fit = AutomationFit::simplify(source, 2.);
    for (int index : { 1, 2, 5, 6, 7 }) {
        REQUIRE(std::any_of(fit.begin(), fit.end(), [index](auto p) { return p.event == index; }));
    }
}

template <typename T>
T* findChild(Component& parent, const String& name = {}) {
    for (auto* child : parent.getChildren()) {
        if (auto* target = dynamic_cast<T*>(child); target && (name.isEmpty() || child->getName() == name)) {
            return target;
        }
        if (auto* nested = findChild<T>(*child, name)) {
            return nested;
        }
    }
    return nullptr;
}

TEST_CASE("Simplify previews the visible source only and publishes once to linked clips", "[daw][ui][simplify]") {
    ScopedJuceInitialiser_GUI gui;
    TemporaryFile cache(".xml");
    Catalog catalog(cache.getFile());
    Session session(catalog);
    auto run = [&](var command) {
        REQUIRE((bool) session.dispatch(command)["ok"]);
        MessageManager::getInstance()->runDispatchLoopUntil(15);
    };
    run(object({ { "type", "addTrack" }, { "trackId", "t" } }));
    Array<var> events;
    // Event order is independent of time order. The two neighbours lie outside the MIDI window.
    for (int beat : { 0, 1, 3, 4, 5, 6, 2 }) {
        events.add(object({ { "beat", beat }, { "value", beat * 15 }, { "controller", 1 },
                { "curve", beat == 5 ? -2. : 0. } }));
    }
    run(object({ { "type", "createAutomationClip" }, { "trackId", "t" }, { "clipId", "a" },
            { "startBeat", 0 }, { "lengthBeats", 6 }, { "cc", events } }));
    run(object({ { "type", "duplicateClip" }, { "clipId", "a" }, { "newId", "b" } }));
    run(object({ { "type", "createClip" }, { "trackId", "t" }, { "clipId", "notes" },
            { "startBeat", 1 }, { "lengthBeats", 4 } }));
    Workspace window(session);
    window.addToDesktop(ComponentPeer::windowIsTemporary);
    window.setVisible(true);
    MessageManager::getInstance()->runDispatchLoopUntil(60);
    const auto clip = locate(session.project(), "a");
    const auto original = JSON::toString(clip["cc"]);
    const int revision = session.revision();
    auto* button = findChild<IconButton>(window, "Simplify automation");
    REQUIRE(button != nullptr);
    REQUIRE(button->isVisible());
    auto preview = [&] {
        button->onClick();
        auto* panel = findChild<CallOutBox>(window);
        REQUIRE(panel != nullptr);
        auto* slider = findChild<Slider>(*panel);
        REQUIRE(slider != nullptr);
        REQUIRE(slider->getTextFromValue(slider->getValue()) == "1.6%");
        REQUIRE(findChild<ToggleButton>(*panel) == nullptr);
        slider->setValue(6., sendNotificationSync);
        slider->setValue(2., sendNotificationSync);
        Component::SafePointer<TextButton> apply = findChild<TextButton>(*panel, "Apply");
        REQUIRE(apply != nullptr);
        for (int i = 0; apply && !apply->isEnabled() && i < 100; ++i) {
            MessageManager::getInstance()->runDispatchLoopUntil(5);
        }
        REQUIRE(apply != nullptr);
        REQUIRE(apply->isEnabled());
        REQUIRE(session.revision() == revision);
        REQUIRE(JSON::toString(clip["cc"]) == original);
        return apply;
    };
    SECTION("A box confines the operation to the selected run") {
        for (auto* child : window.getChildren()) {
            auto* roll = dynamic_cast<Amaranth::PresetMidiEditor*>(child);
            if (roll && roll->isVisible() && roll->isEnabled()) {
                const auto grid = roll->controlGrid();
                const auto now = Time::getCurrentTime();
                MouseEvent down { Desktop::getInstance().getMainMouseSource(), grid.getRelativePoint(0.1f, 0.05f),
                        ModifierKeys::leftButtonModifier | ModifierKeys::shiftModifier, 1.f, 0.f, 0.f, 0.f, 0.f,
                        roll, roll, now, grid.getRelativePoint(0.1f, 0.05f), now, 1, false };
                auto up = down.withNewPosition(grid.getRelativePoint(0.9f, 0.95f));
                roll->mouseDown(down);
                roll->mouseDrag(up);
                roll->mouseUp(up);
                REQUIRE(roll->controlSelection().size() == 3);
            }
        }
        preview()->onClick();
        MessageManager::getInstance()->runDispatchLoopUntil(50);
        REQUIRE(clip["cc"].size() == 6);
        for (const auto& event : *clip["cc"].getArray()) {
            REQUIRE((int) event["beat"] != 3);
        }
    }
    SECTION("A newer remote edit supersedes the pending preview") {
        auto apply = preview();
        run(object({ { "type", "editCCPoints" }, { "clipId", "a" },
                { "edits", Array<var> { object({ { "index", 2 }, { "value", 103 } }) } } }));
        REQUIRE(apply != nullptr);
        apply->onClick();
        MessageManager::getInstance()->runDispatchLoopUntil(50);
        REQUIRE((int) clip["cc"][2]["value"] == 103);
        REQUIRE(clip["cc"].size() == 7);
    }
    SECTION("Cancel discards the preview") {
        preview();
        auto* cancel = findChild<TextButton>(window, "Cancel");
        REQUIRE(cancel != nullptr);
        cancel->onClick();
        MessageManager::getInstance()->runDispatchLoopUntil(50);
        REQUIRE(session.revision() == revision);
        REQUIRE(JSON::toString(clip["cc"]) == original);
    }
    SECTION("Apply and undo keep both hidden ends and the boundary bend") {
        preview()->onClick();
        MessageManager::getInstance()->runDispatchLoopUntil(50);
        REQUIRE(session.revision() == revision + 1);
        REQUIRE(session.selection() == "notes");
        REQUIRE(clip["cc"].size() == 4);
        REQUIRE((int) clip["cc"][0]["beat"] == 0);
        REQUIRE((double) clip["cc"][2]["curve"] == -2.);
        REQUIRE((int) clip["cc"][3]["beat"] == 6);
        REQUIRE(locate(session.project(), "b")["cc"].size() == 4);
        run(object({ { "type", "undo" } }));
        REQUIRE(JSON::toString(clip["cc"]) == original);
        REQUIRE(JSON::toString(locate(session.project(), "b")["cc"]) == original);
    }
}

}
