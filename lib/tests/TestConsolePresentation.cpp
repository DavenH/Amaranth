#include <array>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <UI/Presentation/ConsolePresentation.h>

namespace {

using Catch::Approx;

void expectTransition(const ConsoleState::Transition& transition, bool accepted, int timerMs,
                      bool repaint, bool urgent) {
    REQUIRE(transition.accepted == accepted);
    REQUIRE(transition.timerMs == timerMs);
    REQUIRE(transition.repaint == repaint);
    REQUIRE(transition.urgent == urgent);
}

void expectUsage(const MouseUsage& usage, bool left, bool right, bool scroll, bool middle) {
    REQUIRE(usage.left == left);
    REQUIRE(usage.right == right);
    REQUIRE(usage.scroll == scroll);
    REQUIRE(usage.middle == middle);
}

}

TEST_CASE("Console admits smaller priorities and equal replacements without reversing enum meanings",
          "[console][state]") {
    ConsoleState state;
    REQUIRE(state.snapshot().text.isEmpty());
    REQUIRE(state.snapshot().keys.isEmpty());
    REQUIRE(state.snapshot().priority == 10);
    REQUIRE(state.snapshot().opacity == 1.f);
    expectUsage(state.snapshot().usage, false, false, false, false);

    struct Step {
        const char* text;
        int priority;
        bool accepted;
        bool urgent;
        const char* visibleText;
        int visiblePriority;
    };
    const std::array<Step, 12> steps {{
        { "above idle", 11, false, false, "", 10 },
        { "at idle", 10, true, false, "at idle", 10 },
        { "nonurgent", 4, true, false, "nonurgent", 4 },
        { "critical", IConsole::CriticalPriority, true, true, "critical", 3 },
        { "equal critical", IConsole::CriticalPriority, true, true, "equal critical", 3 },
        { "blocked nonurgent", 4, false, false, "equal critical", 3 },
        { "important", IConsole::ImportantPriority, true, true, "important", 2 },
        { "blocked critical", IConsole::CriticalPriority, false, false, "important", 2 },
        { "low", IConsole::LowPriority, true, true, "low", 1 },
        { "default", IConsole::DefaultPriority, true, true, "default", 0 },
        { "blocked important", IConsole::ImportantPriority, false, false, "default", 0 },
        { "equal default", IConsole::DefaultPriority, true, true, "equal default", 0 }
    }};

    for (const auto& step : steps) {
        CAPTURE(step.text);
        expectTransition(state.write(step.text, step.priority), step.accepted,
                         step.accepted ? 3000 : 0, step.accepted, step.urgent);
        REQUIRE(state.snapshot().text == step.visibleText);
        REQUIRE(state.snapshot().priority == step.visiblePriority);
        REQUIRE(state.snapshot().opacity == 1.f);
    }
}

TEST_CASE("Console fades only its message and refreshes metadata on the tick after crossing the threshold",
          "[console][state]") {
    ConsoleState state;
    ConsoleState::Metadata metadata { "Initial patch", "Initial author" };
    int metadataReads = 0;
    const auto readMetadata = [&metadata, &metadataReads] {
        ++metadataReads;
        return metadata;
    };

    state.setKeys("Ctrl + S");
    state.setMouseUsage(MouseUsage(true, false, true, false));
    expectTransition(state.write("Saved", 4), true, 3000, true, false);
    expectTransition(state.tick(readMetadata), true, 40, true, false);
    REQUIRE(metadataReads == 0);
    REQUIRE(state.snapshot().opacity == 1.f);
    REQUIRE(state.snapshot().text == "Saved");

    for (float opacity : { 0.6f, 0.36f, 0.216f, 0.1296f, 0.07776f }) {
        CAPTURE(opacity);
        expectTransition(state.tick(readMetadata), true, 0, true, false);
        REQUIRE(metadataReads == 0);
        REQUIRE(state.snapshot().opacity == Approx(opacity));
        REQUIRE(state.snapshot().text == "Saved");
        REQUIRE(state.snapshot().keys == "Ctrl + S");
        REQUIRE(state.snapshot().priority == 4);
        expectUsage(state.snapshot().usage, true, false, true, false);
    }

    metadata = { "Later patch", "Later author" };
    expectTransition(state.tick(readMetadata), true, 0, true, false);
    REQUIRE(metadataReads == 1);
    REQUIRE(state.snapshot().text == "Later patch");
    REQUIRE(state.snapshot().keys == "by Later author");
    REQUIRE(state.snapshot().priority == 10);
    REQUIRE(state.snapshot().opacity == 1.f);
    expectUsage(state.snapshot().usage, true, false, true, false);

    metadata = {};
    expectTransition(state.tick(readMetadata), true, 0, true, false);
    REQUIRE(metadataReads == 2);
    REQUIRE(state.snapshot().text.isEmpty());
    REQUIRE(state.snapshot().keys == "by ");
    REQUIRE(state.snapshot().priority == 10);
    REQUIRE(state.snapshot().opacity == 1.f);
    expectUsage(state.snapshot().usage, true, false, true, false);
    expectTransition(state.write("After idle", 4), true, 3000, true, false);
}

