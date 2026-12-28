#include <memory>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include <Inter/MeshInteractionRefresh.h>
#include <UI/AsyncUIUpdateIntent.h>

namespace {

struct Source {
    bool warrants { true };
    bool active { true };
    bool realtime { true };
    bool extra { true };
    bool changed { true };
    bool lowered {};
    bool repaint { true };
};

MeshInteractionRefresh::Hooks hooksFor(Source& source, std::vector<std::string>& events) {
    MeshInteractionRefresh::Hooks hooks;
    hooks.prepareRaw = [&] {
        events.emplace_back("raw");
        return true;
    };
    hooks.updateLocal = [&] {
        events.emplace_back("local");
        return true;
    };
    hooks.queueUpdate = [&] {
        events.emplace_back("queue");
        return true;
    };
    hooks.updateOpposite = [&] {
        events.emplace_back("opposite");
        return true;
    };
    hooks.repaint = [&] {
        events.emplace_back("repaint");
        return true;
    };
    hooks.warrantsGlobalUpdate = [&] {
        events.emplace_back("warrant");
        return source.warrants;
    };
    hooks.isCurrentActive = [&] {
        events.emplace_back("active");
        return source.active;
    };
    hooks.realtime = [&] {
        events.emplace_back("realtime");
        return source.realtime;
    };
    hooks.extraUpdateCondition = [&] {
        events.emplace_back("extra");
        return source.extra;
    };
    return hooks;
}

}

TEST_CASE("Mesh refresh preserves source scope and original ordered work across active and realtime policies",
          "[mesh-interaction-refresh][source-policy]") {
    struct Scenario {
        bool warrants;
        bool active;
        bool realtime;
        bool extra;
        std::vector<std::string> expected;
    };
    const std::vector<Scenario> scenarios {
        { true, true, true, true, { "warrant", "raw", "local", "active", "realtime", "extra", "queue" } },
        { true, true, false, true, { "warrant", "raw", "local", "active", "realtime" } },
        { false, false, true, true, { "warrant", "raw", "local", "opposite" } },
        { false, false, false, true, { "warrant", "raw", "local", "opposite" } },
        { false, true, true, true, { "warrant", "raw", "local", "opposite" } },
        { true, false, true, true, { "warrant", "raw", "local", "active", "realtime" } },
        { true, true, true, false, { "warrant", "raw", "local", "active", "realtime", "extra" } }
    };
    for (const auto& scenario : scenarios) {
        CAPTURE(scenario.warrants, scenario.active, scenario.realtime, scenario.extra);
        Source source;
        source.warrants = scenario.warrants;
        source.active = scenario.active;
        source.realtime = scenario.realtime;
        source.extra = scenario.extra;
        std::vector<std::string> events;
        const auto hooks = hooksFor(source, events);
        REQUIRE(MeshInteractionRefresh::refresh({ source.changed, source.lowered, source.repaint }, hooks));
        REQUIRE(events == scenario.expected);
        REQUIRE(source.changed == !scenario.warrants);
        REQUIRE(source.repaint);
    }
}

