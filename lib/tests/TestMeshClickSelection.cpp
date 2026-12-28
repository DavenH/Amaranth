#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "Curve/Mesh/Vertex.h"
#include "Inter/MeshClickSelection.h"

TEST_CASE("Mesh click selection preserves cached Shift and fallback phase contracts",
          "[mesh-click-selection][selection]") {
    Vertex first;
    Vertex second;
    Vertex fallback;
    std::vector<Vertex*> selected { &first };
    Vertex* current = &second;
    std::vector<std::string> events;
    int fallbackQueries = 0;
    MeshClickSelection::Hooks hooks;
    hooks.fallback = [&] {
        ++fallbackQueries;
        return &fallback;
    };
    hooks.repaint = [&] { events.emplace_back("repaint"); };
    hooks.refreshBounds = [&] { events.emplace_back("bounds"); };
    hooks.prepareSelectedFrames = [&] { events.emplace_back("selected-frames"); };
    hooks.prepareFramesAndNotify = [&] {
        events.emplace_back("frames-notify");
        return true;
    };
    hooks.updateOpposite = [&] { events.emplace_back("opposite"); };
    const std::vector<std::string> shifted { "repaint", "bounds", "selected-frames", "frames-notify", "opposite" };
    const auto added = MeshClickSelection::apply({ selected, current, true }, true, hooks);
    REQUIRE(added.has_value());
    REQUIRE(*added);
    REQUIRE(selected == std::vector<Vertex*> { &first, &second });
    REQUIRE(current == &second);
    REQUIRE(events == shifted);
    REQUIRE(fallbackQueries == 0);

    events.clear();
    const auto removed = MeshClickSelection::apply({ selected, current, true }, true, hooks);
    REQUIRE(removed.has_value());
    REQUIRE(*removed);
    REQUIRE(selected == std::vector<Vertex*> { &first });
    REQUIRE(current == &second);
    REQUIRE(events == shifted);
    REQUIRE(fallbackQueries == 0);

    events.clear();
    current = &first;
    const auto kept = MeshClickSelection::apply({ selected, current, true }, false, hooks);
    REQUIRE(kept.has_value());
    REQUIRE_FALSE(*kept);
    REQUIRE(events == std::vector<std::string> { "frames-notify", "opposite" });
    REQUIRE(fallbackQueries == 0);

    for (const bool hidden : { false, true }) {
        CAPTURE(hidden);
        current = nullptr;
        selected = { &first };
        events.clear();
        hooks.prepareFramesAndNotify = [&] {
            events.emplace_back("frames-notify");
            REQUIRE(selected == std::vector<Vertex*> { &fallback });
            REQUIRE(current == (hidden ? nullptr : &fallback));
            return true;
        };
        const auto replaced = MeshClickSelection::apply({ selected, current, hidden }, false, hooks);
        REQUIRE(replaced.has_value());
        REQUIRE(*replaced);
        REQUIRE(events == std::vector<std::string> { "frames-notify", "opposite" });
    }
    REQUIRE(fallbackQueries == 2);

    events.clear();
    current = nullptr;
    selected = { &first };
    hooks.fallback = []() -> Vertex* { return nullptr; };
    const auto missing = MeshClickSelection::apply({ selected, current, true }, true, hooks);
    REQUIRE(missing.has_value());
    REQUIRE_FALSE(*missing);
    REQUIRE(selected == std::vector<Vertex*> { &first });
    REQUIRE(events.empty());
}

TEST_CASE("Mesh click notifications fence retired storage before the opposite update",
          "[mesh-click-selection][lifetime]") {
    struct Owner {
        std::vector<Vertex*> selected;
        Vertex* current {};
    };
    Vertex vertex;
    for (const bool retireAtNotification : { false, true }) {
        CAPTURE(retireAtNotification);
        auto owner = std::make_unique<Owner>();
        owner->current = &vertex;
        std::vector<std::string> events;
        MeshClickSelection::Hooks hooks;
        hooks.prepareFramesAndNotify = [&] {
            events.emplace_back("frames-notify");
            REQUIRE(owner->selected == std::vector<Vertex*> { &vertex });
            if (retireAtNotification) {
                owner.reset();
                return false;
            }
            return true;
        };
        hooks.updateOpposite = [&] {
            events.emplace_back("opposite");
            owner.reset();
        };
        const auto result = MeshClickSelection::apply({ owner->selected, owner->current, true }, false, hooks);
        REQUIRE(owner == nullptr);
        if (retireAtNotification) {
            REQUIRE_FALSE(result.has_value());
            REQUIRE(events == std::vector<std::string> { "frames-notify" });
        } else {
            REQUIRE(result.has_value());
            REQUIRE(*result);
            REQUIRE(events == std::vector<std::string> { "frames-notify", "opposite" });
        }
    }
}