TEST_CASE("Console setters survive rejection and an equal replacement restarts the full fade sequence",
          "[console][state]") {
    ConsoleState state;
    const ConsoleState::Metadata metadata { "Patch", "Author" };
    state.setKeys("Before");
    state.setMouseUsage(MouseUsage(true, false, false, false));
    expectTransition(state.write("First"), true, 3000, true, true);
    expectTransition(state.tick(metadata), true, 40, true, false);
    expectTransition(state.tick(metadata), true, 0, true, false);
    REQUIRE(state.snapshot().opacity == Approx(0.6f));

    state.setKeys("After");
    state.setMouseUsage(MouseUsage(false, true, false, true));
    expectTransition(state.write("Rejected", IConsole::ImportantPriority), false, 0, false, false);
    REQUIRE(state.snapshot().text == "First");
    REQUIRE(state.snapshot().keys == "After");
    REQUIRE(state.snapshot().priority == 0);
    REQUIRE(state.snapshot().opacity == Approx(0.6f));
    expectUsage(state.snapshot().usage, false, true, false, true);
    expectTransition(state.tick(metadata), true, 0, true, false);
    REQUIRE(state.snapshot().opacity == Approx(0.36f));

    expectTransition(state.write("Replacement"), true, 3000, true, true);
    REQUIRE(state.snapshot().opacity == 1.f);
    expectTransition(state.tick(metadata), true, 40, true, false);
    REQUIRE(state.snapshot().opacity == 1.f);

    for (float opacity : { 0.6f, 0.36f, 0.216f, 0.1296f, 0.07776f }) {
        expectTransition(state.tick(metadata), true, 0, true, false);
        REQUIRE(state.snapshot().opacity == Approx(opacity));
        REQUIRE(state.snapshot().text == "Replacement");
        REQUIRE(state.snapshot().keys == "After");
        expectUsage(state.snapshot().usage, false, true, false, true);
    }

    expectTransition(state.tick(metadata), true, 0, true, false);
    REQUIRE(state.snapshot().text == "Patch");
    REQUIRE(state.snapshot().keys == "by Author");
    expectUsage(state.snapshot().usage, false, true, false, true);
}

TEST_CASE("Console reset retains its guard and delegates the final blank message to default-priority admission",
          "[console][state]") {
    ConsoleState state;
    const ConsoleState::Metadata metadata { "Patch", "Author" };
    int metadataReads = 0;
    const auto readMetadata = [&metadata, &metadataReads] {
        ++metadataReads;
        return metadata;
    };

    state.setKeys("Shortcut");
    state.setMouseUsage(MouseUsage(true, true, true, true));

    SECTION("Initial idle priority does not reset or arm a timer") {
        expectTransition(state.reset(readMetadata), false, 0, false, false);
        REQUIRE(metadataReads == 0);
        REQUIRE(state.snapshot().text.isEmpty());
        REQUIRE(state.snapshot().keys == "Shortcut");
        REQUIRE(state.snapshot().priority == 10);
        REQUIRE(state.snapshot().opacity == 1.f);
        expectUsage(state.snapshot().usage, true, true, true, true);
    }

    SECTION("A positive active priority also leaves the existing fade untouched") {
        state.write("Active", IConsole::ImportantPriority);
        state.tick(metadata);
        state.tick(metadata);
        expectTransition(state.reset(readMetadata), false, 0, false, false);
        REQUIRE(metadataReads == 0);
        REQUIRE(state.snapshot().text == "Active");
        REQUIRE(state.snapshot().keys == "Shortcut");
        REQUIRE(state.snapshot().priority == 2);
        REQUIRE(state.snapshot().opacity == Approx(0.6f));
        expectUsage(state.snapshot().usage, true, true, true, true);
        expectTransition(state.tick(metadata), true, 0, true, false);
        REQUIRE(state.snapshot().opacity == Approx(0.36f));
    }

    SECTION("Default priority clears usage and writes a blank message while retaining attribution") {
        state.write("Active");
        state.tick(metadata);
        state.tick(metadata);
        expectTransition(state.reset(readMetadata), true, 3000, true, true);
        REQUIRE(metadataReads == 1);
        REQUIRE(state.snapshot().text.isEmpty());
        REQUIRE(state.snapshot().keys == "by Author");
        REQUIRE(state.snapshot().priority == 0);
        REQUIRE(state.snapshot().opacity == 1.f);
        expectUsage(state.snapshot().usage, false, false, false, false);
        expectTransition(state.tick(metadata), true, 40, true, false);
        REQUIRE(state.snapshot().opacity == 1.f);
        expectTransition(state.tick(metadata), true, 0, true, false);
        REQUIRE(state.snapshot().opacity == Approx(0.6f));
    }

    SECTION("Negative priority admits metadata changes but rejects the final default-priority write") {
        state.write("Active", -1);
        state.tick(metadata);
        state.tick(metadata);
        expectTransition(state.reset(readMetadata), false, 0, false, false);
        REQUIRE(metadataReads == 1);
        expectTransition(state.refreshIdleMetadata({ "Not idle", "Not applied" }), false, 0, false, false);
        REQUIRE(state.snapshot().text == "Patch");
        REQUIRE(state.snapshot().keys == "by Author");
        REQUIRE(state.snapshot().priority == -1);
        REQUIRE(state.snapshot().opacity == Approx(0.6f));
        expectUsage(state.snapshot().usage, false, false, false, false);
        expectTransition(state.tick(metadata), true, 0, true, false);
        REQUIRE(state.snapshot().opacity == Approx(0.36f));
    }
}