TEST_CASE("Mesh refresh observes live post-local policy and preserves callback changes to original flags",
          "[mesh-interaction-refresh][ordering]") {
    Source source;
    std::vector<std::string> events;
    auto hooks = hooksFor(source, events);
    SECTION("Post-update queries policy after virtual raw and local work without applying the warrant gate") {
        source.warrants = false;
        source.active = false;
        source.realtime = false;
        hooks.prepareRaw = [&] {
            events.emplace_back("raw");
            source.active = true;
            return true;
        };
        hooks.updateLocal = [&] {
            events.emplace_back("local");
            source.realtime = true;
            return true;
        };
        REQUIRE(MeshInteractionRefresh::postUpdate(hooks));
        REQUIRE(events == std::vector<std::string> { "raw", "local", "active", "realtime", "extra", "queue" });
        REQUIRE(source.changed);
        REQUIRE(source.repaint);
    }
    SECTION("The active branch reads the current lowered flag after scheduling") {
        hooks.queueUpdate = [&] {
            events.emplace_back("queue");
            source.lowered = true;
            return true;
        };
        REQUIRE(MeshInteractionRefresh::refresh({ source.changed, source.lowered, source.repaint }, hooks));
        REQUIRE(source.changed);
        REQUIRE(source.lowered);
        REQUIRE(source.repaint);
    }
    SECTION("The local-only branch does not overwrite flags changed by the virtual source callback") {
        source.warrants = false;
        hooks.updateLocal = [&] {
            events.emplace_back("local");
            source.changed = false;
            return true;
        };
        REQUIRE(MeshInteractionRefresh::refresh({ source.changed, source.lowered, source.repaint }, hooks));
        REQUIRE_FALSE(source.changed);
        REQUIRE(source.repaint);
        REQUIRE(events == std::vector<std::string> { "warrant", "raw", "local", "opposite" });
    }
    SECTION("A repaint sees the pending flag and clears only that flag after returning") {
        source.changed = false;
        hooks.repaint = [&] {
            events.emplace_back("repaint");
            REQUIRE(source.repaint);
            source.changed = true;
            return true;
        };
        REQUIRE(MeshInteractionRefresh::refresh({ source.changed, source.lowered, source.repaint }, hooks));
        REQUIRE(source.changed);
        REQUIRE_FALSE(source.repaint);
        REQUIRE(events == std::vector<std::string> { "repaint" });
    }
}

TEST_CASE("Mesh refresh fences every foreign step when the actual borrowed flag owner is destroyed",
          "[mesh-interaction-refresh][lifetime]") {
    enum class RetireAt { Raw, Local, Queue, Opposite, Repaint };
    for (const auto retireAt : { RetireAt::Raw, RetireAt::Local, RetireAt::Queue, RetireAt::Opposite, RetireAt::Repaint }) {
        CAPTURE(int(retireAt));
        auto source = std::make_unique<Source>();
        source->warrants = retireAt != RetireAt::Opposite;
        source->changed = retireAt != RetireAt::Repaint;
        std::vector<std::string> events;
        auto hooks = hooksFor(*source, events);
        const auto step = [&](const char* name, RetireAt current) {
            events.emplace_back(name);
            if (retireAt == current) {
                source.reset();
                return false;
            }
            return true;
        };
        hooks.prepareRaw = [&] { return step("raw", RetireAt::Raw); };
        hooks.updateLocal = [&] { return step("local", RetireAt::Local); };
        hooks.queueUpdate = [&] { return step("queue", RetireAt::Queue); };
        hooks.updateOpposite = [&] { return step("opposite", RetireAt::Opposite); };
        hooks.repaint = [&] { return step("repaint", RetireAt::Repaint); };
        REQUIRE_FALSE(MeshInteractionRefresh::refresh({ source->changed, source->lowered, source->repaint }, hooks));
        REQUIRE(source == nullptr);
        if (retireAt == RetireAt::Raw) {
            REQUIRE(events == std::vector<std::string> { "warrant", "raw" });
        } else if (retireAt == RetireAt::Local) {
            REQUIRE(events == std::vector<std::string> { "warrant", "raw", "local" });
        } else if (retireAt == RetireAt::Queue) {
            REQUIRE(events == std::vector<std::string> { "warrant", "raw", "local", "active", "realtime", "extra", "queue" });
        } else if (retireAt == RetireAt::Opposite) {
            REQUIRE(events == std::vector<std::string> { "warrant", "raw", "local", "opposite" });
        } else {
            REQUIRE(events == std::vector<std::string> { "repaint" });
        }
    }
}

TEST_CASE("Original detail intents coalesce release before dispatch with explicit refresh retention",
          "[interaction-refresh][async-intent]") {
    AsyncUIUpdateIntent intent;
    intent.reduce();
    intent.restore();
    const auto released = intent.take();
    REQUIRE(released.detail == 0);
    REQUIRE(released.refresh);
    REQUIRE_FALSE(intent.pending());

    intent.reduce();
    const auto moving = intent.take();
    REQUIRE(moving.detail == -1);
    REQUIRE_FALSE(moving.refresh);
    intent.restore();
    const auto restored = intent.take(true);
    REQUIRE(restored.detail == 1);
    REQUIRE(restored.refresh);
    REQUIRE(intent.take(true).refresh);
    REQUIRE(intent.take().refresh);
    REQUIRE_FALSE(intent.take().refresh);
}