TEST_CASE("Console idle metadata refresh initializes fallback without consuming the first timer callback",
          "[console][state]") {
    ConsoleState state;
    state.setKeys("Shortcut");
    state.setMouseUsage(MouseUsage(false, true, true, false));

    expectTransition(state.refreshIdleMetadata({ "Initial patch", "Initial author" }), true, 0, true, false);
    REQUIRE(state.snapshot().text == "Initial patch");
    REQUIRE(state.snapshot().keys == "by Initial author");
    REQUIRE(state.snapshot().priority == 10);
    REQUIRE(state.snapshot().opacity == 1.f);
    expectUsage(state.snapshot().usage, false, true, true, false);

    expectTransition(state.write("Rejected", 11), false, 0, false, false);
    expectTransition(state.reset({ "Not applied", "Not applied" }), false, 0, false, false);
    expectTransition(state.refreshIdleMetadata({ "Updated patch", "Updated author" }), true, 0, true, false);
    REQUIRE(state.snapshot().text == "Updated patch");
    REQUIRE(state.snapshot().keys == "by Updated author");
    REQUIRE(state.snapshot().priority == 10);
    REQUIRE(state.snapshot().opacity == 1.f);
    expectUsage(state.snapshot().usage, false, true, true, false);

    expectTransition(state.tick({ "Not yet idle", "Not applied" }), true, 40, true, false);
    REQUIRE(state.snapshot().text == "Updated patch");
    REQUIRE(state.snapshot().keys == "by Updated author");
    REQUIRE(state.snapshot().opacity == 1.f);
    expectTransition(state.tick({ "Not yet idle", "Not applied" }), true, 0, true, false);
    REQUIRE(state.snapshot().opacity == Approx(0.6f));
}

TEST_CASE("Console idle refresh cannot replace admitted messages even at idle priority or below the fade threshold",
          "[console][state]") {
    for (int priority : { -1, 0, 4, 10 }) {
        for (const auto* text : { "Active", "" }) {
            CAPTURE(priority, text);
            ConsoleState state;
            expectTransition(state.refreshIdleMetadata({ "Patch", "Author" }), true, 0, true, false);
            state.setKeys("Ctrl + S");
            state.setMouseUsage(MouseUsage(true, false, true, false));
            expectTransition(state.write(text, priority), true, 3000, true, priority <= 3);

            const auto expectActive = [&state, priority, text](float opacity) {
                expectTransition(state.refreshIdleMetadata({ "Blocked patch", "Blocked author" }),
                                 false, 0, false, false);
                REQUIRE(state.snapshot().text == text);
                REQUIRE(state.snapshot().keys == "Ctrl + S");
                REQUIRE(state.snapshot().priority == priority);
                REQUIRE(state.snapshot().opacity == Approx(opacity));
                expectUsage(state.snapshot().usage, true, false, true, false);
            };

            expectActive(1.f);
            expectTransition(state.tick({ "Ignored", "Ignored" }), true, 40, true, false);
            expectActive(1.f);

            for (float opacity : { 0.6f, 0.36f, 0.216f, 0.1296f, 0.07776f }) {
                expectTransition(state.tick({ "Ignored", "Ignored" }), true, 0, true, false);
                expectActive(opacity);
            }

            expectTransition(state.tick({ "Current patch", "Current author" }), true, 0, true, false);
            REQUIRE(state.snapshot().text == "Current patch");
            REQUIRE(state.snapshot().keys == "by Current author");
            REQUIRE(state.snapshot().priority == 10);
            REQUIRE(state.snapshot().opacity == 1.f);
            expectUsage(state.snapshot().usage, true, false, true, false);

            expectTransition(state.refreshIdleMetadata({ "Next patch", "" }), true, 0, true, false);
            REQUIRE(state.snapshot().text == "Next patch");
            REQUIRE(state.snapshot().keys == "by ");
            REQUIRE(state.snapshot().priority == 10);
            REQUIRE(state.snapshot().opacity == 1.f);
            expectUsage(state.snapshot().usage, true, false, true, false);

            expectTransition(state.tick({ "Latest patch", "Latest author" }), true, 0, true, false);
            REQUIRE(state.snapshot().text == "Latest patch");
            REQUIRE(state.snapshot().keys == "by Latest author");
            REQUIRE(state.snapshot().opacity == 1.f);
        }
    }
}

TEST_CASE("Console frames preserve standalone and plugin layout with grey message-only fading",
          "[console][presentation]") {
    struct Layout {
        bool plugin;
        int messageWidth;
        int keysWidth;
        float dividerX;
    };
    const std::array<Layout, 2> layouts {{
        { false, 520, 600, 603.5f },
        { true, 492, 572, 575.5f }
    }};
    ConsoleState::Snapshot snapshot;

    for (const auto& layout : layouts) {
        for (float opacity : { 1.f, 0.36f, 0.f }) {
            CAPTURE(layout.plugin, opacity);
            snapshot.opacity = opacity;
            const auto frame = ConsolePresentation::frame(640, 27, snapshot, layout.plugin);
            REQUIRE(frame.message == juce::Rectangle<int>(5, 0, layout.messageWidth, 27));
            REQUIRE(frame.keys == juce::Rectangle<int>(0, 0, layout.keysWidth, 27));
            REQUIRE(frame.divider.getStart() == juce::Point<float>(layout.dividerX, 2.f));
            REQUIRE(frame.divider.getEnd() == juce::Point<float>(layout.dividerX, 25.f));
            REQUIRE(frame.background == juce::Colour(23, 23, 23));
            REQUIRE(frame.messageInk == juce::Colour(204, 204, 204).withAlpha(opacity));
            REQUIRE(frame.keysInk == juce::Colour(102, 102, 102));
            REQUIRE(frame.dividerInk == juce::Colour(69, 69, 69));
            REQUIRE(frame.fontHeight == 15.f);
            REQUIRE(frame.mouseOpacity == 0.3f);
            REQUIRE(frame.mouseParts.empty());
        }
    }
}

TEST_CASE("Console mouse flags keep canonical constructor order and exact ordered atlas slices in both modes",
          "[console][presentation]") {
    struct Part {
        unsigned flag;
        ConsolePresentation::ImagePart standalone;
        ConsolePresentation::ImagePart plugin;
    };
    const std::array<Part, 5> parts {{
        { 1, { { 609, -1, 11, 25 }, { 37, 0, 11, 25 } },
             { { 581, -1, 11, 25 }, { 37, 0, 11, 25 } } },
        { 4, { { 620, 0, 6, 6 }, { 48, 0, 6, 6 } },
             { { 592, 0, 6, 6 }, { 48, 0, 6, 6 } } },
        { 4, { { 620, 15, 6, 6 }, { 48, 15, 6, 6 } },
             { { 592, 15, 6, 6 }, { 48, 15, 6, 6 } } },
        { 8, { { 620, 7, 6, 8 }, { 48, 7, 6, 8 } },
             { { 592, 7, 6, 8 }, { 48, 7, 6, 8 } } },
        { 2, { { 626, -1, 11, 25 }, { 54, 0, 11, 25 } },
             { { 598, -1, 11, 25 }, { 54, 0, 11, 25 } } }
    }};

    for (bool plugin : { false, true }) {
        for (unsigned flags = 0; flags < 16; ++flags) {
            CAPTURE(plugin, flags);
            ConsoleState::Snapshot snapshot;
            snapshot.usage = MouseUsage(bool(flags & 1), bool(flags & 2), bool(flags & 4), bool(flags & 8));
            const auto frame = ConsolePresentation::frame(640, 27, snapshot, plugin);
            std::size_t index = 0;

            for (const auto& part : parts) {
                if (flags & part.flag) {
                    REQUIRE(index < frame.mouseParts.size());
                    const auto& expected = plugin ? part.plugin : part.standalone;
                    REQUIRE(frame.mouseParts[index].destination == expected.destination);
                    REQUIRE(frame.mouseParts[index].source == expected.source);
                    ++index;
                }
            }

            REQUIRE(frame.mouseParts.size() == index);
        }
    }
}
